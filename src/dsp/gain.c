#include "nelva/dsp/gain.h"
#include "nelva/core/log.h"

#if defined(__x86_64__) || defined(__i386__)
#  include <cpuid.h>
#  define NELVA_HAVE_CPUID 1
#endif

/* ---- Scalar reference ------------------------------------------------ */

void nelva_gain_c(f32 *buffer, nelva_size_t frames, f32 gain) {
    for (nelva_size_t i = 0; i < frames; i++) {
        buffer[i] *= gain;
    }
}

/*
 * Weak fallbacks for the SIMD kernels. If a real implementation is linked
 * in (from gain_avx2.c / gain_sse42.c), the strong definition wins and
 * these are discarded. Otherwise they behave exactly like nelva_gain_c,
 * so output is identical regardless of which CPU path is selected.
 *
 * TODO: replace with real AVX2 / SSE4.2 kernels in separate TUs compiled
 *       with -mavx2 / -msse4.2 (or __attribute__((target(...)))).
 */
__attribute__((weak))
void nelva_gain_avx2(f32 *buffer, nelva_size_t frames, f32 gain) {
    for (nelva_size_t i = 0; i < frames; i++) buffer[i] *= gain;
}

__attribute__((weak))
void nelva_gain_sse42(f32 *buffer, nelva_size_t frames, f32 gain) {
    for (nelva_size_t i = 0; i < frames; i++) buffer[i] *= gain;
}

/* ---- Dispatch -------------------------------------------------------- */

static nelva_gain_fn g_kernel = NULL;

nelva_gain_fn nelva_gain_get_kernel(void) {
    if (g_kernel) return g_kernel;

#if defined(NELVA_HAVE_CPUID)
    unsigned int eax, ebx, ecx, edx;

    /* AVX2: CPUID leaf 7, EBX bit 5 */
    if (__get_cpuid_max(0, NULL) >= 7) {
        __cpuid_count(7, 0, eax, ebx, ecx, edx);
        if (ebx & (1u << 5)) {
            g_kernel = nelva_gain_avx2;
            NELVA_LOG_INFO("DSP: Using AVX2 gain kernel");
            return g_kernel;
        }
    }

    /* SSE4.2: CPUID leaf 1, ECX bit 20 */
    __get_cpuid(1, &eax, &ebx, &ecx, &edx);
    if (ecx & (1u << 20)) {
        g_kernel = nelva_gain_sse42;
        NELVA_LOG_INFO("DSP: Using SSE4.2 gain kernel");
        return g_kernel;
    }
#endif

    g_kernel = nelva_gain_c;
    NELVA_LOG_INFO("DSP: Using C gain kernel (fallback)");
    return g_kernel;
}