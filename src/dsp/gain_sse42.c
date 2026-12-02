#include "nelva/dsp/gain.h"
#include <immintrin.h>

void nelva_gain_sse42(f32 *buffer, nelva_size_t frames, f32 gain) {
    __m128 g = _mm_set1_ps(gain);
    nelva_size_t i = 0;
    for (; i + 4 <= frames; i += 4) {
        __m128 v = _mm_loadu_ps(buffer + i);
        _mm_storeu_ps(buffer + i, _mm_mul_ps(v, g));
    }
    for (; i < frames; i++) buffer[i] *= gain;
}