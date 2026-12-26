/* The memory map: blocks sorted by address, holes merged on free. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mem.h"
#include "util.h"

static int is_free(const block_t *b)
{
    return b->owner[0] == '\0';
}

void map_init(memmap_t *m, int size)
{
    memset(m, 0, sizeof *m);
    m->size = size;
    m->cap = 16;
    m->b = calloc((size_t)m->cap, sizeof *m->b);
    if (m->b == NULL)
        die("out of memory");
    m->n = 1; /* everything is one hole */
    m->b[0].size = size;
}

void map_destroy(memmap_t *m)
{
    free(m->b);
    m->b = NULL;
}

int map_find(const memmap_t *m, const char *pid)
{
    for (int i = 0; i < m->n; i++)
        if (strcmp(m->b[i].owner, pid) == 0)
            return i;
    return -1;
}

void map_split(memmap_t *m, int i, int size)
{
    if (m->n == m->cap) {
        m->cap *= 2;
        m->b = realloc(m->b, (size_t)m->cap * sizeof *m->b);
        if (m->b == NULL)
            die("out of memory");
    }
    memmove(&m->b[i + 1], &m->b[i], (size_t)(m->n - i) * sizeof *m->b);
    m->n++;
    m->b[i].size = size;
    m->b[i + 1].start += size;
    m->b[i + 1].size -= size;
}

void map_join(memmap_t *m, int i)
{
    m->b[i].size += m->b[i + 1].size;
    memmove(&m->b[i + 1], &m->b[i + 2], (size_t)(m->n - i - 2) * sizeof *m->b);
    m->n--;
}

/* First fit: the lowest-address hole that is large enough. */
int fit_first(const memmap_t *m, int size)
{
    for (int i = 0; i < m->n; i++)
        if (is_free(&m->b[i]) && m->b[i].size >= size)
            return i;
    return -1;
}

/* Best fit: the smallest sufficient hole; ties: lowest address. */
int fit_best(const memmap_t *m, int size)
{
    int best = -1;
    for (int i = 0; i < m->n; i++)
        if (is_free(&m->b[i]) && m->b[i].size >= size &&
            (best < 0 || m->b[i].size < m->b[best].size))
            best = i;
    return best;
}

/* Worst fit: the largest hole; ties: lowest address. */
int fit_worst(const memmap_t *m, int size)
{
    int worst = -1;
    for (int i = 0; i < m->n; i++)
        if (is_free(&m->b[i]) && m->b[i].size >= size &&
            (worst < 0 || m->b[i].size > m->b[worst].size))
            worst = i;
    return worst;
}

/* Next fit: first fit that begins at the block containing next_addr and
 * wraps around once. */
int fit_next(const memmap_t *m, int size)
{
    int from = 0;
    while (from < m->n && m->b[from].start + m->b[from].size <= m->next_addr)
        from++;
    for (int k = 0; k < m->n; k++) {
        int i = (from + k) % m->n;
        if (is_free(&m->b[i]) && m->b[i].size >= size)
            return i;
    }
    return -1;
}

int map_alloc(memmap_t *m, fit_fn fit, const char *pid, int size)
{
    int i = fit(m, size);
    if (i < 0)
        return -1;
    if (m->b[i].size > size)
        map_split(m, i, size); /* the rest stays a hole */
    block_t *b = &m->b[i];
    strcpy(b->owner, pid);
    b->requested = size;
    m->next_addr = b->start + size;
    return b->start;
}

void map_free(memmap_t *m, int i)
{
    m->b[i].owner[0] = '\0';
    m->b[i].requested = 0;
    if (i + 1 < m->n && is_free(&m->b[i + 1]))
        map_join(m, i);
    if (i > 0 && is_free(&m->b[i - 1]))
        map_join(m, i - 1);
}

int map_total_free(const memmap_t *m)
{
    int total = 0;
    for (int i = 0; i < m->n; i++)
        if (is_free(&m->b[i]))
            total += m->b[i].size;
    return total;
}

void map_print(const memmap_t *m)
{
    for (int i = 0; i < m->n; i++) {
        const block_t *b = &m->b[i];
        printf("[%d-%d %s]", b->start, b->start + b->size - 1, is_free(b) ? "FREE" : b->owner);
    }
    printf("\n");
}
