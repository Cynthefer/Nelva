/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file log.h
 * @brief Levelled logging system.
 * 
 * The logging system is designed to be lightweight and safe. 
 * It uses an atomic variable for the log level so it can be 
 * changed from the UI thread while the audio thread is running.
 * 
 * @warning Do not use logging functions (except ERROR) inside the 
 *          real-time audio callback. Writing to stderr can block 
 *          and cause audio dropouts.
 */

#ifndef NELVA_CORE_LOG_H
#define NELVA_CORE_LOG_H

#include "nelva/core/types.h"

/**
 * @brief Log severity levels.
 */
typedef enum {
    NELVA_LOG_TRACE = 0, /**< Extremely detailed tracing. */
    NELVA_LOG_DEBUG = 1, /**< Debugging information. */
    NELVA_LOG_INFO  = 2, /**< General informational messages. */
    NELVA_LOG_WARN  = 3, /**< Warnings (recoverable issues). */
    NELVA_LOG_ERROR = 4, /**< Errors (operation failed). */
    NELVA_LOG_NONE  = 5, /**< Disable logging entirely. */
} nelva_log_level_t;

/**
 * @brief Initialize the logging subsystem.
 * 
 * @param level The initial maximum log level to output.
 */
void nelva_log_init(nelva_log_level_t level);

/**
 * @brief Set the current log level.
 * 
 * This is thread-safe and atomic. Messages with a level lower 
 * than this value will be suppressed.
 * 
 * @param level The new log level.
 */
void nelva_log_set_level(nelva_log_level_t level);

/**
 * @brief Get the current log level.
 * 
 * @return The current log level.
 */
nelva_log_level_t nelva_log_get_level(void);

/**
 * @brief Core logging function (do not call directly).
 * 
 * Use the @ref NELVA_LOG, @ref NELVA_LOG_INFO, etc. macros instead.
 * 
 * @param level The severity of the message.
 * @param file  The source file (usually __FILE__).
 * @param line  The line number (usually __LINE__).
 * @param fmt   Printf-style format string.
 * @param ...   Variadic arguments.
 */
void nelva_log_write(nelva_log_level_t level, const char *file, int line, const char *fmt, ...);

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