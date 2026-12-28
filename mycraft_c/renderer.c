#include "renderer.h"
#include "fb_video.h"
#include "math_fx.h"
#include "textures_data.h"

#include <string.h>

/* ============================================================
 * Pre-converted RGB565 textures (static BSS, zero malloc)
 * ============================================================ */
/* Color key 0x000000 is stored as 0x0000 with parallel 1-bit mask */
static uint16_t g_tex_blk[MAX_BLOCK_ID + 1][4][64];
static uint8_t  g_tex_blk_msk[MAX_BLOCK_ID + 1][4][8]; /* 8 bytes = 64 bits */
static uint16_t g_furnace_lit[64];
static uint16_t g_tex_item[ITEM_COUNT][64];
static uint8_t  g_tex_item_msk[ITEM_COUNT][8];
static uint16_t g_tex_mob[10][4][64];
static uint8_t  g_tex_mob_msk[10][4][8];
static uint16_t g_wall_tile[TEX_WALL_W * TEX_WALL_H];

/* Software rasterizer buffers */
static uint16_t g_small_fb[(SCREEN_W / 2) * (SCREEN_H / 2)];
static uint16_t g_inv_z[SCREEN_PIXELS];
static uint16_t *g_target_fb = NULL;
static int32_t g_rw = SCREEN_W;
static int32_t g_rh = SCREEN_H;

/* Camera & frame parameters (16.16 fixed-point) */
static fx16_t g_cam_x, g_cam_y, g_cam_z;
static fx16_t g_sin_y, g_cos_y, g_sin_p, g_cos_p;
static fx16_t g_fov_fx;
static int32_t g_day_shade = 8; /* 1..8 */
static uint16_t g_sky_color = 0x867D;
static int32_t g_spin_ang = 0;

/* Fast RGB565 multiply shading (k = 0..8, zero unpack/branch!) */
static inline uint16_t shade565(uint16_t c, int32_t k) {
    if (k >= 8) return c;
    if (k <= 0) return 0;
    uint32_t rb = (((uint32_t)(c & 0xF81Fu) * (uint32_t)k) >> 3) & 0xF81Fu;
    uint32_t g  = (((uint32_t)(c & 0x07E0u) * (uint32_t)k) >> 3) & 0x07E0u;
    return (uint16_t)(rb | g);
}

static inline uint16_t blend50(uint16_t dst, uint16_t src) {
    return (uint16_t)(((dst & 0xF7DEu) >> 1) + ((src & 0xF7DEu) >> 1));
}

static inline uint16_t blend_tint_red(uint16_t c) {
    uint16_t r = (uint16_t)((((c >> 11) & 0x1Fu) + 31u) >> 1);
    uint16_t g = (uint16_t)(((c >> 5) & 0x3Fu) >> 1);
    uint16_t b = (uint16_t)((c & 0x1Fu) >> 1);
    return (uint16_t)((r << 11) | (g << 5) | b);
}

static void copy_tile_8x8(const uint32_t *src, int32_t sw, int32_t sh,
                          int32_t ox, int32_t oy, uint16_t *dst, uint8_t *msk) {
    if (msk) memset(msk, 0, 8);
    for (int32_t y = 0; y < 8; y++) {
        int32_t sy = oy + y;
        for (int32_t x = 0; x < 8; x++) {
            int32_t sx = ox + x;
            uint32_t argb = 0;
            if (sx >= 0 && sx < sw && sy >= 0 && sy < sh) {
                argb = src[sy * sw + sx];
            }
            uint32_t rgb = argb & 0x00FFFFFFu;
            int32_t idx = (y << 3) + x;
            if (rgb == 0) {
                dst[idx] = 0;
                /* msk bit stays 0 (transparent) */
            } else {
                uint16_t c = rgb888_to_565(rgb);
                if (c == 0) c = 0x0841; /* keep non-key very dark pixels opaque */
                dst[idx] = c;
                if (msk) msk[y] |= (uint8_t)(1u << x);
            }
        }
    }
}

