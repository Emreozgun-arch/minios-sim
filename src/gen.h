#ifndef MINIOS_GEN_H
#define MINIOS_GEN_H

#include <stdint.h>

/* The generator given in the brief (§8.2). All personal data comes from it. */
void gen_seed(uint32_t seed);
uint32_t gen_next(uint32_t k); /* next number in 0..k-1 */

/* The same generator with the state owned by the caller, so that every
 * thread can have its own and no state is shared. */
uint32_t gen_next_r(uint32_t *state, uint32_t k);

int cmd_variant(int argc, char **argv);

#endif
