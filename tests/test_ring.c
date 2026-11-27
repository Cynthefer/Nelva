/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#include "nelva/audio/ring.h"
#include "nelva/core/log.h"

#include <pthread.h>
#include <stdio.h>
#include <assert.h>

#define N_ITEMS 100000
#define CAP     1024

static void *producer(void *arg)
{
    nelva_ring_t *r = arg;
    for (u32 i = 0; i < N_ITEMS; i++) {
        while (nelva_ring_push(r, &i) != NELVA_OK) {
            /* spin until space */
        }
    }
    return NULL;
}

static void *consumer(void *arg)
{
    nelva_ring_t *r = arg;
    for (u32 i = 0; i < N_ITEMS; i++) {
        u32 v;
        while (nelva_ring_pop(r, &v) != NELVA_OK) {
            /* spin until data */
        }
        assert(v == i);
    }
    return NULL;
}

int main(void)
{
    nelva_log_init(NELVA_LOG_NONE);

    nelva_ring_t *r = nelva_ring_create(CAP, sizeof(u32));
    assert(r);

    pthread_t p, c;
    pthread_create(&p, NULL, producer, r);
    pthread_create(&c, NULL, consumer, r);
    pthread_join(p, NULL);
    pthread_join(c, NULL);

    assert(nelva_ring_size(r) == 0);

    nelva_ring_destroy(r);
    printf("  [OK] Ring buffer SPSC (%d items)\n", N_ITEMS);
    return 0;
}