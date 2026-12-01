#include "nelva/dsp/gain.h"
#include "nelva/core/log.h"
#include <cpuid.h>

void nelva_gain_c(f32 *buffer, nelva_size_t frames, f32 gain) {
    for (nelva_size_t i = 0; i < frames; i++) {
        buffer[i] *= gain;
    }
}

static nelva_gain_fn g_kernel = NULL;

nelva_gain_fn nelva_gain_get_kernel(void) {
    if (g_kernel) return g_kernel;

    unsigned int eax, ebx, ecx, edx;
    /* Check AVX2 (Leaf 7, EBX bit 5) */
    if (__get_cpuid_max(0, NULL) >= 7) {
        __cpuid_count(7, 0, eax, ebx, ecx, edx);
        if (ebx & (1 << 5)) {
            g_kernel = nelva_gain_avx2;
            NELVA_LOG_INFO("DSP: Using AVX2 gain kernel");
            return g_kernel;
        }
    }

    /* Check SSE4.2 (Leaf 1, ECX bit 20) */
    __get_cpuid(1, &eax, &ebx, &ecx, &edx);
    if (ecx & (1 << 20)) {
        g_kernel = nelva_gain_sse42;
        NELVA_LOG_INFO("DSP: Using SSE4.2 gain kernel");
        return g_kernel;
    }

    g_kernel = nelva_gain_c;
    NELVA_LOG_INFO("DSP: Using C gain kernel (fallback)");
    return g_kernel;
}