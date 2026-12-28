#include "fb_video.h"

#include <fcntl.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <linux/fb.h>
#include <string.h>
#include <stdio.h>
#include <signal.h>

#ifndef KDSETMODE
#define KDSETMODE 0x4B3A
#endif
#ifndef KD_TEXT
#define KD_TEXT 0
#endif
#ifndef KD_GRAPHICS
#define KD_GRAPHICS 1
#endif

uint16_t g_backbuffer[SCREEN_PIXELS];

static int g_fb_fd = -1;
static int g_tty_fd = -1;
static uint8_t *g_fb_ptr = NULL;
static size_t g_fb_size = 0;
static uint32_t g_fb_stride = SCREEN_W * 2;
static uint32_t g_fb_w = SCREEN_W;
static uint32_t g_fb_h = SCREEN_H;
static uint32_t g_fb_bpp = 16;

void fb_restore_tty(void) {
    if (g_tty_fd >= 0) {
        ioctl(g_tty_fd, KDSETMODE, KD_TEXT);
        close(g_tty_fd);
        g_tty_fd = -1;
    }
}

int fb_init(void) {
    memset(g_backbuffer, 0, sizeof(g_backbuffer));

    /* Switch active console to KD_GRAPHICS so terminal text won't bleed over */
    g_tty_fd = open("/dev/tty1", O_RDWR);
    if (g_tty_fd < 0) {
        g_tty_fd = open("/dev/tty0", O_RDWR);
    }
    if (g_tty_fd >= 0) {
        ioctl(g_tty_fd, KDSETMODE, KD_GRAPHICS);
    }

    g_fb_fd = open("/dev/fb0", O_RDWR);
    if (g_fb_fd < 0) {
        fb_restore_tty();
        return -1;
    }

    struct fb_var_screeninfo vinfo;
    struct fb_fix_screeninfo finfo;
    if (ioctl(g_fb_fd, FBIOGET_VSCREENINFO, &vinfo) < 0 ||
        ioctl(g_fb_fd, FBIOGET_FSCREENINFO, &finfo) < 0) {
        close(g_fb_fd);
        g_fb_fd = -1;
        fb_restore_tty();
        return -1;
    }

    g_fb_w = vinfo.xres ? vinfo.xres : SCREEN_W;
    g_fb_h = vinfo.yres ? vinfo.yres : SCREEN_H;
    g_fb_bpp = vinfo.bits_per_pixel ? vinfo.bits_per_pixel : 16;
    g_fb_stride = finfo.line_length ? finfo.line_length : (g_fb_w * (g_fb_bpp / 8));
    g_fb_size = finfo.smem_len ? finfo.smem_len : (g_fb_stride * g_fb_h);

    void *map = mmap(NULL, g_fb_size, PROT_READ | PROT_WRITE, MAP_SHARED, g_fb_fd, 0);
    if (map == MAP_FAILED) {
        close(g_fb_fd);
        g_fb_fd = -1;
        fb_restore_tty();
        return -1;
    }
    g_fb_ptr = (uint8_t *)map;
    return 0;
}

void fb_shutdown(void) {
    if (g_fb_ptr) {
        memset(g_fb_ptr, 0, g_fb_size < (SCREEN_W * SCREEN_H * 2) ? g_fb_size : (SCREEN_W * SCREEN_H * 2));
        munmap(g_fb_ptr, g_fb_size);
        g_fb_ptr = NULL;
    }
    if (g_fb_fd >= 0) {
        close(g_fb_fd);
        g_fb_fd = -1;
    }
    fb_restore_tty();
}

