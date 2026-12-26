/* ./minios deadlock detect FILE: deadlock detection and recovery */
#include <stdio.h>
#include <string.h>

#include "deadlock.h"

typedef struct {
    int n, m;
    int avail[1][DL_MAX_R];
    int alloc[DL_MAX_P][DL_MAX_R];
    int request[DL_MAX_P][DL_MAX_R];
    int killed[DL_MAX_P];
} state_t;

static int holds(const state_t *s, int p)
{
    int sum = 0;
    for (int j = 0; j < s->m; j++)
        sum += s->alloc[p][j];
    return sum;
}

/* Marks the deadlocked processes and returns how many there are. */
static int detect(const state_t *s, int *deadlocked)
{
    int work[DL_MAX_R], left = 0;
    memcpy(work, s->avail[0], sizeof work);
    for (int i = 0; i < s->n; i++) {
        /* A process that holds nothing cannot be part of a deadlock. */
        deadlocked[i] = !s->killed[i] && holds(s, i) > 0;
        left += deadlocked[i];
    }

    printf("Detection:");
    for (int i = 0; i < s->n;) {
        if (deadlocked[i] && vec_le(s->request[i], work, s->m)) {
            for (int j = 0; j < s->m; j++)
                work[j] += s->alloc[i][j];
            deadlocked[i] = 0;
            left--;
            printf(" T%d", i);
            i = 0; /* more is free now: look again from the start */
        } else {
            i++;
        }
    }
    printf(" can finish\n");
    return left;
}

/* Fewest resources held; on a tie the higher process number. */
static int pick_victim(const state_t *s, const int *deadlocked)
{
    int v = -1;
    for (int i = 0; i < s->n; i++)
        if (deadlocked[i] && (v < 0 || holds(s, i) <= holds(s, v)))
            v = i;
    return v;
}

int cmd_detect(const char *path)
{
    static state_t s;
    dl_section_t sec[] = {
        {"Available", 1, s.avail, 0},
        {"Allocation", 0, s.alloc, 0},
        {"Request", 0, s.request, 0},
    };
    dl_read(path, &s.n, &s.m, sec, 3, NULL);

    int deadlocked[DL_MAX_P];
    dl_print_vector("Available", s.avail[0], s.m);
    while (detect(&s, deadlocked) > 0) {
        printf("DEADLOCK:");
        for (int i = 0; i < s.n; i++)
            if (deadlocked[i])
                printf(" T%d", i);
        printf("\n");

        int v = pick_victim(&s, deadlocked);
        printf("Terminate T%d (holds %d), release", v, holds(&s, v));
        for (int j = 0; j < s.m; j++) {
            printf(" %d", s.alloc[v][j]);
            s.avail[0][j] += s.alloc[v][j];
            s.alloc[v][j] = s.request[v][j] = 0;
        }
        printf("\n");
        s.killed[v] = 1;
        dl_print_vector("Available", s.avail[0], s.m);
    }
    printf("NO DEADLOCK\n");
    return 0;
}
