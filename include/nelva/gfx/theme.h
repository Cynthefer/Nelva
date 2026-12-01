/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file theme.h
 * @brief Token-based UI color system.
 */

#ifndef NELVA_GFX_THEME_H
#define NELVA_GFX_THEME_H

#include "nelva/core/types.h"

/** @brief UI Color tokens (0xAARRGGBB). */
typedef struct {
    u32 bg;
    u32 panel;
    u32 border;
    u32 text;
    u32 text_dim;
    u32 accent;
    u32 accent_hover;
} nelva_theme_t;

/**
 * @brief Get the built-in "Obsidian" dark theme.
 */
const nelva_theme_t *nelva_theme_obsidian(void);

#endif /* NELVA_GFX_THEME_H */