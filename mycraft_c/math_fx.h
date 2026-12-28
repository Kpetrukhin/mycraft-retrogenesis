#ifndef MATH_FX_H
#define MATH_FX_H

#include <stdint.h>
#include "types.h"

/* 1024-step angle trig LUT (1024 == 2*PI) in 16.16 fixed-point */
void math_fx_init(void);
fx16_t fx_sin(int32_t ang);
fx16_t fx_cos(int32_t ang);
int32_t fx_atan2(fx16_t dy, fx16_t dx);
uint32_t fx_isqrt(uint32_t n);
fx16_t fx_abs(fx16_t v);
int32_t fx_min(int32_t a, int32_t b);
int32_t fx_max(int32_t a, int32_t b);
int32_t fx_clamp(int32_t v, int32_t lo, int32_t hi);

/* Deterministic integer PRNG */
void rng_seed(uint32_t s);
uint32_t rng_next(void);
int32_t rng_range(int32_t bound);

/* Integer 2D value noise (0..65535 output) */
int32_t noise2d(int32_t x, int32_t z, uint32_t seed);
int32_t fbm2d(int32_t x, int32_t z, uint32_t seed, int32_t octaves);

#endif /* MATH_FX_H */
