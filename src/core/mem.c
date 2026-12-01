/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/* _GNU_SOURCE MUST be defined before any system headers 
 * to unlock MADV_HUGEPAGE and other Linux-specific mmap flags. */
#define _GNU_SOURCE

#include "nelva/core/mem.h"
#include "nelva/core/log.h"

#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <sys/mman.h>
#include <unistd.h>

void *nelva_mem_alloc(nelva_size_t size, bool hugepage, bool lock_memory)
{
    if (size == 0) return NULL;

    /* Round up to page size */
    long page = sysconf(_SC_PAGESIZE);
    if (page <= 0) page = 4096;
    nelva_size_t aligned = (size + (nelva_size_t)page - 1) & ~((nelva_size_t)page - 1);

    void *ptr = NULL;
    if (posix_memalign(&ptr, NELVA_CACHELINE, aligned) != 0) {
        NELVA_LOG_ERROR("posix_memalign failed for %zu bytes", aligned);
        return NULL;
    }
    memset(ptr, 0, aligned);

    if (hugepage) {
        if (madvise(ptr, aligned, MADV_HUGEPAGE) != 0) {
            NELVA_LOG_WARN("MADV_HUGEPAGE failed: %s", strerror(errno));
        }
    }

    if (lock_memory) {
        /* Calls the system mlock(), not the parameter */
        if (mlock(ptr, aligned) != 0) {
            NELVA_LOG_WARN("mlock failed for %zu bytes: %s (RAISE RLIMIT_MEMLOCK)",
                           aligned, strerror(errno));
        }
    }

    return ptr;
}

void nelva_mem_free(void *ptr, nelva_size_t size, bool was_locked)
{
    if (!ptr) return;
    if (was_locked) munlock(ptr, size);
    free(ptr);
}

void nelva_mem_release(void *ptr, nelva_size_t size)
{
    if (ptr && size) madvise(ptr, size, MADV_DONTNEED);
}

void nelva_mem_prefetch(void *ptr, nelva_size_t size)
{
    if (ptr && size) madvise(ptr, size, MADV_WILLNEED);
}