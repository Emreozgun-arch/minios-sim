/* Gantt chart, per-process table, averages and CSV output. */
#include <stdio.h>
#include <stdlib.h>

#include "sched.h"

static const workload_t *sort_w;
static int by_pid(const void *a, const void *b)
{
    return pid_cmp(sort_w->p[*(const int *)a].pid, sort_w->p[*(const int *)b].pid);
}

/* Fills idx with process indices sorted by pid. */
static void pid_order(const sim_t *s, int *idx)
{
    for (int i = 0; i < s->w.n; i++)
        idx[i] = i;
    sort_w = &s->w;
    qsort(idx, (size_t)s->w.n, sizeof idx[0], by_pid);
}

metrics_t sim_metrics(const sim_t *s)
{
    metrics_t m = {0};
    const workload_t *w = &s->w;
    for (int i = 0; i < w->n; i++) {
        const pcb_t *p = &w->p[i];
        m.avg_tat += p->completion - p->arrival;
        m.avg_wait += p->waiting;
        m.avg_resp += p->first_dispatch - p->arrival;
    }
    m.avg_tat /= w->n;
    m.avg_wait /= w->n;
    m.avg_resp /= w->n;
    m.end = s->t;
    m.util = m.end > 0 ? 100.0 * s->busy / m.end : 0.0;
    m.throughput = m.end > 0 ? 100.0 * w->n / m.end : 0.0;
    m.switches = s->switches;
    return m;
}

void print_report(const sim_t *s)
{
    printf("Algorithm: %s\n", s->pol->name);
    printf("Gantt: |");
    for (int k = 0; k < s->ngantt; k++)
        printf(" %s %d-%d |", s->gantt[k].label, s->gantt[k].start, s->gantt[k].end);
    printf("\n\n");

    int idx[MAX_PROCS];
    pid_order(s, idx);
    printf("%-6s %8s %11s %11s %8s %9s\n", "PID", "Arrival", "Completion", "Turnaround", "Waiting",
           "Response");
    for (int k = 0; k < s->w.n; k++) {
        const pcb_t *p = &s->w.p[idx[k]];
        printf("%-6s %8d %11d %11d %8d %9d\n", p->pid, p->arrival, p->completion,
               p->completion - p->arrival, p->waiting, p->first_dispatch - p->arrival);
    }

    metrics_t m = sim_metrics(s);
    printf("\nAverage turnaround: %.2f\n", m.avg_tat);
    printf("Average waiting:    %.2f\n", m.avg_wait);
    printf("Average response:   %.2f\n", m.avg_resp);
    printf("CPU utilization:    %.2f %%\n", m.util);
    printf("Throughput:         %.2f processes per 100 ticks\n", m.throughput);
    printf("Context switches:   %d\n", m.switches);
}

void print_csv(const sim_t *s)
{
    int idx[MAX_PROCS];
    pid_order(s, idx);
    printf("pid,arrival,completion,turnaround,waiting,response\n");
    for (int k = 0; k < s->w.n; k++) {
        const pcb_t *p = &s->w.p[idx[k]];
        printf("%s,%d,%d,%d,%d,%d\n", p->pid, p->arrival, p->completion, p->completion - p->arrival,
               p->waiting, p->first_dispatch - p->arrival);
    }
}
