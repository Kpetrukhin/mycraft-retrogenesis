#ifndef GAME_H
#define GAME_H

#include <stdint.h>

void game_init(void);
void game_update(int32_t dt_ms, int32_t current_fps);
void game_render(void);
int  game_should_quit(void);

#endif /* GAME_H */
