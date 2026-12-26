/* ./minios sync barber -c CHAIRS -n CUSTOMERS [--seed S]
 *
 * Sleeping barber. The semaphores and what one unit of each means:
 *   customers  a customer sits in the waiting room (barber sleeps on 0)
 *   invite     the barber calls one waiting customer to the barber chair
 *   seated     that customer now sits in the barber chair
 *   cut_done   the haircut is finished
 *   chair_free the customer has left the barber chair
 * seated and chair_free make barber and customer meet at both ends of the
 * haircut, so there is always exactly one customer in the barber chair.
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "sync.h"
#include "util.h"

#define MAX_CUSTOMERS 20000
#define MAX_LIVE (MAX_THREADS - 4) /* customer threads alive at one time */

static csem_t customers, invite, seated, cut_done, chair_free;

/* Shop state, protected by lock. */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int waiting;   /* customers in the waiting room */
static int in_chair;  /* id of the customer in the barber chair, 0 = none */
static int served, turned_away, max_waiting;
static int closing;

static int chairs, total, max_sleep; /* constant while the threads run */

typedef struct {
    pthread_t thread;
    int id;
} customer_t;

static void *barber(void *arg)
{
    uint32_t rng = *(uint32_t *)arg;
    for (;;) {
        pthread_mutex_lock(&lock);
        if (waiting == 0 && !closing)
            event("barber sleeps");
        pthread_mutex_unlock(&lock);

        csem_wait(&customers);

        pthread_mutex_lock(&lock);
        if (waiting == 0) { /* only the closing signal arrives with nobody waiting */
            assert(closing);
            event("barber goes home");
            pthread_mutex_unlock(&lock);
            return NULL;
        }
        pthread_mutex_unlock(&lock);

        csem_post(&invite);
        csem_wait(&seated);

        pthread_mutex_lock(&lock);
        int id = in_chair;
        assert(id != 0); /* the barber never cuts without a customer */
        event("barber starts cutting C%d", id);
        pthread_mutex_unlock(&lock);

        random_sleep(&rng, 2 * max_sleep); /* the haircut */

        pthread_mutex_lock(&lock);
        assert(in_chair == id);
        served++;
        event("barber finishes C%d (served=%d)", id, served);
        pthread_mutex_unlock(&lock);
        csem_post(&cut_done);
        csem_wait(&chair_free);
    }
}

static void *customer(void *arg)
{
    int id = ((customer_t *)arg)->id;

    pthread_mutex_lock(&lock);
    if (waiting == chairs) {
        turned_away++;
        event("C%d leaves, all chairs taken (turned away=%d)", id, turned_away);
        pthread_mutex_unlock(&lock);
        return NULL;
    }
    waiting++;
    assert(waiting >= 1 && waiting <= chairs);
    if (waiting > max_waiting)
        max_waiting = waiting;
    event("C%d waits (waiting=%d/%d)", id, waiting, chairs);
    pthread_mutex_unlock(&lock);
    csem_post(&customers); /* wakes the barber if he is asleep */

    csem_wait(&invite);
    pthread_mutex_lock(&lock);
    waiting--;
    assert(waiting >= 0);
    assert(in_chair == 0);
    in_chair = id;
    pthread_mutex_unlock(&lock);
    csem_post(&seated);

    csem_wait(&cut_done);
    pthread_mutex_lock(&lock);
    assert(in_chair == id);
    in_chair = 0;
    pthread_mutex_unlock(&lock);
    csem_post(&chair_free);
    return NULL;
}

int cmd_barber(int argc, char **argv)
{
    int seed = 1;
    for (int i = 3; i < argc; i++) {
        if (strcmp(argv[i], "-c") == 0)
            chairs = opt_int(argc, argv, &i, 1);
        else if (strcmp(argv[i], "-n") == 0)
            total = opt_int(argc, argv, &i, 1);
        else if (strcmp(argv[i], "--seed") == 0)
            seed = opt_int(argc, argv, &i, 0);
        else
            die("sync barber: unexpected argument '%s'", argv[i]);
    }
    if (chairs == 0 || total == 0)
        die("sync barber: -c CHAIRS and -n CUSTOMERS are required");
    if (total > MAX_CUSTOMERS)
        die("sync barber: at most %d customers", MAX_CUSTOMERS);

    csem_init(&customers, 0);
    csem_init(&invite, 0);
    csem_init(&seated, 0);
    csem_init(&cut_done, 0);
    csem_init(&chair_free, 0);
    max_sleep = sleep_limit(total, 4000);

    uint32_t arrivals = thread_seed(seed, 0), cutting = thread_seed(seed, 1);
    pthread_t b;
    clock_start();
    start_thread(&b, barber, &cutting);

    /* A ring of customer threads: before slot k is reused, its previous
     * customer is joined, so the thread limit is never exceeded. */
    customer_t c[MAX_LIVE];
    for (int i = 0; i < total; i++) {
        customer_t *slot = &c[i % MAX_LIVE];
        if (i >= MAX_LIVE)
            pthread_join(slot->thread, NULL);
        random_sleep(&arrivals, max_sleep); /* time until the next arrival */
        slot->id = i + 1;
        start_thread(&slot->thread, customer, slot);
    }
    for (int i = total > MAX_LIVE ? total - MAX_LIVE : 0; i < total; i++)
        pthread_join(c[i % MAX_LIVE].thread, NULL);

    pthread_mutex_lock(&lock);
    closing = 1;
    pthread_mutex_unlock(&lock);
    csem_post(&customers);
    pthread_join(b, NULL);

    csem_destroy(&customers);
    csem_destroy(&invite);
    csem_destroy(&seated);
    csem_destroy(&cut_done);
    csem_destroy(&chair_free);

    assert(served + turned_away == total);
    printf("\nserved: %d, turned away: %d, customers: %d\n", served, turned_away, total);
    printf("most customers waiting: %d of %d chairs\n", max_waiting, chairs);
    printf("VERIFIED: served + turned away = %d\n", total);
    return 0;
}
