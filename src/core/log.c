/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#include "nelva/core/log.h"

#include <stdio.h>
#include <stdarg.h>
#include <stdatomic.h>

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

void nelva_log_write(nelva_log_level_t level,
                     const char *file, int line,
                     const char *fmt, ...)
{
    int current = atomic_load_explicit(&g_log_level, memory_order_relaxed);
    if ((int)level < current || level == NELVA_LOG_NONE) return;

    const char *prefix;
    switch (level) {
        case NELVA_LOG_TRACE: prefix = "TRACE"; break;
        case NELVA_LOG_DEBUG: prefix = "DEBUG"; break;
        case NELVA_LOG_INFO:  prefix = "INFO "; break;
        case NELVA_LOG_WARN:  prefix = "WARN "; break;
        case NELVA_LOG_ERROR: prefix = "ERROR"; break;
        default:              prefix = "UNKWN"; break;
    }

    /* Strip directory from path */
    const char *base = file;
    for (const char *p = file; *p; p++) {
        if (*p == '/' || *p == '\\') base = p + 1;
    }

    fprintf(stderr, "[%s] %s:%d: ", prefix, base, line);
    va_list args;
    va_start(args, fmt);
    vfprintf(stderr, fmt, args);
    va_end(args);
    fputc('\n', stderr);
}