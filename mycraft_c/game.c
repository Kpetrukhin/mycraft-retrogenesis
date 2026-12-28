#include "game.h"
#include "types.h"
#include "math_fx.h"
#include "fb_video.h"
#include "input.h"
#include "renderer.h"
#include "world.h"

#include <string.h>
#include <stdio.h>

/* ============================================================
 * Global instances (zero dynamic allocation)
 * ============================================================ */
World g_world;
Settings g_settings;

static GameState g_state = STATE_MENU;
static int g_quit = 0;
static int32_t g_fps = 0;
static int32_t g_menu_cur = 0;
static int32_t g_world_cur = 0;
static int32_t g_inv_cur = 0;
static int32_t g_craft_cur = 0;
static int32_t g_inv_tab = 0; /* 0 = items, 1 = craft */
static int32_t g_chest_cur = 0;
static int32_t g_chest_side = 0; /* 0 = chest, 1 = player inv */
static int32_t g_furn_cur = 0;
static int32_t g_del_slot = 0;
static int32_t g_jump_tap_timer = 0;
static int32_t g_inv_swap_slot = -1;

/* Toast message */
static char g_toast[48] = "";
static int32_t g_toast_ticks = 0;

/* Create world options */
static int32_t g_cw_name_idx = 0;
static int32_t g_cw_size_idx = 0; /* 0=64x64, 1=96x96 */
static int32_t g_cw_mode = 0;     /* 0=Survival, 1=Creative */
static uint32_t g_cw_seed = 12345u;
static const char *const CW_NAMES[] = { "MyWorld", "Survival", "Castle", "NetherRun", "SkyLand", "Creative" };

static WorldMeta g_slots[MAX_WORLD_SLOTS];

static void show_toast(const char *msg) {
    strncpy(g_toast, msg, sizeof(g_toast) - 1);
    g_toast[sizeof(g_toast) - 1] = '\0';
    g_toast_ticks = 75;
}

/* ============================================================
 * Inventory Helpers
 * ============================================================ */
static int inv_add(uint8_t id, uint8_t count) {
    if (id == 0 || count == 0) return 0;
    int32_t max_s = get_item_stack_max(id);
    /* First stack onto existing */
    if (max_s > 1) {
        for (int32_t i = 0; i < INV_SIZE && count > 0; i++) {
            if (g_world.inv_id[i] == id && g_world.inv_cnt[i] < max_s) {
                int32_t add = max_s - g_world.inv_cnt[i];
                if (add > count) add = count;
                g_world.inv_cnt[i] = (uint8_t)(g_world.inv_cnt[i] + add);
                count = (uint8_t)(count - add);
            }
        }
    }
    /* Then empty slots */
    for (int32_t i = 0; i < INV_SIZE && count > 0; i++) {
        if (g_world.inv_id[i] == 0) {
            int32_t add = count > max_s ? max_s : count;
            g_world.inv_id[i] = id;
            g_world.inv_cnt[i] = (uint8_t)add;
            count = (uint8_t)(count - add);
        }
    }
    return count == 0 ? 1 : 0;
}

static int32_t inv_count(uint8_t id) {
    int32_t total = 0;
    for (int32_t i = 0; i < INV_SIZE; i++) {
        if (g_world.inv_id[i] == id) total += g_world.inv_cnt[i];
    }
    return total;
}

static void inv_remove(uint8_t id, int32_t count) {
    for (int32_t i = 0; i < INV_SIZE && count > 0; i++) {
        if (g_world.inv_id[i] == id) {
            int32_t take = g_world.inv_cnt[i] < count ? g_world.inv_cnt[i] : count;
            g_world.inv_cnt[i] = (uint8_t)(g_world.inv_cnt[i] - take);
            count -= take;
            if (g_world.inv_cnt[i] == 0) g_world.inv_id[i] = 0;
        }
    }
}

/* ============================================================
 * Crafting Recipes
 * ============================================================ */
typedef struct {
    uint8_t out_id, out_cnt;
    uint8_t in1_id, in1_cnt;
    uint8_t in2_id, in2_cnt;
    uint8_t needs_bench;
} Recipe;

static const Recipe RECIPES[] = {
    { BLK_PLANKS,        4, BLK_LOG,         1, 0,              0, 0 },
    { BLK_BIRCH_PLANKS,  4, BLK_BIRCH_LOG,   1, 0,              0, 0 },
    { ITM_STICK,         4, BLK_PLANKS,      2, 0,              0, 0 },
    { BLK_WORKBENCH,     1, BLK_PLANKS,      4, 0,              0, 0 },
    { BLK_TORCH,         4, ITM_COAL,        1, ITM_STICK,      1, 0 },
    { BLK_TORCH,         4, ITM_CHARCOAL,    1, ITM_STICK,      1, 0 },
    { BLK_CHEST,         1, BLK_PLANKS,      8, 0,              0, 1 },
    { BLK_FURNACE,       1, BLK_COBBLESTONE, 8, 0,              0, 1 },
    { ITM_WOOD_PICK,     1, BLK_PLANKS,      3, ITM_STICK,      2, 1 },
    { ITM_WOOD_AXE,      1, BLK_PLANKS,      3, ITM_STICK,      2, 1 },
    { ITM_WOOD_SWORD,    1, BLK_PLANKS,      2, ITM_STICK,      1, 1 },
    { ITM_WOOD_SHOVEL,   1, BLK_PLANKS,      1, ITM_STICK,      2, 1 },
    { ITM_STONE_PICK,    1, BLK_COBBLESTONE, 3, ITM_STICK,      2, 1 },
    { ITM_STONE_AXE,     1, BLK_COBBLESTONE, 3, ITM_STICK,      2, 1 },
    { ITM_STONE_SWORD,   1, BLK_COBBLESTONE, 2, ITM_STICK,      1, 1 },
    { ITM_STONE_SHOVEL,  1, BLK_COBBLESTONE, 1, ITM_STICK,      2, 1 },
    { ITM_IRON_PICK,     1, ITM_IRON_INGOT,  3, ITM_STICK,      2, 1 },
    { ITM_IRON_AXE,      1, ITM_IRON_INGOT,  3, ITM_STICK,      2, 1 },
    { ITM_IRON_SWORD,    1, ITM_IRON_INGOT,  2, ITM_STICK,      1, 1 },
    { ITM_DIAMOND_PICK,  1, ITM_DIAMOND,     3, ITM_STICK,      2, 1 },
    { ITM_DIAMOND_SWORD, 1, ITM_DIAMOND,     2, ITM_STICK,      1, 1 },
    { ITM_BREAD,         1, ITM_WHEAT,       3, 0,              0, 1 },
    { ITM_BUCKET,        1, ITM_IRON_INGOT,  3, 0,              0, 1 },
    { ITM_FLINT_STEEL,   1, ITM_IRON_INGOT,  1, ITM_FLINT,      1, 0 },
    { ITM_BOW,           1, ITM_STICK,       3, ITM_STRING,     3, 1 },
    { ITM_ARROW,         4, ITM_FLINT,       1, ITM_STICK,      1, 1 },
    { ITM_BLAZE_POWDER,  2, ITM_BLAZE_ROD,   1, 0,              0, 0 },
    { ITM_ENDER_EYE,     1, ITM_ENDER_PEARL, 1, ITM_BLAZE_POWDER,1,0 },
    { BLK_IRON_BLOCK,    1, ITM_IRON_INGOT,  9, 0,              0, 1 },
    { BLK_DIAMOND_BLOCK, 1, ITM_DIAMOND,     9, 0,              0, 1 },
    { BLK_BRICKS,        1, ITM_BRICK,       4, 0,              0, 0 },
    { BLK_LADDER,        3, ITM_STICK,       7, 0,              0, 1 },
    { BLK_DOOR,          1, BLK_PLANKS,      6, 0,              0, 1 },
    { ITM_IRON_HELMET,   1, ITM_IRON_INGOT,  5, 0,              0, 1 },
    { ITM_IRON_CHEST,    1, ITM_IRON_INGOT,  8, 0,              0, 1 },
    { ITM_IRON_LEGS,     1, ITM_IRON_INGOT,  7, 0,              0, 1 },
    { ITM_IRON_BOOTS,    1, ITM_IRON_INGOT,  4, 0,              0, 1 },
};
#define NUM_RECIPES ((int32_t)(sizeof(RECIPES) / sizeof(RECIPES[0])))

static int can_craft(const Recipe *r, int has_bench) {
    if (r->needs_bench && !has_bench) return 0;
    if (inv_count(r->in1_id) < r->in1_cnt) return 0;
    if (r->in2_id && inv_count(r->in2_id) < r->in2_cnt) return 0;
    return 1;
}

static uint8_t get_smelt_output(uint8_t in_id) {
    switch (in_id) {
        case BLK_IRON_ORE:
        case ITM_RAW_IRON:      return ITM_IRON_INGOT;
        case BLK_NETHER_GOLD_ORE:
        case ITM_RAW_GOLD:      return ITM_GOLD_INGOT;
        case BLK_COBBLESTONE:   return BLK_STONE;
        case BLK_SAND:          return BLK_GLASS;
        case BLK_LOG:
        case BLK_BIRCH_LOG:     return ITM_CHARCOAL;
        case ITM_RAW_PORK:      return ITM_COOKED_PORK;
        case ITM_RAW_CHICKEN:   return ITM_COOKED_CHICKEN;
        case ITM_CLAY_BALL:     return ITM_BRICK;
        default:                return 0;
    }
}

static int16_t get_fuel_burn(uint8_t id) {
    switch (id) {
        case ITM_COAL:
        case ITM_CHARCOAL:   return 400;
        case ITM_BLAZE_ROD:  return 600;
        case BLK_PLANKS:
        case BLK_BIRCH_PLANKS:
        case BLK_LOG:
        case BLK_BIRCH_LOG:  return 120;
        case ITM_STICK:      return 60;
        default:             return 0;
    }
}

