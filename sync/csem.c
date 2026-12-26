/* Counting semaphore using only pthread_mutex_t and pthread_cond_t. */
#include "sync.h"

void csem_init(csem_t *s, int value)
{
    pthread_mutex_init(&s->lock, NULL);
    pthread_cond_init(&s->nonzero, NULL);
    s->value = value;
}

void csem_wait(csem_t *s)
{
    pthread_mutex_lock(&s->lock);
    /* A loop, not an if: the wakeup may be spurious, or another thread
     * may have taken the unit before this one got the lock back. */
    while (s->value == 0)
        pthread_cond_wait(&s->nonzero, &s->lock);
    s->value--;
    pthread_mutex_unlock(&s->lock);
}

void csem_post(csem_t *s)
{
    pthread_mutex_lock(&s->lock);
    s->value++;
    pthread_cond_signal(&s->nonzero); /* one unit, so one waiter is enough */
    pthread_mutex_unlock(&s->lock);
}

void csem_destroy(csem_t *s)
{
    pthread_cond_destroy(&s->nonzero);
    pthread_mutex_destroy(&s->lock);
}
