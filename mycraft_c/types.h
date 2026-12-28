#ifndef MYCRAFT_TYPES_H
#define MYCRAFT_TYPES_H

#include <stdint.h>
#include <stddef.h>

/* ============================================================
 * Platform constants (Allwinner F1C100s / ARM926EJ-S / 32MB)
 * ============================================================ */
#define SCREEN_W 320
#define SCREEN_H 240
#define SCREEN_PIXELS (SCREEN_W * SCREEN_H)

#define SAVE_BASE_DIR "/mnt/emus/mycraft"
#define SAVE_DIR      "/mnt/emus/mycraft/saves"
#define MAX_WORLD_SLOTS 8

/* World max dimensions (static BSS, fits comfortably in 32MB RAM) */
#define MAX_WORLD_W 96
#define MAX_WORLD_H 32
#define MAX_WORLD_D 96
#define MAX_WORLD_VOL (MAX_WORLD_W * MAX_WORLD_H * MAX_WORLD_D)

#define MAX_BLOCK_ID 73
#define ITEM_START   101
#define ITEM_COUNT   91
#define MAX_ITEM_ID  (ITEM_START + ITEM_COUNT - 1)

/* Entity & tile-entity caps (zero dynamic allocation) */
#define MAX_MOBS     48
#define MAX_DROPS    64
#define MAX_ARROWS   24
#define MAX_CHESTS   16
#define MAX_FURNACES 12
#define MAX_SPAWNERS 12
#define INV_SIZE     36 /* 0..8 hotbar, 9..35 backpack */
#define CHEST_SLOTS  27

/* Fixed-point 16.16 */
typedef int32_t fx16_t;
#define FX_SHIFT 16
#define FX_ONE   (1 << FX_SHIFT)
#define FX_HALF  (1 << (FX_SHIFT - 1))
#define INT_TO_FX(x) ((fx16_t)((x) * FX_ONE))
#define FX_TO_INT(x) ((int32_t)((x) >> FX_SHIFT))
#define FX_MUL(a, b) ((fx16_t)(((int64_t)(a) * (int64_t)(b)) >> FX_SHIFT))
#define FX_DIV(a, b) ((fx16_t)((b) == 0 ? 0 : (((int64_t)(a) << FX_SHIFT) / (int64_t)(b))))

/* Block IDs (matching J2ME MyCraft v1.1) */
enum {
    BLK_AIR = 0,
    BLK_GRASS = 1,
    BLK_DIRT = 2,
    BLK_STONE = 3,
    BLK_LOG = 4,
    BLK_LEAVES = 5,
    BLK_BIRCH_LOG = 6,
    BLK_BIRCH_LEAVES = 7,
    BLK_FURNACE = 8,
    BLK_DIAMOND_ORE = 9,
    BLK_IRON_ORE = 10,
    BLK_COAL_ORE = 11,
    BLK_COBBLESTONE = 12,
    BLK_PLANKS = 13,
    BLK_SAND = 14,
    BLK_BIRCH_PLANKS = 15,
    BLK_WORKBENCH = 16,
    BLK_IRON_BLOCK = 17,
    BLK_WATER = 18,
    BLK_CHEST = 19,
    BLK_FURNACE_2 = 20,
    BLK_GRAVEL = 21,
    BLK_BRICKS = 22,
    BLK_CLAY = 23,
    BLK_DIAMOND_BLOCK = 24,
    BLK_FARMLAND = 25,
    BLK_FARMLAND_WET = 26,
    BLK_SANDSTONE = 27,
    BLK_SMOOTH_SANDSTONE = 28,
    BLK_BEDROCK = 29,
    BLK_OBSIDIAN = 30,
    BLK_NETHERRACK = 31,
    BLK_LAVA = 32,
    BLK_FURNACE_LIT_0 = 33,
    BLK_WHEAT_1 = 40,
    BLK_WHEAT_2 = 41,
    BLK_WHEAT_3 = 42,
    BLK_WHEAT_4 = 43,
    BLK_FIRE = 44,
    BLK_GLASS = 45,
    BLK_TALL_GRASS = 46,
    BLK_TORCH = 47,
    BLK_CACTUS = 48,
    BLK_DOOR = 49,
    BLK_LADDER = 50,
    BLK_NETHER_PORTAL = 51,
    BLK_DOOR_TOP = 52,
    BLK_NETHER_BRICKS = 53,
    BLK_CHIS_NETHER_BRICKS = 54,
    BLK_CRACK_NETHER_BRICKS = 55,
    BLK_NETHER_GOLD_ORE = 56,
    BLK_RAW_GOLD_BLOCK = 57,
    BLK_RAW_IRON_BLOCK = 58,
    BLK_NETHER_QUARTZ_ORE = 59,
    BLK_QUARTZ_BLOCK = 60,
    BLK_QUARTZ_PILLAR = 61,
    BLK_QUARTZ_BRICKS = 62,
    BLK_END_STONE = 63,
    BLK_SPAWNER = 64,
    BLK_SAPLING = 65,
    BLK_COBWEB = 66,
    BLK_END_FRAME = 67,
    BLK_END_FRAME_EYE = 68,
    BLK_END_PORTAL = 69
};

