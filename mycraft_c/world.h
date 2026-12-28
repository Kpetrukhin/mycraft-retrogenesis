#ifndef WORLD_H
#define WORLD_H

#include <stdint.h>
#include "types.h"

typedef struct {
    uint8_t exists;
    uint8_t creative;
    int16_t w, h, d;
    int32_t dim;
    char name[24];
} WorldMeta;

void world_ensure_dirs(void);
void world_generate(int32_t slot, const char *name, int32_t w, int32_t d,
                    uint8_t creative, uint32_t seed, int32_t dim);
void world_spawn_mob(uint8_t type, fx16_t x, fx16_t y, fx16_t z);
void world_spawn_drop(uint8_t item_id, uint8_t count, fx16_t x, fx16_t y, fx16_t z);
void world_update_fluids(void);
void world_find_surface_spawn(void);

int world_save(int32_t slot);
int world_load(int32_t slot);
int world_delete(int32_t slot);
void world_scan_slots(WorldMeta out[MAX_WORLD_SLOTS]);

void settings_load(void);
void settings_save(void);

/* Dimension switching with persistent per-dimension files */
int world_switch_dim(int32_t new_dim);

#endif /* WORLD_H */
