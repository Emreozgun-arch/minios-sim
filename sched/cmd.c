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

int cmd_sched(int argc, char **argv)
{
    const char *alg = NULL, *file = NULL;
    int quantum = 4, switch_cost = 0, aging = 0, trace = 0, csv = 0;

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
        } else if (a[0] == '-') {
            die("unknown option '%s'", a);
        } else if (file == NULL) {
            file = a;
        } else {
            die("unexpected argument '%s'", a);
        }
    }
    if (alg == NULL)
        die("sched: missing -a ALGORITHM");
    if (file == NULL)
        die("sched: missing input FILE");

    const policy_t *pol = policy_find(alg);
    if (pol == NULL)
        die("sched: unknown algorithm '%s'", alg);

    sim_t *s = calloc(1, sizeof *s);
    if (s == NULL)
        die("out of memory");
    workload_load(&s->w, file);
    s->pol = pol;
    s->quantum = quantum;
    s->switch_cost = switch_cost;
    s->aging = aging;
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
