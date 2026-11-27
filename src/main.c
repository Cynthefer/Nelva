/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#include "nelva/core/log.h"
#include "nelva/core/types.h"
#include "nelva/audio/engine.h"
#include "nelva/audio/transport.h"
#include "nelva/ui/window.h"

#include <stdio.h>
#include <string.h>
#include <math.h>

#define WIN_W 1000
#define WIN_H 600

/* Colors */
#define C_BG         0xFF18181B
#define C_TOOLBAR    0xFF27272A
#define C_PANEL      0xFF1F1F23
#define C_BORDER     0xFF3F3F46
#define C_TEXT       0xFFE4E4E7
#define C_TEXT_DIM   0xFF71717A
#define C_ACCENT     0xFFF97316
#define C_GRID       0xFF2A2A31
#define C_BEAT       0xFF3F3F46

typedef struct {
    nelva_engine_t    *engine;
    nelva_transport_t *transport;

    float btn_play_x, btn_play_y, btn_play_w, btn_play_h;
    float btn_stop_x, btn_stop_y, btn_stop_w, btn_stop_h;

    float play_hover;
    float stop_hover;
    float accent_pulse;

    float mx, my;
} app_state_t;

nelva_window_t *g_win = NULL;

static bool point_in(float px, float py, float x, float y, float w, float h)
{
    return px >= x && px <= x + w && py >= y && py <= y + h;
}

static void draw_button(const char *label,
                        float x, float y, float w, float h,
                        u32 base_color, float hover)
{
    u32 bg = nelva_color_lerp(base_color, C_ACCENT, hover * 0.8f);
    nelva_window_fill_rect(g_win, x, y, w, h, bg);
    nelva_window_stroke_rect(g_win, x, y, w, h, C_BORDER, 1.0f);

    float tw = (float)strlen(label) * 8.0f;
    float th = 16.0f;
    float tx = x + (w - tw) * 0.5f;
    float ty = y + (h - th) * 0.5f;
    nelva_window_draw_text(g_win, tx, ty, label, C_TEXT);
}

static void draw_timeline(app_state_t *app, float TL_X, float TL_Y, float TL_W, float TL_H)
{
    nelva_window_fill_rect(g_win, TL_X, TL_Y, TL_W, TL_H, C_PANEL);
    nelva_window_stroke_rect(g_win, TL_X, TL_Y, TL_W, TL_H, C_BORDER, 1.0f);

    const float beat_px = 40.0f;
    int beats = (int)(TL_W / beat_px);
    for (int i = 0; i <= beats; i++) {
        float x = TL_X + (float)i * beat_px;
        bool major = (i % 4) == 0;
        u32 col = major ? C_BEAT : C_GRID;
        nelva_window_fill_rect(g_win, x, TL_Y, 1.0f, TL_H, col);
    }

    nelva_window_fill_rect(g_win, TL_X, TL_Y + TL_H * 0.5f, TL_W, 1.0f, C_BORDER);

    double bpm = nelva_transport_get_bpm(app->transport);
    u32 sr = nelva_transport_get_sample_rate(app->transport);
    nelva_frame_t pos = nelva_transport_get_position(app->transport);
    double sec = sr ? (double)pos / (double)sr : 0.0;
    double beats_pos = sec * (bpm / 60.0);
    float px = TL_X + (float)(beats_pos * (double)beat_px);

    if (px >= TL_X && px <= TL_X + TL_W) {
        nelva_window_fill_rect(g_win, px - 2.0f, TL_Y, 4.0f, TL_H, (u32)(0x55F97316));
        nelva_window_fill_rect(g_win, px, TL_Y, 2.0f, TL_H, C_ACCENT);
        nelva_window_fill_rect(g_win, px - 4.0f, TL_Y - 6.0f, 10.0f, 4.0f, C_ACCENT);
    }

    nelva_window_draw_text(g_win, TL_X + 8.0f, TL_Y + 8.0f, "TIMELINE", C_TEXT_DIM);
}

