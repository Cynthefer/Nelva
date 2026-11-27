/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#include "nelva/dsp/osc.h"
#include <math.h>

#define NELVA_TWO_PI 6.28318530717958647692f

void nelva_osc_init(nelva_osc_t *osc, nelva_f32 freq_hz, u32 sample_rate, nelva_f32 amplitude)
{
    osc->phase       = 0.0f;
    osc->frequency   = freq_hz;
    osc->sample_rate = sample_rate;
    osc->amplitude   = amplitude;
}

void nelva_osc_set_freq(nelva_osc_t *osc, nelva_f32 freq_hz)
{
    osc->frequency = freq_hz;
}

void nelva_osc_render(nelva_osc_t *osc, nelva_f32 *out, nelva_size_t n)
{
    nelva_f32 phase_inc = osc->frequency / (nelva_f32)osc->sample_rate;
    nelva_f32 phase = osc->phase;

    for (nelva_size_t i = 0; i < n; i++) {
        out[i] = sinf(phase * NELVA_TWO_PI) * osc->amplitude;
        phase += phase_inc;
        if (phase >= 1.0f) phase -= 1.0f;
    }

    osc->phase = phase;
}