void fb_flip(void) {
    if (!g_fb_ptr) return;

    if (g_fb_bpp == 16 && g_fb_stride == SCREEN_W * 2 && g_fb_h >= SCREEN_H) {
        memcpy(g_fb_ptr, g_backbuffer, SCREEN_PIXELS * sizeof(uint16_t));
        return;
    }

    if (g_fb_bpp == 16) {
        uint32_t copy_w = g_fb_w < SCREEN_W ? g_fb_w : SCREEN_W;
        uint32_t copy_h = g_fb_h < SCREEN_H ? g_fb_h : SCREEN_H;
        for (uint32_t y = 0; y < copy_h; y++) {
            memcpy(g_fb_ptr + y * g_fb_stride,
                   g_backbuffer + y * SCREEN_W,
                   copy_w * sizeof(uint16_t));
        }
    } else if (g_fb_bpp == 32) {
        uint32_t copy_w = g_fb_w < SCREEN_W ? g_fb_w : SCREEN_W;
        uint32_t copy_h = g_fb_h < SCREEN_H ? g_fb_h : SCREEN_H;
        for (uint32_t y = 0; y < copy_h; y++) {
            uint32_t *dst = (uint32_t *)(g_fb_ptr + y * g_fb_stride);
            const uint16_t *src = g_backbuffer + y * SCREEN_W;
            for (uint32_t x = 0; x < copy_w; x++) {
                uint16_t p = src[x];
                uint32_t r = ((p >> 11) & 0x1Fu) << 3;
                uint32_t g = ((p >> 5)  & 0x3Fu) << 2;
                uint32_t b = (p & 0x1Fu) << 3;
                dst[x] = 0xFF000000u | (r << 16) | (g << 8) | b;
            }
        }
    }
}

void fb_clear(uint16_t color) {
    uint32_t pair = ((uint32_t)color << 16) | color;
    uint32_t *dst = (uint32_t *)g_backbuffer;
    for (int32_t i = 0; i < SCREEN_PIXELS / 2; i++) {
        dst[i] = pair;
    }
}

void fb_fill_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color) {
    int32_t x0 = x < 0 ? 0 : x;
    int32_t y0 = y < 0 ? 0 : y;
    int32_t x1 = (x + w) > SCREEN_W ? SCREEN_W : (x + w);
    int32_t y1 = (y + h) > SCREEN_H ? SCREEN_H : (y + h);
    if (x0 >= x1 || y0 >= y1) return;
    for (int32_t py = y0; py < y1; py++) {
        uint16_t *row = g_backbuffer + py * SCREEN_W;
        for (int32_t px = x0; px < x1; px++) {
            row[px] = color;
        }
    }
}

/* 50% translucent blend using RGB565 bit-mask trick (zero unpack!) */
void fb_fill_rect_alpha(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color) {
    int32_t x0 = x < 0 ? 0 : x;
    int32_t y0 = y < 0 ? 0 : y;
    int32_t x1 = (x + w) > SCREEN_W ? SCREEN_W : (x + w);
    int32_t y1 = (y + h) > SCREEN_H ? SCREEN_H : (y + h);
    if (x0 >= x1 || y0 >= y1) return;
    uint16_t c_half = (uint16_t)((color & 0xF7DEu) >> 1);
    for (int32_t py = y0; py < y1; py++) {
        uint16_t *row = g_backbuffer + py * SCREEN_W;
        for (int32_t px = x0; px < x1; px++) {
            row[px] = (uint16_t)(((row[px] & 0xF7DEu) >> 1) + c_half);
        }
    }
}

void fb_draw_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t color) {
    fb_fill_rect(x, y, w, 1, color);
    fb_fill_rect(x, y + h - 1, w, 1, color);
    fb_fill_rect(x, y, 1, h, color);
    fb_fill_rect(x + w - 1, y, 1, h, color);
}

void fb_draw_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t color) {
    int32_t dx = x1 - x0; if (dx < 0) dx = -dx;
    int32_t dy = y1 - y0; if (dy < 0) dy = -dy;
    int32_t sx = x0 < x1 ? 1 : -1;
    int32_t sy = y0 < y1 ? 1 : -1;
    int32_t err = dx - dy;
    int32_t max_steps = 640;
    while (max_steps-- > 0) {
        if ((uint32_t)x0 < SCREEN_W && (uint32_t)y0 < SCREEN_H) {
            g_backbuffer[y0 * SCREEN_W + x0] = color;
        }
        if (x0 == x1 && y0 == y1) break;
        int32_t e2 = err << 1;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 <  dx) { err += dx; y0 += sy; }
    }
}

