/* ./minios sched -a ALG [-q QUANTUM] [-c SWITCH_COST] [--aging N] [--trace] [--csv] FILE */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sched.h"
#include "util.h"

static int opt_int(int argc, char **argv, int *i, int min)
{
    if (*i + 1 >= argc)
        die("option %s needs a value", argv[*i]);
    int v;
    if (parse_int(argv[*i + 1], &v) != 0 || v < min)
        die("invalid value '%s' for %s", argv[*i + 1], argv[*i]);
    (*i)++;
    return v;
}

static sim_t *sim_new(const char *file, const policy_t *pol, int quantum, int switch_cost, int aging)
{
    sim_t *s = calloc(1, sizeof *s);
    if (s == NULL)
        die("out of memory");
    workload_load(&s->w, file);
    s->pol = pol;
    s->quantum = quantum;
    s->switch_cost = switch_cost;
    s->aging = aging;
    return s;
}

/* --compare: the five baseline policies on the same file, one table. */
static int compare(const char *file, int quantum, int switch_cost)
{
    static const char *const algs[] = {"fcfs", "sjf", "srtf", "prio", "rr"};
    printf("Comparison of %s (RR quantum %d)\n\n", file, quantum);
    printf("%-9s %10s %10s %10s %9s %11s %9s\n", "Algorithm", "Avg TAT", "Avg wait", "Avg resp",
           "CPU util", "Throughput", "Switches");
    for (size_t i = 0; i < sizeof algs / sizeof algs[0]; i++) {
        sim_t *s = sim_new(file, policy_find(algs[i]), quantum, switch_cost, 0);
        sim_run(s);
        metrics_t m = sim_metrics(s);
        printf("%-9s %10.2f %10.2f %10.2f %8.2f%% %11.2f %9d\n", s->pol->name, m.avg_tat, m.avg_wait,
               m.avg_resp, m.util, m.throughput, m.switches);
        sim_free(s);
        free(s);
    }
    return 0;
}

int cmd_sched(int argc, char **argv)
{
    const char *alg = NULL, *file = NULL;
    int quantum = 4, switch_cost = 0, aging = 0, trace = 0, csv = 0, cmp = 0;

    for (int i = 2; i < argc; i++) {
        const char *a = argv[i];
        if (strcmp(a, "-a") == 0) {
            if (i + 1 >= argc)
                die("option -a needs a value");
            alg = argv[++i];
        } else if (strcmp(a, "-q") == 0) {
            quantum = opt_int(argc, argv, &i, 1);
        } else if (strcmp(a, "-c") == 0) {
            switch_cost = opt_int(argc, argv, &i, 0);
        } else if (strcmp(a, "--aging") == 0) {
            aging = opt_int(argc, argv, &i, 1);
        } else if (strcmp(a, "--trace") == 0) {
            trace = 1;
        } else if (strcmp(a, "--csv") == 0) {
            csv = 1;
        } else if (strcmp(a, "--compare") == 0) {
            cmp = 1;
        } else if (a[0] == '-') {
            die("unknown option '%s'", a);
        } else if (file == NULL) {
            file = a;
        } else {
            die("unexpected argument '%s'", a);
        }
    }
    if (file == NULL)
        die("sched: missing input FILE");
    if (cmp)
        return compare(file, quantum, switch_cost);
    if (alg == NULL)
        die("sched: missing -a ALGORITHM");

    /* The variant algorithms are part of the Final, not Milestone 1. */
    if (strcmp(alg, "hrrn") == 0 || strcmp(alg, "lottery") == 0 || strcmp(alg, "mlfq") == 0)
        return not_implemented();

    const policy_t *pol = policy_find(alg);
    if (pol == NULL)
        die("sched: unknown algorithm '%s'", alg);

    sim_t *s = sim_new(file, pol, quantum, switch_cost, aging);
    s->trace = (trace && !csv) ? stdout : NULL;

    sim_run(s);
    if (csv)
        print_csv(s);
    else {
        if (trace)
            printf("\n");
        print_report(s);
    }
    sim_free(s);
    free(s);
    return 0;
}
