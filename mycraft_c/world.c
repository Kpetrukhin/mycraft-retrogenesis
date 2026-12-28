#include "world.h"
#include "math_fx.h"

#include <string.h>
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>

#define WORLD_MAGIC 0x4D435731u /* "MCW1" */

static const char *const g_block_names[MAX_BLOCK_ID + 1] = {
    "Air", "Grass", "Dirt", "Stone", "Oak Log", "Oak Leaves", "Birch Log", "Birch Leaves",
    "Furnace", "Diamond Ore", "Iron Ore", "Coal Ore", "Cobblestone", "Oak Planks", "Sand",
    "Birch Planks", "Workbench", "Iron Block", "Water", "Chest", "Furnace", "Gravel",
    "Bricks", "Clay", "Diamond Blk", "Farmland", "Wet Farm", "Sandstone", "Smooth Sand",
    "Bedrock", "Obsidian", "Netherrack", "Lava", "Furnace", "Furnace", "Furnace", "Furnace",
    "Chest", "Chest", "Chest", "Wheat 1", "Wheat 2", "Wheat 3", "Wheat", "Fire", "Glass",
    "Tall Grass", "Torch", "Cactus", "Door", "Ladder", "Nether Port", "Door Top",
    "Nether Brick", "Chis Nether", "Crack Nether", "Nether Gold", "Raw Gold Blk",
    "Raw Iron Blk", "Quartz Ore", "Quartz Blk", "Quartz Pill", "Quartz Brick",
    "End Stone", "Spawner", "Sapling", "Cobweb", "End Frame", "End Frame*", "End Portal",
    "Furnace", "Furnace", "Furnace", "Chest"
};

static const char *const g_item_names[ITEM_COUNT] = {
    "Stick", "Egg:Chicken", "Wood Axe", "Wood Hoe", "Iron Axe", "Water Bkt",
    "Dia Legs", "Dia Chest", "Feather", "Egg:Pig", "Wood Pick", "Wood Shov",
    "Iron Hoe", "Bucket", "Dia Sword", "Dia Boots", "Raw Pork", "Stone Shov",
    "Stone Axe", "Wood Sword", "Iron Pick", "Charcoal", "Dia Pick", "Dia Shov",
    "Cooked Pork", "Stone Swd", "Stone Pick", "Stone Hoe", "Iron Shov", "Diamond",
    "Dia Axe", "Dia Hoe", "Raw Chick", "Cook Chick", "Coal", "Iron Ingot",
    "Iron Sword", "Apple", "Rot Flesh", "Clay Ball", "Iron Nugg", "Raw Iron",
    "Iron Boots", "Iron Legs", "Iron Chest", "Iron Helm", "Arrow", "Bow",
    "Bread", "Wheat", "Seeds", "Flint&Stl", "Flint", "Brick", "Bone", "Dia Helm",
    "", "", "", "Gold Chest", "", "String", "Quartz", "Lava Bkt", "Gold Apple",
    "Gold Helm", "", "", "", "Gold Legs", "Egg:Zombie", "Egg:Skel", "Egg:Blaze",
    "Blaze Rod", "Blaze Pwd", "End Pearl", "Eye Ender", "Magma Crm", "",
    "Gold Boots", "Gold Sword", "Gold Shov", "Gold Pick", "Gold Hoe", "Gold Axe",
    "Gold Nugg", "Gold Ingot", "Raw Gold", "", "Egg:Magma", "End Cryst"
};

const char *item_get_name(int32_t id) {
    if (id >= 1 && id <= MAX_BLOCK_ID) return g_block_names[id];
    if (id >= ITEM_START && id < ITEM_START + ITEM_COUNT) {
        const char *s = g_item_names[id - ITEM_START];
        return s[0] ? s : "Item";
    }
    return "Empty";
}

int is_block_solid(uint8_t id) {
    if (id == BLK_AIR || id == BLK_WATER || id == BLK_LAVA ||
        id == BLK_FIRE || id == BLK_TALL_GRASS || id == BLK_TORCH ||
        id == BLK_NETHER_PORTAL || id == BLK_END_PORTAL ||
        id == BLK_SAPLING || id == BLK_COBWEB ||
        (id >= BLK_WHEAT_1 && id <= BLK_WHEAT_4) || id == BLK_LADDER)
        return 0;
    return 1;
}

int is_block_transparent(uint8_t id) {
    return id == BLK_AIR || id == BLK_WATER || id == BLK_LAVA ||
           id == BLK_GLASS || id == BLK_LEAVES || id == BLK_BIRCH_LEAVES ||
           (id >= 40 && id <= 52) || (id >= 64 && id <= 69);
}

