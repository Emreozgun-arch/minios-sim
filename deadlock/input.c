/* Input files and matrix printing for the deadlock commands. */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "deadlock.h"
#include "util.h"

#define MAX_TOK (DL_MAX_R + 4)

/* Case-insensitive comparison; a trailing ':' in s is ignored. */
static int same_word(const char *s, const char *word)
{
    size_t len = strlen(s);
    if (len > 0 && s[len - 1] == ':')
        len--;
    if (len != strlen(word))
        return 0;
    for (size_t i = 0; i < len; i++)
        if (tolower((unsigned char)s[i]) != tolower((unsigned char)word[i]))
            return 0;
    return 1;
}

/* "T3", "P3" -> 3; anything else -> -1 */
static int process_number(const char *s)
{
    int v;
    if ((s[0] == 'T' || s[0] == 'P') && parse_int(s + 1, &v) == 0)
        return v;
    return -1;
}

static void read_ints(const char *path, int line, char **tok, int ntok, int *out, int want)
{
    if (ntok != want)
        die("%s:%d: expected %d numbers, found %d", path, line, want, ntok);
    for (int i = 0; i < want; i++)
        if (parse_int(tok[i], &out[i]) != 0)
            die("%s:%d: '%s' is not a non-negative integer", path, line, tok[i]);
}

static void add_request(dl_request_t **reqs, int *nreq, const dl_request_t *r)
{
    *reqs = realloc(*reqs, (size_t)(*nreq + 1) * sizeof **reqs);
    if (*reqs == NULL)
        die("out of memory");
    (*reqs)[(*nreq)++] = *r;
}

int dl_read(const char *path, int *n, int *m, dl_section_t *sec, int nsec, dl_request_t **reqs)
{
    FILE *f = fopen(path, "r");
    if (f == NULL)
        die("cannot open '%s'", path);

    char text[4096];
    int line = 0, have_size = 0, cur = 0, nreq = 0;
    if (reqs != NULL)
        *reqs = NULL;

    while (fgets(text, sizeof text, f) != NULL) {
        line++;
        text[strcspn(text, "#")] = '\0'; /* comment */
        char *tok[MAX_TOK];
        int k = 0;
        for (char *t = strtok(text, " \t\r\n"); t != NULL; t = strtok(NULL, " \t\r\n")) {
            if (k == MAX_TOK)
                die("%s:%d: too many values", path, line);
            tok[k++] = t;
        }
        if (k == 0)
            continue;

        if (!have_size) {
            int size[2];
            read_ints(path, line, tok, k, size, 2);
            *n = size[0];
            *m = size[1];
            if (*n < 1 || *n > DL_MAX_P || *m < 1 || *m > DL_MAX_R)
                die("%s:%d: need 1-%d processes and 1-%d resource types", path, line, DL_MAX_P,
                    DL_MAX_R);
            for (int i = 0; i < nsec; i++)
                if (sec[i].rows == 0)
                    sec[i].rows = *n;
            have_size = 1;
            continue;
        }

        char **t = tok;
        if (strcmp(t[0], "REQ") == 0) {
            dl_request_t r;
            if (reqs == NULL)
                die("%s:%d: REQ is not allowed here", path, line);
            for (int i = 0; i < nsec; i++)
                if (sec[i].filled < sec[i].rows)
                    die("%s:%d: REQ before the %s section is complete", path, line, sec[i].name);
            r.p = k > 1 ? process_number(t[1]) : -1;
            if (r.p < 0 || r.p >= *n)
                die("%s:%d: REQ needs a process T0-T%d", path, line, *n - 1);
            read_ints(path, line, t + 2, k - 2, r.req, *m);
            add_request(reqs, &nreq, &r);
            continue;
        }

        /* An optional label selects the section. */
        for (int i = 0; i < nsec; i++)
            if (same_word(t[0], sec[i].name)) {
                cur = i;
                t++;
                k--;
                break;
            }
        if (k == 0)
            continue;
        while (cur < nsec && sec[cur].filled == sec[cur].rows)
            cur++;
        if (cur == nsec)
            die("%s:%d: unexpected line after the last matrix", path, line);
        dl_section_t *s = &sec[cur];
        int p = process_number(t[0]);
        if (p >= 0) {
            if (s->rows != *n || p != s->filled)
                die("%s:%d: row '%s' is out of order", path, line, t[0]);
            t++;
            k--;
        }
        read_ints(path, line, t, k, s->cell[s->filled], *m);
        s->filled++;
    }
    fclose(f);
    if (!have_size)
        die("%s: missing number of processes and resource types", path);
    for (int i = 0; i < nsec; i++)
        if (sec[i].filled < sec[i].rows)
            die("%s: the %s section has %d of %d rows", path, sec[i].name, sec[i].filled,
                sec[i].rows);
    return nreq;
}

void dl_print_vector(const char *title, const int *v, int m)
{
    printf("%s:", title);
    for (int j = 0; j < m; j++)
        printf(" %d", v[j]);
    printf("\n");
}

void dl_print_matrix(const char *title, int (*a)[DL_MAX_R], int n, int m)
{
    printf("%s:\n", title);
    for (int i = 0; i < n; i++) {
        printf("  T%d:", i);
        for (int j = 0; j < m; j++)
            printf(" %d", a[i][j]);
        printf("\n");
    }
}

int cmd_deadlock(int argc, char **argv)
{
    if (argc != 4)
        die("deadlock: usage: minios deadlock bank|detect FILE");
    if (strcmp(argv[2], "bank") == 0)
        return cmd_bank(argv[3]);
    if (strcmp(argv[2], "detect") == 0)
        return cmd_detect(argv[3]);
    die("deadlock: unknown command '%s'", argv[2]);
}
