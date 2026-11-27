/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file wav.h
 * @brief Minimal RIFF/WAV file loader.
 *
 * Supports PCM WAV files with 16, 24, or 32-bit depth, mono or stereo.
 * All data is converted to interleaved 32-bit float on load.
 */

#ifndef NELVA_IO_WAV_H
#define NELVA_IO_WAV_H

#include "nelva/core/result.h"
#include "nelva/model/sample.h"

/**
 * @brief Load a WAV file into memory.
 *
 * @param path    Filesystem path to the .wav file.
 * @param out     Receives the loaded sample.
 * @return NELVA_OK on success, NELVA_ERR_PARSE on malformed file.
 */
nelva_result_t nelva_wav_load(const char *path, nelva_sample_t *out);

#endif /* NELVA_IO_WAV_H */