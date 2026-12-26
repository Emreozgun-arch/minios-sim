#include "util.h"

#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

void die(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    fputs("minios: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
    exit(1);
}

int not_implemented(void)
{
    puts("not implemented");
    return 1;
}

int parse_int(const char *s, int *out)
{
    if (s == NULL || *s == '\0')
        return -1;
    errno = 0;
    char *end;
    long v = strtol(s, &end, 10);
    if (errno != 0 || *end != '\0' || v < 0 || v > INT_MAX)
        return -1;
    *out = (int)v;
    return 0;
}

int opt_int(int argc, char **argv, int *i, int min)
{
    if (*i + 1 >= argc)
        die("option %s needs a value", argv[*i]);
    int v;
    if (parse_int(argv[*i + 1], &v) != 0 || v < min)
        die("invalid value '%s' for %s", argv[*i + 1], argv[*i]);
    (*i)++;
    return v;
}
