/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file engine.h
 * @brief Top-level audio engine.
 *
 * Owns the device, transport, and (in 0.0.1) a single test oscillator.
 * The engine is the only object the UI needs to talk to.
 */

#ifndef NELVA_AUDIO_ENGINE_H
#define NELVA_AUDIO_ENGINE_H

#include "nelva/core/types.h"
#include "nelva/core/result.h"
#include "nelva/audio/transport.h"

typedef struct nelva_engine nelva_engine_t;

/**
 * @brief Create and start the audio engine.
 *
 * @param sample_rate  Desired sample rate (e.g., 48000).
 * @param buffer_size  Desired period size (e.g., 256).
 * @param out_engine   Receives the engine pointer.
 */
nelva_result_t nelva_engine_create(u32 sample_rate, u32 buffer_size,
                                   nelva_engine_t **out_engine);

/**
 * @brief Stop and destroy the engine.
 */
void nelva_engine_destroy(nelva_engine_t *engine);

/**
 * @brief Access the transport (play/stop/BPM). Safe from UI thread.
 */
nelva_transport_t *nelva_engine_transport(nelva_engine_t *engine);

/**
 * @brief Load a WAV file into the engine for playback.
 */
nelva_result_t nelva_engine_load_wav(nelva_engine_t *engine, const char *path);

/**
 * @brief Unload the current WAV.
 */
void nelva_engine_unload_wav(nelva_engine_t *engine);

#endif /* NELVA_AUDIO_ENGINE_H */