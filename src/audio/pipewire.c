#define _GNU_SOURCE
#include "nelva/audio/engine.h"
#include "nelva/audio/transport.h"
#include "nelva/audio/ring.h"
#include "nelva/core/log.h"
#include "nelva/io/wav.h"

#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>
#include <stdlib.h>
#include <stdatomic.h>
#include <string.h>

struct pw_data {
    struct pw_main_loop *loop;
    struct pw_stream *stream;
    nelva_wav_t *wav;               /* Shared WAV data */
    nelva_transport_t *transport;   /* Shared transport state */
    nelva_ring_t *cmd_ring;         /* Lock-free command queue */
};

static void on_process(void *userdata) {
    struct pw_data *data = userdata;
    
    /* 1. Process incoming commands (Play/Stop/Seek) from the UI */
    if (data->cmd_ring && data->transport) {
        nelva_transport_msg_t msg;
        while (nelva_ring_pop(data->cmd_ring, &msg) == NELVA_OK) {
            nelva_transport_apply_msg(data->transport, &msg);
        }
    }

    struct pw_buffer *b = pw_stream_dequeue_buffer(data->stream);
    if (!b) return;
    
    f32 *out = b->buffer->datas[0].data;
    if (!out) {
        pw_stream_queue_buffer(data->stream, b);
        return;
    }

    u32 n_frames = b->buffer->datas[0].chunk->size / (sizeof(f32) * 2);

    nelva_transport_state_t state = NELVA_TRANSPORT_STOPPED;
    if (data->transport) {
        state = atomic_load(&data->transport->state);
    }
    
    if (state == NELVA_TRANSPORT_PLAYING && data->wav && data->wav->data) {
        nelva_frame_t head = atomic_load(&data->transport->position);
        nelva_wav_t *wav = data->wav;

        for (u32 i = 0; i < n_frames; i++) {
            if (head >= (nelva_frame_t)wav->frames) {
                out[i*2] = 0.0f; 
                out[i*2+1] = 0.0f;
            } else {
                if (wav->channels == 1) {
                    out[i*2] = wav->data[head];
                    out[i*2+1] = wav->data[head];
                } else {
                    out[i*2] = wav->data[head * 2];
                    out[i*2+1] = wav->data[head * 2 + 1];
                }
                head++;
            }
        }
        /* Update the shared transport position */
        atomic_store(&data->transport->position, head);
    } else {
        /* Output silence */
        for (u32 i = 0; i < n_frames * 2; i++) out[i] = 0.0f;
    }

    pw_stream_queue_buffer(data->stream, b);
}

static void on_stream_state_changed(void *userdata, enum pw_stream_state old, enum pw_stream_state state, const char *error) {
    (void)userdata; (void)old;
    if (state == PW_STREAM_STATE_ERROR) NELVA_LOG_ERROR("PipeWire stream error: %s", error);
}

static const struct pw_stream_events stream_events = {
    PW_VERSION_STREAM_EVENTS,
    .state_changed = on_stream_state_changed,
    .process = on_process,
};

struct pw_data *nelva_audio_start(nelva_transport_t *transport, nelva_ring_t *cmd_ring) {
    pw_init(NULL, NULL);
    struct pw_data *data = calloc(1, sizeof(*data));
    data->loop = pw_main_loop_new(NULL);
    data->transport = transport;
    data->cmd_ring = cmd_ring;

    data->stream = pw_stream_new_simple(
        pw_main_loop_get_loop(data->loop), "nelva-daw",
        pw_properties_new(
            PW_KEY_MEDIA_TYPE, "Audio", 
            PW_KEY_MEDIA_CATEGORY, "Playback", 
            PW_KEY_NODE_LATENCY, "256/48000", 
            NULL),
        &stream_events, data);

    struct spa_audio_info_raw info = {0};
    info.format = SPA_AUDIO_FORMAT_F32;
    info.rate = 48000;
    info.channels = 2;
    
    u8 buffer[1024];
    struct spa_pod_builder b = SPA_POD_BUILDER_INIT(buffer, sizeof(buffer));
    const struct spa_pod *params[1] = { spa_format_audio_raw_build(&b, SPA_PARAM_EnumFormat, &info) };

    pw_stream_connect(data->stream, PW_DIRECTION_OUTPUT, PW_ID_ANY, PW_STREAM_FLAG_RT_PROCESS, params, 1);
    NELVA_LOG_INFO("Audio engine started on PipeWire");
    return data;
}

struct pw_main_loop *pw_data_get_loop(struct pw_data *d) {
    return d->loop;
}