#include "gen.h"

uint32_t gen_next_r(uint32_t *state, uint32_t k)
{
    *state = (*state * 1103515245u + 12345u) & 0x7fffffff;
    return (*state >> 16) % k;
}

static uint32_t x; /* state of the single-threaded generator */

void gen_seed(uint32_t seed)
{
    x = seed & 0x7fffffff;
}

uint32_t gen_next(uint32_t k)
{
    return gen_next_r(&x, k);
}
