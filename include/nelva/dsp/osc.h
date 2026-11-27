/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file osc.h
 * @brief Minimal sine-wave oscillator for testing audio output.
 *
 * Uses a wavetable-free direct `sinf()` computation for simplicity.
 * Will be replaced by a band-limited oscillator in later phases.
 */

#ifndef NELVA_DSP_OSC_H
#define NELVA_DSP_OSC_H

#include "nelva/core/types.h"

typedef struct {
    nelva_f32 phase;      /* [0.0, 1.0) */
    nelva_f32 frequency;  /* Hz */
    u32       sample_rate;
    nelva_f32 amplitude;
} nelva_osc_t;

/**
 * @brief Initialize an oscillator.
 *
 * @param osc       Oscillator to initialize.
 * @param freq_hz   Initial frequency in Hz.
 * @param sample_rate Sample rate (e.g., 48000).
 * @param amplitude Output amplitude in [0.0, 1.0].
 */
void nelva_osc_init(nelva_osc_t *osc, nelva_f32 freq_hz, u32 sample_rate, nelva_f32 amplitude);

/**
 * @brief Set the oscillator frequency.
 */
void nelva_osc_set_freq(nelva_osc_t *osc, nelva_f32 freq_hz);

/**
 * @brief Render `n` mono samples into `out`.
 */
void nelva_osc_render(nelva_osc_t *osc, nelva_f32 *out, nelva_size_t n);

#endif /* NELVA_DSP_OSC_H */