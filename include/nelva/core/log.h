/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file log.h
 * @brief Thread-safe, level-filtered logging.
 *
 * The log level is stored atomically, so it can be changed at runtime from
 * the UI thread without touching the audio thread.
 *
 * @warning Do not log from the audio callback. `fprintf` may acquire locks
 *          internally and can cause audio dropouts. Use it only from the
 *          main thread or a dedicated non-RT worker.
 */

#ifndef NELVA_CORE_LOG_H
#define NELVA_CORE_LOG_H

#include "nelva/core/types.h"

/** @brief Log severity levels. */
typedef enum {
    NELVA_LOG_TRACE = 0, /**< Extremely detailed tracing. */
    NELVA_LOG_DEBUG = 1, /**< Debugging information. */
    NELVA_LOG_INFO  = 2, /**< General informational messages. */
    NELVA_LOG_WARN  = 3, /**< Recoverable issues. */
    NELVA_LOG_ERROR = 4, /**< Failures. */
    NELVA_LOG_NONE  = 5  /**< Suppress all output. */
} nelva_log_level_t;

/**
 * @brief Initialize logging with a default level.
 * @param level Initial maximum level to emit.
 */
void nelva_log_init(nelva_log_level_t level);

/**
 * @brief Set the current log level (thread-safe).
 */
void nelva_log_set_level(nelva_log_level_t level);

/**
 * @brief Get the current log level.
 */
nelva_log_level_t nelva_log_get_level(void);

/**
 * @brief Emit a log message. Use macros below instead of calling directly.
 * @param level Severity.
 * @param file  Source file (__FILE__).
 * @param line  Source line (__LINE__).
 * @param fmt   printf-style format.
 * @param ...   Variadic args.
 */
void nelva_log_write(nelva_log_level_t level,
                     const char *file, int line,
                     const char *fmt, ...)
    __attribute__((format(printf, 4, 5)));

/** @brief Log at TRACE level. */
#define NELVA_LOG_TRACE(...) nelva_log_write(NELVA_LOG_TRACE, __FILE__, __LINE__, __VA_ARGS__)
/** @brief Log at DEBUG level. */
#define NELVA_LOG_DEBUG(...) nelva_log_write(NELVA_LOG_DEBUG, __FILE__, __LINE__, __VA_ARGS__)
/** @brief Log at INFO level. */
#define NELVA_LOG_INFO(...)  nelva_log_write(NELVA_LOG_INFO,  __FILE__, __LINE__, __VA_ARGS__)
/** @brief Log at WARN level. */
#define NELVA_LOG_WARN(...)  nelva_log_write(NELVA_LOG_WARN,  __FILE__, __LINE__, __VA_ARGS__)
/** @brief Log at ERROR level. */
#define NELVA_LOG_ERROR(...) nelva_log_write(NELVA_LOG_ERROR, __FILE__, __LINE__, __VA_ARGS__)

#endif /* NELVA_CORE_LOG_H */