#define _POSIX_C_SOURCE 199309L

#include <stdint.h>
#include <signal.h>
#include <time.h>
#include <unistd.h>
#include <stdio.h>

#include "fb_video.h"
#include "input.h"
#include "game.h"

static volatile sig_atomic_t g_running = 1;

static void on_signal(int sig) {
    (void)sig;
    g_running = 0;
}

static uint64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)(ts.tv_nsec / 1000000u);
}

int main(void) {
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    signal(SIGHUP, on_signal);

    if (fb_init() < 0) {
        fprintf(stderr, "Error: failed to initialize /dev/fb0 framebuffer.\n");
        return 1;
    }

    /* Non-fatal if running on a device where event0 differs */
    input_init();
    game_init();

    const uint64_t target_frame_ms = 33; /* ~30 FPS cap */
    uint64_t last_ms = now_ms();
    uint64_t fps_timer = last_ms;
    int32_t frame_count = 0;
    int32_t cur_fps = 30;

    while (g_running && !game_should_quit()) {
        uint64_t frame_start = now_ms();
        int32_t dt = (int32_t)(frame_start - last_ms);
        last_ms = frame_start;
        if (dt > 100) dt = 100;

        input_poll();
        game_update(dt, cur_fps);
        game_render();
        fb_flip();

        frame_count++;
        if (frame_start - fps_timer >= 1000u) {
            cur_fps = frame_count;
            frame_count = 0;
            fps_timer = frame_start;
        }

        uint64_t elapsed = now_ms() - frame_start;
        if (elapsed < target_frame_ms) {
            uint64_t sleep_ms = target_frame_ms - elapsed;
            struct timespec ts;
            ts.tv_sec = 0;
            ts.tv_nsec = (long)(sleep_ms * 1000000u);
            nanosleep(&ts, NULL);
        }
    }

    input_shutdown();
    fb_shutdown();
    return 0;
}
