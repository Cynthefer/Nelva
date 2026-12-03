/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef NELVA_AUDIO_TRANSPORT_H
#define NELVA_AUDIO_TRANSPORT_H

#include "nelva/core/types.h"

typedef enum {
    NELVA_TRANSPORT_STOPPED = 0,
    NELVA_TRANSPORT_PLAYING = 1,
    NELVA_TRANSPORT_PAUSED  = 2
} nelva_transport_state_t;

/** @brief Commands sent from UI to Audio thread via ring buffer. */
typedef enum {
    NELVA_CMD_PLAY  = 1,
    NELVA_CMD_STOP  = 2,
    NELVA_CMD_PAUSE = 3,
    NELVA_CMD_SEEK  = 4
} nelva_transport_cmd_t;

typedef struct {
    nelva_transport_cmd_t cmd;
    nelva_frame_t param; /* Used for SEEK */
} nelva_transport_msg_t;

/** @brief Shared transport state (Atomics used for cross-thread reads). */
typedef struct {
    _Atomic nelva_transport_state_t state;
    _Atomic nelva_frame_t position;
    _Atomic u32 bpm;
} nelva_transport_t;

void nelva_transport_init(nelva_transport_t *t);
void nelva_transport_apply_msg(nelva_transport_t *t, const nelva_transport_msg_t *msg);

#endif /* NELVA_AUDIO_TRANSPORT_H */