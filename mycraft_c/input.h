#ifndef INPUT_H
#define INPUT_H

#include <stdint.h>

/* Exact FC3000 / MiyooCFW /dev/input/event0 scancodes */
#define SC_UP     103
#define SC_DOWN   108
#define SC_LEFT   105
#define SC_RIGHT  106
#define SC_A      56
#define SC_B      29
#define SC_X      42
#define SC_Y      57
#define SC_START  28
#define SC_SELECT 1
#define SC_L      15
#define SC_R      14
#define SC_MENU   97

/* Logical button bitmask */
enum {
    BTN_UP     = (1u << 0),
    BTN_DOWN   = (1u << 1),
    BTN_LEFT   = (1u << 2),
    BTN_RIGHT  = (1u << 3),
    BTN_A      = (1u << 4),
    BTN_B      = (1u << 5),
    BTN_X      = (1u << 6),
    BTN_Y      = (1u << 7),
    BTN_START  = (1u << 8),
    BTN_SELECT = (1u << 9),
    BTN_L      = (1u << 10),
    BTN_R      = (1u << 11),
    BTN_MENU   = (1u << 12)
};

typedef struct {
    uint32_t held;
    uint32_t pressed;
    uint32_t released;
} InputState;

extern InputState g_input;

int input_init(void);
void input_shutdown(void);
void input_poll(void);

static inline int btn_held(uint32_t mask)     { return (g_input.held & mask) != 0; }
static inline int btn_pressed(uint32_t mask)  { return (g_input.pressed & mask) != 0; }
static inline int btn_released(uint32_t mask) { return (g_input.released & mask) != 0; }

#endif /* INPUT_H */