int is_block_fluid(uint8_t id) {
    return id == BLK_WATER || id == BLK_LAVA;
}

int is_item_food(int32_t id) {
    return id == ITM_APPLE || id == ITM_GOLDEN_APPLE || id == ITM_BREAD ||
           id == ITM_RAW_PORK || id == ITM_COOKED_PORK ||
           id == ITM_RAW_CHICKEN || id == ITM_COOKED_CHICKEN ||
           id == ITM_ROTTEN_FLESH;
}

int is_item_tool(int32_t id) {
    return (id >= 103 && id <= 105) || (id >= 111 && id <= 113) ||
           id == 115 || (id >= 118 && id <= 121) || (id >= 123 && id <= 124) ||
           (id >= 126 && id <= 129) || (id >= 131 && id <= 132) ||
           id == 137 || id == 148 || id == 152 ||
           (id >= 181 && id <= 185);
}

int is_item_armor(int32_t id) {
    return id == ITM_IRON_HELMET || id == ITM_IRON_CHEST || id == ITM_IRON_LEGS || id == ITM_IRON_BOOTS ||
           id == ITM_GOLD_HELMET || id == ITM_GOLD_CHEST || id == ITM_GOLD_LEGS || id == ITM_GOLD_BOOTS ||
           id == ITM_DIAMOND_HELMET || id == ITM_DIAMOND_CHEST || id == ITM_DIAMOND_LEGS || id == ITM_DIAMOND_BOOTS;
}

int get_item_stack_max(int32_t id) {
    if (is_item_tool(id) || is_item_armor(id) ||
        id == ITM_BUCKET || id == ITM_WATER_BUCKET || id == ITM_LAVA_BUCKET)
        return 1;
    return 64;
}

/* ============================================================
 * Directories & Paths
 * ============================================================ */
void world_ensure_dirs(void) {
    mkdir(SAVE_BASE_DIR, 0755);
    mkdir(SAVE_DIR, 0755);
}

static void get_save_path(char *buf, size_t sz, int32_t slot, int32_t dim) {
    if (dim == DIM_OVERWORLD) {
        snprintf(buf, sz, "%s/world_%d.mcw", SAVE_DIR, (int)slot);
    } else {
        snprintf(buf, sz, "%s/world_%d_d%d.mcw", SAVE_DIR, (int)slot, (int)dim);
    }
}

/* ============================================================
 * Mob & Drop Spawning
 * ============================================================ */
void world_spawn_mob(uint8_t type, fx16_t x, fx16_t y, fx16_t z) {
    for (int32_t i = 0; i < MAX_MOBS; i++) {
        Mob *m = &g_world.mobs[i];
        if (!m->active) {
            memset(m, 0, sizeof(*m));
            m->active = 1;
            m->type = type;
            m->x = x; m->y = y; m->z = z;
            m->tx = x; m->tz = z;
            m->yaw = rng_range(1024);
            switch (type) {
                case MOB_CHICKEN:  m->w = FX_ONE*45/100; m->h = FX_ONE*55/100; m->d = FX_ONE*45/100; m->hp = 4; break;
                case MOB_PIG:      m->w = FX_ONE*65/100; m->h = FX_ONE*65/100; m->d = FX_ONE*85/100; m->hp = 10; break;
                case MOB_ZOMBIE:   m->w = FX_ONE*60/100; m->h = FX_ONE*165/100; m->d = FX_ONE*45/100; m->hp = 20; break;
                case MOB_SKELETON: m->w = FX_ONE*45/100; m->h = FX_ONE*165/100; m->d = FX_ONE*35/100; m->hp = 20; break;
                case MOB_BLAZE:    m->w = FX_ONE*65/100; m->h = FX_ONE*160/100; m->d = FX_ONE*65/100; m->hp = 20; break;
                case MOB_MAGMA:    m->w = FX_ONE*70/100; m->h = FX_ONE*70/100; m->d = FX_ONE*70/100; m->hp = 16; break;
                case MOB_ENDERMAN: m->w = FX_ONE*65/100; m->h = FX_ONE*220/100; m->d = FX_ONE*65/100; m->hp = 40; break;
                case MOB_SPIDER:   m->w = FX_ONE*130/100; m->h = FX_ONE*65/100; m->d = FX_ONE*140/100; m->hp = 16; break;
                case MOB_CRYSTAL:  m->w = FX_ONE; m->h = FX_ONE; m->d = FX_ONE; m->hp = 1; break;
                case MOB_DRAGON:   m->w = FX_ONE*240/100; m->h = FX_ONE*90/100; m->d = FX_ONE*320/100; m->hp = 100; break;
                default:           m->w = FX_ONE*60/100; m->h = FX_ONE*60/100; m->d = FX_ONE*60/100; m->hp = 10; break;
            }
            m->max_hp = m->hp;
            return;
        }
    }
}

