#ifndef MINIOS_UTIL_H
#define MINIOS_UTIL_H

/* Print a one-line error to stderr and exit with status 1. */
_Noreturn void die(const char *fmt, ...);

/* Print "not implemented" and return exit status 1. */
int not_implemented(void);

/* Parse a non-negative integer; returns 0 on success, -1 on error. */
int parse_int(const char *s, int *out);

/* Reads the integer after option argv[*i] and advances *i past it.
 * Exits with an error if it is missing, malformed or below min. */
int opt_int(int argc, char **argv, int *i, int min);

#endif
