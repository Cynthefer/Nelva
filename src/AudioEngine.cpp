/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#include "AudioEngine.h"

#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>
#include <spa/utils/result.h>
#include <spa/utils/hook.h> /* Added for spa_hook instantiation */
#include <iostream>
#include <cmath>

AudioEngine::AudioEngine() {
    playing = false;
    playhead = 0;
    sampleRate = 48000;
    threadLoop = nullptr;
    stream = nullptr;
    streamListener = nullptr;
}

AudioEngine::~AudioEngine() {
    stop();
}

void stream_state_changed_cb(void *data, enum pw_stream_state old, enum pw_stream_state state, const char *error) {
    (void)data; (void)old;
    if (state == PW_STREAM_STATE_ERROR) {
        std::cerr << "PipeWire stream error: " << (error ? error : "unknown") << std::endl;
    }
}

void stream_process_cb(void *data) {
    AudioEngine *engine = static_cast<AudioEngine*>(data);
    
    pw_buffer *b = pw_stream_dequeue_buffer(engine->stream);
    if (!b) return;

    float *buf = static_cast<float*>(b->buffer->datas[0].data);
    uint32_t n_frames = b->buffer->datas[0].chunk->size / (sizeof(float) * 2);

    if (engine->isPlaying()) {
        static double phase = 0.0;
        double phaseInc = (2.0 * M_PI * 440.0) / engine->sampleRate;

        for (uint32_t i = 0; i < n_frames; i++) {
            float sample = static_cast<float>(std::sin(phase) * 0.2);
            buf[i * 2 + 0] = sample;
            buf[i * 2 + 1] = sample;
            phase += phaseInc;
            if (phase > 2.0 * M_PI) phase -= 2.0 * M_PI;
        }
        
        engine->playhead.fetch_add(n_frames, std::memory_order_release);
    } else {
        for (uint32_t i = 0; i < n_frames * 2; i++) {
            buf[i] = 0.0f;
        }
    }

    pw_stream_queue_buffer(engine->stream, b);
}

bool AudioEngine::start() {
    pw_init(nullptr, nullptr);

    threadLoop = pw_thread_loop_new("nelva-audio", nullptr);
    if (!threadLoop) {
        std::cerr << "Failed to create PipeWire thread loop\n";
        return false;
    }

    // Lock the loop BEFORE creating the stream
    pw_thread_loop_lock(threadLoop);

    static struct pw_stream_events streamEvents = {};
    streamEvents.version = PW_VERSION_STREAM_EVENTS;
    streamEvents.state_changed = stream_state_changed_cb;
    streamEvents.process = stream_process_cb;

    // Use _new_simple to automatically attach the listener.
    // DO NOT call pw_stream_add_listener afterwards.
    stream = pw_stream_new_simple(
        pw_thread_loop_get_loop(threadLoop),
        "nelva-engine",
        pw_properties_new(
            PW_KEY_MEDIA_TYPE, "Audio",
            PW_KEY_MEDIA_CATEGORY, "Playback",
            PW_KEY_MEDIA_ROLE, "Production",
            PW_KEY_NODE_LATENCY, "256/48000",
            nullptr
        ),
        &streamEvents, // Pass the events struct here
        this           // Userdata
    );

    if (!stream) {
        pw_thread_loop_unlock(threadLoop);
        std::cerr << "Failed to create PipeWire stream\n";
        return false;
    }

    uint8_t buffer[1024];
    spa_pod_builder b = SPA_POD_BUILDER_INIT(buffer, sizeof(buffer));
    spa_audio_info_raw info = {};
    info.format = SPA_AUDIO_FORMAT_F32;
    info.rate = sampleRate;
    info.channels = 2;

    const spa_pod *params[1];
    params[0] = spa_format_audio_raw_build(&b, SPA_PARAM_EnumFormat, &info);

    if (pw_stream_connect(stream, PW_DIRECTION_OUTPUT, PW_ID_ANY, PW_STREAM_FLAG_RT_PROCESS, params, 1) < 0) {
        pw_thread_loop_unlock(threadLoop);
        std::cerr << "Failed to connect PipeWire stream\n";
        return false;
    }

    // Unlock the loop
    pw_thread_loop_unlock(threadLoop);

    // Start the loop
    if (pw_thread_loop_start(threadLoop) < 0) {
        std::cerr << "Failed to start PipeWire thread loop\n";
        return false;
    }

    std::cout << "PipeWire Audio Engine started\n";
    return true;
}
    
void AudioEngine::stop() {
    if (threadLoop) {
        pw_thread_loop_stop(threadLoop);
    }
    if (stream) {
        pw_stream_destroy(stream);
        stream = nullptr;
    }
    if (threadLoop) {
        pw_thread_loop_destroy(threadLoop);
        threadLoop = nullptr;
    }
    
    // Free the listener
    delete streamListener;
    streamListener = nullptr;
    
    pw_deinit();
}

void AudioEngine::setPlaying(bool p) {
    playing.store(p, std::memory_order_release);
}

bool AudioEngine::isPlaying() const {
    return playing.load(std::memory_order_acquire);
}

void AudioEngine::stopAndRewind() {
    playing.store(false, std::memory_order_release);
    playhead.store(0, std::memory_order_release);
}

uint64_t AudioEngine::getPlayhead() const {
    return playhead.load(std::memory_order_acquire);
}