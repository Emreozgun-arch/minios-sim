#ifndef MINIOS_SCHED_H
#define MINIOS_SCHED_H

#include <stdio.h>

#define MAX_PROCS  256
#define MAX_BURSTS 64
#define PID_LEN    16
#define MAX_TICKS  10000000 /* safety limit: a run never goes this long */

typedef enum { ST_NEW, ST_READY, ST_RUNNING, ST_WAITING, ST_TERMINATED } pstate_t;

/* Process control block. */
typedef struct {
    char pid[PID_LEN];
    int arrival;
    int prio_orig;          /* priority from the input file           */
    int prio;               /* current priority (changes with aging)  */
    int bursts[MAX_BURSTS]; /* CPU, I/O, CPU, ... , CPU               */
    int nbursts;
    int cur;                /* index of the current burst             */
    int remaining;          /* ticks left in the current CPU burst    */
    pstate_t state;

    int ready_tick;         /* tick it last entered READY             */
    long ready_seq;         /* order it entered READY (queue order)   */
    int aging_wait;         /* ticks waited in READY since last aging */
    int io_done_at;         /* tick its current I/O burst finishes    */

    int first_dispatch;     /* -1 until it runs for the first time    */
    int completion;
    int waiting;            /* total ticks spent in READY             */
} pcb_t;

typedef struct {
    pcb_t p[MAX_PROCS];
    int n;
} workload_t;

/* Reads a workload file. Exits with status 1 on any error. */
void workload_load(workload_t *w, const char *path);

/* Compares two pids in increasing order: P2 < P10. */
int pid_cmp(const char *a, const char *b);

/* ---- simulation ---- */

typedef struct sim sim_t;

/* A scheduling policy. The simulation loop is shared; a policy only
 * decides which READY process runs next and whether to preempt. */
typedef struct {
    const char *name;
    int preemptive;   /* may take the CPU from a running process   */
    int use_quantum;  /* running process returns to READY after q  */
    /* Returns the index (into sim->ready) of the process to run next. */
    int (*pick_next)(const sim_t *s);
    /* Returns non-zero if process a should run instead of b. */
    int (*better)(const sim_t *s, int a, int b);
    void (*on_arrival)(sim_t *s, int proc); /* may be NULL */
    void (*on_tick)(sim_t *s);              /* may be NULL */
} policy_t;

typedef struct {
    char label[PID_LEN]; /* pid or "IDLE" */
    int start, end;
} segment_t;

struct sim {
    workload_t w;
    const policy_t *pol;
    int quantum;     /* -q, default 4            */
    int switch_cost; /* -c, default 0            */
    int aging;       /* --aging N, 0 = off       */
    FILE *trace;     /* NULL unless --trace      */

    int ready[MAX_PROCS]; /* READY queue, in the order processes joined */
    int nready;
    long seq;

    int t;
    int running;      /* index of RUNNING process, -1 if none */
    int last_ran;     /* last process that used the CPU       */
    int used;         /* ticks of the current quantum used    */
    int switch_left;  /* idle ticks left for a context switch */
    int busy;         /* ticks the CPU ran a process          */
    int switches;

    segment_t *gantt;
    int ngantt, capgantt;
};

/* Runs the workload in s->w to completion with s->pol. */
void sim_run(sim_t *s);
void sim_free(sim_t *s);

const policy_t *policy_find(const char *name);

/* ---- output ---- */

typedef struct {
    double avg_tat, avg_wait, avg_resp, util, throughput;
    int switches, end;
} metrics_t;

metrics_t sim_metrics(const sim_t *s);
void print_report(const sim_t *s);
void print_csv(const sim_t *s);

int cmd_sched(int argc, char **argv);

#endif