static uint8_t get_block_drop(uint8_t id) {
    switch (id) {
        case BLK_GRASS:            return BLK_DIRT;
        case BLK_STONE:            return BLK_COBBLESTONE;
        case BLK_COAL_ORE:         return ITM_COAL;
        case BLK_IRON_ORE:         return ITM_RAW_IRON;
        case BLK_DIAMOND_ORE:      return ITM_DIAMOND;
        case BLK_NETHER_GOLD_ORE:  return ITM_RAW_GOLD;
        case BLK_NETHER_QUARTZ_ORE:return ITM_QUARTZ;
        case BLK_GLASS:
        case BLK_WATER:
        case BLK_LAVA:
        case BLK_FIRE:
        case BLK_BEDROCK:
        case BLK_NETHER_PORTAL:
        case BLK_END_PORTAL:       return 0;
        case BLK_LEAVES:
        case BLK_BIRCH_LEAVES:     return (rng_range(8) == 0) ? ITM_APPLE : (rng_range(6) == 0 ? BLK_SAPLING : 0);
        case BLK_TALL_GRASS:       return (rng_range(4) == 0) ? ITM_SEEDS : 0;
        case BLK_GRAVEL:           return (rng_range(5) == 0) ? ITM_FLINT : BLK_GRAVEL;
        case BLK_CLAY:             return ITM_CLAY_BALL;
        case BLK_WHEAT_4:          return ITM_WHEAT;
        case BLK_COBWEB:           return ITM_STRING;
        case BLK_END_FRAME_EYE:    return BLK_END_FRAME;
        default:                   return id;
    }
}

static int32_t get_break_ticks(uint8_t blk, uint8_t tool) {
    if (g_world.creative) return 2;
    if (blk == BLK_BEDROCK || blk == BLK_END_FRAME || blk == BLK_END_FRAME_EYE || blk == BLK_END_PORTAL)
        return 9999;
    int32_t base = 24;
    if (blk == BLK_LEAVES || blk == BLK_BIRCH_LEAVES || blk == BLK_TALL_GRASS || blk == BLK_TORCH || blk == BLK_FIRE)
        return 3;
    if (blk == BLK_DIRT || blk == BLK_GRASS || blk == BLK_SAND || blk == BLK_GRAVEL || blk == BLK_CLAY) base = 12;
    else if (blk == BLK_LOG || blk == BLK_BIRCH_LOG || blk == BLK_PLANKS || blk == BLK_WORKBENCH || blk == BLK_CHEST) base = 20;
    else if (blk == BLK_STONE || blk == BLK_COBBLESTONE || blk == BLK_COAL_ORE || blk == BLK_IRON_ORE || blk == BLK_FURNACE) base = 36;
    else if (blk == BLK_DIAMOND_ORE) base = 52;
    else if (blk == BLK_OBSIDIAN) base = 95;

    if (tool == ITM_WOOD_PICK || tool == ITM_WOOD_AXE || tool == ITM_WOOD_SHOVEL) base /= 2;
    else if (tool == ITM_STONE_PICK || tool == ITM_STONE_AXE || tool == ITM_STONE_SHOVEL) base /= 3;
    else if (tool == ITM_IRON_PICK || tool == ITM_IRON_AXE || tool == ITM_IRON_SHOVEL) base /= 4;
    else if (tool == ITM_DIAMOND_PICK || tool == ITM_DIAMOND_AXE || tool == ITM_DIAMOND_SHOVEL) base /= 6;
    if (base < 2) base = 2;
    return base;
}

static int16_t get_weapon_dmg(uint8_t id) {
    switch (id) {
        case ITM_DIAMOND_SWORD: return 7;
        case ITM_IRON_SWORD:    return 6;
        case ITM_STONE_SWORD:   return 5;
        case ITM_WOOD_SWORD:
        case ITM_GOLD_SWORD:    return 4;
        case ITM_DIAMOND_AXE:   return 6;
        case ITM_IRON_AXE:      return 5;
        default:                return 2;
    }
}

static void damage_player(int16_t raw_dmg) {
    if (g_world.creative || g_world.hurt_ticks > 0 || raw_dmg <= 0) return;
    int32_t armor_pts = 0;
    for (int32_t i = 0; i < 4; i++) {
        uint8_t a = g_world.armor_id[i];
        if (a == ITM_DIAMOND_HELMET || a == ITM_DIAMOND_CHEST || a == ITM_DIAMOND_LEGS || a == ITM_DIAMOND_BOOTS) armor_pts += 3;
        else if (a == ITM_IRON_HELMET || a == ITM_IRON_CHEST || a == ITM_IRON_LEGS || a == ITM_IRON_BOOTS) armor_pts += 2;
        else if (a != 0) armor_pts += 1;
    }
    int16_t dmg = (int16_t)(raw_dmg - (armor_pts >> 2));
    if (dmg < 1) dmg = 1;
    g_world.hp = (int16_t)(g_world.hp - dmg);
    g_world.hurt_ticks = 14;
    if (g_world.hp <= 0) {
        g_world.hp = 0;
        g_state = STATE_DEAD;
    }
}

/* ============================================================
 * Chest & Furnace Helpers
 * ============================================================ */
static int32_t find_or_create_chest(int32_t x, int32_t y, int32_t z) {
    for (int32_t i = 0; i < MAX_CHESTS; i++) {
        if (g_world.chests[i].active &&
            g_world.chests[i].x == x && g_world.chests[i].y == y && g_world.chests[i].z == z)
            return i;
    }
    for (int32_t i = 0; i < MAX_CHESTS; i++) {
        if (!g_world.chests[i].active) {
            memset(&g_world.chests[i], 0, sizeof(g_world.chests[i]));
            g_world.chests[i].active = 1;
            g_world.chests[i].x = (uint8_t)x;
            g_world.chests[i].y = (uint8_t)y;
            g_world.chests[i].z = (uint8_t)z;
            return i;
        }
    }
    return -1;
}

static int32_t find_or_create_furnace(int32_t x, int32_t y, int32_t z) {
    for (int32_t i = 0; i < MAX_FURNACES; i++) {
        if (g_world.furnaces[i].active &&
            g_world.furnaces[i].x == x && g_world.furnaces[i].y == y && g_world.furnaces[i].z == z)
            return i;
    }
    for (int32_t i = 0; i < MAX_FURNACES; i++) {
        if (!g_world.furnaces[i].active) {
            memset(&g_world.furnaces[i], 0, sizeof(g_world.furnaces[i]));
            g_world.furnaces[i].active = 1;
            g_world.furnaces[i].x = (uint8_t)x;
            g_world.furnaces[i].y = (uint8_t)y;
            g_world.furnaces[i].z = (uint8_t)z;
            return i;
        }
    }
    return -1;
}

static void update_furnaces(void) {
    for (int32_t i = 0; i < MAX_FURNACES; i++) {
        Furnace *f = &g_world.furnaces[i];
        if (!f->active) continue;
        uint8_t out = get_smelt_output(f->in_id);
        int can_cook = (out != 0 && f->in_cnt > 0 &&
                        (f->out_id == 0 || (f->out_id == out && f->out_cnt < 64)));
        if (f->burn_ticks > 0) {
            f->burn_ticks--;
        } else if (can_cook && f->fuel_cnt > 0) {
            int16_t b = get_fuel_burn(f->fuel_id);
            if (b > 0) {
                f->burn_ticks = b;
                f->burn_max = b;
                f->fuel_cnt--;
                if (f->fuel_cnt == 0) f->fuel_id = 0;
            }
        }
        if (f->burn_ticks > 0 && can_cook) {
            f->cook_ticks++;
            if (f->cook_ticks >= 90) {
                f->cook_ticks = 0;
                f->in_cnt--;
                if (f->in_cnt == 0) f->in_id = 0;
                f->out_id = out;
                f->out_cnt++;
            }
        } else {
            f->cook_ticks = 0;
        }
        /* Toggle lit furnace block appearance */
        uint8_t cur = w_get(f->x, f->y, f->z);
        if (f->burn_ticks > 0 && cur == BLK_FURNACE) w_set(f->x, f->y, f->z, BLK_FURNACE_LIT_0 + 1);
        else if (f->burn_ticks == 0 && cur >= 33 && cur <= 36) w_set(f->x, f->y, f->z, BLK_FURNACE);
    }
}

/* ============================================================
 * Physics & Raycast
 * ============================================================ */
static int player_collides(fx16_t x, fx16_t y, fx16_t z) {
    fx16_t hw = FX_ONE * 3 / 10;
    fx16_t h  = g_world.crouching ? (FX_ONE * 145 / 100) : (FX_ONE * 178 / 100);
    int32_t x0 = FX_TO_INT(x - hw), x1 = FX_TO_INT(x + hw);
    int32_t y0 = FX_TO_INT(y),      y1 = FX_TO_INT(y + h);
    int32_t z0 = FX_TO_INT(z - hw), z1 = FX_TO_INT(z + hw);
    for (int32_t by = y0; by <= y1; by++)
        for (int32_t bz = z0; bz <= z1; bz++)
            for (int32_t bx = x0; bx <= x1; bx++)
                if (is_block_solid(w_get(bx, by, bz))) return 1;
    return 0;
}

static void update_raycast(void) {
    g_world.has_target = 0;
    g_world.tgt_mob = -1;

    fx16_t sy = fx_sin(g_world.yaw), cy = fx_cos(g_world.yaw);
    fx16_t sp = fx_sin(g_world.pitch), cp = fx_cos(g_world.pitch);
    /* Forward direction in world space matching renderer transform */
    fx16_t dx = FX_MUL(sy, cp);
    fx16_t dy = sp;
    fx16_t dz = FX_MUL(cy, cp);

    fx16_t ox = g_world.px;
    fx16_t oy = g_world.py + (g_world.crouching ? (FX_ONE * 13 / 10) : (FX_ONE * 16 / 10));
    fx16_t oz = g_world.pz;

    fx16_t step = FX_ONE / 12;
    int32_t max_steps = g_world.creative ? 72 : 54;
    int32_t prev_x = FX_TO_INT(ox), prev_y = FX_TO_INT(oy), prev_z = FX_TO_INT(oz);

    for (int32_t s = 1; s <= max_steps; s++) {
        fx16_t rx = ox + dx * s / 12;
        fx16_t ry = oy + dy * s / 12;
        fx16_t rz = oz + dz * s / 12;

        /* Check mobs first */
        for (int32_t i = 0; i < MAX_MOBS; i++) {
            const Mob *m = &g_world.mobs[i];
            if (!m->active) continue;
            fx16_t hw = m->w >> 1, hd = m->d >> 1;
            if (rx >= m->x - hw && rx <= m->x + hw &&
                ry >= m->y && ry <= m->y + m->h &&
                rz >= m->z - hd && rz <= m->z + hd) {
                g_world.has_target = 1;
                g_world.tgt_mob = (int16_t)i;
                return;
            }
        }

        int32_t bx = FX_TO_INT(rx), by = FX_TO_INT(ry), bz = FX_TO_INT(rz);
        uint8_t id = w_get(bx, by, bz);
        if (id != BLK_AIR && id != BLK_WATER && id != BLK_LAVA) {
            g_world.has_target = 1;
            g_world.tgt_x = (int16_t)bx;
            g_world.tgt_y = (int16_t)by;
            g_world.tgt_z = (int16_t)bz;
            g_world.place_x = (int16_t)prev_x;
            g_world.place_y = (int16_t)prev_y;
            g_world.place_z = (int16_t)prev_z;
            return;
        }
        prev_x = bx; prev_y = by; prev_z = bz;
        (void)step;
    }
}

