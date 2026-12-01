/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file window.h
 * @brief Native Wayland window and event loop.
 */

#ifndef NELVA_WL_WINDOW_H
#define NELVA_WL_WINDOW_H

#include "nelva/core/result.h"
#include "nelva/gfx/canvas.h"

typedef struct nelva_window nelva_window_t;

/* Called at ~60fps to draw a frame */
typedef void (*nelva_draw_fn)(nelva_canvas_t *canvas, float dt, void *user);

/**
 * @brief Create a Wayland window.
 */
nelva_result_t nelva_window_create(const char *title, u32 width, u32 height, nelva_window_t **out);

/**
 * @brief Run the event loop (blocks until closed).
 */
void nelva_window_run(nelva_window_t *win, nelva_draw_fn draw, void *user);

/**
 * @brief Destroy the window.
 */
void nelva_window_destroy(nelva_window_t *win);

#endif /* NELVA_WL_WINDOW_H */