/* Key Item IDs */
enum {
    ITM_STICK = 101,
    ITM_SPAWN_CHICKEN = 102,
    ITM_WOOD_AXE = 103,
    ITM_WOOD_HOE = 104,
    ITM_IRON_AXE = 105,
    ITM_WATER_BUCKET = 106,
    ITM_DIAMOND_LEGS = 107,
    ITM_DIAMOND_CHEST = 108,
    ITM_FEATHER = 109,
    ITM_SPAWN_PIG = 110,
    ITM_WOOD_PICK = 111,
    ITM_WOOD_SHOVEL = 112,
    ITM_IRON_HOE = 113,
    ITM_BUCKET = 114,
    ITM_DIAMOND_SWORD = 115,
    ITM_DIAMOND_BOOTS = 116,
    ITM_RAW_PORK = 117,
    ITM_STONE_SHOVEL = 118,
    ITM_STONE_AXE = 119,
    ITM_WOOD_SWORD = 120,
    ITM_IRON_PICK = 121,
    ITM_CHARCOAL = 122,
    ITM_DIAMOND_PICK = 123,
    ITM_DIAMOND_SHOVEL = 124,
    ITM_COOKED_PORK = 125,
    ITM_STONE_SWORD = 126,
    ITM_STONE_PICK = 127,
    ITM_STONE_HOE = 128,
    ITM_IRON_SHOVEL = 129,
    ITM_DIAMOND = 130,
    ITM_DIAMOND_AXE = 131,
    ITM_DIAMOND_HOE = 132,
    ITM_RAW_CHICKEN = 133,
    ITM_COOKED_CHICKEN = 134,
    ITM_COAL = 135,
    ITM_IRON_INGOT = 136,
    ITM_IRON_SWORD = 137,
    ITM_APPLE = 138,
    ITM_ROTTEN_FLESH = 139,
    ITM_CLAY_BALL = 140,
    ITM_IRON_NUGGET = 141,
    ITM_RAW_IRON = 142,
    ITM_IRON_BOOTS = 143,
    ITM_IRON_LEGS = 144,
    ITM_IRON_CHEST = 145,
    ITM_IRON_HELMET = 146,
    ITM_ARROW = 147,
    ITM_BOW = 148,
    ITM_BREAD = 149,
    ITM_WHEAT = 150,
    ITM_SEEDS = 151,
    ITM_FLINT_STEEL = 152,
    ITM_FLINT = 153,
    ITM_BRICK = 154,
    ITM_BONE = 155,
    ITM_DIAMOND_HELMET = 156,
    ITM_GOLD_CHEST = 160,
    ITM_STRING = 162,
    ITM_QUARTZ = 163,
    ITM_LAVA_BUCKET = 164,
    ITM_GOLDEN_APPLE = 165,
    ITM_GOLD_HELMET = 166,
    ITM_GOLD_LEGS = 170,
    ITM_SPAWN_ZOMBIE = 171,
    ITM_SPAWN_SKELETON = 172,
    ITM_SPAWN_BLAZE = 173,
    ITM_BLAZE_ROD = 174,
    ITM_BLAZE_POWDER = 175,
    ITM_ENDER_PEARL = 176,
    ITM_ENDER_EYE = 177,
    ITM_MAGMA_CREAM = 178,
    ITM_GOLD_BOOTS = 180,
    ITM_GOLD_SWORD = 181,
    ITM_GOLD_SHOVEL = 182,
    ITM_GOLD_PICK = 183,
    ITM_GOLD_HOE = 184,
    ITM_GOLD_AXE = 185,
    ITM_GOLD_NUGGET = 186,
    ITM_GOLD_INGOT = 187,
    ITM_RAW_GOLD = 188,
    ITM_SPAWN_MAGMA = 190,
    ITM_END_CRYSTAL = 191
};