static void check_nether_portal(int32_t bx, int32_t by, int32_t bz) {
    /* Try filling a simple 2x3 obsidian portal along X or Z */
    for (int32_t axis = 0; axis < 2; axis++) {
        int32_t dx = (axis == 0) ? 1 : 0;
        int32_t dz = (axis == 1) ? 1 : 0;
        if (w_get(bx - dx, by, bz - dz) == BLK_OBSIDIAN ||
            w_get(bx + dx, by, bz + dz) == BLK_OBSIDIAN) {
            for (int32_t y = 0; y < 3; y++) {
                w_set(bx, by + y, bz, BLK_NETHER_PORTAL);
                if (w_get(bx + dx, by + y, bz + dz) == BLK_AIR)
                    w_set(bx + dx, by + y, bz + dz, BLK_NETHER_PORTAL);
            }
            show_toast("Nether Portal lit!");
            return;
        }
    }
}

static void check_end_portal(int32_t fx, int32_t fy, int32_t fz) {
    int32_t eyes = 0;
    for (int32_t dz = -4; dz <= 4; dz++)
        for (int32_t dx = -4; dx <= 4; dx++)
            if (w_get(fx + dx, fy, fz + dz) == BLK_END_FRAME_EYE) eyes++;
    if (eyes >= 8) {
        for (int32_t dz = -1; dz <= 1; dz++)
            for (int32_t dx = -1; dx <= 1; dx++)
                if (w_get(fx + dx, fy, fz + dz) == BLK_AIR)
                    w_set(fx + dx, fy, fz + dz, BLK_END_PORTAL);
        show_toast("End Portal opened!");
    }
}

static void player_use_action(void) {
    uint8_t held = g_world.inv_id[g_world.hotbar];

    /* Eating food */
    if (is_item_food(held) && !g_world.creative && (g_world.hunger < 20 || g_world.hp < 20)) {
        int16_t heal = (held == ITM_GOLDEN_APPLE) ? 8 : (held == ITM_COOKED_PORK || held == ITM_COOKED_CHICKEN) ? 6 : 4;
        g_world.hunger = (int16_t)fx_min(20, g_world.hunger + heal);
        g_world.hp = (int16_t)fx_min(20, g_world.hp + (heal >> 1));
        inv_remove(held, 1);
        show_toast("Ate food");
        return;
    }

    /* Shooting bow */
    if (held == ITM_BOW && (g_world.creative || inv_count(ITM_ARROW) > 0)) {
        for (int32_t i = 0; i < MAX_ARROWS; i++) {
            if (!g_world.arrows[i].active) {
                Arrow *a = &g_world.arrows[i];
                a->active = 1;
                a->from_player = 1;
                a->age = 0;
                fx16_t sy = fx_sin(g_world.yaw), cy = fx_cos(g_world.yaw);
                fx16_t sp = fx_sin(g_world.pitch), cp = fx_cos(g_world.pitch);
                a->x = g_world.px; a->y = g_world.py + (FX_ONE * 3 / 2); a->z = g_world.pz;
                a->vx = FX_MUL(FX_MUL(sy, cp), FX_ONE * 6 / 10);
                a->vy = FX_MUL(sp, FX_ONE * 6 / 10);
                a->vz = FX_MUL(FX_MUL(cy, cp), FX_ONE * 6 / 10);
                if (!g_world.creative) inv_remove(ITM_ARROW, 1);
                g_world.swing_ticks = 8;
                return;
            }
        }
    }

    if (!g_world.has_target || g_world.tgt_mob >= 0) return;

    uint8_t tgt_blk = w_get(g_world.tgt_x, g_world.tgt_y, g_world.tgt_z);
    if (tgt_blk == BLK_WORKBENCH) {
        g_inv_tab = 1; g_craft_cur = 0; g_state = STATE_WORKBENCH;
        return;
    }
    if (tgt_blk == BLK_CHEST || (tgt_blk >= 37 && tgt_blk <= 39)) {
        g_world.open_chest = find_or_create_chest(g_world.tgt_x, g_world.tgt_y, g_world.tgt_z);
        if (g_world.open_chest >= 0) { g_chest_cur = 0; g_chest_side = 0; g_state = STATE_CHEST; }
        return;
    }
    if (tgt_blk == BLK_FURNACE || (tgt_blk >= 33 && tgt_blk <= 36)) {
        g_world.open_furnace = find_or_create_furnace(g_world.tgt_x, g_world.tgt_y, g_world.tgt_z);
        if (g_world.open_furnace >= 0) { g_furn_cur = 0; g_state = STATE_FURNACE; }
        return;
    }
    if (tgt_blk == BLK_END_FRAME && held == ITM_ENDER_EYE) {
        w_set(g_world.tgt_x, g_world.tgt_y, g_world.tgt_z, BLK_END_FRAME_EYE);
        if (!g_world.creative) inv_remove(ITM_ENDER_EYE, 1);
        check_end_portal(g_world.tgt_x, g_world.tgt_y, g_world.tgt_z);
        return;
    }

    /* Place block / special item */
    int32_t px = g_world.place_x, py = g_world.place_y, pz = g_world.place_z;
    if (held >= 1 && held <= MAX_BLOCK_ID) {
        /* Prevent placing inside player body */
        int32_t pbx = FX_TO_INT(g_world.px), pby = FX_TO_INT(g_world.py), pbz = FX_TO_INT(g_world.pz);
        if (is_block_solid(held) && px == pbx && pz == pbz && (py == pby || py == pby + 1)) return;
        if (w_get(px, py, pz) == BLK_AIR || is_block_fluid(w_get(px, py, pz))) {
            w_set(px, py, pz, held);
            if (is_block_fluid(held)) w_set_liq(px, py, pz, 0);
            if (!g_world.creative) inv_remove(held, 1);
            g_world.swing_ticks = 8;
        }
    } else if (held == ITM_FLINT_STEEL) {
        if (w_get(px, py, pz) == BLK_AIR) {
            if (tgt_blk == BLK_OBSIDIAN) check_nether_portal(px, py, pz);
            else w_set(px, py, pz, BLK_FIRE);
            g_world.swing_ticks = 8;
        }
    } else if (held == ITM_WATER_BUCKET) {
        if (w_get(px, py, pz) == BLK_AIR) {
            w_set(px, py, pz, BLK_WATER); w_set_liq(px, py, pz, 0);
            if (!g_world.creative) { g_world.inv_id[g_world.hotbar] = ITM_BUCKET; }
        }
    } else if (held == ITM_LAVA_BUCKET) {
        if (w_get(px, py, pz) == BLK_AIR) {
            w_set(px, py, pz, BLK_LAVA); w_set_liq(px, py, pz, 0);
            if (!g_world.creative) { g_world.inv_id[g_world.hotbar] = ITM_BUCKET; }
        }
    } else if (held == ITM_BUCKET) {
        uint8_t fl = w_get(px, py, pz);
        if (fl == BLK_WATER) { w_set(px, py, pz, BLK_AIR); g_world.inv_id[g_world.hotbar] = ITM_WATER_BUCKET; }
        else if (fl == BLK_LAVA) { w_set(px, py, pz, BLK_AIR); g_world.inv_id[g_world.hotbar] = ITM_LAVA_BUCKET; }
    } else if (held == ITM_SPAWN_CHICKEN) {
        world_spawn_mob(MOB_CHICKEN, INT_TO_FX(px) + FX_HALF, INT_TO_FX(py), INT_TO_FX(pz) + FX_HALF);
    } else if (held == ITM_SPAWN_PIG) {
        world_spawn_mob(MOB_PIG, INT_TO_FX(px) + FX_HALF, INT_TO_FX(py), INT_TO_FX(pz) + FX_HALF);
    } else if (held == ITM_SPAWN_ZOMBIE) {
        world_spawn_mob(MOB_ZOMBIE, INT_TO_FX(px) + FX_HALF, INT_TO_FX(py), INT_TO_FX(pz) + FX_HALF);
    } else if (held == ITM_SPAWN_SKELETON) {
        world_spawn_mob(MOB_SKELETON, INT_TO_FX(px) + FX_HALF, INT_TO_FX(py), INT_TO_FX(pz) + FX_HALF);
    } else if (held == ITM_SPAWN_BLAZE) {
        world_spawn_mob(MOB_BLAZE, INT_TO_FX(px) + FX_HALF, INT_TO_FX(py), INT_TO_FX(pz) + FX_HALF);
    } else if (held == ITM_SPAWN_MAGMA) {
        world_spawn_mob(MOB_MAGMA, INT_TO_FX(px) + FX_HALF, INT_TO_FX(py), INT_TO_FX(pz) + FX_HALF);
    } else if (held == ITM_END_CRYSTAL) {
        world_spawn_mob(MOB_CRYSTAL, INT_TO_FX(px) + FX_HALF, INT_TO_FX(py), INT_TO_FX(pz) + FX_HALF);
    }
}

/* ============================================================
 * Entities Update (Mobs, Drops, Arrows)
 * ============================================================ */
