#ifndef MINIOS_DEADLOCK_H
#define MINIOS_DEADLOCK_H

#define DL_MAX_P 64 /* processes      */
#define DL_MAX_R 16 /* resource types */

/* State of the Banker's algorithm. Need is always max - alloc. */
typedef struct {
    int n, m;
    int total[DL_MAX_R];
    int avail[DL_MAX_R];
    int max[DL_MAX_P][DL_MAX_R];
    int alloc[DL_MAX_P][DL_MAX_R];
} bank_t;

typedef enum { REQ_GRANTED, REQ_EXCEEDS_NEED, REQ_NOT_AVAILABLE, REQ_UNSAFE } req_result_t;

/* a <= b for every resource type */
int vec_le(const int *a, const int *b, int m);

/* Safety algorithm. Returns 1 if the state is safe and stores the safe
 * sequence in seq (if seq is not NULL); returns 0 if it is unsafe. */
int bank_safe(const bank_t *b, int *seq);

/* Decides one request. The state changes only if it is granted. */
req_result_t bank_request(bank_t *b, int p, const int *req);

int cmd_deadlock(int argc, char **argv);
int cmd_bank(const char *path);
int cmd_detect(const char *path);

/* ---- input files (deadlock/input.c) ---- */

typedef struct {
    const char *name; /* section label, e.g. "Allocation" */
    int rows;
    int (*cell)[DL_MAX_R];
    int filled;       /* rows read so far */
} dl_section_t;

typedef struct {
    int p;
    int req[DL_MAX_R];
} dl_request_t;

/* Reads "n m", the sections and then the REQ lines. Sections come in the
 * order of sec[], or in any order when each starts with its label. Rows may
 * start with their process name (T0, T1, ...). A section with rows == 0 has
 * one row per process. reqs == NULL means requests are not allowed.
 * Exits with status 1 on any error. Returns the number of requests, which
 * the caller frees. */
int dl_read(const char *path, int *n, int *m, dl_section_t *sec, int nsec, dl_request_t **reqs);

/* "Need:" style matrix with T0, T1, ... in front of the rows. */
void dl_print_matrix(const char *title, int (*a)[DL_MAX_R], int n, int m);
void dl_print_vector(const char *title, const int *v, int m);

#endif
