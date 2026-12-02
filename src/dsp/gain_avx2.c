#include "nelva/dsp/gain.h"
#include <immintrin.h>

void nelva_gain_avx2(f32 *buffer, nelva_size_t frames, f32 gain) {
    __m256 g = _mm256_set1_ps(gain);
    nelva_size_t i = 0;
    for (; i + 8 <= frames; i += 8) {
        __m256 v = _mm256_loadu_ps(buffer + i);
        _mm256_storeu_ps(buffer + i, _mm256_mul_ps(v, g));
    }
    for (; i < frames; i++) buffer[i] *= gain;
}