/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file result.h
 * @brief Error handling and result codes.
 * 
 * Nelva uses a return-code based error handling system. Functions that 
 * can fail return a @ref nelva_result_t. To provide context for debugging, 
 * the last error (including file, line, and message) is stored in a 
 * thread-local variable.
 * 
 * @note This file intentionally avoids `exit()` and longjmp. Errors 
 *       propagate up to the caller, who decides how to handle them.
 */

#ifndef NELVA_CORE_RESULT_H
#define NELVA_CORE_RESULT_H

#include "nelva/core/types.h"

/**
 * @brief Standard result codes returned by Nelva functions.
 * 
 * All public API functions that can fail should return one of these.
 * Negative values indicate failure; @ref NELVA_OK (0) indicates success.
 */
typedef enum {
    NELVA_OK = 0,                 /**< Operation succeeded. */
    NELVA_ERR_UNKNOWN = -1,       /**< Unspecified or uncategorized error. */
    NELVA_ERR_INVALID_ARG = -2,   /**< A function argument was invalid (e.g., NULL or out of range). */
    NELVA_ERR_OUT_OF_MEMORY = -3, /**< Memory allocation failed. */
    NELVA_ERR_IO = -4,            /**< File or device I/O error (open, read, write, close). */
    NELVA_ERR_AUDIO = -5,         /**< Audio subsystem failure (ALSA-specific). */
    NELVA_ERR_UI = -6,            /**< UI subsystem failure (X11-specific). */
    NELVA_ERR_PARSE = -7,         /**< Malformed data encountered during parsing (JSON, WAV). */
    NELVA_ERR_STATE = -8,         /**< Operation is invalid in the current state (e.g., stop before init). */
} nelva_result_t;

/**
 * @brief Context structure for the last occurred error.
 * 
 * Populated by @ref nelva_error_set. Retrieved via @ref nelva_error_last.
 * Do not modify this structure directly.
 */
typedef struct {
    nelva_result_t code;      /**< The error code. */
    const char    *file;      /**< Source file where the error was recorded. */
    int            line;      /**< Source line where the error was recorded. */
    const char    *msg;       /**< Static string describing the error. */
} nelva_error_t;

/**
 * @brief Propagate an error up the call stack.
 * 
 * Evaluates the expression and returns immediately if it does not 
 * equal @ref NELVA_OK. Useful for sequential fallible calls.
 * 
 * @code
 * NELVA_TRY(nelva_audio_init());
 * NELVA_TRY(nelva_audio_start());
 * @endcode
 * 
 * @param expr An expression evaluating to @ref nelva_result_t.
 */
#define NELVA_TRY(expr) do {                                    \
    nelva_result_t _r = (expr);                                 \
    if (_r != NELVA_OK) return _r;                              \
} while (0)

/**
 * @brief Return an error immediately with debug context.
 * 
 * Records the file, line, and message, then returns the error code. 
 * Use this at the site where the error is first detected.
 * 
 * @warning This macro must only be used in functions returning @ref nelva_result_t.
 *          Using it in a pointer-returning function will cause a compile error.
 * 
 * @param err_code The @ref nelva_result_t code.
 * @param err_msg  A static string describing the failure.
 */
#define NELVA_FAIL(err_code, err_msg) do {                      \
    return nelva_error_set((err_code), __FILE__, __LINE__, (err_msg)); \
} while (0)

/**
 * @brief Return NULL immediately with debug context.
 * 
 * Variant of @ref NELVA_FAIL for functions that return a pointer. 
 * Records the error context, then returns NULL. This is required 
 * because C does not allow returning an integer from a pointer 
 * function (even via macro).
 * 
 * @param err_code The @ref nelva_result_t code.
 * @param err_msg  A static string describing the failure.
 */
#define NELVA_FAIL_NULL(err_code, err_msg) do {                 \
    nelva_error_set((err_code), __FILE__, __LINE__, (err_msg)); \
    return NULL;                                                \
} while (0)

/**
 * @brief Convert a result code into a human-readable string.
 * 
 * @param code The result code to translate.
 * @return A static string (never NULL). Do not free.
 */
const char *nelva_result_str(nelva_result_t code);

/**
 * @brief Store the error context in thread-local storage.
 * 
 * This function is called by the @ref NELVA_FAIL and @ref NELVA_FAIL_NULL 
 * macros. It is thread-safe because the storage is marked with C11 `_Thread_local`.
 * 
 * @param code The result code.
 * @param file The source file (usually __FILE__).
 * @param line The line number (usually __LINE__).
 * @param msg  Static error description.
 * @return The same result code passed in, for convenience.
 */
nelva_result_t nelva_error_set(nelva_result_t code, const char *file, int line, const char *msg);

/**
 * @brief Retrieve the last error context for the current thread.
 * 
 * @return A pointer to the thread-local @ref nelva_error_t structure.
 */
const nelva_error_t *nelva_error_last(void);

#endif /* NELVA_CORE_RESULT_H */