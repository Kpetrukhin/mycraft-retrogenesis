#ifndef RENDERER_H
#define RENDERER_H

#include <stdint.h>
#include "types.h"

void renderer_init(void);
void renderer_render_world(void);
void renderer_draw_menu_bg(void);
void renderer_draw_icon(int32_t id, int32_t x, int32_t y, int32_t sz);
void renderer_mark_vis_dirty(void);
uint16_t renderer_get_sky_color(void);

#endif /* RENDERER_H */
