/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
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

void nelva_time_sleep_us(u64 us)
{
    struct timespec req;
    req.tv_sec  = (time_t)(us / 1000000ULL);
    req.tv_nsec = (long)((us % 1000000ULL) * 1000ULL);

    struct timespec rem;
    while (nanosleep(&req, &rem) == -1 && errno == EINTR) {
        req = rem;
    }
}

void nelva_time_sleep_ms(u32 ms)
{
    nelva_time_sleep_us((u64)ms * 1000ULL);
}

void nelva_time_spin_until(u64 target_us)
{
    while (nelva_time_now_us() < target_us) {
        __builtin_ia32_pause();
    }
}