void world_spawn_drop(uint8_t item_id, uint8_t count, fx16_t x, fx16_t y, fx16_t z) {
    if (item_id == 0 || count == 0) return;
    for (int32_t i = 0; i < MAX_DROPS; i++) {
        DroppedItem *d = &g_world.drops[i];
        if (!d->active) {
            d->active = 1;
            d->item_id = item_id;
            d->count = count;
            d->x = x; d->y = y; d->z = z;
            d->vx = (rng_range(120) - 60) * 60;
            d->vy = FX_ONE / 7;
            d->vz = (rng_range(120) - 60) * 60;
            d->age = 0;
            return;
        }
    }
}

/* ============================================================
 * Generators: Overworld, Nether, End
 * ============================================================ */
static void place_oak_tree(int32_t x, int32_t y, int32_t z) {
    int32_t th = 4 + rng_range(2);
    if (y + th + 2 >= g_world.h) return;
    for (int32_t dy = 0; dy < th; dy++) w_set(x, y + dy, z, BLK_LOG);
    for (int32_t ly = th - 2; ly <= th + 1; ly++) {
        int32_t r = (ly >= th) ? 1 : 2;
        for (int32_t dz = -r; dz <= r; dz++) {
            for (int32_t dx = -r; dx <= r; dx++) {
                if (dx == 0 && dz == 0 && ly < th) continue;
                if (r == 2 && (dx == -2 || dx == 2) && (dz == -2 || dz == 2) && rng_range(2) == 0) continue;
                if (w_get(x + dx, y + ly, z + dz) == BLK_AIR)
                    w_set(x + dx, y + ly, z + dz, BLK_LEAVES);
            }
        }
    }
}

static void place_birch_tree(int32_t x, int32_t y, int32_t z) {
    int32_t th = 4 + rng_range(2);
    if (y + th + 2 >= g_world.h) return;
    for (int32_t dy = 0; dy < th; dy++) w_set(x, y + dy, z, BLK_BIRCH_LOG);
    for (int32_t ly = th - 2; ly <= th + 1; ly++) {
        int32_t r = (ly >= th) ? 1 : 2;
        for (int32_t dz = -r; dz <= r; dz++) {
            for (int32_t dx = -r; dx <= r; dx++) {
                if (dx == 0 && dz == 0 && ly < th) continue;
                if (w_get(x + dx, y + ly, z + dz) == BLK_AIR)
                    w_set(x + dx, y + ly, z + dz, BLK_BIRCH_LEAVES);
            }
        }
    }
}

