/* Clock, event log and random sleeps for the thread demos. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "gen.h"
#include "sync.h"
#include "util.h"

static struct timespec t0;

void clock_start(void)
{
    clock_gettime(CLOCK_MONOTONIC, &t0);
}

double now_s(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)(t.tv_sec - t0.tv_sec) + (double)(t.tv_nsec - t0.tv_nsec) / 1e9;
}

void event(const char *fmt, ...)
{
    va_list ap;
    printf("[%.4f] ", now_s());
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    putchar('\n');
}

uint32_t thread_seed(int seed, int id)
{
    /* Spread neighbouring ids apart, then discard one draw. */
    uint32_t s = ((uint32_t)seed * 7919u + (uint32_t)id * 104729u) & 0x7fffffff;
    gen_next_r(&s, 2);
    return s;
}

void random_sleep(uint32_t *rng, int max_us)
{
    if (max_us <= 0)
        return;
    struct timespec d = {0, (long)gen_next_r(rng, (uint32_t)max_us + 1) * 1000L};
    nanosleep(&d, NULL);
}

int sleep_limit(long steps, int wanted_us)
{
    long us = 8000000L / (steps > 0 ? steps : 1);
    if (us > wanted_us)
        us = wanted_us;
    return us < 20 ? 0 : (int)us; /* shorter sleeps are only overhead */
}

void start_thread(pthread_t *t, void *(*fn)(void *), void *arg)
{
    if (pthread_create(t, NULL, fn, arg) != 0)
        die("cannot create a thread");
}

int cmd_sync(int argc, char **argv)
{
    if (argc < 3)
        die("sync: missing problem (race, pc, philo or barber)");
    const char *p = argv[2];
    if (strcmp(p, "race") == 0)
        return cmd_race(argc, argv);
    if (strcmp(p, "pc") == 0)
        return cmd_pc(argc, argv);
    if (strcmp(p, "philo") == 0)
        return cmd_philo(argc, argv);
    if (strcmp(p, "barber") == 0)
        return cmd_barber(argc, argv);
    /* Variant problems assigned to other students. */
    if (strcmp(p, "rw") == 0 || strcmp(p, "smokers") == 0)
        return not_implemented();
    die("sync: unknown problem '%s'", p);
}
