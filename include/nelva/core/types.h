/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file types.h
 * @brief Fundamental type definitions for the Nelva engine.
 * 
 * This header defines fixed-width aliases to ensure the codebase 
 * behaves identically on 32-bit and 64-bit architectures. It is 
 * mandatory to use these aliases instead of native C types 
 * (e.g., use @c u32 instead of @c unsigned int) to prevent 
 * architecture-dependent bugs in DSP and file I/O.
 */

#ifndef NELVA_CORE_TYPES_H
#define NELVA_CORE_TYPES_H

#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <stdbool.h>

/* ==========================================================================
 * FIXED-WIDTH INTEGER ALIASES
 * ========================================================================== */

/** @brief Unsigned 8-bit integer. */
typedef uint8_t  u8;
/** @brief Unsigned 16-bit integer. */
typedef uint16_t u16;
/** @brief Unsigned 32-bit integer. */
typedef uint32_t u32;
/** @brief Unsigned 64-bit integer. */
typedef uint64_t u64;

/** @brief Signed 8-bit integer. */
typedef int8_t   i8;
/** @brief Signed 16-bit integer. */
typedef int16_t  i16;
/** @brief Signed 32-bit integer. */
typedef int32_t  i32;
/** @brief Signed 64-bit integer. */
typedef int64_t  i64;

/* ==========================================================================
 * AUDIO-SPECIFIC TYPES
 * ========================================================================== */

/**
 * @brief Internal audio sample format.
 * 
 * Nelva uses 32-bit floating-point for all internal audio processing.
 * Values are normalized to the range [-1.0f, 1.0f]. Conversion to 
 * integer formats (like 16-bit PCM) only happens at the final I/O 
 * boundary (e.g., ALSA or WAV writing).
 */
typedef float nelva_f32;

/**
 * @brief Sample frame index.
 * 
 * Represents a discrete point in time in the audio stream. 
 * This is deliberately 64-bit even on 32-bit systems to prevent 
 * integer overflow during long recording sessions. At 48kHz, a 
 * 32-bit counter overflows in ~24 hours; a 64-bit counter takes 
 * billions of years.
 */
typedef uint64_t nelva_frame_t;

/**
 * @brief Memory size and buffer indexing type.
 * 
 * Matches the native pointer width of the target architecture 
 * (32-bit on x86, 64-bit on x86_64). Used for array indexing and 
 * buffer lengths to avoid implicit truncation warnings.
 */
typedef size_t nelva_size_t;

/* ==========================================================================
 * VERSIONING
 * ========================================================================== */

/**
 * @brief Project version macros.
 * 
 * These are generated at build time by the Makefile into 
 * <code>build/gen/nelva_version.h</code> to ensure the binary 
 * always reports the correct version without hardcoding it in C files.
 */
#include "nelva_version.h"

/* ==========================================================================
 * UI / RENDERING HELPERS
 * ========================================================================== */

/**
 * @brief Blend two RGBA colors.
 * @param a   Source color (0xAARRGGBB).
 * @param b   Destination color.
 * @param t   Blend factor [0.0, 1.0]. 0 = a, 1 = b.
 */
static inline u32 nelva_color_lerp(u32 a, u32 b, float t)
{
    u32 ar = (a >> 16) & 0xFF, ag = (a >> 8) & 0xFF, ab = a & 0xFF, aa = (a >> 24) & 0xFF;
    u32 br = (b >> 16) & 0xFF, bg = (b >> 8) & 0xFF, bb = b & 0xFF, ba = (b >> 24) & 0xFF;
    u32 r = (u32)((float)ar + ((float)br - (float)ar) * t);
    u32 g = (u32)((float)ag + ((float)bg - (float)ag) * t);
    u32 bl = (u32)((float)ab + ((float)bb - (float)ab) * t);
    u32 al = (u32)((float)aa + ((float)ba - (float)aa) * t);
    return (al << 24) | (r << 16) | (g << 8) | bl;
}

/**
 * @brief Alpha-blend a source color over a destination color.
 * @param src  Source color (with alpha).
 * @param dst  Destination color (opaque).
 */
static inline u32 nelva_color_blend(u32 src, u32 dst)
{
    u32 sa = (src >> 24) & 0xFF;
    if (sa == 255) return src;
    if (sa == 0)   return dst;
    float t = (float)sa / 255.0f;
    return nelva_color_lerp(dst, src, t);
}

/**
 * @brief Linear interpolation between two floats.
 */
static inline float nelva_lerp(float a, float b, float t)
{
    return a + (b - a) * t;
}

/**
 * @brief Smooth ease-in-out cubic.
 */
static inline float nelva_ease_in_out(float t)
{
    if (t < 0.5f) return 4.0f * t * t * t;
    float f = t - 1.0f;
    return 1.0f + 4.0f * f * f * f;
}

/**
 * @brief Exponential decay (for smooth animation approaching a target).
 */
static inline float nelva_smooth(float current, float target, float speed, float dt)
{
    float k = 1.0f - expf(-speed * dt);
    return current + (target - current) * k;
}

#endif /* NELVA_CORE_TYPES_H */