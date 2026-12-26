#ifndef MINIOS_SYNC_H
#define MINIOS_SYNC_H

#include <pthread.h>
#include <stdint.h>

#define MAX_THREADS 64 /* safety rule of the brief, main thread included */

/* ---- counting semaphore built from a mutex and a condition variable ---- */

typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t nonzero;
    int value; /* never negative */
} csem_t;

void csem_init(csem_t *s, int value);
void csem_wait(csem_t *s);
void csem_post(csem_t *s);
void csem_destroy(csem_t *s);

/* ---- helpers shared by the thread demos ---- */

/* Starts the clock used by now_s() and event(). */
void clock_start(void);
double now_s(void);

/* Prints "[seconds] message". Call it while holding the lock that protects
 * the state being described, so that the log order is the real order. */
void event(const char *fmt, ...);

/* Per-thread random state: thread number `id` of a run with --seed. */
uint32_t thread_seed(int seed, int id);

/* Sleeps 0..max_us microseconds; does nothing when max_us is 0. */
void random_sleep(uint32_t *rng, int max_us);

/* Longest random sleep that keeps `steps` sleeps in a row below about
 * 8 seconds, so every command ends well within the 30 second limit. */
int sleep_limit(long steps, int wanted_us);

void start_thread(pthread_t *t, void *(*fn)(void *), void *arg);

/* ---- subcommands ---- */

int cmd_race(int argc, char **argv);
int cmd_pc(int argc, char **argv);
int cmd_philo(int argc, char **argv);
int cmd_barber(int argc, char **argv);
int cmd_sync(int argc, char **argv);

#endif