static void gen_overworld(void) {
    int32_t W = g_world.w, H = g_world.h, D = g_world.d;
    int32_t sea = 11;
    for (int32_t z = 0; z < D; z++) {
        for (int32_t x = 0; x < W; x++) {
            int32_t n = fbm2d(x * 14, z * 14, g_world.seed, 3); /* 0..65535 */
            int32_t b = noise2d(x * 7, z * 7, g_world.seed ^ 0x55AAu);
            int32_t desert = (b > 42000);
            int32_t h = 9 + ((n * 11) >> 16);
            if (h >= H - 4) h = H - 5;

            for (int32_t y = 0; y < H; y++) {
                if (y == 0) {
                    w_set(x, y, z, BLK_BEDROCK);
                } else if (y < h - 3) {
                    uint8_t blk = BLK_STONE;
                    int32_t r = rng_range(100);
                    if (y < 6 && r < 2) blk = BLK_DIAMOND_ORE;
                    else if (y < 14 && r < 5) blk = BLK_IRON_ORE;
                    else if (r < 9) blk = BLK_COAL_ORE;
                    else if (y < 4 && r < 14) blk = BLK_GRAVEL;
                    w_set(x, y, z, blk);
                } else if (y < h) {
                    w_set(x, y, z, desert ? BLK_SAND : BLK_DIRT);
                } else if (y == h) {
                    if (h < sea) w_set(x, y, z, (rng_range(5) == 0) ? BLK_CLAY : BLK_SAND);
                    else if (desert || h == sea) w_set(x, y, z, BLK_SAND);
                    else w_set(x, y, z, BLK_GRASS);
                } else if (y <= sea) {
                    w_set(x, y, z, BLK_WATER);
                    w_set_liq(x, y, z, 0);
                }
            }

            /* Surface decoration */
            if (h > sea && x > 3 && x < W - 4 && z > 3 && z < D - 4) {
                if (desert) {
                    if (rng_range(45) == 0) {
                        int32_t ch = 2 + rng_range(2);
                        for (int32_t dy = 1; dy <= ch && h + dy < H; dy++)
                            w_set(x, h + dy, z, BLK_CACTUS);
                    }
                } else {
                    int32_t r = rng_range(100);
                    if (r < 2) place_oak_tree(x, h + 1, z);
                    else if (r == 2) place_birch_tree(x, h + 1, z);
                    else if (r < 12) w_set(x, h + 1, z, BLK_TALL_GRASS);
                }
            }
        }
    }

    /* Small underground End Portal chamber */
    int32_t px = W / 2 + 8;
    int32_t pz = D / 2 + 8;
    int32_t py = 4;
    if (px + 4 < W && pz + 4 < D) {
        for (int32_t dy = 0; dy <= 4; dy++)
            for (int32_t dz = -3; dz <= 3; dz++)
                for (int32_t dx = -3; dx <= 3; dx++)
                    w_set(px + dx, py + dy, pz + dz,
                          (dy == 0 || dy == 4 || dx == -3 || dx == 3 || dz == -3 || dz == 3) ? BLK_COBBLESTONE : BLK_AIR);
        for (int32_t i = -1; i <= 1; i++) {
            w_set(px + i, py + 1, pz - 2, BLK_END_FRAME);
            w_set(px + i, py + 1, pz + 2, BLK_END_FRAME);
            w_set(px - 2, py + 1, pz + i, BLK_END_FRAME);
            w_set(px + 2, py + 1, pz + i, BLK_END_FRAME);
        }
        w_set(px - 2, py + 2, pz - 2, BLK_TORCH);
        w_set(px + 2, py + 2, pz + 2, BLK_TORCH);
    }

    /* Spawn initial animals & a couple zombies */
    for (int32_t i = 0; i < 10; i++) {
        int32_t mx = 8 + rng_range(W - 16);
        int32_t mz = 8 + rng_range(D - 16);
        int32_t my = H - 2;
        while (my > 1 && w_get(mx, my, mz) == BLK_AIR) my--;
        if (w_get(mx, my, mz) == BLK_GRASS) {
            world_spawn_mob((uint8_t)(rng_range(2) == 0 ? MOB_CHICKEN : MOB_PIG),
                            INT_TO_FX(mx) + FX_HALF, INT_TO_FX(my + 1), INT_TO_FX(mz) + FX_HALF);
        }
    }
}

static void gen_nether(void) {
    int32_t W = g_world.w, H = g_world.h, D = g_world.d;
    int32_t lava_lvl = 6;
    for (int32_t z = 0; z < D; z++) {
        for (int32_t x = 0; x < W; x++) {
            int32_t fl = 5 + ((fbm2d(x * 16, z * 16, g_world.seed + 7, 2) * 7) >> 16);
            int32_t cl = H - 5 - ((fbm2d(x * 16, z * 16, g_world.seed + 19, 2) * 5) >> 16);
            for (int32_t y = 0; y < H; y++) {
                if (y == 0 || y == H - 1) {
                    w_set(x, y, z, BLK_BEDROCK);
                } else if (y <= fl || y >= cl) {
                    uint8_t blk = BLK_NETHERRACK;
                    int32_t r = rng_range(100);
                    if (r < 4) blk = BLK_NETHER_QUARTZ_ORE;
                    else if (r < 7) blk = BLK_NETHER_GOLD_ORE;
                    w_set(x, y, z, blk);
                } else if (y <= lava_lvl) {
                    w_set(x, y, z, BLK_LAVA);
                    w_set_liq(x, y, z, 0);
                }
            }
        }
    }
    /* Central Nether brick platform */
    int32_t cx = W / 2, cz = D / 2;
    for (int32_t dz = -6; dz <= 6; dz++) {
        for (int32_t dx = -6; dx <= 6; dx++) {
            w_set(cx + dx, 12, cz + dz, BLK_NETHER_BRICKS);
            for (int32_t dy = 13; dy <= 17; dy++) w_set(cx + dx, dy, cz + dz, BLK_AIR);
        }
    }
    world_spawn_mob(MOB_BLAZE, INT_TO_FX(cx + 4), INT_TO_FX(14), INT_TO_FX(cz));
    world_spawn_mob(MOB_MAGMA, INT_TO_FX(cx - 4), INT_TO_FX(14), INT_TO_FX(cz));
}

