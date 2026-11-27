/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file ring.h
 * @brief Lock-free Single-Producer Single-Consumer (SPSC) ring buffer.
 *
 * This is the only safe way to communicate between the UI thread and
 * the real-time audio thread. Never use mutexes in the audio callback.
 *
 * @warning Only ONE producer and ONE consumer may access a ring buffer
 *          at a time. If you need multiple producers, use one ring per
 *          producer or a different data structure.
 */

#ifndef NELVA_AUDIO_RING_H
#define NELVA_AUDIO_RING_H

#include "nelva/core/types.h"
#include "nelva/core/result.h"

/**
 * @brief Opaque SPSC ring buffer.
 */
typedef struct nelva_ring nelva_ring_t;

/**
 * @brief Create a ring buffer for a fixed element size.
 *
 * @param capacity    Number of elements (must be a power of 2).
 * @param elem_size   Size of each element in bytes.
 * @return A new ring buffer, or NULL on failure.
 */
nelva_ring_t *nelva_ring_create(nelva_size_t capacity, nelva_size_t elem_size);

/**
 * @brief Free the ring buffer. Never call from the audio thread.
 */
void nelva_ring_destroy(nelva_ring_t *ring);

/**
 * @brief Try to push an element (producer side).
 *
 * @param ring   The ring buffer.
 * @param data   Pointer to the element to copy in.
 * @return NELVA_OK on success, NELVA_ERR_STATE if the ring is full.
 */
nelva_result_t nelva_ring_push(nelva_ring_t *ring, const void *data);

/**
 * @brief Try to pop an element (consumer side).
 *
 * @param ring   The ring buffer.
 * @param out    Pointer to write the element into.
 * @return NELVA_OK on success, NELVA_ERR_STATE if the ring is empty.
 */
nelva_result_t nelva_ring_pop(nelva_ring_t *ring, void *out);

/**
 * @brief Number of elements currently in the ring.
 */
nelva_size_t nelva_ring_size(const nelva_ring_t *ring);

#endif /* NELVA_AUDIO_RING_H */