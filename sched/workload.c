/* Reads a scheduling workload:  pid arrival priority burst...
 * Bursts alternate CPU and I/O and start and end with CPU. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sched.h"
#include "util.h"

int pid_cmp(const char *a, const char *b)
{
    /* Compare "P<number>" numerically so that P2 comes before P10. */
    if (a[0] == b[0] && isdigit((unsigned char)a[1]) && isdigit((unsigned char)b[1])) {
        long na = strtol(a + 1, NULL, 10), nb = strtol(b + 1, NULL, 10);
        if (na != nb)
            return na < nb ? -1 : 1;
    }
    return strcmp(a, b);
}

void workload_load(workload_t *w, const char *path)
{
    FILE *f = fopen(path, "r");
    if (f == NULL)
        die("cannot open '%s'", path);

    char line[4096];
    int lineno = 0;
    w->n = 0;
    while (fgets(line, sizeof line, f) != NULL) {
        lineno++;
        char *tok = strtok(line, " \t\r\n");
        if (tok == NULL || tok[0] == '#')
            continue; /* blank line or comment */
        if (w->n == MAX_PROCS)
            die("%s:%d: too many processes (max %d)", path, lineno, MAX_PROCS);

        pcb_t *p = &w->p[w->n];
        memset(p, 0, sizeof *p);
        if (strlen(tok) >= PID_LEN)
            die("%s:%d: pid too long", path, lineno);
        strcpy(p->pid, tok);

        int nums[MAX_BURSTS + 2];
        int k = 0;
        while ((tok = strtok(NULL, " \t\r\n")) != NULL) {
            if (k == MAX_BURSTS + 2)
                die("%s:%d: too many bursts (max %d)", path, lineno, MAX_BURSTS);
            if (parse_int(tok, &nums[k]) != 0)
                die("%s:%d: '%s' is not a non-negative integer", path, lineno, tok);
            k++;
        }
        if (k < 3)
            die("%s:%d: expected pid arrival priority and at least one burst", path, lineno);
        p->arrival = nums[0];
        p->prio = p->prio_orig = nums[1];
        p->nbursts = k - 2;
        if (p->nbursts % 2 == 0)
            die("%s:%d: bursts must start and end with CPU (odd count)", path, lineno);
        for (int i = 0; i < p->nbursts; i++) {
            p->bursts[i] = nums[i + 2];
            if (p->bursts[i] == 0)
                die("%s:%d: burst lengths must be positive", path, lineno);
        }
        for (int i = 0; i < w->n; i++)
            if (strcmp(w->p[i].pid, p->pid) == 0)
                die("%s:%d: duplicate pid %s", path, lineno, p->pid);

        p->state = ST_NEW;
        p->cur = 0;
        p->remaining = p->bursts[0];
        p->first_dispatch = -1;
        p->completion = -1;
        w->n++;
    }
    fclose(f);
    if (w->n == 0)
        die("%s: no processes", path);
}