static void gen_end(void) {
    int32_t W = g_world.w, H = g_world.h, D = g_world.d;
    int32_t cx = W / 2, cz = D / 2;
    int32_t rad = (W < D ? W : D) / 3;
    for (int32_t z = 0; z < D; z++) {
        for (int32_t x = 0; x < W; x++) {
            int32_t dx = x - cx, dz = z - cz;
            int32_t dist2 = dx * dx + dz * dz;
            if (dist2 <= rad * rad) {
                int32_t top = 12 + ((noise2d(x * 16, z * 16, g_world.seed + 31) * 3) >> 16);
                int32_t bot = 8 + (dist2 / (rad * 2 + 1));
                for (int32_t y = bot; y <= top && y < H; y++) {
                    w_set(x, y, z, BLK_END_STONE);
                }
            }
        }
    }
    /* Obsidian pillars + End Crystals */
    for (int32_t i = 0; i < 4; i++) {
        int32_t ang = i * 256;
        int32_t px = cx + ((fx_cos(ang) * (rad / 2)) >> FX_SHIFT);
        int32_t pz = cz + ((fx_sin(ang) * (rad / 2)) >> FX_SHIFT);
        for (int32_t y = 10; y <= 20; y++) {
            w_set(px, y, pz, BLK_OBSIDIAN);
            w_set(px + 1, y, pz, BLK_OBSIDIAN);
            w_set(px, y, pz + 1, BLK_OBSIDIAN);
            w_set(px + 1, y, pz + 1, BLK_OBSIDIAN);
        }
        world_spawn_mob(MOB_CRYSTAL, INT_TO_FX(px + 1), INT_TO_FX(21), INT_TO_FX(pz + 1));
    }
    world_spawn_mob(MOB_DRAGON, INT_TO_FX(cx), INT_TO_FX(24), INT_TO_FX(cz));
}

void world_find_surface_spawn(void) {
    int32_t cx = g_world.w / 2;
    int32_t cz = g_world.d / 2;
    int32_t y = g_world.h - 2;
    while (y > 2 && !is_block_solid(w_get(cx, y, cz))) y--;
    g_world.px = INT_TO_FX(cx) + FX_HALF;
    g_world.py = INT_TO_FX(y + 1);
    g_world.pz = INT_TO_FX(cz) + FX_HALF;
    g_world.pvx = g_world.pvy = g_world.pvz = 0;
    g_world.on_ground = 0;
}

void world_generate(int32_t slot, const char *name, int32_t w, int32_t d,
                    uint8_t creative, uint32_t seed, int32_t dim) {
    memset(&g_world, 0, sizeof(g_world));
    g_world.w = fx_clamp(w, 32, MAX_WORLD_W);
    g_world.h = MAX_WORLD_H;
    g_world.d = fx_clamp(d, 32, MAX_WORLD_D);
    g_world.stride_y = g_world.w * g_world.d;
    g_world.dim = dim;
    g_world.seed = seed ? seed : 1337u;
    g_world.creative = creative;
    g_world.world_slot = slot;
    g_world.world_time = 2000;
    g_world.hp = 20;
    g_world.hunger = 20;
    g_world.air_ticks = 300;
    g_world.open_chest = -1;
    g_world.open_furnace = -1;
    strncpy(g_world.world_name, name && name[0] ? name : "New World", sizeof(g_world.world_name) - 1);

    rng_seed(g_world.seed ^ (uint32_t)(dim * 7919));

    if (dim == DIM_OVERWORLD) {
        gen_overworld();
        /* Starter kit */
        if (creative) {
            g_world.inv_id[0] = BLK_GRASS;      g_world.inv_cnt[0] = 64;
            g_world.inv_id[1] = BLK_STONE;      g_world.inv_cnt[1] = 64;
            g_world.inv_id[2] = BLK_PLANKS;     g_world.inv_cnt[2] = 64;
            g_world.inv_id[3] = BLK_COBBLESTONE;g_world.inv_cnt[3] = 64;
            g_world.inv_id[4] = BLK_GLASS;      g_world.inv_cnt[4] = 64;
            g_world.inv_id[5] = BLK_OBSIDIAN;   g_world.inv_cnt[5] = 64;
            g_world.inv_id[6] = ITM_FLINT_STEEL;g_world.inv_cnt[6] = 1;
            g_world.inv_id[7] = ITM_ENDER_EYE;  g_world.inv_cnt[7] = 64;
            g_world.inv_id[8] = BLK_TORCH;      g_world.inv_cnt[8] = 64;
        } else {
            g_world.inv_id[0] = ITM_WOOD_PICK;  g_world.inv_cnt[0] = 1;
            g_world.inv_id[1] = ITM_WOOD_SWORD; g_world.inv_cnt[1] = 1;
            g_world.inv_id[2] = BLK_TORCH;      g_world.inv_cnt[2] = 8;
            g_world.inv_id[3] = ITM_BREAD;      g_world.inv_cnt[3] = 4;
            g_world.inv_id[4] = BLK_WORKBENCH;  g_world.inv_cnt[4] = 1;
        }
    } else if (dim == DIM_NETHER) {
        gen_nether();
    } else {
        gen_end();
    }
    world_find_surface_spawn();
}

