/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file result.h
 * @brief Return-code based error handling with thread-local context.
 *
 * Nelva uses explicit return codes for all fallible operations. A thread-local
 * error context captures the file, line, and message at the failure site.
 *
 * @note No exceptions, no longjmp, no exit(). Errors propagate to the caller.
 * @note The error context is thread-local, so audio and UI threads never
 *       clobber each other's errors.
 */

#ifndef NELVA_CORE_RESULT_H
#define NELVA_CORE_RESULT_H

#include "nelva/core/types.h"

/**
 * @brief Standard result codes returned by Nelva functions.
 *
 * Zero indicates success. Negative values indicate failure categories.
 * Callers should propagate errors with NELVA_TRY or handle them explicitly.
 */
typedef enum {
    NELVA_OK              =  0, /**< Operation succeeded. */
    NELVA_ERR_UNKNOWN     = -1, /**< Unspecified error. */
    NELVA_ERR_INVALID_ARG = -2, /**< Invalid function argument (NULL, out of range). */
    NELVA_ERR_NOMEM       = -3, /**< Memory allocation failed. */
    NELVA_ERR_IO          = -4, /**< File or device I/O error. */
    NELVA_ERR_AUDIO       = -5, /**< Audio subsystem failure. */
    NELVA_ERR_UI          = -6, /**< UI / display subsystem failure. */
    NELVA_ERR_PARSE       = -7, /**< Malformed data during parsing. */
    NELVA_ERR_STATE       = -8, /**< Operation invalid in current state. */
    NELVA_ERR_AGAIN       = -9, /**< Try again (transient, e.g. ring full). */
    NELVA_ERR_WOULDBLOCK  = -10 /**< Non-blocking operation would block. */
} nelva_result_t;

/**
 * @brief Captured context for the last error on the current thread.
 */
typedef struct {
    nelva_result_t code;   /**< Error code. */
    const char    *file;   /**< Source file where error was recorded. */
    int            line;   /**< Source line where error was recorded. */
    const char    *msg;    /**< Static string describing the failure. */
} nelva_error_t;

/**
 * @brief Propagate an error immediately.
 *
 * Evaluates the expression and returns it if it isn't NELVA_OK.
 *
 * @code
 * NELVA_TRY(nelva_audio_init());
 * NELVA_TRY(nelva_audio_start());
 * @endcode
 */
#define NELVA_TRY(expr) do {                                    \
    nelva_result_t _nelva_try_r = (expr);                       \
    if (_nelva_try_r != NELVA_OK) return _nelva_try_r;          \
} while (0)

/**
 * @brief Record an error and return its code. For functions returning nelva_result_t.
 */
#define NELVA_FAIL(code, message) \
    return nelva_error_set((code), __FILE__, __LINE__, (message))

/**
 * @brief Record an error and return NULL. For functions returning pointers.
 */
#define NELVA_FAIL_NULL(code, message) do {                     \
    nelva_error_set((code), __FILE__, __LINE__, (message));     \
    return NULL;                                                \
} while (0)

/**
 * @brief Return a human-readable string for a result code.
 * @param code Result code to describe.
 * @return Static string (never NULL). Do not free.
 */
const char *nelva_result_str(nelva_result_t code);

/**
 * @brief Record an error in the current thread's context and return its code.
 *
 * @param code Error code.
 * @param file Source file (typically __FILE__).
 * @param line Source line (typically __LINE__).
 * @param msg  Static message string (must outlive the process).
 * @return The same code passed in.
 */
nelva_result_t nelva_error_set(nelva_result_t code,
                               const char *file, int line, const char *msg);

/**
 * @brief Get the last error recorded on the current thread.
 * @return Pointer to the thread-local error struct. Never NULL.
 */
const nelva_error_t *nelva_error_last(void);

/**
 * @brief Clear the current thread's error context.
 */
void nelva_error_clear(void);

#endif /* NELVA_CORE_RESULT_H */