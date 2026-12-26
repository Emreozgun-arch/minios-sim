/* ./minios sync philo -n PHILOSOPHERS -m MEALS --strategy naive|ordered|waiter [--seed S]
 *
 * Fork i lies to the left of philosopher i, fork (i+1) mod n to the right.
 *   naive    left fork, then right fork: can deadlock (circular wait)
 *   ordered  lower-numbered fork first: no circular wait is possible
 *   waiter   at most n-1 philosophers at the table: one can always eat
 * A watchdog thread reports a deadlock after 2 seconds without progress.
 */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "sync.h"
#include "util.h"

#define MAX_PHILO (MAX_THREADS - 2) /* main thread and watchdog */
#define STALL_S 2.0
#define NAIVE_GAP_US 10000 /* pause between the two forks in naive mode */

typedef enum { NAIVE, ORDERED, WAITER } strategy_t;

typedef struct {
    pthread_t thread;
    int id;
    uint32_t rng;
    int meals;           /* written only by its own thread */
    double longest_wait; /* hungry until both forks held, same */
} philo_t;

static csem_t forks[MAX_PHILO]; /* each fork is a semaphore with value 1 */
static csem_t seats;            /* waiter strategy: n-1 places */
static philo_t ph[MAX_PHILO];
static int n, meals, max_sleep;
static strategy_t strategy;

/* What the watchdog looks at, protected by lock. */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int holder[MAX_PHILO];   /* who holds fork f, -1 = on the table */
static int wants[MAX_PHILO];    /* fork philosopher i waits for, or -1 */
static double last_progress;
static int finished;

static void take(int p, int f)
{
    pthread_mutex_lock(&lock);
    wants[p] = f;
    pthread_mutex_unlock(&lock);

    csem_wait(&forks[f]);

    pthread_mutex_lock(&lock);
    assert(holder[f] == -1); /* a fork is never in two hands */
    holder[f] = p;
    wants[p] = -1;
    last_progress = now_s();
    pthread_mutex_unlock(&lock);
}

static void put(int f)
{
    pthread_mutex_lock(&lock);
    holder[f] = -1;
    pthread_mutex_unlock(&lock);
    csem_post(&forks[f]);
}

static void *philosopher(void *arg)
{
    philo_t *me = arg;
    int left = me->id, right = (me->id + 1) % n;
    int first = left, second = right;
    if (strategy == ORDERED && right < left) {
        first = right; /* only the last philosopher is affected */
        second = left;
    }
    for (int i = 0; i < meals; i++) {
        double hungry = now_s();
        if (strategy == WAITER)
            csem_wait(&seats);
        take(me->id, first);
        if (strategy == NAIVE) {
            /* Holding one fork while the others take theirs makes the
             * circular wait appear in practically every run. */
            struct timespec gap = {0, NAIVE_GAP_US * 1000L};
            nanosleep(&gap, NULL);
        }
        take(me->id, second);
        double waited = now_s() - hungry;
        if (waited > me->longest_wait)
            me->longest_wait = waited;

        random_sleep(&me->rng, max_sleep); /* eating */
        me->meals++;
        put(second);
        put(first);
        if (strategy == WAITER)
            csem_post(&seats);
        random_sleep(&me->rng, max_sleep); /* thinking */
    }
    return NULL;
}

static void report_deadlock(void)
{
    printf("DEADLOCK suspected: no progress for %.0f seconds\n", STALL_S);
    for (int p = 0; p < n; p++) {
        printf("P%d holds", p);
        int held = 0;
        for (int f = 0; f < n; f++)
            if (holder[f] == p) {
                printf(" fork %d", f);
                held++;
            }
        if (held == 0)
            printf(" nothing");
        if (wants[p] >= 0)
            printf(", waits for fork %d (held by P%d)", wants[p], holder[wants[p]]);
        printf("\n");
    }
}

static void *watchdog(void *arg)
{
    (void)arg;
    for (;;) {
        struct timespec poll = {0, 50000000L}; /* 50 ms */
        nanosleep(&poll, NULL);
        pthread_mutex_lock(&lock);
        if (finished) {
            pthread_mutex_unlock(&lock);
            return NULL;
        }
        if (now_s() - last_progress >= STALL_S) {
            report_deadlock();
            exit(2); /* the philosophers can never be joined */
        }
        pthread_mutex_unlock(&lock);
    }
}

static int report_meals(void)
{
    double longest = 0;
    int ok = 1;
    printf("%-12s %6s %18s\n", "Philosopher", "Meals", "Longest wait (ms)");
    for (int i = 0; i < n; i++) {
        printf("P%-11d %6d %18.2f\n", i, ph[i].meals, ph[i].longest_wait * 1000);
        if (ph[i].longest_wait > longest)
            longest = ph[i].longest_wait;
        ok = ok && ph[i].meals == meals;
    }
    printf("\nLongest waiting time: %.2f ms\n", longest * 1000);
    printf(ok ? "VERIFIED: every philosopher ate %d meals\n"
              : "FAILED: not every philosopher ate %d meals\n", meals);
    return ok;
}

int cmd_philo(int argc, char **argv)
{
    const char *name = NULL;
    int seed = 1;
    for (int i = 3; i < argc; i++) {
        if (strcmp(argv[i], "-n") == 0)
            n = opt_int(argc, argv, &i, 2);
        else if (strcmp(argv[i], "-m") == 0)
            meals = opt_int(argc, argv, &i, 1);
        else if (strcmp(argv[i], "--seed") == 0)
            seed = opt_int(argc, argv, &i, 0);
        else if (strcmp(argv[i], "--strategy") == 0 && i + 1 < argc)
            name = argv[++i];
        else
            die("sync philo: unexpected argument '%s'", argv[i]);
    }
    if (n == 0 || meals == 0 || name == NULL)
        die("sync philo: -n, -m and --strategy are required");
    if (n > MAX_PHILO)
        die("sync philo: at most %d philosophers", MAX_PHILO);
    if ((long)n * meals > 100000)
        die("sync philo: at most 100000 meals in total");
    if (strcmp(name, "naive") == 0)
        strategy = NAIVE;
    else if (strcmp(name, "ordered") == 0)
        strategy = ORDERED;
    else if (strcmp(name, "waiter") == 0)
        strategy = WAITER;
    else
        die("sync philo: unknown strategy '%s'", name);
    if (strategy == NAIVE && meals > 1000)
        die("sync philo: at most 1000 meals each with the naive strategy");

    max_sleep = sleep_limit((long)n * meals, 1000);
    csem_init(&seats, n - 1);
    for (int i = 0; i < n; i++) {
        csem_init(&forks[i], 1);
        holder[i] = wants[i] = -1;
        ph[i].id = i;
        ph[i].rng = thread_seed(seed, i);
    }

    pthread_t dog;
    clock_start();
    start_thread(&dog, watchdog, NULL);
    for (int i = 0; i < n; i++)
        start_thread(&ph[i].thread, philosopher, &ph[i]);
    for (int i = 0; i < n; i++)
        pthread_join(ph[i].thread, NULL);
    pthread_mutex_lock(&lock);
    finished = 1;
    pthread_mutex_unlock(&lock);
    pthread_join(dog, NULL);

    for (int i = 0; i < n; i++)
        csem_destroy(&forks[i]);
    csem_destroy(&seats);
    return !report_meals();
}
