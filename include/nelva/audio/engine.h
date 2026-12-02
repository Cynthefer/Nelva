/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file engine.h
 * @brief Audio engine abstraction and lifecycle management.
 * 
 * This header defines the interface for the real-time audio backend
 * (currently PipeWire). It manages the connection to the audio server,
 * the creation of the output stream, and the processing callback.
 * 
 * The audio engine operates independently of the UI. Communication
 * from the UI to the audio thread is strictly unidirectional and
 * lock-free, handled via a command ring buffer and an atomic transport
 * state.
 */

#ifndef NELVA_AUDIO_ENGINE_H
#define NELVA_AUDIO_ENGINE_H

#include "nelva/core/types.h"
#include "nelva/audio/transport.h"
#include "nelva/audio/ring.h"

/**
 * @brief Opaque audio engine context.
 * 
 * This struct contains the PipeWire stream, the main loop, and the
 * pointers to the shared transport and command queue. The internal
 * layout is hidden to prevent external modification.
 */
struct pw_data;

/**
 * @brief Opaque PipeWire main loop.
 */
struct pw_main_loop;

/**
 * @brief Start the audio engine and establish the connection.
 * 
 * This function initializes PipeWire, creates a playback stream
 * configured for 32-bit float stereo at 48kHz, and connects it to
 * the default audio sink.
 * 
 * @param transport Pointer to the shared transport state. The engine
 *                  will read from this to determine if it should play
 *                  audio or output silence.
 * @param cmd_ring  Pointer to the SPSC ring buffer. The engine will
 *                  pop commands (Play/Stop/Seek) from this queue on
 *                  every audio callback to update the transport state.
 * @return A pointer to the initialized `pw_data` context, or NULL on failure.
 *         The caller must ensure `transport` and `cmd_ring` remain valid
 *         for the lifetime of the engine.
 */
struct pw_data *nelva_audio_start(nelva_transport_t *transport, nelva_ring_t *cmd_ring);

/**
 * @brief Get the underlying PipeWire main loop.
 * 
 * The audio engine requires its own event loop to process stream events
 * and execute the real-time render callback. Because this loop blocks
 * indefinitely, it must be run on a dedicated background thread.
 * 
 * @param d The audio engine context.
 * @return The PipeWire main loop, suitable for passing to `pw_main_loop_run()`.
 */
struct pw_main_loop *pw_data_get_loop(struct pw_data *d);

#endif /* NELVA_AUDIO_ENGINE_H */