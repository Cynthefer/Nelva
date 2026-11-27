/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file engine.c
 * @brief Implementation of the top-level audio engine.
 * 
 * The engine owns the ALSA device, the transport state, and the 
 * currently loaded audio sample. It provides the real-time render 
 * callback that pulls data from the sample and pushes it to the hardware.
 */

#include "nelva/audio/engine.h"
#include "nelva/audio/device.h"
#include "nelva/audio/transport.h"
#include "nelva/io/wav.h"
#include "nelva/core/log.h"

#include <stdlib.h>
#include <stdatomic.h>
#include <string.h>

/**
 * @brief Internal representation of the audio engine.
 */
struct nelva_engine {
    nelva_device_t       *device;       /**< The ALSA device. */
    nelva_transport_t    *transport;    /**< Shared transport state. */
    
    nelva_sample_t        wav;          /**< Currently loaded audio data. */
    _Atomic nelva_frame_t wav_playhead; /**< Current playback position in the WAV. */
};

/**
 * @brief Real-time audio render callback.
 * 
 * This function is called by the ALSA thread. It MUST be real-time safe.
 * No malloc, no locks, no syscalls, no logging.
 */
static void engine_render(nelva_f32 *left, nelva_f32 *right,
                          nelva_size_t n_frames, void *user)
{
    nelva_engine_t *eng = user;

    /* Only play if transport is rolling AND we have a sample loaded */
    if (nelva_transport_is_playing(eng->transport) && eng->wav.data) {
        nelva_frame_t head = atomic_load_explicit(&eng->wav_playhead, memory_order_relaxed);
        
        for (nelva_size_t i = 0; i < n_frames; i++) {
            if (head >= eng->wav.frames) {
                /* Reached the end of the sample: output silence for the rest of the block */
                left[i]  = 0.0f;
                right[i] = 0.0f;
                continue;
            }

            if (eng->wav.channels == 1) {
                /* Mono to stereo */
                left[i]  = eng->wav.data[head];
                right[i] = eng->wav.data[head];
            } else {
                /* Stereo */
                left[i]  = eng->wav.data[head * 2 + 0];
                right[i] = eng->wav.data[head * 2 + 1];
            }
            head++;
        }
        
        atomic_store_explicit(&eng->wav_playhead, head, memory_order_relaxed);
        nelva_transport_advance(eng->transport, n_frames);
    } else {
        /* Transport stopped or no sample loaded: output silence */
        for (nelva_size_t i = 0; i < n_frames; i++) {
            left[i]  = 0.0f;
            right[i] = 0.0f;
        }
    }
}

nelva_result_t nelva_engine_create(u32 sample_rate, u32 buffer_size,
                                   nelva_engine_t **out_engine)
{
    if (!out_engine) {
        NELVA_FAIL(NELVA_ERR_INVALID_ARG, "out_engine is NULL");
    }

    nelva_engine_t *eng = calloc(1, sizeof(nelva_engine_t));
    if (!eng) {
        NELVA_FAIL(NELVA_ERR_OUT_OF_MEMORY, "Failed to allocate engine");
    }

    /* Initialize transport */
    eng->transport = nelva_transport_create();
    if (!eng->transport) {
        free(eng);
        NELVA_FAIL(NELVA_ERR_OUT_OF_MEMORY, "Failed to create transport");
    }
    nelva_transport_set_sample_rate(eng->transport, sample_rate);

    /* Initialize playhead */
    atomic_init(&eng->wav_playhead, 0);

    /* Open ALSA device */
    nelva_result_t r = nelva_device_open(NULL, sample_rate, buffer_size, &eng->device);
    if (r != NELVA_OK) {
        nelva_transport_destroy(eng->transport);
        free(eng);
        return r;
    }

    /* The device might negotiate a different sample rate. Update transport. */
    sample_rate = nelva_device_get_sample_rate(eng->device);
    nelva_transport_set_sample_rate(eng->transport, sample_rate);

    /* Start the audio thread */
    r = nelva_device_start(eng->device, engine_render, eng);
    if (r != NELVA_OK) {
        nelva_device_close(eng->device);
        nelva_transport_destroy(eng->transport);
        free(eng);
        return r;
    }

    NELVA_LOG_INFO("Audio engine started at %u Hz, %u frames/period",
                   sample_rate, nelva_device_get_buffer_size(eng->device));

    *out_engine = eng;
    return NELVA_OK;
}

void nelva_engine_destroy(nelva_engine_t *engine)
{
    if (!engine) return;

    /* Stop the device first to prevent the render callback from 
     * accessing the sample while we free it. */
    if (engine->device) {
        nelva_device_stop(engine->device);
        nelva_device_close(engine->device);
    }

    /* Clean up sample data */
    nelva_sample_destroy(&engine->wav);

    /* Clean up transport */
    if (engine->transport) {
        nelva_transport_destroy(engine->transport);
    }

    free(engine);
}

nelva_result_t nelva_engine_load_wav(nelva_engine_t *engine, const char *path)
{
    if (!engine || !path) {
        NELVA_FAIL(NELVA_ERR_INVALID_ARG, "engine or path is NULL");
    }

    /* Pause playback while swapping buffers to avoid race conditions */
    bool was_playing = nelva_transport_is_playing(engine->transport);
    nelva_transport_set_playing(engine->transport, false);

    /* Clear out the old sample */
    nelva_sample_destroy(&engine->wav);

    /* Load the new sample */
    nelva_result_t r = nelva_wav_load(path, &engine->wav);
    
    /* Reset the playhead to the start of the new file */
    atomic_store_explicit(&engine->wav_playhead, 0, memory_order_release);
    
    /* Reset the transport position */
    nelva_transport_set_position(engine->transport, 0);

    if (r != NELVA_OK) {
        NELVA_LOG_ERROR("Failed to load WAV into engine");
        return r;
    }

    /* Resume playback if it was previously playing */
    if (was_playing) {
        nelva_transport_set_playing(engine->transport, true);
    }

    return NELVA_OK;
}

void nelva_engine_unload_wav(nelva_engine_t *engine)
{
    if (!engine) return;

    /* Stop playback safely */
    nelva_transport_set_playing(engine->transport, false);
    
    /* Free sample */
    nelva_sample_destroy(&engine->wav);
    
    /* Reset playhead */
    atomic_store_explicit(&engine->wav_playhead, 0, memory_order_release);
}

nelva_transport_t *nelva_engine_transport(nelva_engine_t *engine)
{
    return engine ? engine->transport : NULL;
}