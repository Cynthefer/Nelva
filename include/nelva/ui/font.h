/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file font.h
 * @brief Embedded 8x16 bitmap font.
 *
 * Covers printable ASCII 0x20 to 0x7E. Each glyph is 16 bytes;
 * each byte represents one row of 8 pixels, MSB left.
 */

#ifndef NELVA_UI_FONT_H
#define NELVA_UI_FONT_H

#include "nelva/core/types.h"

#define NELVA_FONT_W 8
#define NELVA_FONT_H 16

extern const u8 nelva_font8x16[95][16];

#endif /* NELVA_UI_FONT_H */