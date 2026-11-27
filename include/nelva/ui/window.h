#ifndef NELVA_UI_WINDOW_H
#define NELVA_UI_WINDOW_H

#include "nelva/core/types.h"
#include "nelva/core/result.h"

typedef struct nelva_window nelva_window_t;

typedef void (*nelva_draw_fn)(void *user, float dt, u64 now_us);
typedef void (*nelva_mouse_fn)(int x, int y, bool pressed, void *user);
typedef void (*nelva_key_fn)(int keycode, void *user);
typedef void (*nelva_close_fn)(void *user);

nelva_result_t nelva_window_create(const char *title,
                                   u32 width, u32 height,
                                   nelva_window_t **out);

void nelva_window_destroy(nelva_window_t *win);

void nelva_window_run(nelva_window_t *win,
                      nelva_draw_fn  draw,
                      nelva_mouse_fn mouse,
                      nelva_key_fn   key,
                      nelva_close_fn close,
                      void *user);

/* --- Scaled drawing primitives (all coordinates are in logical pixels) --- */
void nelva_window_clear(nelva_window_t *win, u32 rgb);
void nelva_window_fill_rect(nelva_window_t *win, float x, float y, float w, float h, u32 rgb);
void nelva_window_stroke_rect(nelva_window_t *win, float x, float y, float w, float h, u32 rgb, float thickness);
void nelva_window_draw_text(nelva_window_t *win, float x, float y, const char *text, u32 rgb);
void nelva_window_draw_text_scaled(nelva_window_t *win, float x, float y, const char *text, u32 rgb, float scale);

/* Query */
float nelva_window_ui_scale(nelva_window_t *win);
u32   nelva_window_width(nelva_window_t *win);
u32   nelva_window_height(nelva_window_t *win);

#endif