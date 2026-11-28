/* The simulation loop shared by every scheduling policy.
 *
 * Each tick t runs in the order fixed by the brief (§4 A4):
 *   1. arrivals at t and I/O completions at t join READY, in pid order;
 *   2. the running process finishes its CPU burst (-> WAITING or
 *      TERMINATED), or its quantum expires / it is preempted (-> tail
 *      of READY);
 *   3. if the CPU is free, the policy picks the next READY process.
 * Then the CPU executes one tick: the running process, a context-switch
 * tick, or IDLE.
 */
#include <stdlib.h>
#include <string.h>

#include "sched.h"
#include "util.h"

static const char *state_name[] = {"NEW", "READY", "RUNNING", "WAITING", "TERMINATED"};

static void set_state(sim_t *s, int i, pstate_t st)
{
    pcb_t *p = &s->w.p[i];
    if (s->trace)
        fprintf(s->trace, "t=%d %s %s -> %s\n", s->t, p->pid, state_name[p->state], state_name[st]);
    p->state = st;
}

/* Puts process i at the tail of the READY queue. */
static void make_ready(sim_t *s, int i)
{
    pcb_t *p = &s->w.p[i];
    set_state(s, i, ST_READY);
    p->ready_tick = s->t;
    p->ready_seq = s->seq++;
    p->aging_wait = 0;
    s->ready[s->nready++] = i;
    if (s->pol->on_arrival)
        s->pol->on_arrival(s, i);
}

static int take_ready(sim_t *s, int pos)
{
    int i = s->ready[pos];
    memmove(&s->ready[pos], &s->ready[pos + 1], (size_t)(s->nready - pos - 1) * sizeof s->ready[0]);
    s->nready--;
    return i;
}

/* Adds one tick to the Gantt chart, merging with the previous segment. */
static void gantt_tick(sim_t *s, const char *label)
{
    if (s->ngantt > 0) {
        segment_t *last = &s->gantt[s->ngantt - 1];
        if (last->end == s->t && strcmp(last->label, label) == 0) {
            last->end++;
            return;
        }
    }
    if (s->ngantt == s->capgantt) {
        s->capgantt = s->capgantt ? s->capgantt * 2 : 64;
        s->gantt = realloc(s->gantt, (size_t)s->capgantt * sizeof *s->gantt);
        if (s->gantt == NULL)
            die("out of memory");
    }
    segment_t *seg = &s->gantt[s->ngantt++];
    strcpy(seg->label, label);
    seg->start = s->t;
    seg->end = s->t + 1;
}

static workload_t *sort_ctx; /* qsort has no context argument in C11 */
static int by_pid(const void *a, const void *b)
{
    return pid_cmp(sort_ctx->p[*(const int *)a].pid, sort_ctx->p[*(const int *)b].pid);
}

void sim_run(sim_t *s)
{
    workload_t *w = &s->w;
    int order[MAX_PROCS]; /* process indices in increasing pid order */
    for (int i = 0; i < w->n; i++)
        order[i] = i;
    sort_ctx = w;
    qsort(order, (size_t)w->n, sizeof order[0], by_pid);

    s->t = 0;
    s->nready = 0;
    s->seq = 0;
    s->running = -1;
    s->last_ran = -1;
    s->used = 0;
    s->switch_left = 0;
    s->busy = 0;
    s->switches = 0;

    int done = 0;
    for (;;) {
        if (s->t >= MAX_TICKS)
            die("simulation did not finish within %d ticks", MAX_TICKS);

        /* 1. arrivals and I/O completions join READY in pid order */
        for (int k = 0; k < w->n; k++) {
            int i = order[k];
            pcb_t *p = &w->p[i];
            if ((p->state == ST_NEW && p->arrival == s->t) ||
                (p->state == ST_WAITING && p->io_done_at == s->t))
                make_ready(s, i);
        }

        /* 2. the running process may finish its burst, use up its
         *    quantum or be preempted (not during a context switch) */
        if (s->running >= 0 && s->switch_left == 0) {
            int r = s->running;
            pcb_t *p = &w->p[r];
            if (p->remaining == 0) {
                p->cur++;
                if (p->cur == p->nbursts) {
                    set_state(s, r, ST_TERMINATED);
                    p->completion = s->t;
                    done++;
                } else {
                    set_state(s, r, ST_WAITING);
                    p->io_done_at = s->t + p->bursts[p->cur];
                    p->cur++;
                    p->remaining = p->bursts[p->cur];
                }
                s->running = -1;
            } else if (s->pol->use_quantum && s->used >= s->quantum) {
                make_ready(s, r);
                s->running = -1;
            } else if (s->pol->preemptive && s->nready > 0) {
                int c = s->ready[s->pol->pick_next(s)];
                if (s->pol->better(s, c, r)) {
                    make_ready(s, r);
                    s->running = -1;
                }
            }
        }

        if (done == w->n)
            break;

        /* 3. dispatch if the CPU is free */
        if (s->running == -1 && s->nready > 0) {
            int i = take_ready(s, s->pol->pick_next(s));
            set_state(s, i, ST_RUNNING);
            if (s->last_ran >= 0 && s->last_ran != i) {
                s->switches++;
                s->switch_left = s->switch_cost;
            }
            if (w->p[i].first_dispatch < 0)
                w->p[i].first_dispatch = s->t;
            s->running = i;
            s->used = 0;
        }

        /* execute one tick */
        if (s->running >= 0 && s->switch_left > 0) {
            gantt_tick(s, "IDLE"); /* context-switch overhead */
            s->switch_left--;
        } else if (s->running >= 0) {
            pcb_t *p = &w->p[s->running];
            gantt_tick(s, p->pid);
            p->remaining--;
            s->used++;
            s->busy++;
            s->last_ran = s->running;
        } else {
            gantt_tick(s, "IDLE");
        }

        for (int k = 0; k < s->nready; k++)
            w->p[s->ready[k]].waiting++;
        if (s->pol->on_tick)
            s->pol->on_tick(s);

        s->t++;
    }
}

void sim_free(sim_t *s)
{
    free(s->gantt);
    s->gantt = NULL;
    s->ngantt = s->capgantt = 0;
}
