/* ./minios deadlock bank FILE: deadlock avoidance (Banker's algorithm) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "deadlock.h"
#include "util.h"

int vec_le(const int *a, const int *b, int m)
{
    for (int j = 0; j < m; j++)
        if (a[j] > b[j])
            return 0;
    return 1;
}

static void need_of(const bank_t *b, int p, int *need)
{
    for (int j = 0; j < b->m; j++)
        need[j] = b->max[p][j] - b->alloc[p][j];
}

int bank_safe(const bank_t *b, int *seq)
{
    int work[DL_MAX_R], done[DL_MAX_P] = {0};
    memcpy(work, b->avail, sizeof work);

    for (int step = 0; step < b->n; step++) {
        /* lowest-numbered unfinished process whose Need <= Work */
        int p, need[DL_MAX_R];
        for (p = 0; p < b->n; p++) {
            need_of(b, p, need);
            if (!done[p] && vec_le(need, work, b->m))
                break;
        }
        if (p == b->n)
            return 0;
        /* It can run to its maximum, finish and return what it holds. */
        for (int j = 0; j < b->m; j++)
            work[j] += b->alloc[p][j];
        done[p] = 1;
        if (seq != NULL)
            seq[step] = p;
    }
    return 1;
}

req_result_t bank_request(bank_t *b, int p, const int *req)
{
    int need[DL_MAX_R];
    need_of(b, p, need);
    if (!vec_le(req, need, b->m))
        return REQ_EXCEEDS_NEED;
    if (!vec_le(req, b->avail, b->m))
        return REQ_NOT_AVAILABLE;

    /* Pretend to grant it; undo that if the result is not safe. */
    for (int j = 0; j < b->m; j++) {
        b->avail[j] -= req[j];
        b->alloc[p][j] += req[j];
    }
    if (bank_safe(b, NULL))
        return REQ_GRANTED;
    for (int j = 0; j < b->m; j++) {
        b->avail[j] += req[j];
        b->alloc[p][j] -= req[j];
    }
    return REQ_UNSAFE;
}

static void print_safety(const bank_t *b)
{
    int seq[DL_MAX_P];
    if (!bank_safe(b, seq)) {
        printf("UNSAFE\n");
        return;
    }
    printf("Safe sequence:");
    for (int i = 0; i < b->n; i++)
        printf(" T%d", seq[i]);
    printf("\n");
}

static void load(bank_t *b, const char *path, dl_request_t **reqs, int *nreq)
{
    int total[1][DL_MAX_R];
    dl_section_t sec[] = {
        {"Total", 1, total, 0},
        {"Max", 0, b->max, 0},
        {"Allocation", 0, b->alloc, 0},
    };
    *nreq = dl_read(path, &b->n, &b->m, sec, 3, reqs);

    for (int j = 0; j < b->m; j++) {
        long used = 0;
        for (int i = 0; i < b->n; i++) {
            if (b->alloc[i][j] > b->max[i][j])
                die("%s: T%d holds more than its Max", path, i);
            if (b->max[i][j] > total[0][j])
                die("%s: Max of T%d is above Total", path, i);
            used += b->alloc[i][j];
        }
        if (used > total[0][j])
            die("%s: Allocation is above Total for resource %d", path, j + 1);
        b->total[j] = total[0][j];
        b->avail[j] = total[0][j] - (int)used;
    }
}

int cmd_bank(const char *path)
{
    static const char *const text[] = {
        [REQ_GRANTED] = "GRANTED",
        [REQ_EXCEEDS_NEED] = "DENIED: exceeds need",
        [REQ_NOT_AVAILABLE] = "WAIT: resources not available",
        [REQ_UNSAFE] = "DENIED: unsafe state",
    };
    static bank_t b;
    dl_request_t *reqs;
    int nreq;
    load(&b, path, &reqs, &nreq);

    int need[DL_MAX_P][DL_MAX_R];
    for (int i = 0; i < b.n; i++)
        need_of(&b, i, need[i]);
    dl_print_vector("Available", b.avail, b.m);
    dl_print_matrix("Need", need, b.n, b.m);
    print_safety(&b);

    for (int k = 0; k < nreq; k++) {
        req_result_t r = bank_request(&b, reqs[k].p, reqs[k].req);
        printf("REQ T%d", reqs[k].p);
        for (int j = 0; j < b.m; j++)
            printf(" %d", reqs[k].req[j]);
        printf(" -> %s\n", text[r]);
        if (r == REQ_GRANTED) {
            dl_print_vector("  Available", b.avail, b.m);
            printf("  ");
            print_safety(&b);
        }
    }
    free(reqs);
    return 0;
}