void renderer_init(void) {
    memset(g_tex_blk, 0, sizeof(g_tex_blk));
    memset(g_tex_blk_msk, 0xFF, sizeof(g_tex_blk_msk));
    memset(g_tex_item, 0, sizeof(g_tex_item));
    memset(g_tex_item_msk, 0, sizeof(g_tex_item_msk));
    memset(g_tex_mob, 0, sizeof(g_tex_mob));
    memset(g_tex_mob_msk, 0, sizeof(g_tex_mob_msk));

    /* Exact tile map from original Renderer3D.java for blocks.png (88x96) */
    static const uint8_t map1to32[33] = {
        0, 0, 8, 16, 24, 32, 40, 48, 57, 2, 10,
        18, 26, 34, 42, 50, 59, 72, 0, 75, 57,
        80, 4, 12, 20, 28, 36, 44, 52, 60, 68, 76, 84
    };
    for (int32_t id = 1; id <= 32; id++) {
        if (id == 18) continue;
        int32_t v = map1to32[id];
        int32_t bx = ((v >> 3) & 15) * 8;
        int32_t by = ((v >> 1) & 3) * 24;
        copy_tile_8x8(TEX_BLOCKS_DATA, TEX_BLOCKS_W, TEX_BLOCKS_H, bx, by,      g_tex_blk[id][0], g_tex_blk_msk[id][0]);
        copy_tile_8x8(TEX_BLOCKS_DATA, TEX_BLOCKS_W, TEX_BLOCKS_H, bx, by + 8,  g_tex_blk[id][1], g_tex_blk_msk[id][1]);
        copy_tile_8x8(TEX_BLOCKS_DATA, TEX_BLOCKS_W, TEX_BLOCKS_H, bx, by + 16, g_tex_blk[id][2], g_tex_blk_msk[id][2]);
        if ((v & 1) && bx + 8 <= TEX_BLOCKS_W) {
            copy_tile_8x8(TEX_BLOCKS_DATA, TEX_BLOCKS_W, TEX_BLOCKS_H, bx + 8, by, g_tex_blk[id][3], g_tex_blk_msk[id][3]);
        } else {
            copy_tile_8x8(TEX_BLOCKS_DATA, TEX_BLOCKS_W, TEX_BLOCKS_H, bx, by + 8, g_tex_blk[id][3], g_tex_blk_msk[id][3]);
        }
    }
    /* Row 4 (y=72..95): IDs 53..63 */
    for (int32_t k = 0; k < 11; k++) {
        int32_t bid = 53 + k;
        int32_t bx = k * 8;
        copy_tile_8x8(TEX_BLOCKS_DATA, TEX_BLOCKS_W, TEX_BLOCKS_H, bx, 72, g_tex_blk[bid][0], g_tex_blk_msk[bid][0]);
        copy_tile_8x8(TEX_BLOCKS_DATA, TEX_BLOCKS_W, TEX_BLOCKS_H, bx, 80, g_tex_blk[bid][1], g_tex_blk_msk[bid][1]);
        copy_tile_8x8(TEX_BLOCKS_DATA, TEX_BLOCKS_W, TEX_BLOCKS_H, bx, 88, g_tex_blk[bid][2], g_tex_blk_msk[bid][2]);
        copy_tile_8x8(TEX_BLOCKS_DATA, TEX_BLOCKS_W, TEX_BLOCKS_H, bx, 80, g_tex_blk[bid][3], g_tex_blk_msk[bid][3]);
    }
    /* Lit furnace front (64, 8) */
    copy_tile_8x8(TEX_BLOCKS_DATA, TEX_BLOCKS_W, TEX_BLOCKS_H, 64, 8, g_furnace_lit, NULL);
    /* Lava (32) fill all faces */
    memcpy(g_tex_blk[32][1], g_tex_blk[32][0], sizeof(g_tex_blk[32][0]));
    memcpy(g_tex_blk[32][2], g_tex_blk[32][0], sizeof(g_tex_blk[32][0]));
    memcpy(g_tex_blk[32][3], g_tex_blk[32][0], sizeof(g_tex_blk[32][0]));

    /* Special blocks from blocksa.png (40x40) */
    static const uint8_t aMap[] = {
        40,0,0,0, 41,0,1,0, 42,0,2,0, 43,0,3,0,
        44,0,4,0, 45,0,2,1, 46,0,4,1,
        47,0,0,1, 47,1,0,2,
        48,0,1,1, 48,1,1,2, 48,2,1,3,
        49,0,3,1, 49,1,3,2, 49,2,3,3,
        50,0,4,2, 51,0,4,3,
        18,0,0,3, 18,1,0,3, 64,0,2,2, 65,0,2,3,
        66,0,0,4, 67,0,1,4, 67,1,3,4, 68,0,2,4, 68,1,3,4, 69,0,4,4
    };
    for (size_t i = 0; i < sizeof(aMap); i += 4) {
        int32_t bid = aMap[i], f = aMap[i + 1], cx = aMap[i + 2] * 8, cy = aMap[i + 3] * 8;
        copy_tile_8x8(TEX_BLOCKSA_DATA, TEX_BLOCKSA_W, TEX_BLOCKSA_H, cx, cy,
                      g_tex_blk[bid][f], g_tex_blk_msk[bid][f]);
    }
    memcpy(g_tex_blk[18][2], g_tex_blk[18][0], sizeof(g_tex_blk[18][0]));
    memcpy(g_tex_blk_msk[18][2], g_tex_blk_msk[18][0], 8);
    memcpy(g_tex_blk[67][2], g_tex_blk[63][0], sizeof(g_tex_blk[63][0]));
    memcpy(g_tex_blk[67][3], g_tex_blk[67][1], sizeof(g_tex_blk[67][1]));
    memcpy(g_tex_blk[68][2], g_tex_blk[63][0], sizeof(g_tex_blk[63][0]));
    memcpy(g_tex_blk[68][3], g_tex_blk[68][1], sizeof(g_tex_blk[68][1]));
    memcpy(g_tex_blk[69][1], g_tex_blk[69][0], sizeof(g_tex_blk[69][0]));
    memcpy(g_tex_blk[69][2], g_tex_blk[69][0], sizeof(g_tex_blk[69][0]));

    /* Items from items.png (72x72 = 9x9) */
    int32_t cols = TEX_ITEMS_W / 8;
    int32_t rows = TEX_ITEMS_H / 8;
    for (int32_t r = 0; r < rows && r < 9; r++) {
        for (int32_t c = 0; c < cols; c++) {
            int32_t idx;
            if (cols == 9) {
                if (c == 8) {
                    idx = (r < 5) ? (61 + r) : ((r - 5) * 10 + 59);
                } else if (r < 7) {
                    idx = r * 8 + c;
                } else {
                    idx = r * 10 + c;
                }
            } else {
                idx = r * cols + c;
            }
            if (idx < 0 || idx >= ITEM_COUNT) continue;
            copy_tile_8x8(TEX_ITEMS_DATA, TEX_ITEMS_W, TEX_ITEMS_H, c * 8, r * 8,
                          g_tex_item[idx], g_tex_item_msk[idx]);
        }
    }

    /* Mobs from mobs.png (80x32) */
    static const uint8_t mCoords[20] = { 0,0, 16,0, 0,16, 16,16, 32,0, 32,16, 48,0, 64,0, 48,16, 64,16 };
    for (int32_t m = 0; m < 10; m++) {
        int32_t ox = mCoords[m * 2];
        int32_t oy = mCoords[m * 2 + 1];
        copy_tile_8x8(TEX_MOBS_DATA, TEX_MOBS_W, TEX_MOBS_H, ox,     oy,     g_tex_mob[m][0], g_tex_mob_msk[m][0]);
        copy_tile_8x8(TEX_MOBS_DATA, TEX_MOBS_W, TEX_MOBS_H, ox + 8, oy,     g_tex_mob[m][1], g_tex_mob_msk[m][1]);
        copy_tile_8x8(TEX_MOBS_DATA, TEX_MOBS_W, TEX_MOBS_H, ox,     oy + 8, g_tex_mob[m][2], g_tex_mob_msk[m][2]);
        copy_tile_8x8(TEX_MOBS_DATA, TEX_MOBS_W, TEX_MOBS_H, ox + 8, oy + 8, g_tex_mob[m][3], g_tex_mob_msk[m][3]);
    }
    /* End Crystal item icon (191 -> idx 90) */
    memcpy(g_tex_item[90], g_tex_mob[MOB_CRYSTAL][2], sizeof(g_tex_item[90]));
    memcpy(g_tex_item_msk[90], g_tex_mob_msk[MOB_CRYSTAL][2], 8);

    /* Menu background tile wall.png (darkened 50%) */
    for (int32_t i = 0; i < TEX_WALL_W * TEX_WALL_H; i++) {
        uint32_t c = TEX_WALL_DATA[i];
        uint8_t r = (uint8_t)(((c >> 16) & 0xFFu) >> 1);
        uint8_t g = (uint8_t)(((c >> 8) & 0xFFu) >> 1);
        uint8_t b = (uint8_t)((c & 0xFFu) >> 1);
        g_wall_tile[i] = pack_rgb565(r, g, b);
    }
}

void renderer_mark_vis_dirty(void) {
    /* Kept for API compatibility */
}

uint16_t renderer_get_sky_color(void) {
    return g_sky_color;
}

