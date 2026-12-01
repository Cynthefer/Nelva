/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file canvas.h
 * @brief Software vector rasterizer.
 */

#ifndef NELVA_GFX_CANVAS_H
#define NELVA_GFX_CANVAS_H

#include "nelva/core/types.h"

typedef struct {
    u32 *pixels;
    u32  width;
    u32  height;
    u32  stride;
} nelva_canvas_t;

void nelva_canvas_init(nelva_canvas_t *c, u32 *pixels, u32 width, u32 height);
void nelva_canvas_clear(nelva_canvas_t *c, u32 color);
void nelva_canvas_fill_rect(nelva_canvas_t *c, i32 x, i32 y, i32 w, i32 h, u32 color);
void nelva_canvas_stroke_rect(nelva_canvas_t *c, i32 x, i32 y, i32 w, i32 h, u32 color, i32 thickness);
void nelva_canvas_draw_text(nelva_canvas_t *c, i32 x, i32 y, const char *text, u32 color);

#endif /* NELVA_GFX_CANVAS_H */