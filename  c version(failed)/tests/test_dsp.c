#include "nelva/dsp/gain.h"
#include "nelva/core/log.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define FRAMES 1000
#define ITERATIONS 10000

/* Simple PRNG for reproducibility */
static u32 rng_state = 12345;
static f32 rng_float(void) {
    rng_state = rng_state * 1103515245 + 12345;
    return (f32)(rng_state & 0xFFFFFF) / (f32)0xFFFFFF * 2.0f - 1.0f;
}

static int compare_buffers(const f32 *a, const f32 *b, int frames, const char *name) {
    for (int i = 0; i < frames; i++) {
        /* Bit-for-bit comparison */
        if (memcmp(&a[i], &b[i], sizeof(f32)) != 0) {
            printf("FAIL: %s mismatch at %d (a=%f, b=%f)\n", name, i, a[i], b[i]);
            return 0;
        }
    }
    return 1;
}

int main(void) {
    nelva_log_init(NELVA_LOG_NONE);

    f32 *buf_ref = malloc(FRAMES * sizeof(f32));
    f32 *buf_test = malloc(FRAMES * sizeof(f32));
    assert(buf_ref && buf_test);

    nelva_gain_fn kernel = nelva_gain_get_kernel();
    printf("  Testing kernel: ");
    if (kernel == nelva_gain_avx2) printf("AVX2\n");
    else if (kernel == nelva_gain_sse42) printf("SSE4.2\n");
    else printf("C\n");

    for (int iter = 0; iter < ITERATIONS; iter++) {
        /* Fill with random data */
        for (int i = 0; i < FRAMES; i++) buf_ref[i] = rng_float();
        memcpy(buf_test, buf_ref, FRAMES * sizeof(f32));

        f32 gain = rng_float();

        /* Run reference and optimized */
        nelva_gain_c(buf_ref, FRAMES, gain);
        kernel(buf_test, FRAMES, gain);

        if (!compare_buffers(buf_ref, buf_test, FRAMES, "gain")) {
            free(buf_ref); free(buf_test);
            return 1;
        }
    }

    free(buf_ref);
    free(buf_test);
    printf("  [OK] DSP differential test (10M operations)\n");
    return 0;
}