void renderer_draw_menu_bg(void) {
    for (int32_t y = 0; y < SCREEN_H; y++) {
        const uint16_t *src = g_wall_tile + (y % TEX_WALL_H) * TEX_WALL_W;
        uint16_t *dst = g_backbuffer + y * SCREEN_W;
        for (int32_t x = 0; x < SCREEN_W; x++) {
            dst[x] = src[x % TEX_WALL_W];
        }
    }
}

static int32_t get_tex_block(uint8_t id) {
    if (id == 20 || (id >= 33 && id <= 36) || (id >= 70 && id <= 72)) return 8;
    if ((id >= 37 && id <= 39) || id == 73) return 19;
    if (id > MAX_BLOCK_ID) return 1;
    return id;
}

static void get_face_tex(uint8_t id, int32_t side, const uint16_t **out_px, const uint8_t **out_msk) {
    if ((id == 8 || id == 20) && side == 3) {
        *out_px = g_tex_blk[8][3]; *out_msk = NULL; return;
    }
    if (id == 70 && side == 2) { *out_px = g_tex_blk[8][3]; *out_msk = NULL; return; }
    if (id == 71 && side == 4) { *out_px = g_tex_blk[8][3]; *out_msk = NULL; return; }
    if (id == 72 && side == 5) { *out_px = g_tex_blk[8][3]; *out_msk = NULL; return; }
    if (id >= 33 && id <= 36 && side == (id - 33) + 2) {
        *out_px = g_furnace_lit; *out_msk = NULL; return;
    }
    if (id == 16 && side == 3) { *out_px = g_tex_blk[16][3]; *out_msk = NULL; return; }
    if (id == 19 && side == 3) { *out_px = g_tex_blk[19][3]; *out_msk = NULL; return; }
    if (id >= 37 && id <= 39 && side == (id - 37) + 2) {
        *out_px = g_tex_blk[19][3]; *out_msk = NULL; return;
    }
    if (id == 73 && side == 5) { *out_px = g_tex_blk[19][3]; *out_msk = NULL; return; }

    int32_t tb = get_tex_block(id);
    int32_t face = (side == 0) ? 0 : (side == 1 ? 2 : 1);
    *out_px = g_tex_blk[tb][face];
    if (id == 45 || id == 5 || id == 7 || id == 18 || id == 44 ||
        (id >= 40 && id <= 52) || (id >= 64 && id <= 69)) {
        *out_msk = g_tex_blk_msk[tb][face];
    } else {
        *out_msk = NULL;
    }
}

void renderer_draw_icon(int32_t id, int32_t x, int32_t y, int32_t sz) {
    if (sz <= 0) return;
    const uint16_t *px = NULL;
    const uint8_t *msk = NULL;
    if (id >= 1 && id <= MAX_BLOCK_ID) {
        int32_t icon_face = 1;
        if (id == 8 || id == 16 || id == 19 || id == 20 || (id >= 37 && id <= 39)) icon_face = 3;
        else if (id == 1 || id == 18 || id == 25 || id == 26 || id == 32 ||
                 (id >= 64 && id <= 69) || (id >= 40 && id <= 51 && id != 47 && id != 48 && id != 49)) icon_face = 0;
        int32_t tb = get_tex_block((uint8_t)id);
        px = g_tex_blk[tb][icon_face];
        if ((id >= 40 && id <= 51) || id == 64 || id == 65 || id == 66)
            msk = g_tex_blk_msk[tb][icon_face];
    } else if (id >= ITEM_START && id < ITEM_START + ITEM_COUNT) {
        int32_t idx = id - ITEM_START;
        px = g_tex_item[idx];
        msk = g_tex_item_msk[idx];
    } else {
        return;
    }

    for (int32_t dy = 0; dy < sz; dy++) {
        int32_t py = y + dy;
        if ((uint32_t)py >= SCREEN_H) continue;
        int32_t ty = (dy << 3) / sz;
        uint16_t *dst = g_backbuffer + py * SCREEN_W;
        for (int32_t dx = 0; dx < sz; dx++) {
            int32_t pxx = x + dx;
            if ((uint32_t)pxx >= SCREEN_W) continue;
            int32_t tx = (dx << 3) / sz;
            if (msk && !(msk[ty] & (1u << tx))) continue;
            uint16_t c = px[(ty << 3) + tx];
            if (c != 0 || !msk) dst[pxx] = c;
        }
    }
}

/* ============================================================
 * Fixed-Point 3D Transform, Near-Clip & Rasterizer
 * ============================================================ */
typedef struct {
    fx16_t x, y, z;
    int32_t u, v; /* 0..FX_ONE * 8 (fixed 16.16 texel coords) */
} Vert;

typedef struct {
    int32_t sx, sy;
    int32_t iz; /* inverse z scaled: (1 << 24) / z */
    int32_t u, v; /* 16.16 texel coords 0..7*FX_ONE */
} PVert;

static inline void world_to_cam(fx16_t wx, fx16_t wy, fx16_t wz, fx16_t *ox, fx16_t *oy, fx16_t *oz) {
    fx16_t dx = wx - g_cam_x;
    fx16_t dy = wy - g_cam_y;
    fx16_t dz = wz - g_cam_z;
    /* Rotate around Y (yaw) */
    fx16_t rx = FX_MUL(dx, g_cos_y) - FX_MUL(dz, g_sin_y);
    fx16_t rz = FX_MUL(dx, g_sin_y) + FX_MUL(dz, g_cos_y);
    /* Rotate around X (pitch) */
    *ox = rx;
    *oy = FX_MUL(dy, g_cos_p) - FX_MUL(rz, g_sin_p);
    *oz = FX_MUL(dy, g_sin_p) + FX_MUL(rz, g_cos_p);
}

static inline void project_vert(const Vert *v, PVert *p) {
    fx16_t z = v->z;
    if (z < (FX_ONE >> 4)) z = (FX_ONE >> 4);
    /* iz in [0..65535]: scale so z=0.5 -> ~16384, z=1 -> ~8192, z=16 -> ~512 */
    int32_t iz = (int32_t)(((int64_t)8192 << FX_SHIFT) / z);
    if (iz > 65535) iz = 65535;
    if (iz < 1) iz = 1;
    p->iz = iz;
    p->sx = (g_rw >> 1) + (int32_t)(((int64_t)FX_MUL(v->x, g_fov_fx)) / z);
    p->sy = (g_rh >> 1) - (int32_t)(((int64_t)FX_MUL(v->y, g_fov_fx)) / z);
    p->u = v->u;
    p->v = v->v;
}

