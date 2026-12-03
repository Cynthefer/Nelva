/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

/**
 * @file wav.h
 * @brief WAV file parsing and decoding.
 * 
 * This module handles the loading of RIFF/WAVE audio files. It supports
 * uncompressed PCM (16-bit, 24-bit, 32-bit integer) and IEEE Float 
 * (32-bit) formats. 
 * 
 * All audio data is converted to 32-bit floating-point (normalized to 
 * [-1.0, 1.0]) upon loading, which is the standard internal format for 
 * Nelva's audio engine.
 * 
 * @note The loading process involves allocating memory for the decoded
 *       float array. This function must NOT be called from the audio thread.
 */

#ifndef NELVA_IO_WAV_H
#define NELVA_IO_WAV_H

#include "nelva/core/types.h"
#include "nelva/core/result.h"

/**
 * @brief Container for decoded audio data.
 * 
 * Holds the raw 32-bit float samples in an interleaved layout 
 * (L0, R0, L1, R1, etc. for stereo).
 */
typedef struct {
    f32         *data;       /**< Pointer to the decoded audio samples. */
    nelva_size_t frames;     /**< Number of sample frames (per channel). */
    u32          channels;   /**< Number of channels (1 = mono, 2 = stereo). */
    u32          sample_rate;/**< Native sample rate of the file (e.g., 44100, 48000). */
    i32          fd;         /**< File descriptor (kept for backward compatibility, typically -1). */
} nelva_wav_t;

/**
 * @brief Load and decode a WAV file into memory.
 * 
 * Parses the RIFF header, iterates through the chunks to find the `fmt `
 * and `data` chunks, and converts the raw PCM bytes into 32-bit floats.
 * 
 * @param path Filesystem path to the `.wav` file.
 * @param out  Pointer to a `nelva_wav_t` struct to populate. The `data` 
 *             field will be allocated by this function.
 * 
 * @return NELVA_OK on success.
 * @return NELVA_ERR_IO if the file cannot be opened.
 * @return NELVA_ERR_NOMEM if memory allocation fails.
 * @return NELVA_ERR_PARSE if the file is malformed or uses an unsupported format.
 */
nelva_result_t nelva_wav_load(const char *path, nelva_wav_t *out);

/**
 * @brief Free the memory associated with a loaded WAV.
 * 
 * Releases the internal float buffer. The struct is zeroed out and
 * the file descriptor is reset to -1.
 * 
 * @param wav Pointer to the WAV struct to unload. Passing NULL is a no-op.
 */
void nelva_wav_unload(nelva_wav_t *wav);

#endif /* NELVA_IO_WAV_H */