#include "nelva/core/mem.h"
#include "nelva/core/log.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    nelva_log_init(NELVA_LOG_NONE);

    void *p = nelva_mem_alloc(4096, false, false);
    assert(p);
    memset(p, 0xAB, 4096);
    nelva_mem_release(p, 4096);
    nelva_mem_free(p, 4096, false);

    void *q = nelva_mem_alloc(4096 * 4, true, false);
    assert(q);
    nelva_mem_prefetch(q, 4096 * 4);
    nelva_mem_free(q, 4096 * 4, false);

    printf("  [OK] mem\n");
    return 0;
}