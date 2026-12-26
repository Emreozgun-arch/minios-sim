/* ./minios mem alloc -a first|best|worst|next|buddy -m SIZE_KB [--compact] FILE */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mem.h"
#include "util.h"

typedef struct {
    char op; /* 'A' or 'F' */
    char pid[OWNER_LEN];
    int size;
} request_t;

/* Reads the whole file first, so a malformed line produces no output. */
static request_t *load(const char *path, int *count)
{
    FILE *f = fopen(path, "r");
    if (f == NULL)
        die("cannot open '%s'", path);
    request_t *r = NULL;
    char text[1024];
    int line = 0, n = 0, cap = 0;
    while (fgets(text, sizeof text, f) != NULL) {
        line++;
        text[strcspn(text, "#")] = '\0';
        char *tok[4];
        int k = 0;
        for (char *t = strtok(text, " \t\r\n"); t != NULL && k < 4; t = strtok(NULL, " \t\r\n"))
            tok[k++] = t;
        if (k == 0)
            continue;
        int is_a = strcmp(tok[0], "A") == 0, is_f = strcmp(tok[0], "F") == 0;
        if (!(is_a && k == 3) && !(is_f && k == 2))
            die("%s:%d: expected 'A pid size_kb' or 'F pid'", path, line);
        if (strlen(tok[1]) >= OWNER_LEN)
            die("%s:%d: pid too long", path, line);
        if (n == cap) {
            cap = cap ? cap * 2 : 64;
            r = realloc(r, (size_t)cap * sizeof *r);
            if (r == NULL)
                die("out of memory");
        }
        r[n].op = tok[0][0];
        strcpy(r[n].pid, tok[1]);
        r[n].size = 0;
        if (is_a && (parse_int(tok[2], &r[n].size) != 0 || r[n].size == 0))
            die("%s:%d: '%s' is not a positive size", path, line, tok[2]);
        n++;
    }
    fclose(f);
    if (n == 0)
        die("%s: no requests", path);
    *count = n;
    return r;
}

/* Slides every process down to the lowest addresses, which leaves one
 * hole at the top. Returns the number of KB that had to be moved. */
static int compact(memmap_t *m)
{
    int moved = 0, used = 0, addr = 0;
    int total_free = map_total_free(m);
    for (int i = 0; i < m->n; i++) {
        if (m->b[i].owner[0] == '\0')
            continue;
        block_t b = m->b[i];
        if (b.start != addr)
            moved += b.size;
        b.start = addr;
        addr += b.size;
        m->b[used++] = b;
    }
    /* There was at least one hole, so there is room for this one. */
    memset(&m->b[used], 0, sizeof m->b[used]);
    m->b[used].start = addr;
    m->b[used].size = total_free;
    m->n = used + 1;
    m->next_addr = addr;
    return moved;
}

static void print_summary(const memmap_t *m, int failed, int buddy)
{
    int largest = 0, holes = 0, internal = 0, total = map_total_free(m);
    for (int i = 0; i < m->n; i++) {
        const block_t *b = &m->b[i];
        if (b->owner[0] != '\0') {
            internal += b->size - b->requested;
            continue;
        }
        holes++;
        if (b->size > largest)
            largest = b->size;
    }
    printf("\nfailed requests: %d\n", failed);
    printf("total free: %d KB\n", total);
    printf("largest hole: %d KB\n", largest);
    printf("holes: %d\n", holes);
    printf("external fragmentation: %.2f\n", total > 0 ? 1.0 - (double)largest / total : 0.0);
    if (buddy)
        printf("internal fragmentation: %d KB\n", internal);
}

int cmd_alloc(int argc, char **argv)
{
    static const struct {
        const char *name;
        fit_fn fit; /* NULL = buddy system */
    } algs[] = {
        {"first", fit_first}, {"best", fit_best}, {"worst", fit_worst},
        {"next", fit_next},   {"buddy", NULL},
    };
    const char *alg = NULL, *file = NULL;
    int size = 0, use_compact = 0;
    for (int i = 3; i < argc; i++) {
        if (strcmp(argv[i], "-a") == 0 && i + 1 < argc)
            alg = argv[++i];
        else if (strcmp(argv[i], "-m") == 0)
            size = opt_int(argc, argv, &i, 1);
        else if (strcmp(argv[i], "--compact") == 0)
            use_compact = 1;
        else if (argv[i][0] == '-' || file != NULL)
            die("mem alloc: unexpected argument '%s'", argv[i]);
        else
            file = argv[i];
    }
    if (alg == NULL || size == 0 || file == NULL)
        die("mem alloc: -a ALGORITHM, -m SIZE_KB and FILE are required");
    size_t a = 0;
    while (a < sizeof algs / sizeof algs[0] && strcmp(alg, algs[a].name) != 0)
        a++;
    if (a == sizeof algs / sizeof algs[0])
        die("mem alloc: unknown algorithm '%s'", alg);
    fit_fn fit = algs[a].fit;
    int buddy = fit == NULL;
    if (buddy && (size & (size - 1)) != 0)
        die("mem alloc: buddy needs a power of two for -m");
    if (buddy && use_compact)
        die("mem alloc: --compact cannot be used with buddy");

    int n, failed = 0;
    request_t *r = load(file, &n);
    memmap_t m;
    map_init(&m, size);
    for (int k = 0; k < n; k++) {
        int at = map_find(&m, r[k].pid);
        if (r[k].op == 'F' && at >= 0) {
            if (buddy)
                buddy_free(&m, at);
            else
                map_free(&m, at);
        } else if (r[k].op == 'F') {
            printf("FAIL F %s\n", r[k].pid); /* holds no memory */
            failed++;
        } else {
            int got = -1;
            if (at < 0) { /* one block per process */
                got = buddy ? buddy_alloc(&m, r[k].pid, r[k].size)
                            : map_alloc(&m, fit, r[k].pid, r[k].size);
                if (got < 0 && use_compact && map_total_free(&m) >= r[k].size) {
                    printf("COMPACT moved %d KB\n", compact(&m));
                    got = map_alloc(&m, fit, r[k].pid, r[k].size);
                }
            }
            if (got < 0) {
                printf("FAIL A %s %d\n", r[k].pid, r[k].size);
                failed++;
            }
        }
        map_print(&m);
    }
    print_summary(&m, failed, buddy);
    map_destroy(&m);
    free(r);
    return 0;
}
