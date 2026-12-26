/* MiniOS-Sim: entry point. Dispatches the first argument to a module. */
#include <stdio.h>
#include <string.h>

#include "gen.h"
#include "util.h"
#include "../deadlock/deadlock.h"
#include "../mem/mem.h"
#include "../sched/sched.h"
#include "../sync/sync.h"

static void usage(void)
{
    fprintf(stderr, "usage: minios sched|mem|sync|deadlock|variant|run|fs ...\n");
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        usage();
        return 1;
    }
    const char *cmd = argv[1];

    if (strcmp(cmd, "sched") == 0)
        return cmd_sched(argc, argv);
    if (strcmp(cmd, "variant") == 0)
        return cmd_variant(argc, argv);
    if (strcmp(cmd, "sync") == 0)
        return cmd_sync(argc, argv);
    if (strcmp(cmd, "deadlock") == 0)
        return cmd_deadlock(argc, argv);
    if (strcmp(cmd, "mem") == 0)
        return cmd_mem(argc, argv);
    if (strcmp(cmd, "run") == 0 || strcmp(cmd, "fs") == 0)
        return not_implemented();

    die("unknown command '%s'", cmd);
}
