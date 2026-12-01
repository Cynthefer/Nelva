#include "nelva/core/log.h"
#include "nelva/core/types.h"
#include "nelva/core/result.h"
#include "nelva/wl/window.h"
#include "nelva/gfx/theme.h"
#include <stdio.h>
#include <string.h>

typedef struct {
    float x, y;
    float vx, vy;
} demo_state_t;

static void on_draw(nelva_canvas_t *c, float dt, void *user) {
    demo_state_t *state = user;
    const nelva_theme_t *theme = nelva_theme_obsidian();

    /* Clear background */
    nelva_canvas_clear(c, theme->bg);

    /* Update animation */
    state->x += state->vx * dt;
    state->y += state->vy * dt;

    if (state->x <= 0 || state->x >= (float)c->width - 100) state->vx *= -1.0f;
    if (state->y <= 0 || state->y >= (float)c->height - 100) state->vy *= -1.0f;

    /* Draw panel */
    nelva_canvas_fill_rect(c, 20, 20, (i32)c->width - 40, 60, theme->panel);
    nelva_canvas_stroke_rect(c, 20, 20, (i32)c->width - 40, 60, theme->border, 1);

    /* Draw text */
    nelva_canvas_draw_text(c, 30, 42, "NELVA - Wayland Software Canvas", theme->accent);

    /* Draw bouncing rect */
    nelva_canvas_fill_rect(c, (i32)state->x, (i32)state->y, 100, 100, theme->text_dim);
    nelva_canvas_stroke_rect(c, (i32)state->x, (i32)state->y, 100, 100, theme->accent, 2);
}

int main(int argc, char **argv) {
    nelva_log_init(NELVA_LOG_INFO);
    (void)argc; (void)argv;

    nelva_window_t *win = NULL;
    if (nelva_window_create("Nelva Test", 800, 600, &win) != NELVA_OK) {
        const nelva_error_t *e = nelva_error_last();
        fprintf(stderr, "Window failed: %s\n", e->msg);
        return 1;
    }

    demo_state_t state = { .x = 100, .y = 100, .vx = 200.0f, .vy = 150.0f };

    nelva_window_run(win, on_draw, &state);

    nelva_window_destroy(win);
    return 0;
}