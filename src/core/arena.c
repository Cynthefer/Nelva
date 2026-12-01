/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#include "nelva/core/arena.h"
#include "nelva/core/mem.h"
#include "nelva/core/log.h"

#include <stdlib.h>

struct nelva_arena {
    u8           *base;
    nelva_size_t  capacity;
    nelva_size_t  offset;
    u32           flags;
};

nelva_arena_t *nelva_arena_create(nelva_size_t capacity, u32 flags)
{
    if (capacity == 0) {
        NELVA_FAIL_NULL(NELVA_ERR_INVALID_ARG, "Arena capacity must be > 0");
    }

    nelva_arena_t *a = calloc(1, sizeof(*a));
    if (!a) NELVA_FAIL_NULL(NELVA_ERR_NOMEM, "Failed to alloc arena struct");

    a->base = nelva_mem_alloc(capacity,
                              (flags & NELVA_ARENA_HUGEPAGE) != 0,
                              (flags & NELVA_ARENA_MLOCK)    != 0);
    if (!a->base) {
        free(a);
        NELVA_FAIL_NULL(NELVA_ERR_NOMEM, "Failed to alloc arena backing memory");
    }

    a->capacity = capacity;
    a->offset   = 0;
    a->flags    = flags;

    NELVA_LOG_DEBUG("Arena created: %zu bytes, flags=0x%x", capacity, flags);
    return a;
}

void nelva_arena_destroy(nelva_arena_t *a)
{
    if (!a) return;
    nelva_mem_free(a->base, a->capacity, (a->flags & NELVA_ARENA_MLOCK) != 0);
    free(a);
}

void nelva_arena_reset(nelva_arena_t *a)
{
    if (a) a->offset = 0;
}

void *nelva_arena_alloc(nelva_arena_t *a, nelva_size_t size, nelva_size_t alignment)
{
    if (!a || size == 0) return NULL;
    if (alignment == 0) alignment = 1;
    if ((alignment & (alignment - 1)) != 0) {
        NELVA_LOG_ERROR("Arena alignment %zu is not a power of 2", alignment);
        return NULL;
    }

    nelva_size_t aligned = (a->offset + alignment - 1) & ~(alignment - 1);
    if (aligned > a->capacity || size > a->capacity - aligned) {
        NELVA_LOG_ERROR("Arena exhausted (need %zu, have %zu)",
                        size, a->capacity - a->offset);
        return NULL;
    }

    void *ptr = a->base + aligned;
    a->offset = aligned + size;
    return ptr;
}

nelva_size_t nelva_arena_remaining(const nelva_arena_t *a)
{
    return a ? a->capacity - a->offset : 0;
}

nelva_size_t nelva_arena_capacity(const nelva_arena_t *a)
{
    return a ? a->capacity : 0;
}