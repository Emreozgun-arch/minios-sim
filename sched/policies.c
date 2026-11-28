/* Scheduling policies. Each one plugs into the shared loop in sim.c. */
#include <string.h>

#include "sched.h"

/* FCFS and RR: the READY queue is kept in join order, so the head runs. */
static int pick_head(const sim_t *s)
{
    (void)s;
    return 0;
}

static int never_better(const sim_t *s, int a, int b)
{
    (void)s;
    (void)a;
    (void)b;
    return 0;
}

/* Keyed policies: the READY process with the smallest key runs.
 * Ties: earlier arrival into READY, then smaller pid (§4 A4). */
typedef int (*key_fn)(const pcb_t *p);

static int key_remaining(const pcb_t *p)
{
    /* For a READY process that has not started its burst this is the
     * length of its next CPU burst (SJF); for SRTF it is what is left. */
    return p->remaining;
}

static int pick_by_key(const sim_t *s, key_fn key)
{
    int best = 0;
    for (int k = 1; k < s->nready; k++) {
        const pcb_t *a = &s->w.p[s->ready[k]], *b = &s->w.p[s->ready[best]];
        int ka = key(a), kb = key(b);
        if (ka != kb) {
            if (ka < kb)
                best = k;
        } else if (a->ready_tick != b->ready_tick) {
            if (a->ready_tick < b->ready_tick)
                best = k;
        } else if (pid_cmp(a->pid, b->pid) < 0) {
            best = k;
        }
    }
    return best;
}

static int pick_sjf(const sim_t *s)
{
    return pick_by_key(s, key_remaining);
}

/* Preemption needs a strictly smaller key; a tie keeps the running process. */
static int better_remaining(const sim_t *s, int a, int b)
{
    return key_remaining(&s->w.p[a]) < key_remaining(&s->w.p[b]);
}

/* Priority: lower number = higher priority. */
static int key_prio(const pcb_t *p)
{
    return p->prio;
}

static int pick_prio(const sim_t *s)
{
    return pick_by_key(s, key_prio);
}

static int better_prio(const sim_t *s, int a, int b)
{
    return key_prio(&s->w.p[a]) < key_prio(&s->w.p[b]);
}

/* Aging (--aging N): every N ticks a process waits in READY, it gains
 * one priority level (number - 1, minimum 0). The count restarts each
 * time it re-enters READY. */
static void age_ready(sim_t *s)
{
    if (s->aging <= 0)
        return;
    for (int k = 0; k < s->nready; k++) {
        pcb_t *p = &s->w.p[s->ready[k]];
        if (++p->aging_wait >= s->aging) {
            p->aging_wait = 0;
            if (p->prio > 0)
                p->prio--;
        }
    }
}

static const policy_t policies[] = {
    {"FCFS", 0, 0, pick_head, never_better, NULL, NULL},
    {"SJF", 0, 0, pick_sjf, better_remaining, NULL, NULL},
    {"SRTF", 1, 0, pick_sjf, better_remaining, NULL, NULL},
    {"PRIO", 1, 0, pick_prio, better_prio, NULL, age_ready},
    /* RR: head of the queue runs; after q ticks it goes to the tail. */
    {"RR", 0, 1, pick_head, never_better, NULL, NULL},
};

const policy_t *policy_find(const char *name)
{
    static const char *const opts[] = {"fcfs", "sjf", "srtf", "prio", "rr"};
    for (size_t i = 0; i < sizeof opts / sizeof opts[0]; i++)
        if (strcmp(name, opts[i]) == 0)
            return &policies[i];
    return NULL;
}
