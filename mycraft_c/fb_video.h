#ifndef FB_VIDEO_H
#define FB_VIDEO_H

#include <stdint.h>
#include "types.h"

extern uint16_t g_backbuffer[SCREEN_PIXELS];

static inline uint16_t rgb888_to_565(uint32_t c) {
    uint16_t r = (uint16_t)((c >> 19) & 0x1Fu);
    uint16_t g = (uint16_t)((c >> 10) & 0x3Fu);
    uint16_t b = (uint16_t)((c >> 3)  & 0x1Fu);
    return (uint16_t)((r << 11) | (g << 5) | b);
}

static inline uint16_t pack_rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

int fb_init(void);
void fb_shutdown(void);
void fb_restore_tty(void);
void fb_flip(void);

/* Basic 2D drawing primitives directly into RGB565 backbuffer */
void fb_clear(uint16_t color);
void fb_fill_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color);
void fb_fill_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color);
void fb_draw_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color);
void fb_draw_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t color);
void fb_draw_char(int32_t x, int32_t y, char ch, uint16_t color, int32_t scale);
void fb_draw_text(int32_t x, int32_t y, const char *s, uint16_t color, int32_t scale);
void fb_draw_text_shadow(int32_t x, int32_t y, const char *s, uint16_t color, int32_t scale);
void fb_draw_text_center(int32_t cx, int32_t y, const char *s, uint16_t color, int32_t scale);
void fb_draw_int(int32_t x, int32_t y, int32_t v, uint16_t color, int32_t scale);
int32_t fb_text_width(const char *s, int32_t scale);

#endif /* FB_VIDEO_H */