static void update_mobs(void) {
    int32_t is_night = (g_world.world_time >= 13000 && g_world.world_time < 22500);
    int32_t active_cnt = 0;

    for (int32_t i = 0; i < MAX_MOBS; i++) {
        Mob *m = &g_world.mobs[i];
        if (!m->active) continue;
        active_cnt++;
        if (m->hurt_ticks > 0) m->hurt_ticks--;
        if (m->attack_cd > 0) m->attack_cd--;

        fx16_t dx = g_world.px - m->x;
        fx16_t dz = g_world.pz - m->z;
        int32_t dist_i = (int32_t)fx_isqrt((uint32_t)(FX_TO_INT(dx) * FX_TO_INT(dx) + FX_TO_INT(dz) * FX_TO_INT(dz)));

        if (m->type == MOB_CRYSTAL) continue;

        if (m->type == MOB_DRAGON) {
            m->dragon_angle = (m->dragon_angle + 8) & 1023;
            int32_t cx = g_world.w / 2, cz = g_world.d / 2;
            m->x = INT_TO_FX(cx) + fx_cos(m->dragon_angle) * 14;
            m->z = INT_TO_FX(cz) + fx_sin(m->dragon_angle) * 14;
            m->y = INT_TO_FX(22) + fx_sin(m->dragon_angle * 2) * 2;
            m->yaw = (m->dragon_angle + 256) & 1023;
            /* Heal from any living crystal */
            if ((m->dragon_angle & 63) == 0 && m->hp < m->max_hp) {
                for (int32_t k = 0; k < MAX_MOBS; k++) {
                    if (g_world.mobs[k].active && g_world.mobs[k].type == MOB_CRYSTAL) {
                        m->hp = (int16_t)fx_min(m->max_hp, m->hp + 1);
                        break;
                    }
                }
            }
            continue;
        }

        int hostile = (m->type == MOB_ZOMBIE || m->type == MOB_SKELETON || m->type == MOB_BLAZE ||
                       m->type == MOB_MAGMA || m->type == MOB_SPIDER);
        fx16_t speed = (m->type == MOB_CHICKEN) ? (FX_ONE / 30) : (FX_ONE / 22);

        if (hostile && dist_i < 12 && !g_world.creative) {
            m->yaw = fx_atan2(dx, dz);
            if (dist_i <= 1 && m->attack_cd == 0) {
                damage_player((m->type == MOB_ZOMBIE || m->type == MOB_MAGMA) ? 3 : 2);
                m->attack_cd = 25;
            } else if (m->type == MOB_SKELETON && dist_i < 10 && m->attack_cd == 0) {
                /* Shoot arrow at player */
                for (int32_t k = 0; k < MAX_ARROWS; k++) {
                    if (!g_world.arrows[k].active) {
                        Arrow *a = &g_world.arrows[k];
                        a->active = 1; a->from_player = 0; a->age = 0;
                        a->x = m->x; a->y = m->y + FX_ONE; a->z = m->z;
                        fx16_t sy = fx_sin(m->yaw), cy = fx_cos(m->yaw);
                        a->vx = sy / 3; a->vy = FX_ONE / 24; a->vz = cy / 3;
                        m->attack_cd = 60;
                        break;
                    }
                }
            } else {
                fx16_t nx = m->x + FX_MUL(fx_sin(m->yaw), speed);
                fx16_t nz = m->z + FX_MUL(fx_cos(m->yaw), speed);
                if (!is_block_solid(w_get(FX_TO_INT(nx), FX_TO_INT(m->y), FX_TO_INT(nz)))) {
                    m->x = nx; m->z = nz;
                } else if (m->on_ground) {
                    m->vy = FX_ONE / 5;
                }
            }
        } else {
            /* Passive wandering */
            if (m->wait_ticks > 0) m->wait_ticks--;
            else {
                m->yaw = (m->yaw + rng_range(240) - 120) & 1023;
                m->wait_ticks = (int16_t)(40 + rng_range(80));
            }
            fx16_t nx = m->x + FX_MUL(fx_sin(m->yaw), speed >> 1);
            fx16_t nz = m->z + FX_MUL(fx_cos(m->yaw), speed >> 1);
            if (!is_block_solid(w_get(FX_TO_INT(nx), FX_TO_INT(m->y), FX_TO_INT(nz)))) {
                m->x = nx; m->z = nz;
            }
        }

        /* Gravity */
        m->vy -= FX_ONE / 45;
        if (m->vy < -(FX_ONE / 2)) m->vy = -(FX_ONE / 2);
        fx16_t ny = m->y + m->vy;
        if (is_block_solid(w_get(FX_TO_INT(m->x), FX_TO_INT(ny), FX_TO_INT(m->z)))) {
            m->y = INT_TO_FX(FX_TO_INT(ny) + 1);
            m->vy = 0;
            m->on_ground = 1;
        } else {
            m->y = ny;
            m->on_ground = 0;
        }
        if (m->y < 0) m->active = 0;
    }

    /* Occasional night monster spawn */
    if (g_world.dim == DIM_OVERWORLD && is_night && active_cnt < 16 && rng_range(240) == 0) {
        int32_t sx = FX_TO_INT(g_world.px) + rng_range(20) - 10;
        int32_t sz = FX_TO_INT(g_world.pz) + rng_range(20) - 10;
        if (sx > 2 && sx < g_world.w - 2 && sz > 2 && sz < g_world.d - 2) {
            int32_t sy = g_world.h - 2;
            while (sy > 2 && !is_block_solid(w_get(sx, sy, sz))) sy--;
            if (is_block_solid(w_get(sx, sy, sz))) {
                uint8_t mt = (uint8_t)(rng_range(3) == 0 ? MOB_SKELETON : (rng_range(2) == 0 ? MOB_SPIDER : MOB_ZOMBIE));
                world_spawn_mob(mt, INT_TO_FX(sx) + FX_HALF, INT_TO_FX(sy + 1), INT_TO_FX(sz) + FX_HALF);
            }
        }
    }
}

static void update_drops(void) {
    for (int32_t i = 0; i < MAX_DROPS; i++) {
        DroppedItem *d = &g_world.drops[i];
        if (!d->active) continue;
        d->age++;
        if (d->age > 1800) { d->active = 0; continue; }

        d->vy -= FX_ONE / 50;
        fx16_t nx = d->x + d->vx, ny = d->y + d->vy, nz = d->z + d->vz;
        if (is_block_solid(w_get(FX_TO_INT(nx), FX_TO_INT(d->y), FX_TO_INT(nz)))) {
            d->vx = d->vz = 0;
        } else {
            d->x = nx; d->z = nz;
        }
        if (is_block_solid(w_get(FX_TO_INT(d->x), FX_TO_INT(ny), FX_TO_INT(d->z)))) {
            d->y = INT_TO_FX(FX_TO_INT(ny) + 1);
            d->vy = 0;
            d->vx = (d->vx * 3) >> 2;
            d->vz = (d->vz * 3) >> 2;
        } else {
            d->y = ny;
        }

        /* Pickup */
        if (d->age > 8 && fx_abs(d->x - g_world.px) < FX_ONE &&
            fx_abs(d->z - g_world.pz) < FX_ONE && fx_abs(d->y - g_world.py) < INT_TO_FX(2)) {
            if (inv_add(d->item_id, d->count)) d->active = 0;
        }
    }
}

static void update_arrows(void) {
    for (int32_t i = 0; i < MAX_ARROWS; i++) {
        Arrow *a = &g_world.arrows[i];
        if (!a->active) continue;
        a->age++;
        if (a->age > 150) { a->active = 0; continue; }
        a->vy -= FX_ONE / 90;
        a->x += a->vx; a->y += a->vy; a->z += a->vz;
        if (is_block_solid(w_get(FX_TO_INT(a->x), FX_TO_INT(a->y), FX_TO_INT(a->z)))) {
            a->active = 0; continue;
        }
        if (a->from_player) {
            for (int32_t m = 0; m < MAX_MOBS; m++) {
                Mob *mob = &g_world.mobs[m];
                if (!mob->active) continue;
                fx16_t hw = mob->w >> 1, hd = mob->d >> 1;
                if (a->x >= mob->x - hw && a->x <= mob->x + hw &&
                    a->y >= mob->y && a->y <= mob->y + mob->h &&
                    a->z >= mob->z - hd && a->z <= mob->z + hd) {
                    mob->hp -= 6;
                    mob->hurt_ticks = 8;
                    a->active = 0;
                    if (mob->hp <= 0) {
                        mob->active = 0;
                        if (mob->type == MOB_DRAGON) show_toast("Dragon Defeated!");
                        else if (mob->type == MOB_CRYSTAL) show_toast("Crystal Destroyed!");
                    }
                    break;
                }
            }
        } else if (fx_abs(a->x - g_world.px) < FX_HALF && fx_abs(a->z - g_world.pz) < FX_HALF &&
                   a->y >= g_world.py && a->y <= g_world.py + INT_TO_FX(2)) {
            damage_player(3);
            a->active = 0;
        }
    }
}

/* ============================================================
 * Gameplay Update
 * ============================================================ */
