#include "math_fx.h"

/* Quarter-wave sine table (257 entries, 0..pi/2) in 16.16 fixed-point.
 * Zero libm / FPU dependency! */
static fx16_t sin_quarter[257];
static uint32_t g_rng_state = 0x12345678u;

/* Fast integer polynomial approximation for sin(x) on [0, pi/2] using Bhaskara-I:
 * sin(t) ~= 16*t*(pi-t) / (5*pi^2 - 4*t*(pi-t)) — max error < 0.0016, zero floats! */
void math_fx_init(void) {
    /* Let u = i in [0..256], representing angle i/256 * (pi/2).
     * Map u to degrees * 10: d = i * 900 / 256. Better: use exact symmetry
     * with normalized t in [0..512] where 512 == pi (180 deg).
     * Bhaskara formula with T = 512:
     *   num = 16 * t * (512 - t)
     *   den = 5 * 512 * 512 - 4 * t * (512 - t) = 1310720 - 4 * t * (512 - t)
     */
    for (int32_t i = 0; i <= 256; i++) {
        int64_t t = i;
        int64_t p = t * (512 - t);
        int64_t num = 16 * p;
        int64_t den = 1310720 - 4 * p;
        sin_quarter[i] = (fx16_t)((num * FX_ONE + (den >> 1)) / den);
    }
    sin_quarter[0] = 0;
    sin_quarter[256] = FX_ONE;
}

fx16_t fx_sin(int32_t ang) {
    int32_t a = ang & 1023;
    if (a < 256) return sin_quarter[a];
    if (a < 512) return sin_quarter[512 - a];
    if (a < 768) return -sin_quarter[a - 512];
    return -sin_quarter[1024 - a];
}

fx16_t fx_cos(int32_t ang) {
    return fx_sin(ang + 256);
}

uint32_t fx_isqrt(uint32_t n) {
    uint32_t res = 0;
    uint32_t bit = 1u << 30;
    while (bit > n) bit >>= 2;
    while (bit != 0) {
        if (n >= res + bit) {
            n -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    return res;
}

int32_t fx_atan2(fx16_t dy, fx16_t dx) {
    if (dx == 0 && dy == 0) return 0;
    int32_t abs_y = dy < 0 ? -dy : dy;
    int32_t abs_x = dx < 0 ? -dx : dx;
    int32_t a;
    if (abs_x >= abs_y) {
        int32_t r = (int32_t)(((int64_t)abs_y * 128) / (abs_x == 0 ? 1 : abs_x));
        /* refine slightly: r - 0.002 * r * (128 - r) */
        a = r + (int32_t)(((int64_t)r * (128 - r) * 35) >> 14);
        if (a > 128) a = 128;
    } else {
        int32_t r = (int32_t)(((int64_t)abs_x * 128) / (abs_y == 0 ? 1 : abs_y));
        a = 256 - (r + (int32_t)(((int64_t)r * (128 - r) * 35) >> 14));
        if (a < 128) a = 128;
    }
    if (dx < 0) a = 512 - a;
    if (dy < 0) a = -a;
    return a & 1023;
}

fx16_t fx_abs(fx16_t v) { return v < 0 ? -v : v; }
int32_t fx_min(int32_t a, int32_t b) { return a < b ? a : b; }
int32_t fx_max(int32_t a, int32_t b) { return a > b ? a : b; }
int32_t fx_clamp(int32_t v, int32_t lo, int32_t hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

void rng_seed(uint32_t s) {
    g_rng_state = s ? s : 0x9E3779B9u;
}

uint32_t rng_next(void) {
    uint32_t x = g_rng_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rng_state = x;
    return x;
}

int32_t rng_range(int32_t bound) {
    if (bound <= 0) return 0;
    return (int32_t)(rng_next() % (uint32_t)bound);
}

static uint32_t hash2d(int32_t x, int32_t z, uint32_t seed) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)z * 668265263u + seed * 1442695041u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

/* Smoothstep in 8-bit fraction [0..255] */
static int32_t smooth8(int32_t t) {
    return (t * t * (768 - 2 * t)) >> 16;
}

/* x, z in 8-bit fractional grid coords (256 == 1 cell) */
int32_t noise2d(int32_t x, int32_t z, uint32_t seed) {
    int32_t ix = x >> 8;
    int32_t iz = z >> 8;
    int32_t fx = smooth8(x & 255);
    int32_t fz = smooth8(z & 255);

    int32_t v00 = (int32_t)(hash2d(ix, iz, seed) & 0xFFFFu);
    int32_t v10 = (int32_t)(hash2d(ix + 1, iz, seed) & 0xFFFFu);
    int32_t v01 = (int32_t)(hash2d(ix, iz + 1, seed) & 0xFFFFu);
    int32_t v11 = (int32_t)(hash2d(ix + 1, iz + 1, seed) & 0xFFFFu);

    int32_t a = v00 + (((v10 - v00) * fx) >> 8);
    int32_t b = v01 + (((v11 - v01) * fx) >> 8);
    return a + (((b - a) * fz) >> 8);
}

int32_t fbm2d(int32_t x, int32_t z, uint32_t seed, int32_t octaves) {
    int32_t sum = 0;
    int32_t amp = 128;
    int32_t norm = 0;
    for (int32_t i = 0; i < octaves; i++) {
        sum += (noise2d(x << i, z << i, seed + (uint32_t)i * 97u) * amp) >> 8;
        norm += amp;
        amp >>= 1;
    }
    return norm > 0 ? (int32_t)(((int64_t)sum * 256) / norm) : 0;
}