static void draw_tri_affine(const PVert *v0, const PVert *v1, const PVert *v2,
                            const uint16_t *tex, const uint8_t *msk,
                            int32_t shade, int32_t flags) {
    /* flags: bit 0 = translucent 50%, bit 1 = hurt red flash */
    const PVert *a = v0, *b = v1, *c = v2;
    if (a->sy > b->sy) { const PVert *t = a; a = b; b = t; }
    if (b->sy > c->sy) { const PVert *t = b; b = c; c = t; }
    if (a->sy > b->sy) { const PVert *t = a; a = b; b = t; }

    int32_t total_h = c->sy - a->sy;
    if (total_h <= 0 || a->sy >= g_rh || c->sy < 0) return;

    int32_t y_start = a->sy < 0 ? 0 : a->sy;
    int32_t y_end   = c->sy >= g_rh ? (g_rh - 1) : c->sy;
    int32_t mid_h = b->sy - a->sy;
    int32_t bot_h = c->sy - b->sy;

    for (int32_t y = y_start; y <= y_end; y++) {
        int32_t second = (y >= b->sy);
        int32_t t_ac = ((y - a->sy) << 12) / total_h;
        int32_t x1 = a->sx + (((c->sx - a->sx) * t_ac) >> 12);
        int32_t z1 = a->iz + (((c->iz - a->iz) * t_ac) >> 12);
        int32_t u1 = a->u  + (int32_t)(((int64_t)(c->u - a->u) * t_ac) >> 12);
        int32_t vv1 = a->v + (int32_t)(((int64_t)(c->v - a->v) * t_ac) >> 12);

        int32_t x2, z2, u2, vv2;
        if (!second && mid_h > 0) {
            int32_t t_ab = ((y - a->sy) << 12) / mid_h;
            x2 = a->sx + (((b->sx - a->sx) * t_ab) >> 12);
            z2 = a->iz + (((b->iz - a->iz) * t_ab) >> 12);
            u2 = a->u  + (int32_t)(((int64_t)(b->u - a->u) * t_ab) >> 12);
            vv2 = a->v + (int32_t)(((int64_t)(b->v - a->v) * t_ab) >> 12);
        } else if (bot_h > 0) {
            int32_t t_bc = ((y - b->sy) << 12) / bot_h;
            x2 = b->sx + (((c->sx - b->sx) * t_bc) >> 12);
            z2 = b->iz + (((c->iz - b->iz) * t_bc) >> 12);
            u2 = b->u  + (int32_t)(((int64_t)(c->u - b->u) * t_bc) >> 12);
            vv2 = b->v + (int32_t)(((int64_t)(c->v - b->v) * t_bc) >> 12);
        } else {
            continue;
        }

        if (x1 > x2) {
            int32_t tmp;
            tmp = x1; x1 = x2; x2 = tmp;
            tmp = z1; z1 = z2; z2 = tmp;
            tmp = u1; u1 = u2; u2 = tmp;
            tmp = vv1; vv1 = vv2; vv2 = tmp;
        }
        int32_t span = x2 - x1;
        if (span <= 0) continue;

        int32_t sx0 = x1 < 0 ? 0 : x1;
        int32_t sx1 = x2 >= g_rw ? (g_rw - 1) : x2;
        if (sx0 > sx1) continue;

        int32_t dz = (z2 - z1) / span;
        int32_t du = (u2 - u1) / span;
        int32_t dv = (vv2 - vv1) / span;
        int32_t skip = sx0 - x1;
        int32_t cz = z1 + dz * skip;
        int32_t cu = u1 + du * skip;
        int32_t cv = vv1 + dv * skip;

        int32_t row_off = y * g_rw;
        uint16_t *fb_row = g_target_fb + row_off;
        uint16_t *z_row  = g_inv_z + row_off;

        if (!msk && flags == 0) {
            /* Fast path: opaque solid block face (zero branches except Z!) */
            for (int32_t x = sx0; x <= sx1; x++) {
                uint16_t iz = (uint16_t)cz;
                if (iz > z_row[x]) {
                    int32_t tx = (cu >> 16) & 7;
                    int32_t ty = (cv >> 16) & 7;
                    uint16_t col = tex[(ty << 3) + tx];
                    col = shade565(col, shade);
                    if (g_settings.fog_enabled && iz < 1500) {
                        col = blend50(col, g_sky_color);
                    }
                    fb_row[x] = col;
                    z_row[x] = iz;
                }
                cz += dz; cu += du; cv += dv;
            }
        } else {
            for (int32_t x = sx0; x <= sx1; x++) {
                uint16_t iz = (uint16_t)cz;
                if (iz > z_row[x]) {
                    int32_t tx = (cu >> 16) & 7;
                    int32_t ty = (cv >> 16) & 7;
                    if (msk && !(msk[ty] & (1u << tx))) {
                        cz += dz; cu += du; cv += dv;
                        continue;
                    }
                    uint16_t col = tex[(ty << 3) + tx];
                    col = shade565(col, shade);
                    if (flags & 2) col = blend_tint_red(col);
                    if (flags & 1) {
                        fb_row[x] = blend50(fb_row[x], col);
                    } else {
                        if (g_settings.fog_enabled && iz < 1500) {
                            col = blend50(col, g_sky_color);
                        }
                        fb_row[x] = col;
                        z_row[x] = iz;
                    }
                }
                cz += dz; cu += du; cv += dv;
            }
        }
    }
}

