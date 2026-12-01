/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file mem.h
 * @brief Memory allocation with Linux-specific optimizations.
 *
 * Wraps posix_memalign, madvise(MADV_HUGEPAGE), and mlock to give us:
 *  - cache-aligned allocations
 *  - transparent hugepages for large DSP buffers
 *  - locked pages to prevent swapping of hot audio memory
 */

#ifndef NELVA_CORE_MEM_H
#define NELVA_CORE_MEM_H

#include "nelva/core/types.h"

/**
 * @brief Allocate memory, optionally hugepage-backed and/or locked.
 *
 * @param size      Bytes to allocate (will be page-aligned internally).
 * @param hugepage  If true, request MADV_HUGEPAGE.
 * @param mlock     If true, lock the memory into RAM (requires CAP_IPC_LOCK
 *                  or RLIMIT_MEMLOCK > 0 for RT use).
 * @return Pointer on success, NULL on failure.
 */
void *nelva_mem_alloc(nelva_size_t size, bool hugepage, bool lock_memory);

/**
 * @brief Free memory allocated with nelva_mem_alloc().
 */
void nelva_mem_free(void *ptr, nelva_size_t size, bool was_locked);

/**
 * @brief Advise the kernel that a range is no longer needed.
 *
 * Uses MADV_DONTNEED on Linux; the pages may be reclaimed but remain valid
 * (reads return zero until touched again).
 */
void nelva_mem_release(void *ptr, nelva_size_t size);

/**
 * @brief Advise the kernel that a range will be accessed soon.
 */
void nelva_mem_prefetch(void *ptr, nelva_size_t size);

#endif /* NELVA_CORE_MEM_H */