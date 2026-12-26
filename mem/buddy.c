/* Buddy system on the same block list. All blocks are powers of two and a
 * block of size s starts at a multiple of s, so the buddy of a block is
 * found by flipping one address bit: start XOR size. */
#include <string.h>

#include "mem.h"

int buddy_alloc(memmap_t *m, const char *pid, int size)
{
    if (size > m->size)
        return -1;
    int need = 1;
    while (need < size)
        need *= 2;

    /* smallest sufficient free block, lowest address on a tie */
    int i = fit_best(m, need);
    if (i < 0)
        return -1;
    while (m->b[i].size > need)
        map_split(m, i, m->b[i].size / 2);
    strcpy(m->b[i].owner, pid);
    m->b[i].requested = size;
    return m->b[i].start;
}

void buddy_free(memmap_t *m, int i)
{
    m->b[i].owner[0] = '\0';
    m->b[i].requested = 0;
    while (m->b[i].size < m->size) {
        int size = m->b[i].size;
        int buddy = m->b[i].start ^ size;
        int j = buddy > m->b[i].start ? i + 1 : i - 1;
        /* The buddy may be in use or split into smaller blocks. */
        if (m->b[j].start != buddy || m->b[j].size != size || m->b[j].owner[0] != '\0')
            return;
        i = j < i ? j : i;
        map_join(m, i);
    }
}
