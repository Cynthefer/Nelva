/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file device.h
 * @brief ALSA audio device abstraction.
 *
 * Wraps the ALSA PCM output in a clean API. The buffer size is fixed
 * per session (typically 256 frames @ 48 kHz for ~5.3ms latency).
 */

#ifndef NELVA_AUDIO_DEVICE_H
#define NELVA_AUDIO_DEVICE_H

#include "nelva/core/types.h"
#include "nelva/core/result.h"

typedef struct nelva_device nelva_device_t;

/**
 * @brief Open the ALSA device and configure its parameters.
 *
 * @param device_name  ALSA PCM device name (e.g., "default", "hw:0,0").
 *                     Pass NULL for "default".
 * @param sample_rate  Requested sample rate (e.g., 48000).
 * @param buffer_size  Requested period size in frames (e.g., 256).
 * @param out_dev      Pointer to receive the created device.
 * @return NELVA_OK on success.
 */
nelva_result_t nelva_device_open(const char *device_name,
                                 u32 sample_rate,
                                 u32 buffer_size,
                                 nelva_device_t **out_dev);

/**
 * @brief Close and free the device.
 */
void nelva_device_close(nelva_device_t *dev);

/**
 * @brief Get the actual configured period (buffer) size in frames.
 */
u32 nelva_device_get_buffer_size(const nelva_device_t *dev);

/**
 * @brief Get the actual sample rate negotiated with the device.
 */
u32 nelva_device_get_sample_rate(const nelva_device_t *dev);

/* The device calls this callback to fill a stereo block. */
typedef void (*nelva_render_fn)(nelva_f32 *left,
                                nelva_f32 *right,
                                nelva_size_t n_frames,
                                void *user);

/**
 * @brief Start the audio stream, calling `render` every period.
 *
 * The callback runs on a separate real-time thread inside ALSA.
 * It MUST be real-time safe (no malloc, no blocking calls).
 */
nelva_result_t nelva_device_start(nelva_device_t *dev, nelva_render_fn render, void *user);

/**
 * @brief Stop the audio stream.
 */
nelva_result_t nelva_device_stop(nelva_device_t *dev);

#endif /* NELVA_AUDIO_DEVICE_H */