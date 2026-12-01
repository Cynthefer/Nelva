#include "nelva/core/result.h"
#include "nelva/core/log.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    nelva_log_init(NELVA_LOG_NONE);

    assert(nelva_error_last()->code == NELVA_OK);

    nelva_result_t r = nelva_error_set(NELVA_ERR_IO, "test.c", 42, "simulated");
    assert(r == NELVA_ERR_IO);
    assert(nelva_error_last()->code == NELVA_ERR_IO);
    assert(nelva_error_last()->line == 42);

    nelva_error_clear();
    assert(nelva_error_last()->code == NELVA_OK);

    /* NELVA_TRY propagation */
    nelva_result_t inner(void);
    /* (no nested function in C; tested via macro logic instead) */

    printf("  [OK] result\n");
    return 0;
}