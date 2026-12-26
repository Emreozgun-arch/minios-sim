/* ./minios variant STUDENT_NO [--workload | --refs] */
#include <stdio.h>
#include <string.h>

#include "gen.h"
#include "util.h"

static void print_picks(int n)
{
    static const char *const sched[] = {"hrrn", "lottery", "mlfq"};
    static const char *const sync[] = {"rw", "barber", "smokers"};
    static const char *const alloc[] = {"next", "buddy"};
    static const char *const page[] = {"clock", "lfu"};
    int v = n % 36;
    printf("v = %d\n", v);
    printf("scheduler: %s\n", sched[v % 3]);
    printf("synchronization: %s\n", sync[(v / 3) % 3]);
    printf("allocator: %s\n", alloc[(v / 9) % 2]);
    printf("page replacement: %s\n", page[(v / 18) % 2]);
}

/* The order of the gen_next calls is fixed by the brief, so every draw
 * is a separate statement. */
static void print_workload(int n)
{
    gen_seed((uint32_t)n);
    uint32_t arrival = 0;
    for (int i = 1; i <= 8; i++) {
        arrival += gen_next(4);
        uint32_t priority = gen_next(5);
        uint32_t count = 1 + 2 * gen_next(3);
        printf("P%d %u %u", i, arrival, priority);
        for (uint32_t b = 0; b < count; b++)
            printf(" %u", 1 + gen_next(8));
        printf("\n");
    }
}

static void print_refs(int n)
{
    gen_seed((uint32_t)n);
    for (int i = 0; i < 30; i++)
        printf("%s%u", i ? " " : "", gen_next(8));
    printf("\n");
}

int cmd_variant(int argc, char **argv)
{
    int n;
    if (argc < 3)
        die("variant: missing STUDENT_NO");
    if (parse_int(argv[2], &n) != 0)
        die("variant: invalid student number '%s'", argv[2]);
    if (argc > 4)
        die("variant: unexpected argument '%s'", argv[4]);

    if (argc == 3)
        print_picks(n);
    else if (strcmp(argv[3], "--workload") == 0)
        print_workload(n);
    else if (strcmp(argv[3], "--refs") == 0)
        print_refs(n);
    else
        die("variant: unknown option '%s'", argv[3]);
    return 0;
}
