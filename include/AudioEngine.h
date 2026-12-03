/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include <atomic>
#include <cstdint>

/**
 * @file AudioEngine.h
 * @brief Defines the real-time audio engine and PipeWire integration.
 * 
 * The `AudioEngine` is the absolute core of Nelva. It is responsible for
 * outputting audio to the system and maintaining the master transport state.
 * 
 * **Architecture & Threading:**
 * The engine runs on a dedicated, high-priority real-time thread managed 
 * internally by PipeWire (`pw_thread_loop`). This ensures that no matter how 
 * hard the UI is working (rendering waveforms, handling window resizes), the 
 * audio never glitches.
 * 
 * **Thread Safety Contract:**
 * - The UI thread (Qt) MUST NOT directly call any DSP or PipeWire functions.
 * - The UI thread communicates ONLY via the public methods of this class.
 * - All shared state (playhead, playing status) is protected by C++ `std::atomic`.
 * - **Zero Allocation Rule:** The real-time audio callback (`stream_process_cb`) 
 *   is strictly forbidden from allocating memory, locking mutexes, or performing I/O.
 */

// Forward declarations to prevent leaking PipeWire headers into the UI code.
// This keeps compile times fast and the UI decoupled from the audio backend.
struct pw_thread_loop;
struct pw_stream;
struct spa_hook;

/**
 * @brief The real-time audio processing callback.
 * 
 * This function is invoked by PipeWire on the real-time thread whenever a new 
 * audio buffer (typically 256 frames) needs to be filled.
 * 
 * @warning This function MUST be real-time safe. Do NOT allocate memory, 
 *          lock mutexes, or perform file I/O here.
 * 
 * @param data Pointer to the `AudioEngine` instance (passed via userdata).
 */
void stream_process_cb(void *data);

/**
 * @brief Callback invoked when the PipeWire stream state changes.
 * 
 * Used to detect connection errors, disconnections, or when the server
 * is suspended.
 * 
 * @param data Pointer to the `AudioEngine` instance.
 * @param state The new state of the stream (e.g., PW_STREAM_STATE_ERROR).
 * @param error An optional string describing the error (if any).
 */
void stream_state_changed_cb(void *data, int state, const char *error);

/**
 * @class AudioEngine
 * @brief Manages the real-time audio thread and the PipeWire stream.
 * 
 * This class is designed to be owned by the main application (or MainWindow).
 * It provides a safe, lock-free API for the UI to control playback and read
 * the current transport position.
 */
class AudioEngine {
public:
    /**
     * @brief Constructs the AudioEngine.
     * 
     * Initializes the atomic variables but does not connect to PipeWire yet.
     * The engine is dormant until `start()` is called.
     */
    AudioEngine();

    /**
     * @brief Destroys the AudioEngine.
     * 
     * Ensures the audio thread is safely stopped and PipeWire is disconnected
     * to prevent use-after-free crashes on shutdown.
     */
    ~AudioEngine();

    /**
     * @brief Initializes PipeWire and starts the real-time audio thread.
     * 
     * Connects to the default system audio sink, configures a 32-bit float,
     * 48kHz stereo stream, and starts the processing loop.
     * 
     * @return True on success, false if PipeWire fails to initialize or connect.
     */
    bool start();

    /**
     * @brief Stops the audio thread and disconnects from PipeWire.
     * 
     * This safely tears down the stream and thread loop. It is safe to call
     * this method multiple times or on an uninitialized engine.
     */
    void stop();

    /**
     * @brief Sets the transport state.
     * 
     * When playing is true, the engine outputs audio and advances the playhead.
     * When false, it outputs silence and freezes the playhead.
     * 
     * @param playing True to start audio playback, false to stop.
     * @note This method is lock-free and safe to call from the UI thread.
     */
    void setPlaying(bool playing);

    /**
     * @brief Checks if the transport is currently playing.
     * 
     * @return True if playing, false otherwise.
     */
    bool isPlaying() const;

    /**
     * @brief Stops playback and immediately resets the playhead to zero.
     * 
     * This is used by the STOP button to return the DAW to the start of the song.
     */
    void stopAndRewind();

    /**
     * @brief Gets the current playhead position in samples.
     * 
     * The UI thread calls this at 60 FPS to update the visual playhead and
     * the time label. It reads directly from the atomic variable set by the
     * audio thread.
     * 
     * @return The current sample position (64-bit to prevent overflow).
     */
    uint64_t getPlayhead() const;

    /**
     * @brief Gets the sample rate negotiated with PipeWire.
     * 
     * The UI uses this to convert the sample position into seconds for the
     * time display (e.g., `playhead / sampleRate`).
     * 
     * @return The sample rate in Hz (typically 48000).
     */
    uint32_t getSampleRate() const { return sampleRate; }

private:
    // Allow the C-style PipeWire callbacks to access the private members
    friend void stream_process_cb(void *data);
    friend void stream_state_changed_cb(void *data, int state, const char *error);

    struct pw_thread_loop *threadLoop; /**< The dedicated real-time event loop. */
    struct pw_stream *stream;          /**< The PipeWire output stream. */
    struct spa_hook *streamListener;    /**< Hooks the stream events to our callbacks. */
    
    std::atomic<bool> playing;         /**< Thread-safe play/pause state. */
    std::atomic<uint64_t> playhead;    /**< Thread-safe sample position. */
    uint32_t sampleRate;               /**< Negotiated sample rate (e.g., 48000). */
};