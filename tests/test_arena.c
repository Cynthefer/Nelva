#include "nelva/core/arena.h"
#include "nelva/core/log.h"
#include <assert.h>
#include <stdio.h>
#include <stdint.h>

int main(void)
{
    nelva_log_init(NELVA_LOG_NONE);

    nelva_arena_t *a = nelva_arena_create(1024, 0);
    assert(a);
    assert(nelva_arena_capacity(a) >= 1024);

    /* 16-byte aligned allocations */
    void *p1 = nelva_arena_alloc(a, 100, 16);
    void *p2 = nelva_arena_alloc(a, 100, 16);
    assert(p1 && p2 && p1 != p2);
    assert(((uintptr_t)p1 % 16) == 0);
    assert(((uintptr_t)p2 % 16) == 0);

    /* Exhaustion */
    void *p3 = nelva_arena_alloc(a, 2000, 16);
    assert(p3 == NULL);

    /* Reset reuses start */
    nelva_arena_reset(a);
    void *p4 = nelva_arena_alloc(a, 100, 16);
    assert(p4 == p1);

    /* Mlock + hugepage flags don't crash */
    nelva_arena_t *b = nelva_arena_create(1 << 20, NELVA_ARENA_HUGEPAGE | NELVA_ARENA_MLOCK);
    assert(b);
    void *q = nelva_arena_alloc(b, 4096, 64);
    assert(q);
    nelva_arena_destroy(b);

    nelva_arena_destroy(a);
    printf("  [OK] arena\n");
    return 0;
}