static void draw_ui(void *user, float dt, u64 now_us)
{
    (void)now_us;
    app_state_t *app = user;
    nelva_transport_t *t = app->transport;
    bool playing = nelva_transport_is_playing(t);

    /* Fetch current dimensions for responsive layout */
    float w_win = (float)nelva_window_width(g_win);
    float h_win = (float)nelva_window_height(g_win);

    /* --- Animations --- */
    bool over_play = point_in(app->mx, app->my,
                              app->btn_play_x, app->btn_play_y,
                              app->btn_play_w, app->btn_play_h);
    bool over_stop = point_in(app->mx, app->my,
                              app->btn_stop_x, app->btn_stop_y,
                              app->btn_stop_w, app->btn_stop_h);

    app->play_hover = nelva_smooth(app->play_hover, over_play ? 1.0f : 0.0f, 15.0f, dt);
    app->stop_hover = nelva_smooth(app->stop_hover, over_stop ? 1.0f : 0.0f, 15.0f, dt);

    if (playing) {
        app->accent_pulse = nelva_smooth(app->accent_pulse, 1.0f, 8.0f, dt);
    } else {
        app->accent_pulse = nelva_smooth(app->accent_pulse, 0.0f, 8.0f, dt);
    }

    /* --- Background --- */
    nelva_window_clear(g_win, C_BG);

    /* --- Responsive Toolbar --- */
    nelva_window_fill_rect(g_win, 0.0f, 0.0f, w_win, 70.0f, C_TOOLBAR);
    nelva_window_fill_rect(g_win, 0.0f, 70.0f, w_win, 1.0f, C_BORDER);

    /* Logo (Left anchored) */
    nelva_window_draw_text_scaled(g_win, 20.0f, 26.0f, "NELVA", C_ACCENT, 1.5f);
    nelva_window_draw_text(g_win, 100.0f, 34.0f, "0.0.1", C_TEXT_DIM);

    /* Buttons (Left anchored) */
    app->btn_play_x = 140.0f; app->btn_play_y = 20.0f;
    app->btn_play_w = 90.0f;  app->btn_play_h = 30.0f;
    app->btn_stop_x = 240.0f; app->btn_stop_y = 20.0f;
    app->btn_stop_w = 90.0f;  app->btn_stop_h = 30.0f;

    u32 play_base = playing ? C_ACCENT : C_PANEL;
    draw_button(playing ? "PAUSE" : "PLAY",
                app->btn_play_x, app->btn_play_y,
                app->btn_play_w, app->btn_play_h,
                play_base, app->play_hover);

    draw_button("STOP",
                app->btn_stop_x, app->btn_stop_y,
                app->btn_stop_w, app->btn_stop_h,
                C_PANEL, app->stop_hover);

    /* Time and BPM (Right anchored, dynamically adjusting to window width) */
    float info_x = w_win - 250.0f; 
    if (info_x < 360.0f) info_x = 360.0f; /* Prevent overlapping buttons on small windows */

    char buf[64];
    snprintf(buf, sizeof(buf), "%.2fs", (double)nelva_transport_get_position(t) /
                                       (double)nelva_transport_get_sample_rate(t));
    nelva_window_draw_text(g_win, info_x, 20.0f, "TIME", C_TEXT_DIM);
    nelva_window_draw_text(g_win, info_x, 36.0f, buf, C_TEXT);

    snprintf(buf, sizeof(buf), "%.1f", nelva_transport_get_bpm(t));
    nelva_window_draw_text(g_win, info_x + 120.0f, 20.0f, "BPM", C_TEXT_DIM);
    nelva_window_draw_text(g_win, info_x + 120.0f, 36.0f, buf, C_TEXT);

    /* Playing indicator */
    if (app->accent_pulse > 0.01f) {
        u32 ind = nelva_color_lerp(C_TOOLBAR, C_ACCENT, app->accent_pulse);
        nelva_window_fill_rect(g_win, w_win - 30.0f, 30.0f, 10.0f, 10.0f, ind);
    }

    /* --- Responsive Timeline (Fills all remaining space) --- */
    float TL_X = 20.0f;
    float TL_Y = 100.0f;
    float TL_W = w_win - 40.0f;         /* Full width minus margins */
    float TL_H = h_win - TL_Y - 40.0f;  /* Height down to footer */

    if (TL_W > 0 && TL_H > 0) {
        draw_timeline(app, TL_X, TL_Y, TL_W, TL_H);
    }

    /* --- Footer --- */
    nelva_window_draw_text(g_win, 20.0f, h_win - 30.0f,
                           "SPACE = play/stop    ESC = quit", C_TEXT_DIM);
}

static void on_mouse(int x, int y, bool pressed, void *user)
{
    app_state_t *app = user;
    app->mx = (float)x;
    app->my = (float)y;

    if (!pressed) return;

    if (point_in(app->mx, app->my, app->btn_play_x, app->btn_play_y,
                 app->btn_play_w, app->btn_play_h)) {
        nelva_transport_set_playing(app->transport,
                                    !nelva_transport_is_playing(app->transport));
    } else if (point_in(app->mx, app->my, app->btn_stop_x, app->btn_stop_y,
                        app->btn_stop_w, app->btn_stop_h)) {
        nelva_transport_set_playing(app->transport, false);
        nelva_transport_set_position(app->transport, 0);
    }
}

static void on_key(int keycode, void *user)
{
    app_state_t *app = user;
    if (keycode == 0x0020) { /* XK_space */
        nelva_transport_set_playing(app->transport,
                                    !nelva_transport_is_playing(app->transport));
    }
}

static void print_version(void)
{
    printf("Nelva %s\nAuthor : %s <%s>\nRepo   : %s\nLicense: MIT\n",
           NELVA_VERSION, NELVA_AUTHOR, NELVA_EMAIL, NELVA_REPO);
}

int main(int argc, char **argv)
{
    nelva_log_init(NELVA_LOG_INFO);

    const char *wav_path = NULL;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--version") == 0) { print_version(); return 0; }
        if (argv[i][0] != '-') wav_path = argv[i];
    }

    nelva_engine_t *engine = NULL;
    if (nelva_engine_create(48000, 256, &engine) != NELVA_OK) {
        fprintf(stderr, "audio engine failed\n");
        return 1;
    }

    if (wav_path) nelva_engine_load_wav(engine, wav_path);

    nelva_transport_t *transport = nelva_engine_transport(engine);

    if (nelva_window_create("Nelva 0.0.1", WIN_W, WIN_H, &g_win) != NELVA_OK) {
        fprintf(stderr, "UI failed\n");
        nelva_engine_destroy(engine);
        return 1;
    }

    app_state_t app = {0};
    app.engine    = engine;
    app.transport = transport;

    nelva_window_run(g_win, draw_ui, on_mouse, on_key, NULL, &app);

    nelva_window_destroy(g_win);
    nelva_engine_destroy(engine);

    NELVA_LOG_INFO("Nelva shut down cleanly.");
    return 0;
}