#define _GNU_SOURCE
#include "nelva/io/wav.h"
#include "nelva/core/log.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static u16 read_u16(const u8 *p) { return (u16)(p[0] | (p[1] << 8)); }
static u32 read_u32(const u8 *p) { return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }

nelva_result_t nelva_wav_load(const char *path, nelva_wav_t *out) {
    memset(out, 0, sizeof(*out));
    out->fd = -1;

    FILE *f = fopen(path, "rb");
    if (!f) NELVA_FAIL(NELVA_ERR_IO, "Failed to open WAV");

    u8 header[12];
    if (fread(header, 1, 12, f) != 12) goto bad;
    if (memcmp(header, "RIFF", 4) != 0 || memcmp(header + 8, "WAVE", 4) != 0) goto bad;

    u16 audio_format = 0, channels = 0, bits = 0;
    u32 sample_rate = 0;
    u8 *raw_data = NULL;
    u32 data_size = 0;

    while (1) {
        u8 chunk_hdr[8];
        if (fread(chunk_hdr, 1, 8, f) != 8) break;
        u32 chunk_size = read_u32(chunk_hdr + 4);

        if (memcmp(chunk_hdr, "fmt ", 4) == 0) {
            u8 fmt[16];
            if (fread(fmt, 1, 16, f) != 16) goto bad;
            audio_format = read_u16(fmt + 0);
            channels     = read_u16(fmt + 2);
            sample_rate  = read_u32(fmt + 4);
            bits         = read_u16(fmt + 14);
            if (chunk_size > 16) fseek(f, chunk_size - 16, SEEK_CUR);
        } else if (memcmp(chunk_hdr, "data", 4) == 0) {
            data_size = chunk_size;
            raw_data = malloc(data_size);
            if (!raw_data) goto bad;
            if (fread(raw_data, 1, data_size, f) != data_size) goto bad;
        } else {
            fseek(f, chunk_size + (chunk_size & 1), SEEK_CUR);
        }
    }
    fclose(f);

    if (!raw_data || (channels != 1 && channels != 2)) goto bad;
    if (audio_format != 1 && audio_format != 3) goto bad; /* 1=PCM, 3=Float */

    u32 bytes_per_sample = bits / 8;
    u32 total_samples = data_size / bytes_per_sample;
    
    /* Allocate our 32-bit float internal buffer */
    out->data = malloc(total_samples * sizeof(f32));
    if (!out->data) goto bad;

    for (u32 i = 0; i < total_samples; i++) {
        const u8 *p = raw_data + i * bytes_per_sample;
        if (bits == 16) {
            i16 s = (i16)read_u16(p);
            out->data[i] = (f32)s / 32768.0f;
        } else if (bits == 24) {
            i32 s = (i32)((u32)p[0] << 8 | (u32)p[1] << 16 | (u32)p[2] << 24);
            s >>= 8;
            out->data[i] = (f32)s / 8388608.0f;
        } else if (bits == 32 && audio_format == 3) {
            memcpy(&out->data[i], p, 4); /* Float */
        } else if (bits == 32 && audio_format == 1) {
            i32 s = (i32)read_u32(p);
            out->data[i] = (f32)s / 2147483648.0f;
        }
    }

    free(raw_data);

    out->frames      = total_samples / channels;
    out->channels    = channels;
    out->sample_rate = sample_rate;

    NELVA_LOG_INFO("Loaded WAV '%s': %llu frames, %u ch, %u Hz, %u-bit", 
                   path, (unsigned long long)out->frames, channels, sample_rate, bits);
    return NELVA_OK;

bad:
    if (f) fclose(f);
    free(raw_data);
    if (out->data) { free(out->data); out->data = NULL; }
    NELVA_FAIL(NELVA_ERR_PARSE, "Invalid or unsupported WAV format");
}

void nelva_wav_unload(nelva_wav_t *wav) {
    if (!wav) return;
    if (wav->data) {
        free(wav->data);
        wav->data = NULL;
    }
    memset(wav, 0, sizeof(*wav));
    wav->fd = -1;
}