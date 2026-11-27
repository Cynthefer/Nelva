/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file time.c
 * @brief Implementation of monotonic clock wrappers.
 */

#include "nelva/core/time.h"

#include <time.h>
#include <errno.h>

u64 nelva_time_now_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ((u64)ts.tv_sec * 1000000ULL) + ((u64)ts.tv_nsec / 1000ULL);
}

u64 nelva_time_now_ms(void)
{
    return nelva_time_now_us() / 1000ULL;
}

void nelva_time_sleep_ms(u32 ms)
{
    struct timespec req;
    req.tv_sec  = ms / 1000;
    req.tv_nsec = (ms % 1000) * 1000000L;

    struct timespec rem;
    /* Handle EINTR: if interrupted by a signal, sleep for the remainder */
    while (nanosleep(&req, &rem) == -1 && errno == EINTR) {
        req = rem;
    }
}