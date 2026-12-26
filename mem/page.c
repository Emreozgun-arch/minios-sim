/* ./minios mem page -a fifo|lru|opt|clock|lfu -f FRAMES (-p PAGE_SIZE | --pages)
 *                   [--trace] FILE
 *
 * One loop handles every reference; a replacement policy only chooses the
 * victim frame when all frames are full. A reference may be marked as a
 * read or a write ("R 5", "W 5"); written pages are dirty and must be
 * written back to disk when they are evicted. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mem.h"
#include "util.h"

#define MAX_FRAMES 1024
#define MAX_REFS 50000

typedef struct {
    int addr;  /* the number in the file */
    int page;
    int write;
    int next;  /* index of the next reference to this page (OPT) */
} ref_t;

typedef struct {
    int page;      /* -1 = empty */
    int loaded_at; /* reference index when loaded   (FIFO, LFU ties) */
    int used_at;   /* reference index of the last use          (LRU) */
    int next_use;  /* reference index of the next use          (OPT) */
    int count;     /* references since it was loaded           (LFU) */
    int ref_bit;   /*                                        (clock) */
    int dirty;
} frame_t;

typedef struct {
    frame_t *f;
    int n;
    int hand; /* clock */
} table_t;

static int victim_fifo(table_t *t)
{
    int v = 0;
    for (int i = 1; i < t->n; i++)
        if (t->f[i].loaded_at < t->f[v].loaded_at)
            v = i;
    return v;
}

static int victim_lru(table_t *t)
{
    int v = 0;
    for (int i = 1; i < t->n; i++)
        if (t->f[i].used_at < t->f[v].used_at)
            v = i;
    return v;
}

/* Used furthest in the future; ties (never used again): lowest page. */
static int victim_opt(table_t *t)
{
    int v = 0;
    for (int i = 1; i < t->n; i++)
        if (t->f[i].next_use > t->f[v].next_use ||
            (t->f[i].next_use == t->f[v].next_use && t->f[i].page < t->f[v].page))
            v = i;
    return v;
}

/* Second chance: a set bit is cleared and the frame is passed over once. */
static int victim_clock(table_t *t)
{
    while (t->f[t->hand].ref_bit) {
        t->f[t->hand].ref_bit = 0;
        t->hand = (t->hand + 1) % t->n;
    }
    int v = t->hand;
    t->hand = (t->hand + 1) % t->n;
    return v;
}

/* Fewest references since loading; ties: loaded earliest. */
static int victim_lfu(table_t *t)
{
    int v = 0;
    for (int i = 1; i < t->n; i++)
        if (t->f[i].count < t->f[v].count ||
            (t->f[i].count == t->f[v].count && t->f[i].loaded_at < t->f[v].loaded_at))
            v = i;
    return v;
}

static const struct {
    const char *name;
    int (*victim)(table_t *t);
} policies[] = {
    {"fifo", victim_fifo},   {"lru", victim_lru}, {"opt", victim_opt},
    {"clock", victim_clock}, {"lfu", victim_lfu},
};

/* References are separated by any white space, so both one number per line
 * and the one-line output of "variant N --refs" work. */
static ref_t *load(const char *path, int page_size, int *count, int *has_rw)
{
    FILE *f = fopen(path, "r");
    if (f == NULL)
        die("cannot open '%s'", path);
    ref_t *r = calloc(MAX_REFS, sizeof *r);
    if (r == NULL)
        die("out of memory");
    char word[32];
    int n = 0, c;
    char op = 0;
    while (fscanf(f, "%31s", word) == 1) {
        if (word[0] == '#') {
            while ((c = fgetc(f)) != EOF && c != '\n')
                ;
            continue;
        }
        if (op == 0 && (strcmp(word, "R") == 0 || strcmp(word, "W") == 0)) {
            op = word[0];
            *has_rw = 1;
            continue;
        }
        if (n == MAX_REFS)
            die("%s: at most %d references", path, MAX_REFS);
        if (parse_int(word, &r[n].addr) != 0)
            die("%s: '%s' is not a non-negative integer", path, word);
        r[n].page = page_size > 0 ? r[n].addr / page_size : r[n].addr;
        r[n].write = op == 'W';
        op = 0;
        n++;
    }
    fclose(f);
    if (op != 0)
        die("%s: %c without an address at the end", path, op);
    if (n == 0)
        die("%s: no references", path);
    *count = n;
    return r;
}

