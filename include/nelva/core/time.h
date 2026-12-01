/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file time.h
 * @brief Monotonic clock and frame pacing helpers.
 *
 * All timing in Nelva uses CLOCK_MONOTONIC to prevent wall-clock jumps
 * (NTP, daylight saving) from breaking audio sync.
 */

#ifndef NELVA_CORE_TIME_H
#define NELVA_CORE_TIME_H

#include "nelva/core/types.h"

/**
 * @brief Current monotonic time in microseconds.
 */
u64 nelva_time_now_us(void);

/**
 * @brief Current monotonic time in milliseconds.
 */
u64 nelva_time_now_ms(void);

/**
 * @brief Sleep for the given number of microseconds.
 *
 * Handles EINTR automatically. Safe to call from any non-RT thread.
 *
 * @param us Microseconds to sleep.
 */
void nelva_time_sleep_us(u64 us);

/**
 * @brief Sleep for the given number of milliseconds.
 */
void nelva_time_sleep_ms(u32 ms);

/**
 * @brief Busy-wait (tight spin) until the given deadline.
 *
 * For the last ~50 µs of frame pacing, a spin is more precise than nanosleep.
 *
 * @param target_us Absolute deadline in monotonic microseconds.
 */
void nelva_time_spin_until(u64 target_us);

#endif /* NELVA_CORE_TIME_H */