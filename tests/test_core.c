/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file test_core.c
 * @brief Unit tests for core modules (types, result, memory).
 */

#include "nelva/core/types.h"
#include "nelva/core/result.h"
#include "nelva/core/memory.h"
#include "nelva/core/log.h"

#include <stdio.h>
#include <assert.h>

static void test_types(void)
{
    assert(sizeof(u32) == 4);
    assert(sizeof(nelva_f32) == 4);
    assert(sizeof(nelva_frame_t) == 8);
}

static void test_result(void)
{
    nelva_result_t r = nelva_error_set(NELVA_ERR_IO, "test.c", 42, "Simulated error");
    assert(r == NELVA_ERR_IO);
    
    const nelva_error_t *err = nelva_error_last();
    assert(err->code == NELVA_ERR_IO);
    assert(err->line == 42);
    
    printf("  [OK] Result handling\n");
}

static void test_arena(void)
{
    nelva_arena_t *arena = nelva_arena_create(1024);
    assert(arena != NULL);

    /* Allocate 16-byte aligned blocks */
    void *p1 = nelva_arena_alloc(arena, 100, 16);
    assert(p1 != NULL);
    assert(((uintptr_t)p1 % 16) == 0);

    void *p2 = nelva_arena_alloc(arena, 100, 16);
    assert(p2 != NULL);
    assert(((uintptr_t)p2 % 16) == 0);
    assert(p1 != p2);

    /* Test exhaustion (allocated 200 + padding, so 1024 should fail on a huge request) */
    void *p3 = nelva_arena_alloc(arena, 2048, 16);
    assert(p3 == NULL);

    /* Reset and verify reuse */
    nelva_arena_reset(arena);
    void *p4 = nelva_arena_alloc(arena, 512, 16);
    assert(p4 == p1); /* Should reuse the start of the buffer */

    nelva_arena_destroy(arena);
    printf("  [OK] Arena allocator\n");
}

int main(void)
{
    /* Silence logs during tests unless a test fails */
    nelva_log_init(NELVA_LOG_NONE);

    printf("Running core tests...\n");
    test_types();
    printf("  [OK] Types\n");
    test_result();
    test_arena();

    printf("All core tests passed.\n");
    return 0;
}