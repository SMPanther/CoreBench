#ifndef COREBENCH_ANIMATION_H
#define COREBENCH_ANIMATION_H

#include "bench.h"

#define ANIMATION_MAX_ROWS 16

/* Only the coordinator sets the observer, before workers start or after they join. */
void observe_matrix_blocks(void (*observer)(const Job *, Range));

enum sort_stage { LOCAL_MERGE, CHUNK_DONE, FINAL_MERGE };
typedef void (*SortObserver)(enum sort_stage, size_t, size_t, size_t, size_t, const int *);
void observe_sort(SortObserver observer);

typedef struct {
    int reader, writer;
    pid_t display;
} Animation;

int animation_begin(Animation *a, const char *mode, const Job *job, int workers);
int animation_end(Animation *a);

#endif
