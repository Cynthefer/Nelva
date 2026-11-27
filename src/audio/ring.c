/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file ring.c
 * @brief Implementation of the lock-free SPSC ring buffer.
 *
 * Uses C11 atomics with acquire/release semantics. The producer and
 * consumer each own one index (write and read respectively), and read
 * the other side's index atomically. This makes the whole thing
 * wait-free in both directions.
 */

#include "nelva/audio/ring.h"
#include "nelva/core/log.h"

#include <stdlib.h>
#include <string.h>
#include <stdatomic.h>

struct nelva_ring {
    u8          *buffer;
    nelva_size_t capacity;      /* power of 2 */
    nelva_size_t mask;          /* capacity - 1 */
    nelva_size_t elem_size;

    /* Producer writes to head, consumer reads tail */
    _Atomic nelva_size_t head;
    _Atomic nelva_size_t tail;
};

nelva_ring_t *nelva_ring_create(nelva_size_t capacity, nelva_size_t elem_size)
{
    if (capacity == 0 || (capacity & (capacity - 1)) != 0) {
        NELVA_FAIL_NULL(NELVA_ERR_INVALID_ARG, "Ring capacity must be a power of 2");
    }
    if (elem_size == 0) {
        NELVA_FAIL_NULL(NELVA_ERR_INVALID_ARG, "Element size must be > 0");
    }

    nelva_ring_t *ring = malloc(sizeof(nelva_ring_t));
    if (!ring) {
        NELVA_FAIL_NULL(NELVA_ERR_OUT_OF_MEMORY, "Failed to allocate ring struct");
    }

    ring->buffer = calloc(capacity, elem_size);
    if (!ring->buffer) {
        free(ring);
        NELVA_FAIL_NULL(NELVA_ERR_OUT_OF_MEMORY, "Failed to allocate ring buffer");
    }

    ring->capacity  = capacity;
    ring->mask      = capacity - 1;
    ring->elem_size = elem_size;
    atomic_init(&ring->head, 0);
    atomic_init(&ring->tail, 0);

    NELVA_LOG_DEBUG("Ring created: capacity=%zu, elem_size=%zu", capacity, elem_size);
    return ring;
}

void nelva_ring_destroy(nelva_ring_t *ring)
{
    if (!ring) return;
    free(ring->buffer);
    free(ring);
}

nelva_result_t nelva_ring_push(nelva_ring_t *ring, const void *data)
{
    nelva_size_t head = atomic_load_explicit(&ring->head, memory_order_relaxed);
    nelva_size_t tail = atomic_load_explicit(&ring->tail, memory_order_acquire);

    if ((head - tail) >= ring->capacity) {
        return NELVA_ERR_STATE; /* full */
    }

    memcpy(ring->buffer + (head & ring->mask) * ring->elem_size,
           data, ring->elem_size);

    atomic_store_explicit(&ring->head, head + 1, memory_order_release);
    return NELVA_OK;
}

nelva_result_t nelva_ring_pop(nelva_ring_t *ring, void *out)
{
    nelva_size_t tail = atomic_load_explicit(&ring->tail, memory_order_relaxed);
    nelva_size_t head = atomic_load_explicit(&ring->head, memory_order_acquire);

    if (head == tail) {
        return NELVA_ERR_STATE; /* empty */
    }

    memcpy(out, ring->buffer + (tail & ring->mask) * ring->elem_size,
           ring->elem_size);

    atomic_store_explicit(&ring->tail, tail + 1, memory_order_release);
    return NELVA_OK;
}

nelva_size_t nelva_ring_size(const nelva_ring_t *ring)
{
    nelva_size_t head = atomic_load_explicit(&ring->head, memory_order_acquire);
    nelva_size_t tail = atomic_load_explicit(&ring->tail, memory_order_acquire);
    return head - tail;
}