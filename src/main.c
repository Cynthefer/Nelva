/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#define _GNU_SOURCE
#include "nelva/core/log.h"
#include "nelva/core/types.h"
#include "nelva/wl/window.h"
#include "nelva/gfx/theme.h"
#include "nelva/io/wav.h"
#include "nelva/audio/engine.h"
#include "nelva/audio/transport.h"
#include "nelva/audio/ring.h"

#include <stdio.h>
#include <string.h>
#include <pthread.h>
#include <stdatomic.h>

/* Forward declaration from libpipewire */
struct pw_main_loop;
void pw_main_loop_run(struct pw_main_loop *loop);

/**
 * @brief Application state shared between the UI and the input callbacks.
 */
typedef struct {
    nelva_wav_t *wav;
    nelva_transport_t *transport;
    nelva_ring_t *cmd_ring;
    int mouse_x;
    int mouse_y;
} ui_state_t;

/* Button dimensions (logical pixels) */
#define BTN_PLAY_X 140
#define BTN_PLAY_Y 15
#define BTN_PLAY_W 80
#define BTN_PLAY_H 30

#define BTN_STOP_X 230
#define BTN_STOP_Y 15
#define BTN_STOP_W 80
#define BTN_STOP_H 30

/**
 * @brief Audio thread entry point. Runs the PipeWire main loop.
 */
static void *audio_thread(void *arg) {
    struct pw_data *audio = arg;
    pw_main_loop_run(pw_data_get_loop(audio));
    return NULL;
}

/**
 * @brief Helper to send a transport command to the audio thread.
 */
static void send_cmd(ui_state_t *state, nelva_transport_cmd_t cmd) {
    nelva_transport_msg_t msg = { .cmd = cmd, .param = 0 };
    nelva_ring_push(state->cmd_ring, &msg);
}

/**
 * @brief Mouse click handler.
 */
static void on_mouse(int x, int y, bool pressed, void *user) {
    ui_state_t *state = user;
    
    /* Update hover coordinates on every mouse event */
    state->mouse_x = x;
    state->mouse_y = y;

    if (!pressed) return;

    /* Play Button Hit-test */
    if (x >= BTN_PLAY_X && x <= BTN_PLAY_X + BTN_PLAY_W &&
        y >= BTN_PLAY_Y && y <= BTN_PLAY_Y + BTN_PLAY_H) {
        
        nelva_transport_state_t current = atomic_load(&state->transport->state);
        if (current == NELVA_TRANSPORT_PLAYING) {
            send_cmd(state, NELVA_CMD_PAUSE);
        } else {
            send_cmd(state, NELVA_CMD_PLAY);
        }
    }
    /* Stop Button Hit-test */
    else if (x >= BTN_STOP_X && x <= BTN_STOP_X + BTN_STOP_W &&
             y >= BTN_STOP_Y && y <= BTN_STOP_Y + BTN_STOP_H) {
        send_cmd(state, NELVA_CMD_STOP);
    }
}

/**
 * @brief Keyboard handler.
 */
static void on_keypress(int keycode, void *user) {
    ui_state_t *state = user;
    /* Linux KEY_SPACE (evdev) is 57. Wayland subtracts 8, giving 49. */
    if (keycode == 49) {
        nelva_transport_state_t current = atomic_load(&state->transport->state);
        if (current == NELVA_TRANSPORT_PLAYING) {
            send_cmd(state, NELVA_CMD_PAUSE);
        } else {
            send_cmd(state, NELVA_CMD_PLAY);
        }
    }
}

/**
 * @brief Main rendering callback (60 FPS).
 */
