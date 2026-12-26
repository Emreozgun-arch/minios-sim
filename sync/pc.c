/* ./minios sync pc -p PRODUCERS -c CONSUMERS -b BUFFER -n ITEMS [--seed S]
 *
 * Bounded buffer with two counting semaphores and one mutex:
 *   empty = free slots,  full = filled slots,  lock = protects the buffer.
 * A producer waits on empty and posts full; a consumer does the reverse.
 * The semaphore wait must come BEFORE the lock: a producer that slept on
 * empty while holding the lock would keep every consumer out for ever.
 */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sync.h"
#include "util.h"

#define MAX_ITEMS 1000000

static csem_t empty, full;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;

/* Everything below is protected by lock. */
static int *buf;
static int in, out, count; /* next put, next take, items inside */
static int next_item = 1;  /* next item to be produced */
static int to_take;        /* items no consumer has claimed yet */
static int max_count;
static int *taken;         /* taken[i] = how often item i was consumed */

static int size, items; /* constant while the threads run */
static int max_sleep;

typedef struct {
    pthread_t thread;
    int id;
    uint32_t rng;
} worker_t;

static void check_bounds(void)
{
    assert(count >= 0 && count <= size);
    if (count > max_count)
        max_count = count;
}

static void *producer(void *arg)
{
    worker_t *w = arg;
    for (;;) {
        pthread_mutex_lock(&lock);
        int item = next_item <= items ? next_item++ : 0;
        pthread_mutex_unlock(&lock);
        if (item == 0)
            return NULL;
        random_sleep(&w->rng, max_sleep); /* "producing" */

        csem_wait(&empty);
        pthread_mutex_lock(&lock);
        buf[in] = item;
        in = (in + 1) % size;
        count++;
        check_bounds();
        event("P%d put item %d (count=%d/%d)", w->id, item, count, size);
        pthread_mutex_unlock(&lock);
        csem_post(&full);
    }
}

static void *consumer(void *arg)
{
    worker_t *w = arg;
    for (;;) {
        /* Claim one item first, so that no consumer waits for an item
         * that will never be produced and all of them can finish. */
        pthread_mutex_lock(&lock);
        int claimed = to_take > 0;
        if (claimed)
            to_take--;
        pthread_mutex_unlock(&lock);
        if (!claimed)
            return NULL;

        csem_wait(&full);
        pthread_mutex_lock(&lock);
        int item = buf[out];
        out = (out + 1) % size;
        count--;
        check_bounds();
        assert(item >= 1 && item <= items);
        taken[item]++;
        event("C%d took item %d (count=%d/%d)", w->id, item, count, size);
        pthread_mutex_unlock(&lock);
        csem_post(&empty);

        random_sleep(&w->rng, max_sleep); /* "consuming" */
    }
}

/* Every item exactly once: checks the count, the checksum and each item. */
static int verify(void)
{
    long total = 0, sum = 0;
    int wrong = 0;
    for (int i = 1; i <= items; i++) {
        total += taken[i];
        sum += (long)taken[i] * i;
        if (taken[i] != 1)
            wrong++;
    }
    long want = (long)items * (items + 1) / 2;
    printf("\nconsumed: %ld of %d items\n", total, items);
    printf("checksum: %ld (expected %ld)\n", sum, want);
    printf("buffer count: largest %d of %d, at the end %d\n", max_count, size, count);
    int ok = wrong == 0 && total == items && sum == want && count == 0;
    printf(ok ? "VERIFIED: every item consumed exactly once\n"
              : "FAILED: %d items not consumed exactly once\n", wrong);
    return ok;
}

int cmd_pc(int argc, char **argv)
{
    int producers = 0, consumers = 0, seed = 1;
    for (int i = 3; i < argc; i++) {
        if (strcmp(argv[i], "-p") == 0)
            producers = opt_int(argc, argv, &i, 1);
        else if (strcmp(argv[i], "-c") == 0)
            consumers = opt_int(argc, argv, &i, 1);
        else if (strcmp(argv[i], "-b") == 0)
            size = opt_int(argc, argv, &i, 1);
        else if (strcmp(argv[i], "-n") == 0)
            items = opt_int(argc, argv, &i, 1);
        else if (strcmp(argv[i], "--seed") == 0)
            seed = opt_int(argc, argv, &i, 0);
        else
            die("sync pc: unexpected argument '%s'", argv[i]);
    }
    if (producers == 0 || consumers == 0 || size == 0 || items == 0)
        die("sync pc: -p, -c, -b and -n are required");
    if (producers > MAX_THREADS || consumers > MAX_THREADS ||
        producers + consumers > MAX_THREADS - 1)
        die("sync pc: at most %d producers and consumers together", MAX_THREADS - 1);
    if (items > MAX_ITEMS || size > MAX_ITEMS)
        die("sync pc: at most %d items and buffer slots", MAX_ITEMS);

    buf = calloc((size_t)size, sizeof *buf);
    taken = calloc((size_t)items + 1, sizeof *taken);
    if (buf == NULL || taken == NULL)
        die("out of memory");
    to_take = items;
    max_sleep = sleep_limit(items, 2000);
    csem_init(&empty, size);
    csem_init(&full, 0);

    worker_t w[MAX_THREADS];
    int n = producers + consumers;
    clock_start();
    for (int i = 0; i < n; i++) {
        int is_producer = i < producers;
        w[i].id = is_producer ? i + 1 : i - producers + 1;
        w[i].rng = thread_seed(seed, i);
        start_thread(&w[i].thread, is_producer ? producer : consumer, &w[i]);
    }
    for (int i = 0; i < n; i++)
        pthread_join(w[i].thread, NULL);

    int ok = verify();
    csem_destroy(&empty);
    csem_destroy(&full);
    free(buf);
    free(taken);
    return !ok;
}
