/* ./minios mem alloc|page ... */
#include <string.h>

#include "mem.h"
#include "util.h"

int cmd_mem(int argc, char **argv)
{
    if (argc < 3)
        die("mem: missing command (alloc)");
    if (strcmp(argv[2], "alloc") == 0)
        return cmd_alloc(argc, argv);
    die("mem: unknown command '%s'", argv[2]);
}