/* Lightweight throttled fluid update (zero allocations) */
void world_update_fluids(void) {
    static int32_t tick = 0;
    tick++;
    if ((tick & 7) != 0) return;

    int32_t pcx = FX_TO_INT(g_world.px);
    int32_t pcz = FX_TO_INT(g_world.pz);
    int32_t rad = 10;
    int32_t x0 = fx_max(1, pcx - rad), x1 = fx_min(g_world.w - 2, pcx + rad);
    int32_t z0 = fx_max(1, pcz - rad), z1 = fx_min(g_world.d - 2, pcz + rad);

    for (int32_t y = 1; y < g_world.h - 1; y++) {
        for (int32_t z = z0; z <= z1; z++) {
            for (int32_t x = x0; x <= x1; x++) {
                uint8_t id = w_get(x, y, z);
                if (id != BLK_WATER && id != BLK_LAVA) continue;
                uint8_t lv = w_get_liq(x, y, z);
                uint8_t max_lv = (id == BLK_WATER) ? 7 : 3;
                if (id == BLK_LAVA && (tick & 31) != 0) continue;

                uint8_t below = w_get(x, y - 1, z);
                if (below == BLK_AIR) {
                    w_set(x, y - 1, z, id);
                    w_set_liq(x, y - 1, z, 0);
                    continue;
                }
                if (id == BLK_WATER && below == BLK_LAVA) {
                    w_set(x, y - 1, z, BLK_OBSIDIAN);
                    continue;
                }
                if (lv < max_lv) {
                    static const int8_t dx[4] = {1, -1, 0, 0};
                    static const int8_t dz[4] = {0, 0, 1, -1};
                    for (int32_t k = 0; k < 4; k++) {
                        int32_t nx = x + dx[k], nz = z + dz[k];
                        uint8_t nb = w_get(nx, y, nz);
                        if (nb == BLK_AIR) {
                            w_set(nx, y, nz, id);
                            w_set_liq(nx, y, nz, (uint8_t)(lv + 1));
                        } else if ((id == BLK_WATER && nb == BLK_LAVA) || (id == BLK_LAVA && nb == BLK_WATER)) {
                            w_set(nx, y, nz, BLK_COBBLESTONE);
                        }
                    }
                }
            }
        }
    }
}

/* ============================================================
 * POSIX Binary Save / Load (/mnt/emus/mycraft/saves/)
 * ============================================================ */
typedef struct {
    uint32_t magic;
    uint32_t seed;
    int32_t w, h, d;
    int32_t dim;
    int32_t world_time;
    uint8_t creative;
    uint8_t pad[3];
    char name[24];
    fx16_t px, py, pz;
    int32_t yaw, pitch;
    int16_t hp, hunger;
    uint8_t inv_id[INV_SIZE];
    uint8_t inv_cnt[INV_SIZE];
    uint8_t armor_id[4];
} SaveHeader;

static int write_all(int fd, const void *buf, size_t len) {
    const uint8_t *p = (const uint8_t *)buf;
    while (len > 0) {
        ssize_t n = write(fd, p, len);
        if (n <= 0) return -1;
        p += n; len -= (size_t)n;
    }
    return 0;
}

static int read_all(int fd, void *buf, size_t len) {
    uint8_t *p = (uint8_t *)buf;
    while (len > 0) {
        ssize_t n = read(fd, p, len);
        if (n <= 0) return -1;
        p += n; len -= (size_t)n;
    }
    return 0;
}