static void draw_quad_3d(fx16_t x0, fx16_t y0, fx16_t z0,
                         fx16_t x1, fx16_t y1, fx16_t z1,
                         fx16_t x2, fx16_t y2, fx16_t z2,
                         fx16_t x3, fx16_t y3, fx16_t z3,
                         const uint16_t *tex, const uint8_t *msk,
                         int32_t shade, int32_t flags) {
    static const fx16_t NEAR_Z = (FX_ONE >> 3); /* 0.125 */
    Vert in_v[4], out_v[8];
    world_to_cam(x0, y0, z0, &in_v[0].x, &in_v[0].y, &in_v[0].z);
    in_v[0].u = 0; in_v[0].v = 0;
    world_to_cam(x1, y1, z1, &in_v[1].x, &in_v[1].y, &in_v[1].z);
    in_v[1].u = (7 * FX_ONE) + (FX_ONE - 1); in_v[1].v = 0;
    world_to_cam(x2, y2, z2, &in_v[2].x, &in_v[2].y, &in_v[2].z);
    in_v[2].u = (7 * FX_ONE) + (FX_ONE - 1); in_v[2].v = (7 * FX_ONE) + (FX_ONE - 1);
    world_to_cam(x3, y3, z3, &in_v[3].x, &in_v[3].y, &in_v[3].z);
    in_v[3].u = 0; in_v[3].v = (7 * FX_ONE) + (FX_ONE - 1);

    /* Quick reject: all behind near plane */
    if (in_v[0].z < NEAR_Z && in_v[1].z < NEAR_Z && in_v[2].z < NEAR_Z && in_v[3].z < NEAR_Z)
        return;

    /* Clip against z = NEAR_Z */
    int32_t n_out = 0;
    for (int32_t i = 0; i < 4; i++) {
        const Vert *cur = &in_v[i];
        const Vert *nxt = &in_v[(i + 1) & 3];
        int cur_in = (cur->z >= NEAR_Z);
        int nxt_in = (nxt->z >= NEAR_Z);
        if (cur_in) out_v[n_out++] = *cur;
        if (cur_in != nxt_in) {
            fx16_t dz = nxt->z - cur->z;
            if (dz == 0) continue;
            int32_t t = (int32_t)(((int64_t)(NEAR_Z - cur->z) * 4096) / dz);
            Vert iv;
            iv.x = cur->x + (int32_t)(((int64_t)(nxt->x - cur->x) * t) >> 12);
            iv.y = cur->y + (int32_t)(((int64_t)(nxt->y - cur->y) * t) >> 12);
            iv.z = NEAR_Z;
            iv.u = cur->u + (int32_t)(((int64_t)(nxt->u - cur->u) * t) >> 12);
            iv.v = cur->v + (int32_t)(((int64_t)(nxt->v - cur->v) * t) >> 12);
            out_v[n_out++] = iv;
        }
    }
    if (n_out < 3) return;

    PVert pv[8];
    int32_t min_x = 9999, max_x = -9999, min_y = 9999, max_y = -9999;
    for (int32_t i = 0; i < n_out; i++) {
        project_vert(&out_v[i], &pv[i]);
        if (pv[i].sx < min_x) min_x = pv[i].sx;
        if (pv[i].sx > max_x) max_x = pv[i].sx;
        if (pv[i].sy < min_y) min_y = pv[i].sy;
        if (pv[i].sy > max_y) max_y = pv[i].sy;
    }
    if (max_x < 0 || min_x >= g_rw || max_y < 0 || min_y >= g_rh) return;

    for (int32_t i = 1; i < n_out - 1; i++) {
        draw_tri_affine(&pv[0], &pv[i], &pv[i + 1], tex, msk, shade, flags);
    }
}

static void draw_line_3d(fx16_t x0, fx16_t y0, fx16_t z0,
                         fx16_t x1, fx16_t y1, fx16_t z1, uint16_t col) {
    fx16_t ax, ay, az, bx, by, bz;
    world_to_cam(x0, y0, z0, &ax, &ay, &az);
    world_to_cam(x1, y1, z1, &bx, &by, &bz);
    const fx16_t NEAR_Z = (FX_ONE >> 3);
    if (az < NEAR_Z && bz < NEAR_Z) return;
    if (az < NEAR_Z) {
        int32_t t = (int32_t)(((int64_t)(NEAR_Z - az) * 4096) / (bz - az));
        ax += (int32_t)(((int64_t)(bx - ax) * t) >> 12);
        ay += (int32_t)(((int64_t)(by - ay) * t) >> 12);
        az = NEAR_Z;
    } else if (bz < NEAR_Z) {
        int32_t t = (int32_t)(((int64_t)(NEAR_Z - bz) * 4096) / (az - bz));
        bx += (int32_t)(((int64_t)(ax - bx) * t) >> 12);
        by += (int32_t)(((int64_t)(ay - by) * t) >> 12);
        bz = NEAR_Z;
    }
    int32_t sx0 = (g_rw >> 1) + (int32_t)(((int64_t)FX_MUL(ax, g_fov_fx)) / az);
    int32_t sy0 = (g_rh >> 1) - (int32_t)(((int64_t)FX_MUL(ay, g_fov_fx)) / az);
    int32_t sx1 = (g_rw >> 1) + (int32_t)(((int64_t)FX_MUL(bx, g_fov_fx)) / bz);
    int32_t sy1 = (g_rh >> 1) - (int32_t)(((int64_t)FX_MUL(by, g_fov_fx)) / bz);

    int32_t dx = sx1 - sx0; if (dx < 0) dx = -dx;
    int32_t dy = sy1 - sy0; if (dy < 0) dy = -dy;
    int32_t stx = sx0 < sx1 ? 1 : -1;
    int32_t sty = sy0 < sy1 ? 1 : -1;
    int32_t err = dx - dy;
    int32_t steps = 320;
    while (steps-- > 0) {
        if ((uint32_t)sx0 < (uint32_t)g_rw && (uint32_t)sy0 < (uint32_t)g_rh)
            g_target_fb[sy0 * g_rw + sx0] = col;
        if (sx0 == sx1 && sy0 == sy1) break;
        int32_t e2 = err << 1;
        if (e2 > -dy) { err -= dy; sx0 += stx; }
        if (e2 <  dx) { err += dx; sy0 += sty; }
    }
}

static void draw_box_outline(int32_t bx, int32_t by, int32_t bz, uint16_t col) {
    fx16_t pad = 328; /* ~0.005 */
    fx16_t x0 = INT_TO_FX(bx) - pad, x1 = INT_TO_FX(bx + 1) + pad;
    fx16_t y0 = INT_TO_FX(by) - pad, y1 = INT_TO_FX(by + 1) + pad;
    fx16_t z0 = INT_TO_FX(bz) - pad, z1 = INT_TO_FX(bz + 1) + pad;
    draw_line_3d(x0,y0,z0, x1,y0,z0, col);
    draw_line_3d(x1,y0,z0, x1,y0,z1, col);
    draw_line_3d(x1,y0,z1, x0,y0,z1, col);
    draw_line_3d(x0,y0,z1, x0,y0,z0, col);
    draw_line_3d(x0,y1,z0, x1,y1,z0, col);
    draw_line_3d(x1,y1,z0, x1,y1,z1, col);
    draw_line_3d(x1,y1,z1, x0,y1,z1, col);
    draw_line_3d(x0,y1,z1, x0,y1,z0, col);
    draw_line_3d(x0,y0,z0, x0,y1,z0, col);
    draw_line_3d(x1,y0,z0, x1,y1,z0, col);
    draw_line_3d(x1,y0,z1, x1,y1,z1, col);
    draw_line_3d(x0,y0,z1, x0,y1,z1, col);
}

