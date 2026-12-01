/*
 * Nelva - lightweight digital audio workstation
 * Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef NELVA_AUDIO_RING_H
#define NELVA_AUDIO_RING_H

#include "nelva/core/types.h"
#include "nelva/core/result.h"

typedef struct nelva_ring nelva_ring_t;

nelva_ring_t *nelva_ring_create(nelva_size_t capacity, nelva_size_t elem_size);
void nelva_ring_destroy(nelva_ring_t *ring);
nelva_result_t nelva_ring_push(nelva_ring_t *ring, const void *data);
nelva_result_t nelva_ring_pop(nelva_ring_t *ring, void *out);
nelva_size_t nelva_ring_size(const nelva_ring_t *ring);

#endif /* NELVA_AUDIO_RING_H */