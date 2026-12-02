/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef NELVA_IO_PROJECT_H
#define NELVA_IO_PROJECT_H

#include "nelva/core/types.h"
#include "nelva/core/result.h"

#define NELVA_PROJECT_MAGIC 0x4E454C56 /* "NELV" */
#define NELVA_PROJECT_VER   1

typedef struct {
    u32 magic;
    u32 version;
    u32 bpm;
    u32 checksum;
    char wav_path[256];
} nelva_project_t;

nelva_result_t nelva_project_save(const char *path, const nelva_project_t *proj);
nelva_result_t nelva_project_load(const char *path, nelva_project_t *out_proj);

#endif /* NELVA_IO_PROJECT_H */