static void find_next_uses(ref_t *r, int n)
{
    for (int i = 0; i < n; i++) {
        int j = i + 1;
        while (j < n && r[j].page != r[i].page)
            j++;
        r[i].next = j; /* n = never again */
    }
}

static void print_frames(const table_t *t)
{
    printf(" frames [");
    for (int i = 0; i < t->n; i++) {
        if (i > 0)
            printf(" ");
        if (t->f[i].page < 0)
            printf("-");
        else
            printf("%d", t->f[i].page);
    }
    printf("]");
}

int cmd_page(int argc, char **argv)
{
    const char *alg = NULL, *file = NULL;
    int frames = 0, page_size = 0, pages = 0, trace = 0;
    for (int i = 3; i < argc; i++) {
        if (strcmp(argv[i], "-a") == 0 && i + 1 < argc)
            alg = argv[++i];
        else if (strcmp(argv[i], "-f") == 0)
            frames = opt_int(argc, argv, &i, 1);
        else if (strcmp(argv[i], "-p") == 0)
            page_size = opt_int(argc, argv, &i, 1);
        else if (strcmp(argv[i], "--pages") == 0)
            pages = 1;
        else if (strcmp(argv[i], "--trace") == 0)
            trace = 1;
        else if (argv[i][0] == '-' || file != NULL)
            die("mem page: unexpected argument '%s'", argv[i]);
        else
            file = argv[i];
    }
    if (alg == NULL || frames == 0 || file == NULL)
        die("mem page: -a ALGORITHM, -f FRAMES and FILE are required");
    if (pages == (page_size > 0))
        die("mem page: give either -p PAGE_SIZE or --pages");
    if (frames > MAX_FRAMES)
        die("mem page: at most %d frames", MAX_FRAMES);
    size_t a = 0;
    while (a < sizeof policies / sizeof policies[0] && strcmp(alg, policies[a].name) != 0)
        a++;
    if (a == sizeof policies / sizeof policies[0])
        die("mem page: unknown algorithm '%s'", alg);

    int n, has_rw = 0;
    ref_t *r = load(file, page_size, &n, &has_rw);
    if (policies[a].victim == victim_opt)
        find_next_uses(r, n);

    table_t t = {calloc((size_t)frames, sizeof(frame_t)), frames, 0};
    if (t.f == NULL)
        die("out of memory");
    for (int i = 0; i < frames; i++)
        t.f[i].page = -1;

    int faults = 0, used = 0, write_backs = 0;
    for (int i = 0; i < n; i++) {
        int k = 0, victim = -1, wrote = 0;
        while (k < used && t.f[k].page != r[i].page)
            k++;
        int hit = k < used;
        if (!hit) {
            faults++;
            if (used < frames) {
                k = used++; /* free frames in increasing order */
            } else {
                k = policies[a].victim(&t);
                victim = t.f[k].page;
                wrote = t.f[k].dirty;
                write_backs += wrote;
            }
            t.f[k].page = r[i].page;
            t.f[k].loaded_at = i;
            t.f[k].count = 0;
            t.f[k].dirty = 0;
        }
        frame_t *fr = &t.f[k];
        fr->used_at = i;
        fr->next_use = r[i].next;
        fr->count++;
        fr->ref_bit = 1;
        fr->dirty |= r[i].write;

        if (!trace && pages)
            continue;
        if (!pages)
            printf("addr %d ", r[i].addr);
        printf("page %d", r[i].page);
        if (!pages)
            printf(" offset %d", r[i].addr % page_size);
        printf(hit ? " HIT" : " FAULT");
        if (trace) {
            if (victim >= 0)
                printf(" victim %d%s", victim, wrote ? " (written back)" : "");
            print_frames(&t);
        }
        if (!pages)
            printf(" physical %ld", (long)k * page_size + r[i].addr % page_size);
        printf("\n");
    }

    if (trace || !pages)
        printf("\n");
    printf("references: %d\n", n);
    printf("page faults: %d\n", faults);
    printf("hit ratio: %.2f\n", (double)(n - faults) / n);
    if (has_rw) {
        int dirty = 0;
        for (int i = 0; i < used; i++)
            dirty += t.f[i].dirty;
        printf("write-backs: %d (still dirty in memory: %d)\n", write_backs, dirty);
    }
    free(t.f);
    free(r);
    return 0;
}
