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

static const policy_t policies[] = {
    {"FCFS", 0, 0, pick_head, never_better, NULL, NULL},
};

const policy_t *policy_find(const char *name)
{
    static const char *const opts[] = {"fcfs"};
    for (size_t i = 0; i < sizeof opts / sizeof opts[0]; i++)
        if (strcmp(name, opts[i]) == 0)
            return &policies[i];
    return NULL;
}