/* Compact 5x7 ASCII bitmap font (32..126), column-major 5 bytes per char */
static const uint8_t FONT5X7[95][5] = {
    {0x00,0x00,0x00,0x00,0x00}, /*   */
    {0x00,0x00,0x5F,0x00,0x00}, /* ! */
    {0x00,0x07,0x00,0x07,0x00}, /* " */
    {0x14,0x7F,0x14,0x7F,0x14}, /* # */
    {0x24,0x2A,0x7F,0x2A,0x12}, /* $ */
    {0x23,0x13,0x08,0x64,0x62}, /* % */
    {0x36,0x49,0x55,0x22,0x50}, /* & */
    {0x00,0x05,0x03,0x00,0x00}, /* ' */
    {0x00,0x1C,0x22,0x41,0x00}, /* ( */
    {0x00,0x41,0x22,0x1C,0x00}, /* ) */
    {0x14,0x08,0x3E,0x08,0x14}, /* * */
    {0x08,0x08,0x3E,0x08,0x08}, /* + */
    {0x00,0x50,0x30,0x00,0x00}, /* , */
    {0x08,0x08,0x08,0x08,0x08}, /* - */
    {0x00,0x60,0x60,0x00,0x00}, /* . */
    {0x20,0x10,0x08,0x04,0x02}, /* / */
    {0x3E,0x51,0x49,0x45,0x3E}, /* 0 */
    {0x00,0x42,0x7F,0x40,0x00}, /* 1 */
    {0x42,0x61,0x51,0x49,0x46}, /* 2 */
    {0x21,0x41,0x45,0x4B,0x31}, /* 3 */
    {0x18,0x14,0x12,0x7F,0x10}, /* 4 */
    {0x27,0x45,0x45,0x45,0x39}, /* 5 */
    {0x3C,0x4A,0x49,0x49,0x30}, /* 6 */
    {0x01,0x71,0x09,0x05,0x03}, /* 7 */
    {0x36,0x49,0x49,0x49,0x36}, /* 8 */
    {0x06,0x49,0x49,0x29,0x1E}, /* 9 */
    {0x00,0x36,0x36,0x00,0x00}, /* : */
    {0x00,0x56,0x36,0x00,0x00}, /* ; */
    {0x08,0x14,0x22,0x41,0x00}, /* < */
    {0x14,0x14,0x14,0x14,0x14}, /* = */
    {0x00,0x41,0x22,0x14,0x08}, /* > */
    {0x02,0x01,0x51,0x09,0x06}, /* ? */
    {0x32,0x49,0x79,0x41,0x3E}, /* @ */
    {0x7E,0x11,0x11,0x11,0x7E}, /* A */
    {0x7F,0x49,0x49,0x49,0x36}, /* B */
    {0x3E,0x41,0x41,0x41,0x22}, /* C */
    {0x7F,0x41,0x41,0x22,0x1C}, /* D */
    {0x7F,0x49,0x49,0x49,0x41}, /* E */
    {0x7F,0x09,0x09,0x09,0x01}, /* F */
    {0x3E,0x41,0x49,0x49,0x7A}, /* G */
    {0x7F,0x08,0x08,0x08,0x7F}, /* H */
    {0x00,0x41,0x7F,0x41,0x00}, /* I */
    {0x20,0x40,0x41,0x3F,0x01}, /* J */
    {0x7F,0x08,0x14,0x22,0x41}, /* K */
    {0x7F,0x40,0x40,0x40,0x40}, /* L */
    {0x7F,0x02,0x0C,0x02,0x7F}, /* M */
    {0x7F,0x04,0x08,0x10,0x7F}, /* N */
    {0x3E,0x41,0x41,0x41,0x3E}, /* O */
    {0x7F,0x09,0x09,0x09,0x06}, /* P */
    {0x3E,0x41,0x51,0x21,0x5E}, /* Q */
    {0x7F,0x09,0x19,0x29,0x46}, /* R */
    {0x46,0x49,0x49,0x49,0x31}, /* S */
    {0x01,0x01,0x7F,0x01,0x01}, /* T */
    {0x3F,0x40,0x40,0x40,0x3F}, /* U */
    {0x1F,0x20,0x40,0x20,0x1F}, /* V */
    {0x3F,0x40,0x38,0x40,0x3F}, /* W */
    {0x63,0x14,0x08,0x14,0x63}, /* X */
    {0x07,0x08,0x70,0x08,0x07}, /* Y */
    {0x61,0x51,0x49,0x45,0x43}, /* Z */
    {0x00,0x7F,0x41,0x41,0x00}, /* [ */
    {0x02,0x04,0x08,0x10,0x20}, /* \ */
    {0x00,0x41,0x41,0x7F,0x00}, /* ] */
    {0x04,0x02,0x01,0x02,0x04}, /* ^ */
    {0x40,0x40,0x40,0x40,0x40}, /* _ */
    {0x00,0x01,0x02,0x04,0x00}, /* ` */
    {0x20,0x54,0x54,0x54,0x78}, /* a */
    {0x7F,0x48,0x44,0x44,0x38}, /* b */
    {0x38,0x44,0x44,0x44,0x20}, /* c */
    {0x38,0x44,0x44,0x48,0x7F}, /* d */
    {0x38,0x54,0x54,0x54,0x18}, /* e */
    {0x08,0x7E,0x09,0x01,0x02}, /* f */
    {0x0C,0x52,0x52,0x52,0x3E}, /* g */
    {0x7F,0x08,0x04,0x04,0x78}, /* h */
    {0x00,0x44,0x7D,0x40,0x00}, /* i */
    {0x20,0x40,0x44,0x3D,0x00}, /* j */
    {0x7F,0x10,0x28,0x44,0x00}, /* k */
    {0x00,0x41,0x7F,0x40,0x00}, /* l */
    {0x7C,0x04,0x18,0x04,0x78}, /* m */
    {0x7C,0x08,0x04,0x04,0x78}, /* n */
    {0x38,0x44,0x44,0x44,0x38}, /* o */
    {0x7C,0x14,0x14,0x14,0x08}, /* p */
    {0x08,0x14,0x14,0x18,0x7C}, /* q */
    {0x7C,0x08,0x04,0x04,0x08}, /* r */
    {0x48,0x54,0x54,0x54,0x20}, /* s */
    {0x04,0x3F,0x44,0x40,0x20}, /* t */
    {0x3C,0x40,0x40,0x20,0x7C}, /* u */
    {0x1C,0x20,0x40,0x20,0x1C}, /* v */
    {0x3C,0x40,0x30,0x40,0x3C}, /* w */
    {0x44,0x28,0x10,0x28,0x44}, /* x */
    {0x0C,0x50,0x50,0x50,0x3C}, /* y */
    {0x44,0x64,0x54,0x4C,0x44}, /* z */
    {0x00,0x08,0x36,0x41,0x00}, /* { */
    {0x00,0x00,0x7F,0x00,0x00}, /* | */
    {0x00,0x41,0x36,0x08,0x00}, /* } */
    {0x10,0x08,0x08,0x10,0x08}, /* ~ */
};

