#ifndef MINIOS_MEM_H
#define MINIOS_MEM_H

#define OWNER_LEN 16

/* ---- contiguous memory: a list of blocks sorted by address ---- */

typedef struct {
    int start, size;       /* KB */
    int requested;         /* KB asked for; below size only with buddy */
    char owner[OWNER_LEN]; /* pid, or "" for a free block (hole) */
} block_t;

typedef struct {
    int size;      /* total memory */
    block_t *b;    /* covers 0..size-1 without gaps */
    int n, cap;
    int next_addr; /* next fit: end of the previous allocation */
} memmap_t;

/* Returns the index of the hole to use for size KB, or -1. */
typedef int (*fit_fn)(const memmap_t *m, int size);

int fit_first(const memmap_t *m, int size);
int fit_best(const memmap_t *m, int size);
int fit_worst(const memmap_t *m, int size);
int fit_next(const memmap_t *m, int size);

void map_init(memmap_t *m, int size);
void map_destroy(memmap_t *m);
int map_find(const memmap_t *m, const char *pid); /* block index or -1 */

/* Return the start address, or -1 if the request does not fit. */
int map_alloc(memmap_t *m, fit_fn fit, const char *pid, int size);
int buddy_alloc(memmap_t *m, const char *pid, int size);

/* Free block i and merge it with its free neighbours / its buddies. */
void map_free(memmap_t *m, int i);
void buddy_free(memmap_t *m, int i);

/* Splits block i so that it keeps its first size KB. */
void map_split(memmap_t *m, int i, int size);
/* Joins block i with block i+1. */
void map_join(memmap_t *m, int i);

int map_total_free(const memmap_t *m);
void map_print(const memmap_t *m);

/* ---- subcommands ---- */

int cmd_alloc(int argc, char **argv);
int cmd_page(int argc, char **argv);
int cmd_mem(int argc, char **argv);

#endif