static void on_draw(nelva_canvas_t *c, float dt, void *user) {
    ui_state_t *state = user;
    const nelva_theme_t *theme = nelva_theme_obsidian();
    (void)dt;

    /* 1. Clear background */
    nelva_canvas_clear(c, theme->bg);

    /* 2. Toolbar */
    nelva_canvas_fill_rect(c, 0, 0, (i32)c->width, 60, theme->panel);
    nelva_canvas_stroke_rect(c, 0, 60, (i32)c->width, 1, theme->border, 1);
    
    /* Logo */
    nelva_canvas_draw_text(c, 20, 22, "NELVA", theme->accent);
    nelva_canvas_draw_text(c, 80, 22, "0.0.1", theme->text_dim);

    /* Read state from the audio thread */
    nelva_transport_state_t t_state = atomic_load(&state->transport->state);
    nelva_frame_t pos = atomic_load(&state->transport->position);

    /* Hover logic */
    bool hover_play = (state->mouse_x >= BTN_PLAY_X && state->mouse_x <= BTN_PLAY_X + BTN_PLAY_W &&
                       state->mouse_y >= BTN_PLAY_Y && state->mouse_y <= BTN_PLAY_Y + BTN_PLAY_H);
    bool hover_stop = (state->mouse_x >= BTN_STOP_X && state->mouse_x <= BTN_STOP_X + BTN_STOP_W &&
                       state->mouse_y >= BTN_STOP_Y && state->mouse_y <= BTN_STOP_Y + BTN_STOP_H);

    /* 3. Draw Buttons (Visual feedback based on state and hover) */
    u32 play_border = (t_state == NELVA_TRANSPORT_PLAYING) ? theme->accent : (hover_play ? theme->text : theme->border);
    u32 play_fill   = (t_state == NELVA_TRANSPORT_PLAYING) ? theme->panel : theme->bg;
    nelva_canvas_fill_rect(c, BTN_PLAY_X, BTN_PLAY_Y, BTN_PLAY_W, BTN_PLAY_H, play_fill);
    nelva_canvas_stroke_rect(c, BTN_PLAY_X, BTN_PLAY_Y, BTN_PLAY_W, BTN_PLAY_H, play_border, 1);
    nelva_canvas_draw_text(c, BTN_PLAY_X + 20, BTN_PLAY_Y + 7, "PLAY", theme->text);

    u32 stop_border = hover_stop ? theme->text : theme->border;
    nelva_canvas_fill_rect(c, BTN_STOP_X, BTN_STOP_Y, BTN_STOP_W, BTN_STOP_H, theme->bg);
    nelva_canvas_stroke_rect(c, BTN_STOP_X, BTN_STOP_Y, BTN_STOP_W, BTN_STOP_H, stop_border, 1);
    nelva_canvas_draw_text(c, BTN_STOP_X + 20, BTN_STOP_Y + 7, "STOP", theme->text);

    /* 4. Timeline Area */
    i32 tl_x = 20;
    i32 tl_y = 80;
    i32 tl_w = (i32)c->width - 40;
    i32 tl_h = (i32)c->height - 100;

    nelva_canvas_fill_rect(c, tl_x, tl_y, tl_w, tl_h, theme->panel);
    nelva_canvas_stroke_rect(c, tl_x, tl_y, tl_w, tl_h, theme->border, 1);

    /* Timeline Grid (beats every 40px, major beats every 160px) */
    for (i32 i = 0; i < tl_w; i += 40) {
        u32 col = (i % 160 == 0) ? theme->border : theme->bg; 
        nelva_canvas_fill_rect(c, tl_x + i, tl_y, 1, tl_h, col);
    }

    /* 5. Playhead and WAV Info */
    if (state->wav) {
        /* Calculate playhead pixel based on actual audio position */
        float pos_sec = (float)pos / 48000.0f;
        i32 px = tl_x + (i32)(pos_sec * 100.0f); /* 100 pixels per second */

        /* Draw playhead if within timeline bounds */
        if (px >= tl_x && px <= tl_x + tl_w) {
            nelva_canvas_fill_rect(c, px, tl_y, 2, tl_h, theme->accent);
        }
        
        char buf[128];
        snprintf(buf, sizeof(buf), "Time: %.2fs / Frames: %llu", 
                 pos_sec, (unsigned long long)pos);
        nelva_canvas_draw_text(c, 20, (i32)c->height - 20, buf, theme->text);
    } else {
        nelva_canvas_draw_text(c, 20, (i32)c->height - 20, "No WAV loaded. Pass a file as argument.", theme->text_dim);
    }
    
    /* Instructions */
    nelva_canvas_draw_text(c, (i32)c->width - 200, (i32)c->height - 20, "SPACE = Play/Pause", theme->text_dim);
}

int main(int argc, char **argv) {
    nelva_log_init(NELVA_LOG_INFO);

    /* 1. Initialize Transport and Command Ring */
    nelva_transport_t transport;
    nelva_transport_init(&transport);

    /* Buffer holds up to 64 commands. Each command is a small struct. */
    nelva_ring_t *cmd_ring = nelva_ring_create(64, sizeof(nelva_transport_msg_t));
    if (!cmd_ring) {
        NELVA_LOG_ERROR("Failed to create command ring");
        return 1;
    }

    /* 2. Start Audio Engine */
    struct pw_data *audio = nelva_audio_start(&transport, cmd_ring);
    if (!audio) {
        NELVA_LOG_ERROR("Failed to start audio engine");
        nelva_ring_destroy(cmd_ring);
        return 1;
    }
    
    pthread_t audio_tid;
    pthread_create(&audio_tid, NULL, audio_thread, audio);

    /* 3. Load WAV if provided */
    nelva_wav_t wav = {0};
    if (argc > 1) {
        if (nelva_wav_load(argv[1], &wav) == NELVA_OK) {
            NELVA_LOG_INFO("WAV loaded successfully");
        } else {
            NELVA_LOG_ERROR("Failed to load WAV");
        }
    }

    /* 4. Start UI */
    nelva_window_t *win = NULL;
    if (nelva_window_create("Nelva DAW", 1000, 600, &win) != NELVA_OK) {
        nelva_wav_unload(&wav);
        nelva_ring_destroy(cmd_ring);
        return 1;
    }

    /* Wire up input callbacks */
    nelva_window_set_callbacks(win, on_mouse, on_keypress);

    ui_state_t state = { 
        .wav = (wav.data ? &wav : NULL), 
        .transport = &transport,
        .cmd_ring = cmd_ring,
        .mouse_x = -1,
        .mouse_y = -1
    };

    /* Blocks until window closes */
    nelva_window_run(win, on_draw, &state);

    /* Cleanup */
    nelva_window_destroy(win);
    nelva_wav_unload(&wav);
    nelva_ring_destroy(cmd_ring);
    
    NELVA_LOG_INFO("Nelva shut down cleanly.");
    return 0;
}