typedef enum {
    STATE_MENU = 0,
    STATE_WORLDS = 1,
    STATE_CREATE = 2,
    STATE_SETTINGS = 3,
    STATE_GAME = 4,
    STATE_PAUSE = 5,
    STATE_INV = 6,
    STATE_WORKBENCH = 7,
    STATE_FURNACE = 8,
    STATE_CHEST = 9,
    STATE_DEL_WORLD = 10,
    STATE_DEAD = 11,
    STATE_HELP = 12
} GameState;

typedef enum {
    MOB_CHICKEN = 0,
    MOB_PIG = 1,
    MOB_ZOMBIE = 2,
    MOB_SKELETON = 3,
    MOB_BLAZE = 4,
    MOB_MAGMA = 5,
    MOB_ENDERMAN = 6,
    MOB_SPIDER = 7,
    MOB_CRYSTAL = 8,
    MOB_DRAGON = 9
} MobType;

typedef enum {
    DIM_OVERWORLD = 0,
    DIM_NETHER = 1,
    DIM_END = 2
} Dimension;

typedef struct {
    uint8_t active;
    uint8_t type;
    uint8_t on_ground;
    uint8_t hurt_ticks;
    fx16_t x, y, z;
    fx16_t vy;
    int32_t yaw; /* 0..1023 angle units (1024 = 360 deg) */
    fx16_t w, h, d;
    int16_t hp;
    int16_t max_hp;
    int16_t wait_ticks;
    int16_t attack_cd;
    int16_t panic_ticks;
    int16_t dragon_timer;
    int32_t dragon_angle;
    fx16_t tx, tz;
} Mob;

typedef struct {
    uint8_t active;
    uint8_t item_id;
    uint8_t count;
    uint8_t pad;
    fx16_t x, y, z;
    fx16_t vx, vy, vz;
    int16_t age;
} DroppedItem;

typedef struct {
    uint8_t active;
    uint8_t from_player;
    uint16_t age;
    fx16_t x, y, z;
    fx16_t vx, vy, vz;
} Arrow;

typedef struct {
    uint8_t active;
    uint8_t x, y, z;
    uint8_t items[CHEST_SLOTS];
    uint8_t counts[CHEST_SLOTS];
} Chest;

typedef struct {
    uint8_t active;
    uint8_t x, y, z;
    uint8_t in_id, in_cnt;
    uint8_t fuel_id, fuel_cnt;
    uint8_t out_id, out_cnt;
    int16_t burn_ticks;
    int16_t burn_max;
    int16_t cook_ticks;
} Furnace;

typedef struct {
    uint8_t active;
    uint8_t x, y, z;
    uint8_t mob_type;
    int16_t timer;
} Spawner;

typedef struct {
    int32_t render_scale; /* 1 = 320x240, 2 = 160x120 */
    int32_t view_dist;    /* 4..10 blocks radius */
    int32_t fog_enabled;  /* 0/1 */
    int32_t invert_pitch; /* 0/1 */
    int32_t show_fps;     /* 0/1 */
    int32_t bobbing;      /* 0/1 */
} Settings;

