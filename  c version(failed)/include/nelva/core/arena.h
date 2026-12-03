/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file arena.h
 * @brief Bump-pointer arena allocator for zero-fragmentation, RT-safe allocation.
 *
 * The arena is a single large block of memory from which sub-allocations are
 * carved linearly. Freeing is O(1) by resetting the whole arena.
 *
 * @note The arena is NOT thread-safe for concurrent allocation. It is designed
 *       to be owned by a single thread at a time (typically the audio thread).
 *
 * @note Hugepage-backed allocation is available via NELVA_ARENA_HUGEPAGE.
 */

#ifndef NELVA_CORE_ARENA_H
#define NELVA_CORE_ARENA_H

#include "types.h"
#include "result.h"

/** @brief Flags for nelva_arena_create(). */
#define NELVA_ARENA_HUGEPAGE (1u << 0) /**< Request transparent hugepages. */
#define NELVA_ARENA_MLOCK    (1u << 1) /**< Lock into RAM (no swap). */

/** @brief Opaque arena handle. */
typedef struct nelva_arena nelva_arena_t;

/**
 * @brief Create an arena of fixed capacity.
 *
 * @param capacity Total bytes available.
 * @param flags    NELVA_ARENA_HUGEPAGE, NELVA_ARENA_MLOCK, or 0.
 * @return Arena pointer on success, NULL on failure.
 */
nelva_arena_t *nelva_arena_create(nelva_size_t capacity, u32 flags);

/**
 * @brief Destroy the arena and release its memory.
 * @param a Arena to destroy. NULL is a safe no-op.
 */
void nelva_arena_destroy(nelva_arena_t *a);

/**
 * @brief Reset the arena to empty (bump pointer returns to start).
 *
 * Does NOT free the underlying memory. All pointers previously returned
 * become invalid. O(1) operation.
 */
void nelva_arena_reset(nelva_arena_t *a);

/**
 * @brief Allocate aligned memory from the arena.
 *
 * @param a         Arena to allocate from.
 * @param size      Bytes requested (must be > 0).
 * @param alignment Alignment in bytes; must be a power of 2 (0 defaults to 1).
 * @return Pointer to the block, or NULL if the arena is exhausted.
 */
void *nelva_arena_alloc(nelva_arena_t *a, nelva_size_t size, nelva_size_t alignment);

/**
 * @brief Total bytes remaining in the arena.
 */
nelva_size_t nelva_arena_remaining(const nelva_arena_t *a);

/**
 * @brief Total capacity of the arena in bytes.
 */
nelva_size_t nelva_arena_capacity(const nelva_arena_t *a);

#endif /* NELVA_CORE_ARENA_H */