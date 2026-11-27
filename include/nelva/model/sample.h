/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file sample.h
 * @brief In-memory audio sample buffer.
 */

#ifndef NELVA_MODEL_SAMPLE_H
#define NELVA_MODEL_SAMPLE_H

#include "nelva/core/types.h"

/**
 * @brief A block of mono or stereo audio in 32-bit float format.
 */
typedef struct {
    nelva_f32   *data;          /**< Interleaved L/R samples (L0,R0,L1,R1...). */
    nelva_size_t frames;        /**< Number of frames (samples per channel). */
    u32          channels;      /**< 1 = mono, 2 = stereo. */
    u32          sample_rate;   /**< Native sample rate (e.g., 44100). */
} nelva_sample_t;

/**
 * @brief Free the sample's internal buffer and zero the struct.
 */
void nelva_sample_destroy(nelva_sample_t *s);

#endif /* NELVA_MODEL_SAMPLE_H */