/* Global state shared across modules */
typedef struct {
    uint8_t blocks[MAX_WORLD_VOL];
    uint8_t liq_lvl[MAX_WORLD_VOL];
    int32_t w, h, d;
    int32_t stride_y;
    int32_t dim; /* DIM_OVERWORLD, DIM_NETHER, DIM_END */
    uint32_t seed;
    int32_t world_time; /* 0..23999 */
    uint8_t creative;
    char world_name[24];
    int32_t world_slot;

    /* Player */
    fx16_t px, py, pz;
    fx16_t pvx, pvy, pvz;
    int32_t yaw;   /* 0..1023 */
    int32_t pitch; /* -240..240 (angle units) */
    uint8_t on_ground;
    uint8_t crouching;
    uint8_t flying;
    int16_t hp;
    int16_t hunger;
    int16_t hunger_tick;
    int16_t hurt_ticks;
    int16_t air_ticks;
    fx16_t fall_start_y;
    uint8_t falling;
    fx16_t walk_dist;
    int16_t swing_ticks;
    int16_t mine_ticks;
    int16_t mine_x, mine_y, mine_z;
    int16_t portal_ticks;
    uint8_t portal_cd;

    /* Inventory */
    uint8_t inv_id[INV_SIZE];
    uint8_t inv_cnt[INV_SIZE];
    uint8_t armor_id[4]; /* 0: helmet, 1: chest, 2: legs, 3: boots */
    int32_t hotbar;

    /* Raycast target */
    uint8_t has_target;
    int16_t tgt_x, tgt_y, tgt_z;
    int16_t place_x, place_y, place_z;
    int16_t tgt_mob;

    /* Entities */
    Mob mobs[MAX_MOBS];
    DroppedItem drops[MAX_DROPS];
    Arrow arrows[MAX_ARROWS];
    Chest chests[MAX_CHESTS];
    Furnace furnaces[MAX_FURNACES];
    Spawner spawners[MAX_SPAWNERS];

    /* Open container index */
    int32_t open_chest;
    int32_t open_furnace;
} World;

extern World g_world;
extern Settings g_settings;

static inline int32_t w_idx(int32_t x, int32_t y, int32_t z) {
    return y * g_world.stride_y + z * g_world.w + x;
}

static inline uint8_t w_get(int32_t x, int32_t y, int32_t z) {
    if (x < 0 || x >= g_world.w || y < 0 || y >= g_world.h || z < 0 || z >= g_world.d)
        return 0;
    return g_world.blocks[w_idx(x, y, z)];
}

static inline void w_set(int32_t x, int32_t y, int32_t z, uint8_t id) {
    if (x < 0 || x >= g_world.w || y < 0 || y >= g_world.h || z < 0 || z >= g_world.d)
        return;
    g_world.blocks[w_idx(x, y, z)] = id;
}

static inline uint8_t w_get_liq(int32_t x, int32_t y, int32_t z) {
    if (x < 0 || x >= g_world.w || y < 0 || y >= g_world.h || z < 0 || z >= g_world.d)
        return 0;
    return g_world.liq_lvl[w_idx(x, y, z)];
}

static inline void w_set_liq(int32_t x, int32_t y, int32_t z, uint8_t lv) {
    if (x < 0 || x >= g_world.w || y < 0 || y >= g_world.h || z < 0 || z >= g_world.d)
        return;
    g_world.liq_lvl[w_idx(x, y, z)] = lv;
}

const char *item_get_name(int32_t id);
int is_block_solid(uint8_t id);
int is_block_transparent(uint8_t id);
int is_block_fluid(uint8_t id);
int is_item_food(int32_t id);
int is_item_tool(int32_t id);
int is_item_armor(int32_t id);
int get_item_stack_max(int32_t id);

#endif /* MYCRAFT_TYPES_H */