static void draw_textured_box(fx16_t cx, fx16_t by, fx16_t cz,
                              fx16_t w, fx16_t h, fx16_t d,
                              int32_t yaw,
                              const uint16_t *t_top, const uint8_t *m_top,
                              const uint16_t *t_side, const uint8_t *m_side,
                              const uint16_t *t_front, const uint8_t *m_front,
                              const uint16_t *t_back, const uint8_t *m_back,
                              int32_t flags) {
    fx16_t hw = w >> 1, hd = d >> 1;
    fx16_t s = fx_sin(yaw), c = fx_cos(yaw);
    fx16_t lx[4] = { -hw,  hw,  hw, -hw };
    fx16_t lz[4] = { -hd, -hd,  hd,  hd };
    fx16_t wx[4], wz[4];
    for (int32_t i = 0; i < 4; i++) {
        wx[i] = cx + FX_MUL(lx[i], c) + FX_MUL(lz[i], s);
        wz[i] = cz - FX_MUL(lx[i], s) + FX_MUL(lz[i], c);
    }
    fx16_t y0 = by, y1 = by + h;
    int32_t sh_top = g_day_shade;
    int32_t sh_side = (g_day_shade * 6) / 8; if (sh_side < 1) sh_side = 1;
    int32_t sh_front = (g_day_shade * 7) / 8; if (sh_front < 1) sh_front = 1;

    draw_quad_3d(wx[0],y1,wz[0], wx[1],y1,wz[1], wx[2],y1,wz[2], wx[3],y1,wz[3], t_top, m_top, sh_top, flags);
    draw_quad_3d(wx[0],y1,wz[0], wx[1],y1,wz[1], wx[1],y0,wz[1], wx[0],y0,wz[0], t_back, m_back, sh_side, flags);
    draw_quad_3d(wx[2],y1,wz[2], wx[3],y1,wz[3], wx[3],y0,wz[3], wx[2],y0,wz[2], t_front, m_front, sh_front, flags);
    draw_quad_3d(wx[3],y1,wz[3], wx[0],y1,wz[0], wx[0],y0,wz[0], wx[3],y0,wz[3], t_side, m_side, sh_side, flags);
    draw_quad_3d(wx[1],y1,wz[1], wx[2],y1,wz[2], wx[2],y0,wz[2], wx[1],y0,wz[1], t_side, m_side, sh_side, flags);
}

static void update_sky_light(void) {
    if (g_world.dim == DIM_END) {
        g_day_shade = 6;
        g_sky_color = pack_rgb565(12, 8, 22);
        return;
    }
    if (g_world.dim == DIM_NETHER) {
        g_day_shade = 6;
        g_sky_color = pack_rgb565(64, 12, 12);
        return;
    }
    int32_t t = g_world.world_time;
    int32_t light = 8;
    if (t < 12000) {
        light = 8;
    } else if (t < 14000) {
        light = 8 - ((t - 12000) * 6) / 2000;
    } else if (t < 22000) {
        light = 2;
    } else {
        light = 2 + ((t - 22000) * 6) / 2000;
    }
    g_day_shade = fx_clamp(light, 2, 8);
    uint8_t sr = (uint8_t)((135 * g_day_shade) >> 3);
    uint8_t sg = (uint8_t)((206 * g_day_shade) >> 3);
    uint8_t sb = (uint8_t)((235 * g_day_shade) >> 3);
    if (sb < 24) sb = 24;
    g_sky_color = pack_rgb565(sr, sg, sb);
}

