/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file memory.h
 * @brief Arena memory allocator for real-time safe operations.
 * 
 * Nelva uses an arena (or bump) allocator to avoid fragmentation 
 * and `malloc()` calls during audio processing. Allocate a large 
 * block upfront (on the main thread), then dispatch sub-allocations 
 * from the arena on the audio thread without locks.
 * 
 * @warning The arena is **not thread-safe** for simultaneous allocation. 
 *          It is designed to be owned by a single thread (usually the 
 *          audio thread) at any given time.
 */

#ifndef NELVA_CORE_MEMORY_H
#define NELVA_CORE_MEMORY_H

#include "nelva/core/types.h"
#include "nelva/core/result.h"

/**
 * @brief An opaque arena allocator.
 * 
 * The internal structure is hidden to enforce the use of the 
 * provided API and prevent external modification of the bump pointer.
 */
typedef struct nelva_arena nelva_arena_t;

/**
 * @brief Create a new arena with a fixed capacity.
 * 
 * This calls `malloc()` internally and should be called 
 * from the main thread, *not* the audio thread. Once created, 
 * the memory remains valid until @ref nelva_arena_destroy is called.
 * 
 * @param capacity_bytes The total size of the arena in bytes.
 * @return A pointer to the arena, or NULL on failure (check @ref nelva_error_last).
 */
nelva_arena_t *nelva_arena_create(nelva_size_t capacity_bytes);

/**
 * @brief Destroy the arena and free all memory.
 * 
 * This frees both the internal struct and the underlying buffer. 
 * Do not call this from the audio thread. After this call, the 
 * arena pointer is invalid.
 * 
 * @param arena The arena to destroy. Passing NULL is a safe no-op.
 */
void nelva_arena_destroy(nelva_arena_t *arena);

/**
 * @brief Reset the arena to empty.
 * 
 * This does not free the memory back to the OS; it simply resets 
 * the internal pointer so the memory can be reused. This is 
 * extremely fast and real-time safe. All pointers previously 
 * returned by @ref nelva_arena_alloc become invalid.
 * 
 * @param arena The arena to reset. Passing NULL is a safe no-op.
 */
void nelva_arena_reset(nelva_arena_t *arena);

/**
 * @brief Allocate memory from the arena.
 * 
 * This function is real-time safe (no `malloc`, no locks). 
 * It simply bumps a pointer forward. If the arena is full, it 
 * returns NULL.
 * 
 * @param arena The arena to allocate from.
 * @param size  The number of bytes requested. Must be > 0.
 * @param alignment The required alignment (e.g., 16 for SIMD). Must be a power of 2.
 *                  Passing 0 defaults to 1-byte alignment.
 * @return A pointer to the allocated block, or NULL if out of space or invalid arguments.
 */
void *nelva_arena_alloc(nelva_arena_t *arena, nelva_size_t size, nelva_size_t alignment);

#endif /* NELVA_CORE_MEMORY_H */