int world_save(int32_t slot) {
    world_ensure_dirs();
    char path[128];
    get_save_path(path, sizeof(path), slot, g_world.dim);
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return -1;

    SaveHeader hdr;
    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = WORLD_MAGIC;
    hdr.seed = g_world.seed;
    hdr.w = g_world.w; hdr.h = g_world.h; hdr.d = g_world.d;
    hdr.dim = g_world.dim;
    hdr.world_time = g_world.world_time;
    hdr.creative = g_world.creative;
    memcpy(hdr.name, g_world.world_name, sizeof(hdr.name) - 1);
    hdr.name[sizeof(hdr.name) - 1] = '\0';
    hdr.px = g_world.px; hdr.py = g_world.py; hdr.pz = g_world.pz;
    hdr.yaw = g_world.yaw; hdr.pitch = g_world.pitch;
    hdr.hp = g_world.hp; hdr.hunger = g_world.hunger;
    memcpy(hdr.inv_id, g_world.inv_id, INV_SIZE);
    memcpy(hdr.inv_cnt, g_world.inv_cnt, INV_SIZE);
    memcpy(hdr.armor_id, g_world.armor_id, 4);

    size_t vol = (size_t)(g_world.w * g_world.h * g_world.d);
    int ok = (write_all(fd, &hdr, sizeof(hdr)) == 0 &&
              write_all(fd, g_world.blocks, vol) == 0 &&
              write_all(fd, g_world.liq_lvl, vol) == 0 &&
              write_all(fd, g_world.chests, sizeof(g_world.chests)) == 0 &&
              write_all(fd, g_world.furnaces, sizeof(g_world.furnaces)) == 0 &&
              write_all(fd, g_world.mobs, sizeof(g_world.mobs)) == 0);
    close(fd);
    return ok ? 0 : -1;
}

int world_load(int32_t slot) {
    char path[128];
    get_save_path(path, sizeof(path), slot, DIM_OVERWORLD);
    int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;

    SaveHeader hdr;
    if (read_all(fd, &hdr, sizeof(hdr)) != 0 || hdr.magic != WORLD_MAGIC) {
        close(fd);
        return -1;
    }
    if (hdr.w <= 0 || hdr.w > MAX_WORLD_W || hdr.h <= 0 || hdr.h > MAX_WORLD_H ||
        hdr.d <= 0 || hdr.d > MAX_WORLD_D) {
        close(fd);
        return -1;
    }

    memset(&g_world, 0, sizeof(g_world));
    g_world.world_slot = slot;
    g_world.seed = hdr.seed;
    g_world.w = hdr.w; g_world.h = hdr.h; g_world.d = hdr.d;
    g_world.stride_y = hdr.w * hdr.d;
    g_world.dim = hdr.dim;
    g_world.world_time = hdr.world_time;
    g_world.creative = hdr.creative;
    memcpy(g_world.world_name, hdr.name, sizeof(g_world.world_name) - 1);
    g_world.world_name[sizeof(g_world.world_name) - 1] = '\0';
    g_world.px = hdr.px; g_world.py = hdr.py; g_world.pz = hdr.pz;
    g_world.yaw = hdr.yaw; g_world.pitch = hdr.pitch;
    g_world.hp = hdr.hp > 0 ? hdr.hp : 20;
    g_world.hunger = hdr.hunger > 0 ? hdr.hunger : 20;
    g_world.air_ticks = 300;
    g_world.open_chest = -1;
    g_world.open_furnace = -1;
    memcpy(g_world.inv_id, hdr.inv_id, INV_SIZE);
    memcpy(g_world.inv_cnt, hdr.inv_cnt, INV_SIZE);
    memcpy(g_world.armor_id, hdr.armor_id, 4);

    size_t vol = (size_t)(hdr.w * hdr.h * hdr.d);
    int ok = (read_all(fd, g_world.blocks, vol) == 0 &&
              read_all(fd, g_world.liq_lvl, vol) == 0 &&
              read_all(fd, g_world.chests, sizeof(g_world.chests)) == 0 &&
              read_all(fd, g_world.furnaces, sizeof(g_world.furnaces)) == 0 &&
              read_all(fd, g_world.mobs, sizeof(g_world.mobs)) == 0);
    close(fd);
    return ok ? 0 : -1;
}

