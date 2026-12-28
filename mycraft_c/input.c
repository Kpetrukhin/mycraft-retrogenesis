#include "input.h"

#include <fcntl.h>
#include <unistd.h>
#include <linux/input.h>
#include <errno.h>

InputState g_input = {0, 0, 0};

static int g_input_fd = -1;
static uint32_t g_prev_held = 0;

static uint32_t map_scancode(uint16_t code) {
    switch (code) {
        case SC_UP:     return BTN_UP;
        case SC_DOWN:   return BTN_DOWN;
        case SC_LEFT:   return BTN_LEFT;
        case SC_RIGHT:  return BTN_RIGHT;
        case SC_A:      return BTN_A;
        case SC_B:      return BTN_B;
        case SC_X:      return BTN_X;
        case SC_Y:      return BTN_Y;
        case SC_START:  return BTN_START;
        case SC_SELECT: return BTN_SELECT;
        case SC_L:      return BTN_L;
        case SC_R:      return BTN_R;
        case SC_MENU:   return BTN_MENU;
        default:        return 0;
    }
}

int input_init(void) {
    g_input.held = 0;
    g_input.pressed = 0;
    g_input.released = 0;
    g_prev_held = 0;

    g_input_fd = open("/dev/input/event0", O_RDONLY | O_NONBLOCK);
    if (g_input_fd < 0) {
        return -1;
    }
    return 0;
}

void input_shutdown(void) {
    if (g_input_fd >= 0) {
        close(g_input_fd);
        g_input_fd = -1;
    }
}

void input_poll(void) {
    if (g_input_fd < 0) {
        g_input.pressed = 0;
        g_input.released = 0;
        return;
    }

    struct input_event ev;
    for (;;) {
        ssize_t n = read(g_input_fd, &ev, sizeof(ev));
        if (n < (ssize_t)sizeof(ev)) {
            if (n < 0 && errno == EINTR) continue;
            break;
        }
        if (ev.type == EV_KEY) {
            uint32_t bit = map_scancode(ev.code);
            if (bit) {
                if (ev.value == 1 || ev.value == 2) {
                    g_input.held |= bit;
                } else if (ev.value == 0) {
                    g_input.held &= ~bit;
                }
            }
        }
    }

    g_input.pressed  = g_input.held & ~g_prev_held;
    g_input.released = ~g_input.held & g_prev_held;
    g_prev_held = g_input.held;
}
