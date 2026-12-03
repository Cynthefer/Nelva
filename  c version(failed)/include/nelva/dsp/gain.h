/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef NELVA_DSP_GAIN_H
#define NELVA_DSP_GAIN_H

#include "nelva/core/types.h"   /* f32, nelva_size_t */

typedef void (*nelva_gain_fn)(f32 *buffer, nelva_size_t frames, f32 gain);

/* Scalar reference implementation. */
void nelva_gain_c(f32 *buffer, nelva_size_t frames, f32 gain);

/*
 * SIMD kernels. Declared weak so this file links even when the real
 * AVX2 / SSE4.2 implementations are not yet present. Replace the
 * definitions (in gain_avx2.c / gain_sse42.c) and remove the weak
 * fallbacks in gain.c when they exist.
 */
void nelva_gain_avx2(f32 *buffer, nelva_size_t frames, f32 gain);
void nelva_gain_sse42(f32 *buffer, nelva_size_t frames, f32 gain);

/* Returns the best kernel for the current CPU (cached). */
nelva_gain_fn nelva_gain_get_kernel(void);

#endif /* NELVA_DSP_GAIN_H */