static void update_game_play(void) {
    if (btn_pressed(BTN_MENU)) { g_menu_cur = 0; g_state = STATE_PAUSE; return; }
    if (btn_pressed(BTN_START)) { g_inv_cur = g_world.hotbar; g_inv_tab = 0; g_inv_swap_slot = -1; g_state = STATE_INV; return; }

    /* Hotbar switching L / R */
    if (btn_pressed(BTN_L)) g_world.hotbar = (g_world.hotbar + 8) % 9;
    if (btn_pressed(BTN_R)) g_world.hotbar = (g_world.hotbar + 1) % 9;

    /* Crouch toggle */
    if (btn_pressed(BTN_SELECT)) g_world.crouching = (uint8_t)!g_world.crouching;

    int look_mod = btn_held(BTN_Y);
    int32_t turn_spd = 22;
    fx16_t move_spd = g_world.crouching ? (FX_ONE / 14) : (FX_ONE / 8);

    fx16_t forward = 0, strafe = 0;
    if (look_mod) {
        int32_t ps = g_settings.invert_pitch ? -16 : 16;
        if (btn_held(BTN_UP))    g_world.pitch = fx_clamp(g_world.pitch + ps, -220, 220);
        if (btn_held(BTN_DOWN))  g_world.pitch = fx_clamp(g_world.pitch - ps, -220, 220);
        if (btn_held(BTN_LEFT))  strafe = -move_spd;
        if (btn_held(BTN_RIGHT)) strafe = move_spd;
    } else {
        if (btn_held(BTN_UP))    forward = move_spd;
        if (btn_held(BTN_DOWN))  forward = -move_spd;
        if (btn_held(BTN_LEFT))  g_world.yaw = (g_world.yaw - turn_spd) & 1023;
        if (btn_held(BTN_RIGHT)) g_world.yaw = (g_world.yaw + turn_spd) & 1023;
    }

    /* Double-tap A in Creative toggles Flight */
    if (g_jump_tap_timer > 0) g_jump_tap_timer--;
    if (btn_pressed(BTN_A) && g_world.creative) {
        if (g_jump_tap_timer > 0) {
            g_world.flying = (uint8_t)!g_world.flying;
            g_world.pvy = 0;
            g_jump_tap_timer = 0;
        } else {
            g_jump_tap_timer = 12;
        }
    }

    uint8_t foot_blk = w_get(FX_TO_INT(g_world.px), FX_TO_INT(g_world.py), FX_TO_INT(g_world.pz));
    uint8_t body_blk = w_get(FX_TO_INT(g_world.px), FX_TO_INT(g_world.py + FX_HALF), FX_TO_INT(g_world.pz));
    int in_water = (foot_blk == BLK_WATER || body_blk == BLK_WATER);
    int in_lava  = (foot_blk == BLK_LAVA || body_blk == BLK_LAVA);
    int in_web   = (foot_blk == BLK_COBWEB);
    if (in_web) { forward >>= 1; strafe >>= 1; }

    fx16_t sy = fx_sin(g_world.yaw), cy = fx_cos(g_world.yaw);
    fx16_t mx = FX_MUL(sy, forward) + FX_MUL(cy, strafe);
    fx16_t mz = FX_MUL(cy, forward) - FX_MUL(sy, strafe);

    if (mx != 0 && !player_collides(g_world.px + mx, g_world.py, g_world.pz)) {
        g_world.px += mx;
        g_world.walk_dist += fx_abs(mx);
    }
    if (mz != 0 && !player_collides(g_world.px, g_world.py, g_world.pz + mz)) {
        g_world.pz += mz;
        g_world.walk_dist += fx_abs(mz);
    }
    /* Clamp inside world bounds */
    g_world.px = fx_clamp(g_world.px, FX_ONE, INT_TO_FX(g_world.w - 1));
    g_world.pz = fx_clamp(g_world.pz, FX_ONE, INT_TO_FX(g_world.d - 1));

    /* Vertical movement / Gravity / Swimming / Flying */
    if (g_world.flying) {
        g_world.pvy = 0;
        if (btn_held(BTN_A)) g_world.pvy = FX_ONE / 6;
        if (look_mod && btn_held(BTN_B)) g_world.pvy = -(FX_ONE / 6);
    } else if (in_water || foot_blk == BLK_LADDER) {
        g_world.pvy = btn_held(BTN_A) ? (FX_ONE / 8) : -(FX_ONE / 28);
        g_world.falling = 0;
    } else {
        g_world.pvy -= FX_ONE / 38;
        if (g_world.pvy < -(FX_ONE * 7 / 10)) g_world.pvy = -(FX_ONE * 7 / 10);
        if (btn_held(BTN_A) && g_world.on_ground) {
            g_world.pvy = FX_ONE * 26 / 100;
            g_world.on_ground = 0;
        }
    }

    fx16_t next_y = g_world.py + g_world.pvy;
    if (!player_collides(g_world.px, next_y, g_world.pz)) {
        if (g_world.pvy < 0 && !g_world.falling) {
            g_world.falling = 1;
            g_world.fall_start_y = g_world.py;
        }
        g_world.py = next_y;
        g_world.on_ground = 0;
    } else {
        if (g_world.pvy < 0) {
            if (g_world.falling && !g_world.flying && !in_water) {
                int32_t fell = FX_TO_INT(g_world.fall_start_y - g_world.py);
                if (fell > 3) damage_player((int16_t)(fell - 3));
            }
            g_world.falling = 0;
            g_world.on_ground = 1;
        }
        g_world.pvy = 0;
    }
    if (g_world.py < INT_TO_FX(-4)) {
        if (g_world.creative) g_world.py = INT_TO_FX(20);
        else damage_player(20);
    }

    /* Lava / Fire / Portal check */
    if (in_lava || foot_blk == BLK_FIRE) damage_player(3);
    if (foot_blk == BLK_NETHER_PORTAL && !g_world.portal_cd) {
        g_world.portal_ticks++;
        if (g_world.portal_ticks > 45) {
            world_switch_dim(g_world.dim == DIM_NETHER ? DIM_OVERWORLD : DIM_NETHER);
            show_toast(g_world.dim == DIM_NETHER ? "Entered Nether" : "Returned Overworld");
        }
    } else if (foot_blk == BLK_END_PORTAL && !g_world.portal_cd) {
        world_switch_dim(g_world.dim == DIM_END ? DIM_OVERWORLD : DIM_END);
        show_toast(g_world.dim == DIM_END ? "Entered The End" : "Returned Overworld");
    } else {
        g_world.portal_ticks = 0;
        if (foot_blk != BLK_NETHER_PORTAL && foot_blk != BLK_END_PORTAL) g_world.portal_cd = 0;
    }

    /* Timers */
    if (g_world.hurt_ticks > 0) g_world.hurt_ticks--;
    if (g_world.swing_ticks > 0) g_world.swing_ticks--;
    g_world.world_time = (g_world.world_time + 1) % 24000;
    if (!g_world.creative) {
        g_world.hunger_tick++;
        if (g_world.hunger_tick > 900) {
            g_world.hunger_tick = 0;
            if (g_world.hunger > 0) g_world.hunger--;
            else damage_player(1);
        }
    }

    update_raycast();

    /* B = Break block / Attack mob */
    if (btn_held(BTN_B) && !look_mod && g_world.has_target) {
        if (g_world.tgt_mob >= 0) {
            if (btn_pressed(BTN_B)) {
                Mob *m = &g_world.mobs[g_world.tgt_mob];
                m->hp = (int16_t)(m->hp - get_weapon_dmg(g_world.inv_id[g_world.hotbar]));
                m->hurt_ticks = 10;
                g_world.swing_ticks = 8;
                if (m->hp <= 0) {
                    m->active = 0;
                    if (m->type == MOB_CHICKEN) { world_spawn_drop(ITM_RAW_CHICKEN, 1, m->x, m->y, m->z); world_spawn_drop(ITM_FEATHER, 1, m->x, m->y, m->z); }
                    else if (m->type == MOB_PIG) world_spawn_drop(ITM_RAW_PORK, 2, m->x, m->y, m->z);
                    else if (m->type == MOB_ZOMBIE) world_spawn_drop(ITM_ROTTEN_FLESH, 1, m->x, m->y, m->z);
                    else if (m->type == MOB_SKELETON) { world_spawn_drop(ITM_BONE, 1, m->x, m->y, m->z); world_spawn_drop(ITM_ARROW, 2, m->x, m->y, m->z); }
                    else if (m->type == MOB_BLAZE) world_spawn_drop(ITM_BLAZE_ROD, 1, m->x, m->y, m->z);
                    else if (m->type == MOB_MAGMA) world_spawn_drop(ITM_MAGMA_CREAM, 1, m->x, m->y, m->z);
                    else if (m->type == MOB_ENDERMAN) world_spawn_drop(ITM_ENDER_PEARL, 1, m->x, m->y, m->z);
                    else if (m->type == MOB_SPIDER) world_spawn_drop(ITM_STRING, 2, m->x, m->y, m->z);
                    else if (m->type == MOB_DRAGON) show_toast("Ender Dragon slain!");
                }
            }
        } else {
            if (g_world.mine_x != g_world.tgt_x || g_world.mine_y != g_world.tgt_y || g_world.mine_z != g_world.tgt_z) {
                g_world.mine_x = g_world.tgt_x; g_world.mine_y = g_world.tgt_y; g_world.mine_z = g_world.tgt_z;
                g_world.mine_ticks = 0;
            }
            uint8_t blk = w_get(g_world.tgt_x, g_world.tgt_y, g_world.tgt_z);
            int32_t need = get_break_ticks(blk, g_world.inv_id[g_world.hotbar]);
            g_world.mine_ticks++;
            if (g_world.swing_ticks == 0) g_world.swing_ticks = 6;
            if (g_world.mine_ticks >= need) {
                uint8_t drop = get_block_drop(blk);
                w_set(g_world.tgt_x, g_world.tgt_y, g_world.tgt_z, BLK_AIR);
                if (!g_world.creative && drop > 0) {
                    world_spawn_drop(drop, 1, INT_TO_FX(g_world.tgt_x) + FX_HALF,
                                     INT_TO_FX(g_world.tgt_y) + FX_HALF,
                                     INT_TO_FX(g_world.tgt_z) + FX_HALF);
                }
                g_world.mine_ticks = 0;
            }
        }
    } else {
        g_world.mine_ticks = 0;
    }

    /* X = Place block / Use */
    if (btn_pressed(BTN_X)) player_use_action();

    world_update_fluids();
    update_furnaces();
    update_mobs();
    update_drops();
    update_arrows();
}

/* ============================================================
 * State Updates
 * ============================================================ */
void game_init(void) {
    math_fx_init();
    world_ensure_dirs();
    settings_load();
    renderer_init();
    world_scan_slots(g_slots);
    g_state = STATE_MENU;
    g_menu_cur = 0;
    g_quit = 0;
}

int game_should_quit(void) {
    return g_quit;
}