int world_switch_dim(int32_t new_dim) {
    if (new_dim == g_world.dim) return 0;
    /* Preserve player inventory & stats across dimensions */
    uint8_t saved_inv_id[INV_SIZE], saved_inv_cnt[INV_SIZE], saved_armor[4];
    memcpy(saved_inv_id, g_world.inv_id, INV_SIZE);
    memcpy(saved_inv_cnt, g_world.inv_cnt, INV_SIZE);
    memcpy(saved_armor, g_world.armor_id, 4);
    int16_t hp = g_world.hp, hunger = g_world.hunger;
    uint8_t creative = g_world.creative;
    uint32_t seed = g_world.seed;
    int32_t slot = g_world.world_slot;
    int32_t w = g_world.w, d = g_world.d;
    char wname[24];
    strncpy(wname, g_world.world_name, sizeof(wname) - 1);
    wname[sizeof(wname) - 1] = '\0';

    world_save(slot);

    char path[128];
    get_save_path(path, sizeof(path), slot, new_dim);
    int fd = open(path, O_RDONLY);
    if (fd >= 0) {
        SaveHeader hdr;
        if (read_all(fd, &hdr, sizeof(hdr)) == 0 && hdr.magic == WORLD_MAGIC) {
            size_t vol = (size_t)(hdr.w * hdr.h * hdr.d);
            read_all(fd, g_world.blocks, vol);
            read_all(fd, g_world.liq_lvl, vol);
            read_all(fd, g_world.chests, sizeof(g_world.chests));
            read_all(fd, g_world.furnaces, sizeof(g_world.furnaces));
            read_all(fd, g_world.mobs, sizeof(g_world.mobs));
            g_world.dim = new_dim;
            g_world.w = hdr.w; g_world.h = hdr.h; g_world.d = hdr.d;
            g_world.stride_y = hdr.w * hdr.d;
        }
        close(fd);
    } else {
        world_generate(slot, wname, w, d, creative, seed, new_dim);
    }

    memcpy(g_world.inv_id, saved_inv_id, INV_SIZE);
    memcpy(g_world.inv_cnt, saved_inv_cnt, INV_SIZE);
    memcpy(g_world.armor_id, saved_armor, 4);
    g_world.hp = hp; g_world.hunger = hunger;
    g_world.creative = creative;
    g_world.portal_ticks = 0;
    g_world.portal_cd = 1;
    world_find_surface_spawn();
    return 0;
}

int world_delete(int32_t slot) {
    for (int32_t dim = 0; dim < 3; dim++) {
        char path[128];
        get_save_path(path, sizeof(path), slot, dim);
        unlink(path);
    }
    return 0;
}

void world_scan_slots(WorldMeta out[MAX_WORLD_SLOTS]) {
    memset(out, 0, sizeof(WorldMeta) * MAX_WORLD_SLOTS);
    for (int32_t i = 0; i < MAX_WORLD_SLOTS; i++) {
        char path[128];
        get_save_path(path, sizeof(path), i, DIM_OVERWORLD);
        int fd = open(path, O_RDONLY);
        if (fd >= 0) {
            SaveHeader hdr;
            if (read_all(fd, &hdr, sizeof(hdr)) == 0 && hdr.magic == WORLD_MAGIC) {
                out[i].exists = 1;
                out[i].creative = hdr.creative;
                out[i].w = (int16_t)hdr.w;
                out[i].h = (int16_t)hdr.h;
                out[i].d = (int16_t)hdr.d;
                out[i].dim = hdr.dim;
                memcpy(out[i].name, hdr.name, sizeof(out[i].name) - 1);
                out[i].name[sizeof(out[i].name) - 1] = '\0';
            }
            close(fd);
        }
    }
}

void settings_load(void) {
    g_settings.render_scale = 2; /* 160x120 upscaled default for silky FPS on F1C100s */
    g_settings.view_dist = 7;
    g_settings.fog_enabled = 1;
    g_settings.invert_pitch = 0;
    g_settings.show_fps = 1;
    g_settings.bobbing = 1;

    int fd = open(SAVE_BASE_DIR "/settings.cfg", O_RDONLY);
    if (fd >= 0) {
        Settings tmp;
        if (read_all(fd, &tmp, sizeof(tmp)) == 0) {
            if (tmp.render_scale == 1 || tmp.render_scale == 2) g_settings.render_scale = tmp.render_scale;
            g_settings.view_dist = fx_clamp(tmp.view_dist, 4, 10);
            g_settings.fog_enabled = tmp.fog_enabled ? 1 : 0;
            g_settings.invert_pitch = tmp.invert_pitch ? 1 : 0;
            g_settings.show_fps = tmp.show_fps ? 1 : 0;
            g_settings.bobbing = tmp.bobbing ? 1 : 0;
        }
        close(fd);
    }
}

void settings_save(void) {
    world_ensure_dirs();
    int fd = open(SAVE_BASE_DIR "/settings.cfg", O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        write_all(fd, &g_settings, sizeof(g_settings));
        close(fd);
    }
}
