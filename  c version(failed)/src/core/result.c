/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#include "nelva/core/result.h"

static _Thread_local nelva_error_t g_last_error = { NELVA_OK, NULL, 0, NULL };

const char *nelva_result_str(nelva_result_t code)
{
    switch (code) {
        case NELVA_OK:              return "success";
        case NELVA_ERR_UNKNOWN:     return "unknown error";
        case NELVA_ERR_INVALID_ARG: return "invalid argument";
        case NELVA_ERR_NOMEM:       return "out of memory";
        case NELVA_ERR_IO:          return "I/O error";
        case NELVA_ERR_AUDIO:       return "audio subsystem error";
        case NELVA_ERR_UI:          return "UI subsystem error";
        case NELVA_ERR_PARSE:       return "parse error";
        case NELVA_ERR_STATE:       return "invalid state";
        case NELVA_ERR_AGAIN:       return "retry later";
        case NELVA_ERR_WOULDBLOCK:  return "would block";
        default:                    return "unrecognized code";
    }
}

nelva_result_t nelva_error_set(nelva_result_t code,
                               const char *file, int line, const char *msg)
{
    g_last_error.code = code;
    g_last_error.file = file;
    g_last_error.line = line;
    g_last_error.msg  = msg;
    return code;
}

const nelva_error_t *nelva_error_last(void)
{
    return &g_last_error;
}

void nelva_error_clear(void)
{
    g_last_error.code = NELVA_OK;
    g_last_error.file = NULL;
    g_last_error.line = 0;
    g_last_error.msg  = NULL;
}