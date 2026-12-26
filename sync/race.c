/* ./minios sync race -t THREADS -n INCREMENTS [--unsafe]
 * T threads increment one shared counter N times each. */
#include <stdio.h>
#include <string.h>

#include "sync.h"
#include "util.h"

#define MAX_TOTAL 100000000L /* keeps the slowest (locked) run under 30 s */

/* volatile makes the compiler emit a separate load, add and store for each
 * increment instead of folding the loop into one addition. It does NOT make
 * the increment atomic: that is what the race demonstrates. */
static volatile long counter;
static pthread_mutex_t counter_lock = PTHREAD_MUTEX_INITIALIZER;
static int increments;

static void *add_unsafe(void *arg)
{
    (void)arg;
    for (int i = 0; i < increments; i++)
        counter = counter + 1; /* load, add, store: another thread can run in between */
    return NULL;
}

static void *add_locked(void *arg)
{
    (void)arg;
    for (int i = 0; i < increments; i++) {
        pthread_mutex_lock(&counter_lock);
        counter = counter + 1;
        pthread_mutex_unlock(&counter_lock);
    }
    return NULL;
}

int cmd_race(int argc, char **argv)
{
    int threads = 0, unsafe = 0;
    for (int i = 3; i < argc; i++) {
        if (strcmp(argv[i], "-t") == 0)
            threads = opt_int(argc, argv, &i, 1);
        else if (strcmp(argv[i], "-n") == 0)
            increments = opt_int(argc, argv, &i, 1);
        else if (strcmp(argv[i], "--unsafe") == 0)
            unsafe = 1;
        else
            die("sync race: unexpected argument '%s'", argv[i]);
    }
    if (threads == 0 || increments == 0)
        die("sync race: -t THREADS and -n INCREMENTS are required");
    if (threads > MAX_THREADS - 1)
        die("sync race: at most %d threads", MAX_THREADS - 1);
    long expected = (long)threads * increments;
    if (expected > MAX_TOTAL)
        die("sync race: at most %ld increments in total", MAX_TOTAL);

    pthread_t t[MAX_THREADS];
    clock_start();
    for (int i = 0; i < threads; i++)
        start_thread(&t[i], unsafe ? add_unsafe : add_locked, NULL);
    for (int i = 0; i < threads; i++)
        pthread_join(t[i], NULL);
    double elapsed = now_s();

    long actual = counter;
    printf("mode:     %s\n", unsafe ? "unsafe (no lock)" : "mutex");
    printf("expected: %ld\n", expected);
    printf("actual:   %ld\n", actual);
    printf("lost:     %ld\n", expected - actual);
    printf("elapsed:  %.4f s\n", elapsed);
    return !unsafe && actual != expected;
}
