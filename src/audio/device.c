/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#include "nelva/audio/device.h"
#include "nelva/core/log.h"

#include <alsa/asoundlib.h>
#include <stdlib.h>
#include <alloca.h>
#include <string.h>
#include <pthread.h>

struct nelva_device {
    snd_pcm_t     *pcm;
    u32            sample_rate;
    u32            buffer_size;
    nelva_render_fn render;
    void          *user;
};

nelva_result_t nelva_device_open(const char *device_name,
                                 u32 sample_rate,
                                 u32 buffer_size,
                                 nelva_device_t **out_dev)
{
    if (!out_dev) {
        NELVA_FAIL(NELVA_ERR_INVALID_ARG, "out_dev is NULL");
    }

    const char *name = device_name ? device_name : "default";

    nelva_device_t *dev = calloc(1, sizeof(nelva_device_t));
    if (!dev) {
        NELVA_FAIL(NELVA_ERR_OUT_OF_MEMORY, "Failed to allocate device struct");
    }

    int err = snd_pcm_open(&dev->pcm, name, SND_PCM_STREAM_PLAYBACK, 0);
    if (err < 0) {
        free(dev);
        NELVA_FAIL(NELVA_ERR_AUDIO, snd_strerror(err));
    }

    /* Configure hardware parameters */
    snd_pcm_hw_params_t *hw;
    snd_pcm_hw_params_alloca(&hw);
    snd_pcm_hw_params_any(dev->pcm, hw);

    snd_pcm_hw_params_set_access(dev->pcm, hw, SND_PCM_ACCESS_RW_INTERLEAVED);
    snd_pcm_hw_params_set_format(dev->pcm, hw, SND_PCM_FORMAT_FLOAT_LE);

    unsigned int rate = sample_rate;
    snd_pcm_hw_params_set_rate_near(dev->pcm, hw, &rate, 0);

    snd_pcm_uframes_t period = buffer_size;
    snd_pcm_hw_params_set_period_size_near(dev->pcm, hw, &period, 0);

    snd_pcm_uframes_t bufsize = period * 4;   /* 4 periods of buffering */
    snd_pcm_hw_params_set_buffer_size_near(dev->pcm, hw, &bufsize);

    err = snd_pcm_hw_params(dev->pcm, hw);
    if (err < 0) {
        snd_pcm_close(dev->pcm);
        free(dev);
        NELVA_FAIL(NELVA_ERR_AUDIO, snd_strerror(err));
    }

    dev->sample_rate = rate;
    dev->buffer_size = (u32)period;

    NELVA_LOG_INFO("ALSA device '%s' opened: %u Hz, %u frames/period",
                   name, rate, (unsigned)period);

    *out_dev = dev;
    return NELVA_OK;
}

void nelva_device_close(nelva_device_t *dev)
{
    if (!dev) return;
    if (dev->pcm) {
        snd_pcm_drop(dev->pcm);
        snd_pcm_close(dev->pcm);
    }
    free(dev);
}

u32 nelva_device_get_buffer_size(const nelva_device_t *dev)
{
    return dev ? dev->buffer_size : 0;
}

u32 nelva_device_get_sample_rate(const nelva_device_t *dev)
{
    return dev ? dev->sample_rate : 0;
}

/*
 * Internal render thread body: pulls frames from the render callback
 * and pushes them to ALSA. Blocking write is fine because this thread
 * is dedicated to audio.
 */
static void *render_thread(void *arg)
{
    nelva_device_t *dev = arg;

    /* Two-channel interleaved scratch buffer. Allocated once, up front. */
    const nelva_size_t max_frames = dev->buffer_size;
    nelva_f32 *interleaved = malloc(max_frames * 2 * sizeof(nelva_f32));
    nelva_f32 *left        = malloc(max_frames * sizeof(nelva_f32));
    nelva_f32 *right       = malloc(max_frames * sizeof(nelva_f32));

    if (!interleaved || !left || !right) {
        NELVA_LOG_ERROR("Failed to allocate render buffers");
        free(interleaved); free(left); free(right);
        return NULL;
    }

    NELVA_LOG_INFO("Audio render thread started");

    for (;;) {
        /* Render one period */
        dev->render(left, right, max_frames, dev->user);

        /* Interleave L/R */
        for (nelva_size_t i = 0; i < max_frames; i++) {
            interleaved[i * 2 + 0] = left[i];
            interleaved[i * 2 + 1] = right[i];
        }

        snd_pcm_sframes_t written = 0;
        nelva_size_t remaining = max_frames;
        nelva_f32 *ptr = interleaved;

        while (remaining > 0) {
            written = snd_pcm_writei(dev->pcm, ptr, remaining);
            if (written < 0) {
                /* Recover from underrun or suspend */
                written = snd_pcm_recover(dev->pcm, (int)written, 1);
                if (written < 0) {
                    NELVA_LOG_ERROR("snd_pcm_writei failed: %s",
                                    snd_strerror((int)written));
                    goto done;
                }
            }
            ptr       += (size_t)written * 2;
            remaining -= (nelva_size_t)written;
        }
    }

done:
    free(interleaved);
    free(left);
    free(right);
    return NULL;
}

nelva_result_t nelva_device_start(nelva_device_t *dev, nelva_render_fn render, void *user)
{
    if (!dev || !render) {
        NELVA_FAIL(NELVA_ERR_INVALID_ARG, "dev or render is NULL");
    }

    dev->render = render;
    dev->user   = user;

    snd_pcm_prepare(dev->pcm);

    pthread_t tid;
    if (pthread_create(&tid, NULL, render_thread, dev) != 0) {
        NELVA_FAIL(NELVA_ERR_AUDIO, "Failed to spawn render thread");
    }
    pthread_detach(tid);

    return NELVA_OK;
}

nelva_result_t nelva_device_stop(nelva_device_t *dev)
{
    if (!dev) return NELVA_OK;
    snd_pcm_drop(dev->pcm);
    return NELVA_OK;
}