/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file window.h
 * @brief Native Wayland window and event loop management.
 * 
 * This header defines the abstraction for the native Wayland window.
 * It handles the connection to the compositor, the creation of the
 * xdg_toplevel surface, shared memory (wl_shm) buffer allocation, and
 * the processing of input events (keyboard and mouse).
 * 
 * The UI runs on the main thread. The rendering is software-based,
 * drawing directly into a raw 32-bit pixel buffer which is then
 * presented to the compositor.
 */

#ifndef NELVA_WL_WINDOW_H
#define NELVA_WL_WINDOW_H

#include "nelva/core/result.h"
#include "nelva/gfx/canvas.h"

/**
 * @brief Opaque handle to the Wayland window.
 */
typedef struct nelva_window nelva_window_t;

/**
 * @brief Callback function type for drawing a frame.
 * 
 * This function is called at approximately 60 FPS on the main thread.
 * The canvas passed to this function contains a pointer to the raw
 * 32-bit pixel buffer that will be pushed to the screen.
 * 
 * @warning Do NOT perform heavy file I/O or blocking operations inside
 *          this callback, as it will stall the UI frame rate.
 * 
 * @param canvas Pointer to the canvas to draw into.
 * @param dt     Delta time in seconds since the last frame.
 * @param user   Pointer to user-defined state (passed in `nelva_window_run`).
 */
typedef void (*nelva_draw_fn)(nelva_canvas_t *canvas, float dt, void *user);

/**
 * @brief Callback function type for mouse events.
 * 
 * @param x       X coordinate of the pointer, relative to the window origin.
 * @param y       Y coordinate of the pointer, relative to the window origin.
 * @param pressed True if the mouse button was pressed, false if released.
 * @param user    Pointer to user-defined state.
 */
typedef void (*nelva_mouse_fn)(int x, int y, bool pressed, void *user);

/**
 * @brief Callback function type for keyboard events.
 * 
 * The keycode provided is a standard Linux evdev keycode offset by -8
 * (to align with XKB keycodes). For example, the Spacebar is `49`.
 * 
 * @param keycode The translated XKB keycode.
 * @param user    Pointer to user-defined state.
 */
typedef void (*nelva_key_fn)(int keycode, void *user);

/**
 * @brief Create a new native Wayland window.
 * 
 * Initializes the Wayland connection, binds to the necessary globals
 * (compositor, shm, xdg_wm_base, seat), and allocates the double buffers.
 * 
 * @param title  The window title to display in the compositor.
 * @param width  The logical width of the window in pixels.
 * @param height The logical height of the window in pixels.
 * @param out    Pointer to receive the created window handle.
 * @return NELVA_OK on success, or an error code on failure.
 */
nelva_result_t nelva_window_create(const char *title, u32 width, u32 height, nelva_window_t **out);

/**
 * @brief Set input event callbacks.
 * 
 * Must be called before `nelva_window_run`. If a callback is NULL,
 * that input type is ignored.
 * 
 * @param win   The window handle.
 * @param mouse The mouse event callback (or NULL).
 * @param key   The keyboard event callback (or NULL).
 */
void nelva_window_set_callbacks(nelva_window_t *win, nelva_mouse_fn mouse, nelva_key_fn key);

/**
 * @brief Run the window event loop.
 * 
 * This function blocks until the window is closed (by the user or
 * by a request to the compositor). It handles Wayland events (input,
 * configure, etc.), calls the draw callback at ~60 FPS, and flushes
 * the updated pixels to the screen.
 * 
 * @param win  The window handle.
 * @param draw The draw callback function.
 * @param user Pointer to user-defined state passed to the callbacks.
 */
void nelva_window_run(nelva_window_t *win, nelva_draw_fn draw, void *user);

/**
 * @brief Destroy the window and disconnect from Wayland.
 * 
 * Frees all buffers, destroys the surfaces, and releases the display.
 * 
 * @param win The window handle. Passing NULL is a safe no-op.
 */
void nelva_window_destroy(nelva_window_t *win);

#endif /* NELVA_WL_WINDOW_H */