void game_update(int32_t dt_ms, int32_t current_fps) {
    (void)dt_ms;
    g_fps = current_fps;
    if (g_toast_ticks > 0) g_toast_ticks--;

    switch (g_state) {
        case STATE_MENU:
            if (btn_pressed(BTN_UP))   g_menu_cur = (g_menu_cur + 3) % 4;
            if (btn_pressed(BTN_DOWN)) g_menu_cur = (g_menu_cur + 1) % 4;
            if (btn_pressed(BTN_A) || btn_pressed(BTN_START)) {
                if (g_menu_cur == 0) { world_scan_slots(g_slots); g_world_cur = 0; g_state = STATE_WORLDS; }
                else if (g_menu_cur == 1) { g_menu_cur = 0; g_state = STATE_SETTINGS; }
                else if (g_menu_cur == 2) { g_state = STATE_HELP; }
                else { g_quit = 1; }
            }
            break;

        case STATE_WORLDS:
            if (btn_pressed(BTN_UP))   g_world_cur = (g_world_cur + MAX_WORLD_SLOTS - 1) % MAX_WORLD_SLOTS;
            if (btn_pressed(BTN_DOWN)) g_world_cur = (g_world_cur + 1) % MAX_WORLD_SLOTS;
            if (btn_pressed(BTN_B) || btn_pressed(BTN_MENU)) { g_menu_cur = 0; g_state = STATE_MENU; }
            if (btn_pressed(BTN_X) && g_slots[g_world_cur].exists) {
                g_del_slot = g_world_cur; g_menu_cur = 1; g_state = STATE_DEL_WORLD;
            }
            if (btn_pressed(BTN_A) || btn_pressed(BTN_START)) {
                if (g_slots[g_world_cur].exists) {
                    if (world_load(g_world_cur) == 0) { g_state = STATE_GAME; show_toast("World loaded"); }
                    else show_toast("Load failed!");
                } else {
                    g_cw_seed = (uint32_t)(10000 + g_world_cur * 7919);
                    g_menu_cur = 0;
                    g_state = STATE_CREATE;
                }
            }
            break;

        case STATE_CREATE:
            if (btn_pressed(BTN_UP))   g_menu_cur = (g_menu_cur + 4) % 5;
            if (btn_pressed(BTN_DOWN)) g_menu_cur = (g_menu_cur + 1) % 5;
            if (btn_pressed(BTN_B) || btn_pressed(BTN_MENU)) g_state = STATE_WORLDS;
            if (btn_pressed(BTN_LEFT) || btn_pressed(BTN_RIGHT)) {
                int dir = btn_pressed(BTN_RIGHT) ? 1 : -1;
                if (g_menu_cur == 0) g_cw_name_idx = (g_cw_name_idx + dir + 6) % 6;
                else if (g_menu_cur == 1) g_cw_size_idx = 1 - g_cw_size_idx;
                else if (g_menu_cur == 2) g_cw_mode = 1 - g_cw_mode;
                else if (g_menu_cur == 3) g_cw_seed = (uint32_t)(g_cw_seed + dir * 137);
            }
            if (btn_pressed(BTN_A) && g_menu_cur == 4) {
                int32_t sz = (g_cw_size_idx == 0) ? 64 : 96;
                world_generate(g_world_cur, CW_NAMES[g_cw_name_idx], sz, sz,
                               (uint8_t)g_cw_mode, g_cw_seed, DIM_OVERWORLD);
                world_save(g_world_cur);
                g_state = STATE_GAME;
                show_toast("World created!");
            }
            break;

        case STATE_DEL_WORLD:
            if (btn_pressed(BTN_LEFT) || btn_pressed(BTN_RIGHT)) g_menu_cur = 1 - g_menu_cur;
            if (btn_pressed(BTN_B)) g_state = STATE_WORLDS;
            if (btn_pressed(BTN_A)) {
                if (g_menu_cur == 0) { world_delete(g_del_slot); world_scan_slots(g_slots); }
                g_state = STATE_WORLDS;
            }
            break;

        case STATE_SETTINGS:
            if (btn_pressed(BTN_UP))   g_menu_cur = (g_menu_cur + 6) % 7;
            if (btn_pressed(BTN_DOWN)) g_menu_cur = (g_menu_cur + 1) % 7;
            if (btn_pressed(BTN_LEFT) || btn_pressed(BTN_RIGHT) || btn_pressed(BTN_A)) {
                int dir = btn_pressed(BTN_LEFT) ? -1 : 1;
                if (g_menu_cur == 0) g_settings.render_scale = (g_settings.render_scale == 1) ? 2 : 1;
                else if (g_menu_cur == 1) g_settings.view_dist = fx_clamp(g_settings.view_dist + dir, 4, 10);
                else if (g_menu_cur == 2) g_settings.fog_enabled = !g_settings.fog_enabled;
                else if (g_menu_cur == 3) g_settings.invert_pitch = !g_settings.invert_pitch;
                else if (g_menu_cur == 4) g_settings.show_fps = !g_settings.show_fps;
                else if (g_menu_cur == 5) g_settings.bobbing = !g_settings.bobbing;
                else if (g_menu_cur == 6 && btn_pressed(BTN_A)) {
                    settings_save(); g_menu_cur = 0; g_state = STATE_MENU;
                }
            }
            if (btn_pressed(BTN_B) || btn_pressed(BTN_MENU)) {
                settings_save(); g_menu_cur = 0; g_state = STATE_MENU;
            }
            break;

        case STATE_HELP:
            if (btn_pressed(BTN_A) || btn_pressed(BTN_B) || btn_pressed(BTN_MENU) || btn_pressed(BTN_START)) {
                g_menu_cur = 0; g_state = STATE_MENU;
            }
            break;

        case STATE_GAME:
            update_game_play();
            break;

        case STATE_PAUSE:
            if (btn_pressed(BTN_UP))   g_menu_cur = (g_menu_cur + 4) % 5;
            if (btn_pressed(BTN_DOWN)) g_menu_cur = (g_menu_cur + 1) % 5;
            if (btn_pressed(BTN_B) || btn_pressed(BTN_MENU)) g_state = STATE_GAME;
            if (btn_pressed(BTN_A) || btn_pressed(BTN_START)) {
                if (g_menu_cur == 0) g_state = STATE_GAME;
                else if (g_menu_cur == 1) {
                    if (world_save(g_world.world_slot) == 0) show_toast("World saved!");
                    else show_toast("Save failed!");
                    g_state = STATE_GAME;
                }
                else if (g_menu_cur == 2) {
                    g_world.creative = (uint8_t)!g_world.creative;
                    if (!g_world.creative) g_world.flying = 0;
                    show_toast(g_world.creative ? "Creative Mode" : "Survival Mode");
                    g_state = STATE_GAME;
                }
                else if (g_menu_cur == 3) {
                    world_save(g_world.world_slot);
                    g_menu_cur = 0;
                    g_state = STATE_MENU;
                }
                else {
                    world_save(g_world.world_slot);
                    g_quit = 1;
                }
            }
            break;

        case STATE_INV:
        case STATE_WORKBENCH: {
            int bench = (g_state == STATE_WORKBENCH);
            if (btn_pressed(BTN_L) || btn_pressed(BTN_R)) g_inv_tab = 1 - g_inv_tab;
            if (btn_pressed(BTN_B) || btn_pressed(BTN_START) || btn_pressed(BTN_MENU)) {
                g_state = STATE_GAME; break;
            }
            if (g_inv_tab == 0) {
                if (btn_pressed(BTN_LEFT))  g_inv_cur = (g_inv_cur + INV_SIZE - 1) % INV_SIZE;
                if (btn_pressed(BTN_RIGHT)) g_inv_cur = (g_inv_cur + 1) % INV_SIZE;
                if (btn_pressed(BTN_UP))    g_inv_cur = (g_inv_cur + INV_SIZE - 9) % INV_SIZE;
                if (btn_pressed(BTN_DOWN))  g_inv_cur = (g_inv_cur + 9) % INV_SIZE;
                if (btn_pressed(BTN_A)) {
                    if (g_inv_swap_slot < 0) {
                        g_inv_swap_slot = g_inv_cur;
                    } else {
                        uint8_t ti = g_world.inv_id[g_inv_swap_slot];
                        uint8_t tc = g_world.inv_cnt[g_inv_swap_slot];
                        g_world.inv_id[g_inv_swap_slot] = g_world.inv_id[g_inv_cur];
                        g_world.inv_cnt[g_inv_swap_slot] = g_world.inv_cnt[g_inv_cur];
                        g_world.inv_id[g_inv_cur] = ti;
                        g_world.inv_cnt[g_inv_cur] = tc;
                        g_inv_swap_slot = -1;
                    }
                }
                /* Quick equip armor with X */
                if (btn_pressed(BTN_X)) {
                    uint8_t id = g_world.inv_id[g_inv_cur];
                    int32_t as = -1;
                    if (id == ITM_IRON_HELMET || id == ITM_GOLD_HELMET || id == ITM_DIAMOND_HELMET) as = 0;
                    else if (id == ITM_IRON_CHEST || id == ITM_GOLD_CHEST || id == ITM_DIAMOND_CHEST) as = 1;
                    else if (id == ITM_IRON_LEGS || id == ITM_GOLD_LEGS || id == ITM_DIAMOND_LEGS) as = 2;
                    else if (id == ITM_IRON_BOOTS || id == ITM_GOLD_BOOTS || id == ITM_DIAMOND_BOOTS) as = 3;
                    if (as >= 0) {
                        uint8_t old = g_world.armor_id[as];
                        g_world.armor_id[as] = id;
                        g_world.inv_id[g_inv_cur] = old;
                        g_world.inv_cnt[g_inv_cur] = old ? 1 : 0;
                    }
                }
            } else {
                if (btn_pressed(BTN_UP))   g_craft_cur = (g_craft_cur + NUM_RECIPES - 1) % NUM_RECIPES;
                if (btn_pressed(BTN_DOWN)) g_craft_cur = (g_craft_cur + 1) % NUM_RECIPES;
                if (btn_pressed(BTN_A)) {
                    const Recipe *r = &RECIPES[g_craft_cur];
                    if (can_craft(r, bench)) {
                        inv_remove(r->in1_id, r->in1_cnt);
                        if (r->in2_id) inv_remove(r->in2_id, r->in2_cnt);
                        inv_add(r->out_id, r->out_cnt);
                        show_toast("Crafted!");
                    } else if (r->needs_bench && !bench) {
                        show_toast("Need Workbench");
                    } else {
                        show_toast("Need materials");
                    }
                }
            }
            break;
        }

        case STATE_FURNACE: {
            Furnace *f = (g_world.open_furnace >= 0) ? &g_world.furnaces[g_world.open_furnace] : NULL;
            if (!f || btn_pressed(BTN_B) || btn_pressed(BTN_START) || btn_pressed(BTN_MENU)) {
                g_state = STATE_GAME; break;
            }
            if (btn_pressed(BTN_UP))   g_furn_cur = (g_furn_cur + 2) % 3;
            if (btn_pressed(BTN_DOWN)) g_furn_cur = (g_furn_cur + 1) % 3;
            if (btn_pressed(BTN_A)) {
                uint8_t held = g_world.inv_id[g_world.hotbar];
                if (g_furn_cur == 0 && held && get_smelt_output(held)) {
                    if (f->in_id == 0 || f->in_id == held) {
                        f->in_id = held; f->in_cnt++; inv_remove(held, 1);
                    }
                } else if (g_furn_cur == 1 && held && get_fuel_burn(held) > 0) {
                    if (f->fuel_id == 0 || f->fuel_id == held) {
                        f->fuel_id = held; f->fuel_cnt++; inv_remove(held, 1);
                    }
                } else if (g_furn_cur == 2 && f->out_id && f->out_cnt > 0) {
                    if (inv_add(f->out_id, f->out_cnt)) { f->out_id = 0; f->out_cnt = 0; }
                }
            }
            break;
        }

        case STATE_CHEST: {
            Chest *c = (g_world.open_chest >= 0) ? &g_world.chests[g_world.open_chest] : NULL;
            if (!c || btn_pressed(BTN_B) || btn_pressed(BTN_START) || btn_pressed(BTN_MENU)) {
                g_state = STATE_GAME; break;
            }
            if (btn_pressed(BTN_L) || btn_pressed(BTN_R)) { g_chest_side = 1 - g_chest_side; g_chest_cur = 0; }
            int32_t lim = g_chest_side == 0 ? CHEST_SLOTS : INV_SIZE;
            if (btn_pressed(BTN_LEFT))  g_chest_cur = (g_chest_cur + lim - 1) % lim;
            if (btn_pressed(BTN_RIGHT)) g_chest_cur = (g_chest_cur + 1) % lim;
            if (btn_pressed(BTN_UP))    g_chest_cur = (g_chest_cur + lim - 9) % lim;
            if (btn_pressed(BTN_DOWN))  g_chest_cur = (g_chest_cur + 9) % lim;
            if (btn_pressed(BTN_A)) {
                if (g_chest_side == 0 && c->items[g_chest_cur]) {
                    if (inv_add(c->items[g_chest_cur], c->counts[g_chest_cur])) {
                        c->items[g_chest_cur] = 0; c->counts[g_chest_cur] = 0;
                    }
                } else if (g_chest_side == 1 && g_world.inv_id[g_chest_cur]) {
                    for (int32_t s = 0; s < CHEST_SLOTS; s++) {
                        if (c->items[s] == 0) {
                            c->items[s] = g_world.inv_id[g_chest_cur];
                            c->counts[s] = g_world.inv_cnt[g_chest_cur];
                            g_world.inv_id[g_chest_cur] = 0;
                            g_world.inv_cnt[g_chest_cur] = 0;
                            break;
                        }
                    }
                }
            }
            break;
        }

        case STATE_DEAD:
            if (btn_pressed(BTN_A) || btn_pressed(BTN_START)) {
                g_world.hp = 20; g_world.hunger = 20; g_world.hurt_ticks = 0;
                world_find_surface_spawn();
                g_state = STATE_GAME;
            }
            if (btn_pressed(BTN_B) || btn_pressed(BTN_MENU)) {
                g_menu_cur = 0; g_state = STATE_MENU;
            }
            break;
    }
}

