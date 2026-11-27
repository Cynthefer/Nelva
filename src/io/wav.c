/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#include "nelva/io/wav.h"
#include "nelva/core/log.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* ---------- Little-endian readers ---------- */
static u16 read_u16le(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }

static u32 read_u32le(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

void nelva_sample_destroy(nelva_sample_t *s)
{
    if (!s) return;
    free(s->data);
    s->data = NULL;
    s->frames = 0;
    s->channels = 0;
}

nelva_result_t nelva_wav_load(const char *path, nelva_sample_t *out)
{
    if (!path || !out) NELVA_FAIL(NELVA_ERR_INVALID_ARG, "path or out is NULL");
    memset(out, 0, sizeof(*out));

    FILE *fp = fopen(path, "rb");
    if (!fp) NELVA_FAIL(NELVA_ERR_IO, "Failed to open WAV file");

    u8 header[12];
    if (fread(header, 1, 12, fp) != 12) goto bad;
    if (memcmp(header, "RIFF", 4) != 0 || memcmp(header + 8, "WAVE", 4) != 0) goto bad;

    u16 audio_format = 0;
    u16 channels = 0;
    u32 sample_rate = 0;
    u16 bits_per_sample = 0;
    u8 *data_chunk = NULL;
    u32 data_size = 0;

    /* Iterate chunks */
    while (1) {
        u8 chunk_hdr[8];
        if (fread(chunk_hdr, 1, 8, fp) != 8) break;

        u32 chunk_size = read_u32le(chunk_hdr + 4);

        if (memcmp(chunk_hdr, "fmt ", 4) == 0) {
            if (chunk_size < 16) goto bad;
            u8 fmt[16];
            if (fread(fmt, 1, 16, fp) != 16) goto bad;
            audio_format    = read_u16le(fmt + 0);
            channels        = read_u16le(fmt + 2);
            sample_rate     = read_u32le(fmt + 4);
            bits_per_sample = read_u16le(fmt + 14);

            /* Skip any extra format bytes */
            if (chunk_size > 16) fseek(fp, chunk_size - 16, SEEK_CUR);
        } else if (memcmp(chunk_hdr, "data", 4) == 0) {
            data_size = chunk_size;
            data_chunk = malloc(data_size);
            if (!data_chunk) { fclose(fp); NELVA_FAIL(NELVA_ERR_OUT_OF_MEMORY, "Failed to alloc data"); }
            if (fread(data_chunk, 1, data_size, fp) != data_size) {
                free(data_chunk); goto bad;
            }
        } else {
            /* Skip unknown chunk (pad to even) */
            u32 skip = chunk_size + (chunk_size & 1);
            fseek(fp, skip, SEEK_CUR);
        }
    }

    fclose(fp);
    fp = NULL;

    /* Validate */
    if (audio_format != 1) { /* 1 = PCM */
        free(data_chunk);
        NELVA_FAIL(NELVA_ERR_PARSE, "Only uncompressed PCM WAV supported");
    }
    if (channels != 1 && channels != 2) {
        free(data_chunk);
        NELVA_FAIL(NELVA_ERR_PARSE, "Only mono or stereo WAV supported");
    }
    if (bits_per_sample != 16 && bits_per_sample != 24 && bits_per_sample != 32) {
        free(data_chunk);
        NELVA_FAIL(NELVA_ERR_PARSE, "Only 16/24/32-bit WAV supported");
    }
    if (!data_chunk || data_size == 0) {
        free(data_chunk);
        NELVA_FAIL(NELVA_ERR_PARSE, "Missing data chunk");
    }

    /* Convert to float */
    const u32 bytes_per_sample = bits_per_sample / 8;
    const u32 num_samples = data_size / bytes_per_sample;
    const u32 num_frames  = num_samples / channels;

    out->data = malloc(num_samples * sizeof(nelva_f32));
    if (!out->data) { free(data_chunk); NELVA_FAIL(NELVA_ERR_OUT_OF_MEMORY, "Failed to alloc float buffer"); }

    for (u32 i = 0; i < num_samples; i++) {
        const u8 *p = data_chunk + i * bytes_per_sample;
        if (bits_per_sample == 16) {
            i16 s = (i16)read_u16le(p);
            out->data[i] = (nelva_f32)s / 32768.0f;
        } else if (bits_per_sample == 24) {
            /* Sign-extend 24-bit to 32-bit */
            i32 s = (i32)((u32)p[0] << 8 | (u32)p[1] << 16 | (u32)p[2] << 24);
            s >>= 8;
            out->data[i] = (nelva_f32)s / 8388608.0f;
        } else {
            i32 s = (i32)read_u32le(p);
            out->data[i] = (nelva_f32)s / 2147483648.0f;
        }
    }

    out->frames      = num_frames;
    out->channels    = channels;
    out->sample_rate = sample_rate;

    free(data_chunk);

    NELVA_LOG_INFO("Loaded WAV '%s': %u frames, %u ch, %u Hz, %u-bit",
                   path, num_frames, channels, sample_rate, bits_per_sample);
    return NELVA_OK;

bad:
    if (fp) fclose(fp);
    NELVA_FAIL(NELVA_ERR_PARSE, "Malformed WAV file");
}