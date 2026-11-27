/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file transport.h
 * @brief Shared transport state (play/stop/BPM/position).
 *
 * All fields are atomic. The UI thread writes (e.g., toggles play),
 * the audio thread reads and advances the position.
 */

#ifndef NELVA_AUDIO_TRANSPORT_H
#define NELVA_AUDIO_TRANSPORT_H

#include "nelva/core/types.h"
#include "nelva/core/result.h"

/**
 * @brief Opaque transport state.
 */
typedef struct nelva_transport nelva_transport_t;

nelva_transport_t *nelva_transport_create(void);
void               nelva_transport_destroy(nelva_transport_t *t);

/* --- UI-thread callable --- */
void  nelva_transport_set_playing(nelva_transport_t *t, bool playing);
bool  nelva_transport_is_playing(const nelva_transport_t *t);

void  nelva_transport_set_bpm(nelva_transport_t *t, double bpm);
double nelva_transport_get_bpm(const nelva_transport_t *t);

nelva_frame_t nelva_transport_get_position(const nelva_transport_t *t);
void          nelva_transport_set_position(nelva_transport_t *t, nelva_frame_t frame);

/* --- Audio-thread callable --- */
/**
 * @brief Advance the transport position by n frames (called from audio thread).
 */
void nelva_transport_advance(nelva_transport_t *t, nelva_frame_t n_frames);

/**
 * @brief Set the sample rate (called once at init from main thread).
 */
void nelva_transport_set_sample_rate(nelva_transport_t *t, u32 sample_rate);
u32  nelva_transport_get_sample_rate(const nelva_transport_t *t);

#endif /* NELVA_AUDIO_TRANSPORT_H */