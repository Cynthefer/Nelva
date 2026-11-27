/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file memory.c
 * @brief Implementation of the arena allocator.
 * 
 * The arena allocator is a simple bump-pointer allocator. It provides 
 * extremely fast, lock-free memory allocation, which is critical for 
 * real-time audio processing.
 */

#include "nelva/core/memory.h"
#include "nelva/core/log.h"

#include <stdlib.h>
#include <string.h>

/**
 * @brief Internal representation of the arena.
 */
struct nelva_arena {
    u8           *buffer;       /**< The raw memory block. */
    nelva_size_t  capacity;     /**< Total size of the buffer in bytes. */
    nelva_size_t  offset;       /**< Current allocation offset (bump pointer). */
};

nelva_arena_t *nelva_arena_create(nelva_size_t capacity_bytes)
{
    if (capacity_bytes == 0) {
        NELVA_FAIL_NULL(NELVA_ERR_INVALID_ARG, "Arena capacity must be > 0");
    }

    nelva_arena_t *arena = malloc(sizeof(nelva_arena_t));
    if (!arena) {
        NELVA_FAIL_NULL(NELVA_ERR_OUT_OF_MEMORY, "Failed to allocate arena struct");
    }

    arena->buffer = malloc(capacity_bytes);
    if (!arena->buffer) {
        free(arena);
        NELVA_FAIL_NULL(NELVA_ERR_OUT_OF_MEMORY, "Failed to allocate arena buffer");
    }

    arena->capacity = capacity_bytes;
    arena->offset = 0;

    NELVA_LOG_DEBUG("Arena created with capacity %zu bytes", capacity_bytes);
    return arena;
}

void nelva_arena_destroy(nelva_arena_t *arena)
{
    if (!arena) return;
    free(arena->buffer);
    free(arena);
}

void nelva_arena_reset(nelva_arena_t *arena)
{
    if (arena) {
        arena->offset = 0;
    }
}

void *nelva_arena_alloc(nelva_arena_t *arena, nelva_size_t size, nelva_size_t alignment)
{
    if (!arena || size == 0) return NULL;
    
    /* Ensure alignment is a power of 2 (or 0, which we default to 1) */
    if (alignment == 0) alignment = 1;
    if ((alignment & (alignment - 1)) != 0) {
        NELVA_LOG_ERROR("Arena alignment %zu is not a power of 2", alignment);
        return NULL;
    }

    /* Calculate aligned offset */
    nelva_size_t current = arena->offset;
    nelva_size_t padding = (alignment - (current % alignment)) % alignment;
    nelva_size_t aligned_offset = current + padding;

    /* Check for overflow / exhaustion */
    if (aligned_offset > arena->capacity || size > (arena->capacity - aligned_offset)) {
        NELVA_LOG_ERROR("Arena out of memory (requested %zu, available %zu)", 
                        size, arena->capacity - aligned_offset);
        return NULL;
    }

    void *ptr = arena->buffer + aligned_offset;
    arena->offset = aligned_offset + size;

    return ptr;
}