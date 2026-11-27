/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file time.h
 * @brief High-resolution time utilities.
 * 
 * These functions wrap `clock_gettime()` using `CLOCK_MONOTONIC` 
 * to provide stable, non-drifting time measurements. This is 
 * critical for the transport (BPM timing) and for calculating 
 * audio thread CPU load.
 */

#ifndef NELVA_CORE_TIME_H
#define NELVA_CORE_TIME_H

#include "nelva/core/types.h"

/**
 * @brief Get the current time in microseconds.
 * 
 * @return The monotonic time in microseconds (us).
 */
u64 nelva_time_now_us(void);

/**
 * @brief Get the current time in milliseconds.
 * 
 * @return The monotonic time in milliseconds (ms).
 */
u64 nelva_time_now_ms(void);

/**
 * @brief Sleep for a given number of milliseconds.
 * 
 * This is a wrapper around `nanosleep()` that handles interruptions 
 * (EINTR) automatically.
 * 
 * @param ms The number of milliseconds to sleep.
 */
void nelva_time_sleep_ms(u32 ms);

#endif /* NELVA_CORE_TIME_H */