void renderer_render_world(void) {
    g_spin_ang = (g_spin_ang + 12) & 1023;
    update_sky_light();

    int32_t scale = (g_settings.render_scale == 2) ? 2 : 1;
    g_rw = SCREEN_W / scale;
    g_rh = SCREEN_H / scale;
    g_target_fb = (scale == 2) ? g_small_fb : g_backbuffer;
    g_fov_fx = INT_TO_FX(g_rh); /* ~60-65 deg vertical FOV */

    /* Clear color & inverse-Z buffer */
    int32_t total = g_rw * g_rh;
    uint32_t sky_pair = ((uint32_t)g_sky_color << 16) | g_sky_color;
    uint32_t *fb32 = (uint32_t *)g_target_fb;
    for (int32_t i = 0; i < (total >> 1); i++) fb32[i] = sky_pair;
    memset(g_inv_z, 0, (size_t)total * sizeof(uint16_t));

    fx16_t eye_h = g_world.crouching ? (FX_ONE * 13 / 10) : (FX_ONE * 16 / 10);
    fx16_t bob_y = 0;
    if (g_settings.bobbing && g_world.on_ground && !g_world.flying) {
        bob_y = FX_MUL(fx_sin(FX_TO_INT(g_world.walk_dist * 160)), FX_ONE / 25);
    }
    g_cam_x = g_world.px;
    g_cam_y = g_world.py + eye_h + bob_y;
    g_cam_z = g_world.pz;

    g_sin_y = fx_sin(g_world.yaw);
    g_cos_y = fx_cos(g_world.yaw);
    g_sin_p = fx_sin(g_world.pitch);
    g_cos_p = fx_cos(g_world.pitch);

    int32_t rad = fx_clamp(g_settings.view_dist, 4, 10);
    int32_t pcx = FX_TO_INT(g_cam_x);
    int32_t pcy = FX_TO_INT(g_cam_y);
    int32_t pcz = FX_TO_INT(g_cam_z);

    int32_t x0 = fx_max(0, pcx - rad), x1 = fx_min(g_world.w - 1, pcx + rad);
    int32_t y0 = fx_max(0, pcy - rad), y1 = fx_min(g_world.h - 1, pcy + rad);
    int32_t z0 = fx_max(0, pcz - rad), z1 = fx_min(g_world.d - 1, pcz + rad);

    int32_t sh_top   = g_day_shade;
    int32_t sh_bot   = fx_max(1, (g_day_shade * 5) >> 3);
    int32_t sh_z     = fx_max(1, (g_day_shade * 7) >> 3);
    int32_t sh_x     = fx_max(1, (g_day_shade * 6) >> 3);

    /* Pass 1: Solid opaque blocks */
    for (int32_t y = y0; y <= y1; y++) {
        fx16_t fy0 = INT_TO_FX(y), fy1 = INT_TO_FX(y + 1);
        for (int32_t z = z0; z <= z1; z++) {
            fx16_t fz0 = INT_TO_FX(z), fz1 = INT_TO_FX(z + 1);
            int32_t dz_i = z - pcz;
            for (int32_t x = x0; x <= x1; x++) {
                uint8_t id = g_world.blocks[w_idx(x, y, z)];
                if (id == BLK_AIR || id == BLK_WATER || id == BLK_LAVA) continue;
                int32_t dx_i = x - pcx;
                if (dx_i * dx_i + dz_i * dz_i > rad * rad + 2) continue;

                fx16_t fx0 = INT_TO_FX(x), fx1 = INT_TO_FX(x + 1);

                /* Special X-cross blocks: wheat, fire, tall grass, sapling, cobweb */
                if ((id >= 40 && id <= 44) || id == 46 || id == 65 || id == 66) {
                    const uint16_t *tx = g_tex_blk[id][0];
                    const uint8_t *ms = g_tex_blk_msk[id][0];
                    int32_t sh = (id == 44) ? 8 : sh_top;
                    fx16_t p1 = fx0 + (FX_ONE / 6), p2 = fx1 - (FX_ONE / 6);
                    fx16_t q1 = fz0 + (FX_ONE / 6), q2 = fz1 - (FX_ONE / 6);
                    draw_quad_3d(p1,fy1,q1, p2,fy1,q2, p2,fy0,q2, p1,fy0,q1, tx, ms, sh, 0);
                    draw_quad_3d(p1,fy1,q2, p2,fy1,q1, p2,fy0,q1, p1,fy0,q2, tx, ms, sh, 0);
                    continue;
                }
                /* Torch (47) */
                if (id == 47) {
                    const uint16_t *tx = g_tex_blk[47][1];
                    const uint8_t *ms = g_tex_blk_msk[47][1];
                    fx16_t cx = fx0 + FX_HALF, cz = fz0 + FX_HALF;
                    fx16_t hw = FX_ONE / 8;
                    draw_quad_3d(cx-hw,fy0+(FX_ONE*3/4),cz, cx+hw,fy0+(FX_ONE*3/4),cz, cx+hw,fy0,cz, cx-hw,fy0,cz, tx, ms, 8, 0);
                    draw_quad_3d(cx,fy0+(FX_ONE*3/4),cz-hw, cx,fy0+(FX_ONE*3/4),cz+hw, cx,fy0,cz+hw, cx,fy0,cz-hw, tx, ms, 8, 0);
                    continue;
                }
                /* End Portal horizontal slab */
                if (id == 69) {
                    draw_quad_3d(fx0,fy0+(FX_ONE*3/4),fz0, fx1,fy0+(FX_ONE*3/4),fz0,
                                 fx1,fy0+(FX_ONE*3/4),fz1, fx0,fy0+(FX_ONE*3/4),fz1,
                                 g_tex_blk[69][0], NULL, 8, 1);
                    continue;
                }
                /* Nether Portal translucent plane */
                if (id == 51) {
                    draw_quad_3d(fx0,fy1,fz0+FX_HALF, fx1,fy1,fz0+FX_HALF,
                                 fx1,fy0,fz0+FX_HALF, fx0,fy0,fz0+FX_HALF,
                                 g_tex_blk[51][0], g_tex_blk_msk[51][0], 8, 1);
                    continue;
                }

                int32_t self_lit = (id == BLK_LAVA || id == BLK_FIRE || id == BLK_TORCH || (id >= 33 && id <= 36));
                const uint16_t *tpx; const uint8_t *tmsk;

                /* Top (+Y) */
                if (g_cam_y > fy1 && (y + 1 >= g_world.h || is_block_transparent(w_get(x, y + 1, z)))) {
                    get_face_tex(id, 0, &tpx, &tmsk);
                    draw_quad_3d(fx0,fy1,fz0, fx1,fy1,fz0, fx1,fy1,fz1, fx0,fy1,fz1,
                                 tpx, tmsk, self_lit ? 8 : sh_top, 0);
                }
                /* Bottom (-Y) */
                if (g_cam_y < fy0 && (y - 1 < 0 || is_block_transparent(w_get(x, y - 1, z)))) {
                    get_face_tex(id, 1, &tpx, &tmsk);
                    draw_quad_3d(fx0,fy0,fz1, fx1,fy0,fz1, fx1,fy0,fz0, fx0,fy0,fz0,
                                 tpx, tmsk, self_lit ? 8 : sh_bot, 0);
                }
                /* North (-Z) */
                if (g_cam_z < fz0 && (z - 1 < 0 || is_block_transparent(w_get(x, y, z - 1)))) {
                    get_face_tex(id, 2, &tpx, &tmsk);
                    draw_quad_3d(fx1,fy1,fz0, fx0,fy1,fz0, fx0,fy0,fz0, fx1,fy0,fz0,
                                 tpx, tmsk, self_lit ? 8 : sh_z, 0);
                }
                /* South (+Z) */
                if (g_cam_z > fz1 && (z + 1 >= g_world.d || is_block_transparent(w_get(x, y, z + 1)))) {
                    get_face_tex(id, 3, &tpx, &tmsk);
                    draw_quad_3d(fx0,fy1,fz1, fx1,fy1,fz1, fx1,fy0,fz1, fx0,fy0,fz1,
                                 tpx, tmsk, self_lit ? 8 : sh_z, 0);
                }
                /* West (-X) */
                if (g_cam_x < fx0 && (x - 1 < 0 || is_block_transparent(w_get(x - 1, y, z)))) {
                    get_face_tex(id, 4, &tpx, &tmsk);
                    draw_quad_3d(fx0,fy1,fz0, fx0,fy1,fz1, fx0,fy0,fz1, fx0,fy0,fz0,
                                 tpx, tmsk, self_lit ? 8 : sh_x, 0);
                }
                /* East (+X) */
                if (g_cam_x > fx1 && (x + 1 >= g_world.w || is_block_transparent(w_get(x + 1, y, z)))) {
                    get_face_tex(id, 5, &tpx, &tmsk);
                    draw_quad_3d(fx1,fy1,fz1, fx1,fy1,fz0, fx1,fy0,fz0, fx1,fy0,fz1,
                                 tpx, tmsk, self_lit ? 8 : sh_x, 0);
                }
            }
        }
    }

    /* Pass 2: Fluids (Water 18, Lava 32) */
    for (int32_t y = y0; y <= y1; y++) {
        fx16_t fy0 = INT_TO_FX(y);
        for (int32_t z = z0; z <= z1; z++) {
            fx16_t fz0 = INT_TO_FX(z), fz1 = INT_TO_FX(z + 1);
            for (int32_t x = x0; x <= x1; x++) {
                uint8_t id = g_world.blocks[w_idx(x, y, z)];
                if (id != BLK_WATER && id != BLK_LAVA) continue;
                int32_t lv = g_world.liq_lvl[w_idx(x, y, z)];
                fx16_t top_h = (w_get(x, y + 1, z) == id) ? FX_ONE : (FX_ONE - ((lv * FX_ONE) >> 4) - (FX_ONE / 12));
                if (top_h < FX_ONE / 8) top_h = FX_ONE / 8;
                fx16_t fy1 = fy0 + top_h;
                fx16_t fx0 = INT_TO_FX(x), fx1 = INT_TO_FX(x + 1);
                const uint16_t *tpx = g_tex_blk[id][0];
                int32_t fl = (id == BLK_WATER) ? 1 : 0;
                int32_t sh = (id == BLK_LAVA) ? 8 : sh_top;

                if (w_get(x, y + 1, z) != id && g_cam_y > fy1) {
                    draw_quad_3d(fx0,fy1,fz0, fx1,fy1,fz0, fx1,fy1,fz1, fx0,fy1,fz1, tpx, NULL, sh, fl);
                }
                if (g_cam_z < fz0 && w_get(x, y, z - 1) == BLK_AIR)
                    draw_quad_3d(fx1,fy1,fz0, fx0,fy1,fz0, fx0,fy0,fz0, fx1,fy0,fz0, tpx, NULL, sh, fl);
                if (g_cam_z > fz1 && w_get(x, y, z + 1) == BLK_AIR)
                    draw_quad_3d(fx0,fy1,fz1, fx1,fy1,fz1, fx1,fy0,fz1, fx0,fy0,fz1, tpx, NULL, sh, fl);
                if (g_cam_x < fx0 && w_get(x - 1, y, z) == BLK_AIR)
                    draw_quad_3d(fx0,fy1,fz0, fx0,fy1,fz1, fx0,fy0,fz1, fx0,fy0,fz0, tpx, NULL, sh, fl);
                if (g_cam_x > fx1 && w_get(x + 1, y, z) == BLK_AIR)
                    draw_quad_3d(fx1,fy1,fz1, fx1,fy1,fz0, fx1,fy0,fz0, fx1,fy0,fz1, tpx, NULL, sh, fl);
            }
        }
    }

    /* Pass 3: Mobs */
    for (int32_t i = 0; i < MAX_MOBS; i++) {
        const Mob *m = &g_world.mobs[i];
        if (!m->active) continue;
        fx16_t dx = m->x - g_cam_x, dz = m->z - g_cam_z;
        if (fx_abs(dx) > INT_TO_FX(rad + 2) || fx_abs(dz) > INT_TO_FX(rad + 2)) continue;
        int32_t mt = m->type;
        if (mt < 0 || mt > 9) continue;
        int32_t flags = (m->hurt_ticks > 0) ? 2 : 0;
        draw_textured_box(m->x, m->y, m->z, m->w, m->h, m->d, m->yaw,
                          g_tex_mob[mt][0], NULL,
                          g_tex_mob[mt][1], NULL,
                          g_tex_mob[mt][2], NULL,
                          g_tex_mob[mt][3], NULL,
                          flags);
    }

    /* Pass 4: Dropped items */
    for (int32_t i = 0; i < MAX_DROPS; i++) {
        const DroppedItem *d = &g_world.drops[i];
        if (!d->active) continue;
        fx16_t bob = FX_MUL(fx_sin((g_spin_ang + i * 73) & 1023), FX_ONE / 16);
        fx16_t sz = FX_ONE / 3;
        const uint16_t *tpx = NULL;
        const uint8_t *tmsk = NULL;
        if (d->item_id >= 1 && d->item_id <= MAX_BLOCK_ID) {
            tpx = g_tex_blk[get_tex_block(d->item_id)][1];
            tmsk = g_tex_blk_msk[get_tex_block(d->item_id)][1];
        } else if (d->item_id >= ITEM_START && d->item_id <= MAX_ITEM_ID) {
            tpx = g_tex_item[d->item_id - ITEM_START];
            tmsk = g_tex_item_msk[d->item_id - ITEM_START];
        }
        if (tpx) {
            draw_textured_box(d->x, d->y + bob, d->z, sz, sz, sz, g_spin_ang,
                              tpx, tmsk, tpx, tmsk, tpx, tmsk, tpx, tmsk, 0);
        }
    }

    /* Pass 5: Arrows */
    for (int32_t i = 0; i < MAX_ARROWS; i++) {
        const Arrow *a = &g_world.arrows[i];
        if (!a->active) continue;
        draw_line_3d(a->x, a->y, a->z,
                     a->x - a->vx * 2, a->y - a->vy * 2, a->z - a->vz * 2,
                     pack_rgb565(220, 210, 180));
    }

    /* Block selection wireframe */
    if (g_world.has_target && g_world.tgt_mob < 0) {
        draw_box_outline(g_world.tgt_x, g_world.tgt_y, g_world.tgt_z, 0x0000);
    }

    /* Upscale 160x120 -> 320x240 if render_scale == 2 */
    if (scale == 2) {
        for (int32_t y = 0; y < SCREEN_H / 2; y++) {
            const uint16_t *src = g_small_fb + y * (SCREEN_W / 2);
            uint16_t *dst0 = g_backbuffer + (y << 1) * SCREEN_W;
            uint16_t *dst1 = dst0 + SCREEN_W;
            for (int32_t x = 0; x < SCREEN_W / 2; x++) {
                uint16_t c = src[x];
                dst0[x << 1] = c;
                dst0[(x << 1) + 1] = c;
            }
            memcpy(dst1, dst0, SCREEN_W * sizeof(uint16_t));
        }
    }

    /* Underwater / Lava screen tint */
    uint8_t head_blk = w_get(FX_TO_INT(g_cam_x), FX_TO_INT(g_cam_y), FX_TO_INT(g_cam_z));
    if (head_blk == BLK_WATER) {
        fb_fill_rect_alpha(0, 0, SCREEN_W, SCREEN_H, pack_rgb565(20, 70, 210));
    } else if (head_blk == BLK_LAVA) {
        fb_fill_rect_alpha(0, 0, SCREEN_W, SCREEN_H, pack_rgb565(220, 60, 10));
    }
    if (g_world.hurt_ticks > 0) {
        fb_fill_rect_alpha(0, 0, SCREEN_W, SCREEN_H, pack_rgb565(200, 20, 20));
    }

    /* First-person held item / hand with swing animation */
    int32_t held_id = g_world.inv_id[g_world.hotbar];
    int32_t swing = g_world.swing_ticks;
    int32_t sw_x = swing > 0 ? -(swing * 3) : 0;
    int32_t sw_y = swing > 0 ? -(fx_sin(swing * 60) >> 12) : 0;
    if (held_id > 0) {
        renderer_draw_icon(held_id, SCREEN_W - 64 + sw_x, SCREEN_H - 76 + sw_y, 44);
    } else {
        fb_fill_rect(SCREEN_W - 50 + sw_x, SCREEN_H - 58 + sw_y, 26, 40, pack_rgb565(212, 165, 130));
        fb_draw_rect(SCREEN_W - 50 + sw_x, SCREEN_H - 58 + sw_y, 26, 40, pack_rgb565(130, 92, 65));
    }

    /* Crisp center crosshair */
    fb_fill_rect(SCREEN_W / 2 - 4, SCREEN_H / 2, 9, 1, 0xFFFF);
    fb_fill_rect(SCREEN_W / 2, SCREEN_H / 2 - 4, 1, 9, 0xFFFF);
}