/* ============================================================
 * Rendering
 * ============================================================ */
static void draw_button_box(int32_t x, int32_t y, int32_t w, int32_t h, const char *label, int sel) {
    uint16_t bg = sel ? pack_rgb565(76, 130, 56) : pack_rgb565(72, 72, 72);
    uint16_t bd = sel ? 0xFFFF : pack_rgb565(30, 30, 30);
    fb_fill_rect(x, y, w, h, bg);
    fb_draw_rect(x, y, w, h, bd);
    fb_draw_text_center(x + w / 2, y + (h - 7) / 2, label, sel ? pack_rgb565(255, 255, 160) : 0xFFFF, 1);
}

static void render_hud(void) {
    /* Hearts & Hunger (Survival) */
    if (!g_world.creative) {
        for (int32_t i = 0; i < 10; i++) {
            int32_t hx = 6 + i * 9;
            fb_fill_rect(hx, 6, 7, 7, pack_rgb565(40, 20, 20));
            if (g_world.hp >= (i + 1) * 2) fb_fill_rect(hx + 1, 7, 5, 5, pack_rgb565(220, 30, 30));
            else if (g_world.hp == i * 2 + 1) fb_fill_rect(hx + 1, 7, 3, 5, pack_rgb565(220, 30, 30));

            int32_t fx = SCREEN_W - 13 - i * 9;
            fb_fill_rect(fx, 6, 7, 7, pack_rgb565(40, 30, 20));
            if (g_world.hunger >= (i + 1) * 2) fb_fill_rect(fx + 1, 7, 5, 5, pack_rgb565(210, 145, 45));
        }
    } else {
        fb_draw_text_shadow(6, 6, g_world.flying ? "CREATIVE [FLY]" : "CREATIVE", pack_rgb565(120, 255, 120), 1);
    }

    /* Dragon boss bar if alive in End */
    for (int32_t i = 0; i < MAX_MOBS; i++) {
        if (g_world.mobs[i].active && g_world.mobs[i].type == MOB_DRAGON) {
            int32_t bw = 180, bx = (SCREEN_W - bw) / 2;
            fb_draw_text_center(SCREEN_W / 2, 16, "ENDER DRAGON", pack_rgb565(235, 120, 255), 1);
            fb_fill_rect(bx, 25, bw, 6, pack_rgb565(40, 10, 40));
            fb_fill_rect(bx + 1, 26, ((bw - 2) * g_world.mobs[i].hp) / g_world.mobs[i].max_hp, 4, pack_rgb565(210, 50, 220));
            break;
        }
    }

    /* FPS & Coords */
    if (g_settings.show_fps) {
        char buf[32];
        snprintf(buf, sizeof(buf), "FPS:%d", (int)g_fps);
        fb_draw_text_shadow(6, 17, buf, pack_rgb565(255, 255, 120), 1);
    }

    /* Mining progress bar */
    if (g_world.mine_ticks > 0 && g_world.has_target && g_world.tgt_mob < 0) {
        uint8_t blk = w_get(g_world.tgt_x, g_world.tgt_y, g_world.tgt_z);
        int32_t need = get_break_ticks(blk, g_world.inv_id[g_world.hotbar]);
        int32_t pw = 60, px = (SCREEN_W - pw) / 2, py = SCREEN_H / 2 + 12;
        fb_fill_rect(px, py, pw, 5, 0x0000);
        fb_fill_rect(px + 1, py + 1, fx_clamp((pw - 2) * g_world.mine_ticks / need, 0, pw - 2), 3, pack_rgb565(255, 220, 50));
    }

    /* Toast message */
    if (g_toast_ticks > 0) {
        fb_draw_text_center(SCREEN_W / 2, SCREEN_H - 52, g_toast, pack_rgb565(255, 255, 180), 1);
    }

    /* 9-slot Hotbar */
    int32_t slot_w = 24, bar_w = 9 * slot_w, bx = (SCREEN_W - bar_w) / 2, by = SCREEN_H - 28;
    fb_fill_rect_alpha(bx - 1, by - 1, bar_w + 2, slot_w + 2, 0x0000);
    for (int32_t i = 0; i < 9; i++) {
        int32_t sx = bx + i * slot_w;
        fb_fill_rect(sx, by, slot_w, slot_w, pack_rgb565(60, 60, 60));
        fb_draw_rect(sx, by, slot_w, slot_w, i == g_world.hotbar ? 0xFFFF : pack_rgb565(120, 120, 120));
        uint8_t id = g_world.inv_id[i];
        if (id > 0) {
            renderer_draw_icon(id, sx + 4, by + 4, 16);
            if (g_world.inv_cnt[i] > 1) {
                char cb[8];
                snprintf(cb, sizeof(cb), "%d", (int)g_world.inv_cnt[i]);
                fb_draw_text_shadow(sx + 2, by + 15, cb, 0xFFFF, 1);
            }
        }
    }
    uint8_t cur_id = g_world.inv_id[g_world.hotbar];
    if (cur_id > 0) {
        fb_draw_text_center(SCREEN_W / 2, by - 10, item_get_name(cur_id), 0xFFFF, 1);
    }
}

