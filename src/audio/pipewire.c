#include "nelva/core/log.h"
#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>
#include <stdlib.h>
#include "nelva/dsp/gain.h"

struct pw_data {
    struct pw_main_loop *loop;
    struct pw_stream *stream;
};

static void on_process(void *userdata) {
    struct pw_data *data = userdata;
    struct pw_buffer *b;
    struct spa_buffer *buf;
    f32 *samples;

    if ((b = pw_stream_dequeue_buffer(data->stream)) == NULL) return;

    buf = b->buffer;
    samples = buf->datas[0].data;
    if (!samples) return;

    u32 n_frames = buf->datas[0].chunk->size / sizeof(f32);

    /* Fill with silence (eventually, this is where the graph renders) */
    for (u32 i = 0; i < n_frames; i++) samples[i] = 0.0f;

    /* Apply a DSP kernel to prove assembly is running */
    nelva_gain_fn gain = nelva_gain_get_kernel();
    gain(samples, n_frames, 1.0f);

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

void nelva_audio_start(void) {
    pw_init(NULL, NULL);
    
    struct pw_data *data = calloc(1, sizeof(*data));
    data->loop = pw_main_loop_new(NULL);

    data->stream = pw_stream_new_simple(
        pw_main_loop_get_loop(data->loop),
        "nelva-daw",
        pw_properties_new(
            PW_KEY_MEDIA_TYPE, "Audio",
            PW_KEY_MEDIA_CATEGORY, "Playback",
            PW_KEY_MEDIA_ROLE, "Production",
            PW_KEY_NODE_LATENCY, "256/48000", /* 256 frames @ 48kHz */
            NULL),
        &stream_events,
        data);

    const struct spa_pod *params[1];
    u8 buffer[1024];
    struct spa_pod_builder b = SPA_POD_BUILDER_INIT(buffer, sizeof(buffer));
    
    struct spa_audio_info_raw info = {0};
    info.format = SPA_AUDIO_FORMAT_F32;
    info.rate = 48000;
    info.channels = 2;

    params[0] = spa_format_audio_raw_build(&b, SPA_PARAM_EnumFormat, &info);

    pw_stream_connect(data->stream, PW_DIRECTION_OUTPUT, PW_ID_ANY,
                      PW_STREAM_FLAG_RT_PROCESS, params, 1);

    NELVA_LOG_INFO("Audio engine started on PipeWire");
    
    pw_main_loop_run(data->loop);
}