void fb_draw_char(int32_t x, int32_t y, char ch, uint16_t color, int32_t scale) {
    if (scale < 1) scale = 1;
    uint8_t c = (uint8_t)ch;
    if (c < 32 || c > 126) c = '?';
    const uint8_t *glyph = FONT5X7[c - 32];
    for (int32_t col = 0; col < 5; col++) {
        uint8_t bits = glyph[col];
        for (int32_t row = 0; row < 7; row++) {
            if (bits & (1 << row)) {
                if (scale == 1) {
                    int32_t px = x + col, py = y + row;
                    if ((uint32_t)px < SCREEN_W && (uint32_t)py < SCREEN_H)
                        g_backbuffer[py * SCREEN_W + px] = color;
                } else {
                    fb_fill_rect(x + col * scale, y + row * scale, scale, scale, color);
                }
            }
        }
    }
}

int32_t fb_text_width(const char *s, int32_t scale) {
    if (!s || !*s) return 0;
    int32_t n = 0;
    while (s[n]) n++;
    return n * 6 * scale - scale;
}

void fb_draw_text(int32_t x, int32_t y, const char *s, uint16_t color, int32_t scale) {
    if (!s) return;
    int32_t cx = x;
    while (*s) {
        fb_draw_char(cx, y, *s, color, scale);
        cx += 6 * scale;
        s++;
    }
}

void fb_draw_text_shadow(int32_t x, int32_t y, const char *s, uint16_t color, int32_t scale) {
    fb_draw_text(x + scale, y + scale, s, 0x0000, scale);
    fb_draw_text(x, y, s, color, scale);
}

void fb_draw_text_center(int32_t cx, int32_t y, const char *s, uint16_t color, int32_t scale) {
    int32_t w = fb_text_width(s, scale);
    fb_draw_text_shadow(cx - w / 2, y, s, color, scale);
}

void fb_draw_int(int32_t x, int32_t y, int32_t v, uint16_t color, int32_t scale) {
    char buf[16];
    snprintf(buf, sizeof(buf), "%d", (int)v);
    fb_draw_text_shadow(x, y, buf, color, scale);
}
