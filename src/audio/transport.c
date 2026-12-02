#include "nelva/audio/transport.h"
#include <stdatomic.h>

void nelva_transport_init(nelva_transport_t *t) {
    atomic_init(&t->state, NELVA_TRANSPORT_STOPPED);
    atomic_init(&t->position, 0);
    atomic_init(&t->bpm, 120);
}

void nelva_transport_apply_msg(nelva_transport_t *t, const nelva_transport_msg_t *msg) {
    switch (msg->cmd) {
        case NELVA_CMD_PLAY:
            atomic_store(&t->state, NELVA_TRANSPORT_PLAYING);
            break;
        case NELVA_CMD_STOP:
            atomic_store(&t->state, NELVA_TRANSPORT_STOPPED);
            atomic_store(&t->position, 0); /* Reset playhead on stop */
            break;
        case NELVA_CMD_PAUSE:
            atomic_store(&t->state, NELVA_TRANSPORT_PAUSED);
            break;
        case NELVA_CMD_SEEK:
            atomic_store(&t->position, msg->param);
            break;
    }
}