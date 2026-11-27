/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file transport.c
 * @brief Implementation of shared transport state.
 *
 * BPM is stored as an atomic u64 holding the IEEE-754 bit pattern of a
 * double (since C11 atomics don't support double portably across all
 * compilers/targets). We use memcpy for the conversion.
 */

#include "nelva/audio/transport.h"
#include "nelva/core/log.h"

#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>

struct nelva_transport {
    _Atomic bool          playing;
    _Atomic u64           bpm_bits;   /* IEEE-754 bits of a double */
    _Atomic nelva_frame_t position;
    _Atomic u32           sample_rate;
};

nelva_transport_t *nelva_transport_create(void)
{
    nelva_transport_t *t = calloc(1, sizeof(nelva_transport_t));
    if (!t) {
        NELVA_FAIL_NULL(NELVA_ERR_OUT_OF_MEMORY, "Failed to allocate transport");
    }
    atomic_init(&t->playing, false);
    atomic_init(&t->position, 0);
    atomic_init(&t->sample_rate, 48000);

    /* Store 120.0 BPM as default */
    double bpm = 120.0;
    u64 bits;
    memcpy(&bits, &bpm, sizeof(bits));
    atomic_init(&t->bpm_bits, bits);

    return t;
}

void nelva_transport_destroy(nelva_transport_t *t)
{
    free(t);
}

void nelva_transport_set_playing(nelva_transport_t *t, bool playing)
{
    atomic_store_explicit(&t->playing, playing, memory_order_release);
}

bool nelva_transport_is_playing(const nelva_transport_t *t)
{
    return atomic_load_explicit(&t->playing, memory_order_acquire);
}

void nelva_transport_set_bpm(nelva_transport_t *t, double bpm)
{
    if (bpm < 20.0)   bpm = 20.0;
    if (bpm > 999.0)  bpm = 999.0;
    u64 bits;
    memcpy(&bits, &bpm, sizeof(bits));
    atomic_store_explicit(&t->bpm_bits, bits, memory_order_release);
}

double nelva_transport_get_bpm(const nelva_transport_t *t)
{
    u64 bits = atomic_load_explicit(&t->bpm_bits, memory_order_acquire);
    double bpm;
    memcpy(&bpm, &bits, sizeof(bpm));
    return bpm;
}

nelva_frame_t nelva_transport_get_position(const nelva_transport_t *t)
{
    return atomic_load_explicit(&t->position, memory_order_acquire);
}

void nelva_transport_set_position(nelva_transport_t *t, nelva_frame_t frame)
{
    atomic_store_explicit(&t->position, frame, memory_order_release);
}

void nelva_transport_advance(nelva_transport_t *t, nelva_frame_t n_frames)
{
    if (!nelva_transport_is_playing(t)) return;
    atomic_fetch_add_explicit(&t->position, n_frames, memory_order_acq_rel);
}

void nelva_transport_set_sample_rate(nelva_transport_t *t, u32 sample_rate)
{
    atomic_store_explicit(&t->sample_rate, sample_rate, memory_order_release);
}

u32 nelva_transport_get_sample_rate(const nelva_transport_t *t)
{
    return atomic_load_explicit(&t->sample_rate, memory_order_acquire);
}