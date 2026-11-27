/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file log.c
 * @brief Implementation of the logging system.
 * 
 * Uses C11 atomics for the log level to allow thread-safe runtime changes.
 */

#include "nelva/core/log.h"

#include <stdio.h>
#include <stdarg.h>
#include <stdatomic.h>

/**
 * @brief Global atomic log level.
 * 
 * Stored as `int` instead of the enum type to prevent C compiler 
 * warnings regarding signedness when comparing with `atomic_load`.
 */
static atomic_int g_log_level = NELVA_LOG_INFO;

void nelva_log_init(nelva_log_level_t level)
{
    atomic_store(&g_log_level, (int)level);
}

void nelva_log_set_level(nelva_log_level_t level)
{
    atomic_store(&g_log_level, (int)level);
}

nelva_log_level_t nelva_log_get_level(void)
{
    return (nelva_log_level_t)atomic_load(&g_log_level);
}

void nelva_log_write(nelva_log_level_t level, const char *file, int line, const char *fmt, ...)
{
    /* Fast path: drop if level is too low. 
     * Cast to int to prevent -Wsign-compare warnings. */
    int current_level = atomic_load(&g_log_level);
    if ((int)level < current_level || level == NELVA_LOG_NONE) {
        return;
    }

    /* Map level to a fixed-width prefix */
    const char *prefix = "TRACE";
    switch (level) {
        case NELVA_LOG_TRACE: prefix = "TRACE"; break;
        case NELVA_LOG_DEBUG: prefix = "DEBUG"; break;
        case NELVA_LOG_INFO:  prefix = "INFO "; break;
        case NELVA_LOG_WARN:  prefix = "WARN "; break;
        case NELVA_LOG_ERROR: prefix = "ERROR"; break;
        default:              prefix = "UNKWN"; break;
    }

    /* Strip directories from file path to keep output clean */
    const char *basename = file;
    const char *p = file;
    while (*p) {
        if (*p == '/' || *p == '\\') {
            basename = p + 1;
        }
        p++;
    }

    /* Output to stderr with file and line info */
    fprintf(stderr, "[%s] %s:%d: ", prefix, basename, line);

    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);

    fprintf(stderr, "\n");
}