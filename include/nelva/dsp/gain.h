/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef NELVA_DSP_GAIN_H
#define NELVA_DSP_GAIN_H

#include "nelva/core/types.h"

/** @brief Function pointer type for the gain kernel. */
typedef void (*nelva_gain_fn)(f32 *buffer, nelva_size_t frames, f32 gain);

/** @brief C reference implementation. */
void nelva_gain_c(f32 *buffer, nelva_size_t frames, f32 gain);

/** @brief AVX2 optimized implementation. */
void nelva_gain_avx2(f32 *buffer, nelva_size_t frames, f32 gain);

/** @brief SSE4.2 optimized implementation. */
void nelva_gain_sse42(f32 *buffer, nelva_size_t frames, f32 gain);

/** 
 * @brief Get the best gain kernel for the current CPU.
 * Uses CPUID dispatch to select AVX2, SSE4.2, or C fallback.
 */
nelva_gain_fn nelva_gain_get_kernel(void);

#endif /* NELVA_DSP_GAIN_H */