void game_render(void) {
    if (g_state == STATE_GAME) {
        renderer_render_world();
        render_hud();
        return;
    }

    if (g_state == STATE_PAUSE || g_state == STATE_INV || g_state == STATE_WORKBENCH ||
        g_state == STATE_FURNACE || g_state == STATE_CHEST || g_state == STATE_DEAD) {
        renderer_render_world();
        fb_fill_rect_alpha(0, 0, SCREEN_W, SCREEN_H, 0x0000);
    } else {
        renderer_draw_menu_bg();
    }

    if (g_state == STATE_MENU) {
        fb_draw_text_center(SCREEN_W / 2, 28, "MYCRAFT", pack_rgb565(255, 255, 255), 3);
        fb_draw_text_center(SCREEN_W / 2, 56, "MiyooCFW / FC3000 Native C99", pack_rgb565(180, 220, 180), 1);
        static const char *const items[4] = { "PLAY / WORLDS", "SETTINGS", "CONTROLS", "QUIT" };
        for (int32_t i = 0; i < 4; i++) {
            draw_button_box(70, 82 + i * 32, 180, 24, items[i], g_menu_cur == i);
        }
        fb_draw_text_center(SCREEN_W / 2, 224, "A: Select   D-Pad: Move", pack_rgb565(200, 200, 200), 1);
    }
    else if (g_state == STATE_WORLDS) {
        fb_draw_text_center(SCREEN_W / 2, 12, "SELECT WORLD", 0xFFFF, 2);
        for (int32_t i = 0; i < MAX_WORLD_SLOTS; i++) {
            int32_t y = 36 + i * 22;
            char line[48];
            if (g_slots[i].exists) {
                snprintf(line, sizeof(line), "%d. %s [%s %dx%d]",
                         (int)(i + 1), g_slots[i].name,
                         g_slots[i].creative ? "CRV" : "SRV",
                         (int)g_slots[i].w, (int)g_slots[i].d);
            } else {
                snprintf(line, sizeof(line), "%d. <Empty - Create New>", (int)(i + 1));
            }
            draw_button_box(28, y, 264, 19, line, g_world_cur == i);
        }
        fb_draw_text_center(SCREEN_W / 2, 224, "A: Play/New   X: Delete   B: Back", pack_rgb565(210, 210, 210), 1);
    }
    else if (g_state == STATE_CREATE) {
        fb_draw_text_center(SCREEN_W / 2, 18, "CREATE WORLD", 0xFFFF, 2);
        char b0[32], b1[32], b2[32], b3[32];
        snprintf(b0, sizeof(b0), "Name: < %s >", CW_NAMES[g_cw_name_idx]);
        snprintf(b1, sizeof(b1), "Size: < %s >", g_cw_size_idx == 0 ? "64x64 Small" : "96x96 Large");
        snprintf(b2, sizeof(b2), "Mode: < %s >", g_cw_mode ? "Creative" : "Survival");
        snprintf(b3, sizeof(b3), "Seed: < %u >", (unsigned)g_cw_seed);
        draw_button_box(50, 56, 220, 24, b0, g_menu_cur == 0);
        draw_button_box(50, 86, 220, 24, b1, g_menu_cur == 1);
        draw_button_box(50, 116, 220, 24, b2, g_menu_cur == 2);
        draw_button_box(50, 146, 220, 24, b3, g_menu_cur == 3);
        draw_button_box(70, 184, 180, 26, "GENERATE WORLD", g_menu_cur == 4);
    }
    else if (g_state == STATE_DEL_WORLD) {
        fb_draw_text_center(SCREEN_W / 2, 70, "DELETE THIS WORLD?", pack_rgb565(255, 100, 100), 2);
        draw_button_box(60, 120, 90, 26, "YES", g_menu_cur == 0);
        draw_button_box(170, 120, 90, 26, "NO", g_menu_cur == 1);
    }
    else if (g_state == STATE_SETTINGS) {
        fb_draw_text_center(SCREEN_W / 2, 12, "SETTINGS", 0xFFFF, 2);
        char b0[32], b1[32], b2[32], b3[32], b4[32], b5[32];
        snprintf(b0, sizeof(b0), "Res: %s", g_settings.render_scale == 1 ? "320x240 Full" : "160x120 Fast");
        snprintf(b1, sizeof(b1), "View Dist: %d blocks", (int)g_settings.view_dist);
        snprintf(b2, sizeof(b2), "Fog: %s", g_settings.fog_enabled ? "ON" : "OFF");
        snprintf(b3, sizeof(b3), "Invert Pitch: %s", g_settings.invert_pitch ? "YES" : "NO");
        snprintf(b4, sizeof(b4), "Show FPS: %s", g_settings.show_fps ? "ON" : "OFF");
        snprintf(b5, sizeof(b5), "View Bobbing: %s", g_settings.bobbing ? "ON" : "OFF");
        draw_button_box(45, 42, 230, 22, b0, g_menu_cur == 0);
        draw_button_box(45, 68, 230, 22, b1, g_menu_cur == 1);
        draw_button_box(45, 94, 230, 22, b2, g_menu_cur == 2);
        draw_button_box(45, 120, 230, 22, b3, g_menu_cur == 3);
        draw_button_box(45, 146, 230, 22, b4, g_menu_cur == 4);
        draw_button_box(45, 172, 230, 22, b5, g_menu_cur == 5);
        draw_button_box(90, 202, 140, 24, "SAVE & BACK", g_menu_cur == 6);
    }
    else if (g_state == STATE_HELP) {
        fb_draw_text_center(SCREEN_W / 2, 14, "CONTROLS", 0xFFFF, 2);
        fb_draw_text_shadow(24, 48, "UP/DOWN      : Move Fwd / Back", 0xFFFF, 1);
        fb_draw_text_shadow(24, 64, "LEFT/RIGHT   : Turn Yaw", 0xFFFF, 1);
        fb_draw_text_shadow(24, 80, "A            : Jump (2x = Fly)", 0xFFFF, 1);
        fb_draw_text_shadow(24, 96, "B (hold)     : Break / Attack", 0xFFFF, 1);
        fb_draw_text_shadow(24, 112,"X            : Place / Use / Eat", 0xFFFF, 1);
        fb_draw_text_shadow(24, 128,"Y + D-Pad    : Pitch / Strafe", 0xFFFF, 1);
        fb_draw_text_shadow(24, 144,"L / R        : Hotbar Slot", 0xFFFF, 1);
        fb_draw_text_shadow(24, 160,"START        : Inventory / Craft", 0xFFFF, 1);
        fb_draw_text_shadow(24, 176,"SELECT       : Crouch", 0xFFFF, 1);
        fb_draw_text_shadow(24, 192,"MENU         : Pause / Save", 0xFFFF, 1);
        fb_draw_text_center(SCREEN_W / 2, 220, "Press A / B to return", pack_rgb565(200, 255, 200), 1);
    }
    else if (g_state == STATE_PAUSE) {
        fb_draw_text_center(SCREEN_W / 2, 28, "PAUSED", 0xFFFF, 2);
        static const char *const pi[5] = { "RESUME", "SAVE WORLD", "TOGGLE MODE", "SAVE & MENU", "SAVE & QUIT" };
        for (int32_t i = 0; i < 5; i++) {
            draw_button_box(70, 62 + i * 30, 180, 24, pi[i], g_menu_cur == i);
        }
    }
    else if (g_state == STATE_INV || g_state == STATE_WORKBENCH) {
        int bench = (g_state == STATE_WORKBENCH);
        fb_draw_text_center(SCREEN_W / 2, 10, bench ? "WORKBENCH (L/R TAB)" : "INVENTORY (L/R TAB)", 0xFFFF, 1);
        draw_button_box(30, 24, 120, 18, "ITEMS", g_inv_tab == 0);
        draw_button_box(170, 24, 120, 18, "CRAFTING", g_inv_tab == 1);

        if (g_inv_tab == 0) {
            int32_t ox = (SCREEN_W - 9 * 26) / 2, oy = 56;
            for (int32_t i = 0; i < INV_SIZE; i++) {
                int32_t r = i / 9, c = i % 9;
                int32_t x = ox + c * 26, y = oy + r * 26 + (r == 0 ? 96 : -30);
                uint16_t bg = (i == g_inv_swap_slot) ? pack_rgb565(120, 100, 40) : pack_rgb565(65, 65, 65);
                fb_fill_rect(x, y, 24, 24, bg);
                fb_draw_rect(x, y, 24, 24, i == g_inv_cur ? 0xFFFF : pack_rgb565(130, 130, 130));
                if (g_world.inv_id[i]) {
                    renderer_draw_icon(g_world.inv_id[i], x + 4, y + 4, 16);
                    if (g_world.inv_cnt[i] > 1) {
                        char cb[8]; snprintf(cb, sizeof(cb), "%d", (int)g_world.inv_cnt[i]);
                        fb_draw_text_shadow(x + 2, y + 15, cb, 0xFFFF, 1);
                    }
                }
            }
            fb_draw_text_center(SCREEN_W / 2, 186, item_get_name(g_world.inv_id[g_inv_cur]), pack_rgb565(255, 255, 160), 1);
            fb_draw_text_center(SCREEN_W / 2, 222, "A: Swap   X: Equip Armor   B: Close", pack_rgb565(210, 210, 210), 1);
        } else {
            int32_t start = fx_clamp(g_craft_cur - 3, 0, fx_max(0, NUM_RECIPES - 7));
            for (int32_t i = 0; i < 7 && start + i < NUM_RECIPES; i++) {
                int32_t idx = start + i;
                const Recipe *r = &RECIPES[idx];
                int ok = can_craft(r, bench);
                int32_t y = 50 + i * 23;
                fb_fill_rect(22, y, 276, 20, idx == g_craft_cur ? pack_rgb565(76, 120, 56) : pack_rgb565(55, 55, 55));
                fb_draw_rect(22, y, 276, 20, idx == g_craft_cur ? 0xFFFF : pack_rgb565(100, 100, 100));
                renderer_draw_icon(r->out_id, 26, y + 2, 16);
                char line[56];
                if (r->in2_id) {
                    snprintf(line, sizeof(line), "%dx%s <- %d%s+%d%s",
                             r->out_cnt, item_get_name(r->out_id),
                             r->in1_cnt, item_get_name(r->in1_id),
                             r->in2_cnt, item_get_name(r->in2_id));
                } else {
                    snprintf(line, sizeof(line), "%dx%s <- %d%s",
                             r->out_cnt, item_get_name(r->out_id),
                             r->in1_cnt, item_get_name(r->in1_id));
                }
                fb_draw_text_shadow(46, y + 6, line, ok ? 0xFFFF : pack_rgb565(160, 160, 160), 1);
            }
            fb_draw_text_center(SCREEN_W / 2, 222, "A: Craft   L/R: Tab   B: Close", pack_rgb565(210, 210, 210), 1);
        }
    }
    else if (g_state == STATE_FURNACE) {
        Furnace *f = &g_world.furnaces[g_world.open_furnace];
        fb_draw_text_center(SCREEN_W / 2, 22, "FURNACE", 0xFFFF, 2);
        char b0[48], b1[48], b2[48];
        snprintf(b0, sizeof(b0), "Input : %dx %s", f->in_cnt, item_get_name(f->in_id));
        snprintf(b1, sizeof(b1), "Fuel  : %dx %s", f->fuel_cnt, item_get_name(f->fuel_id));
        snprintf(b2, sizeof(b2), "Output: %dx %s", f->out_cnt, item_get_name(f->out_id));
        draw_button_box(40, 66, 240, 26, b0, g_furn_cur == 0);
        draw_button_box(40, 102, 240, 26, b1, g_furn_cur == 1);
        draw_button_box(40, 138, 240, 26, b2, g_furn_cur == 2);
        fb_fill_rect(40, 178, 240, 8, 0x0000);
        fb_fill_rect(41, 179, (238 * f->cook_ticks) / 90, 6, pack_rgb565(255, 160, 30));
        fb_draw_text_center(SCREEN_W / 2, 216, "A: Insert/Take   B: Close", 0xFFFF, 1);
    }
    else if (g_state == STATE_CHEST) {
        Chest *c = &g_world.chests[g_world.open_chest];
        fb_draw_text_center(SCREEN_W / 2, 10, g_chest_side == 0 ? "CHEST (L/R -> INV)" : "INV (L/R -> CHEST)", 0xFFFF, 1);
        int32_t ox = (SCREEN_W - 9 * 26) / 2;
        for (int32_t i = 0; i < CHEST_SLOTS; i++) {
            int32_t x = ox + (i % 9) * 26, y = 26 + (i / 9) * 24;
            fb_fill_rect(x, y, 22, 22, pack_rgb565(90, 65, 40));
            fb_draw_rect(x, y, 22, 22, (g_chest_side == 0 && g_chest_cur == i) ? 0xFFFF : pack_rgb565(130, 100, 70));
            if (c->items[i]) renderer_draw_icon(c->items[i], x + 3, y + 3, 16);
        }
        for (int32_t i = 0; i < INV_SIZE; i++) {
            int32_t x = ox + (i % 9) * 26, y = 112 + (i / 9) * 24;
            fb_fill_rect(x, y, 22, 22, pack_rgb565(65, 65, 65));
            fb_draw_rect(x, y, 22, 22, (g_chest_side == 1 && g_chest_cur == i) ? 0xFFFF : pack_rgb565(120, 120, 120));
            if (g_world.inv_id[i]) renderer_draw_icon(g_world.inv_id[i], x + 3, y + 3, 16);
        }
        fb_draw_text_center(SCREEN_W / 2, 222, "A: Transfer   L/R: Switch   B: Close", 0xFFFF, 1);
    }
    else if (g_state == STATE_DEAD) {
        fb_draw_text_center(SCREEN_W / 2, 70, "YOU DIED!", pack_rgb565(255, 60, 60), 3);
        fb_draw_text_center(SCREEN_W / 2, 130, "A: Respawn    B: Menu", 0xFFFF, 1);
    }
}
