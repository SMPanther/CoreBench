#include "animation.h"
#include <string.h>

static void (*on_matrix_block)(const Job *, Range);

void observe_matrix_blocks(void (*observer)(const Job *, Range)) {
    on_matrix_block = observer;
}

static SortObserver sort_observer;
void observe_sort(SortObserver observer) { sort_observer = observer; }

static void merge(int *values, int *scratch, size_t lo, size_t mid, size_t hi) {
    size_t left = lo, right = mid, dest = lo;
    while (left < mid && right < hi) {
        if (values[left] <= values[right]) scratch[dest++] = values[left++];
        else scratch[dest++] = values[right++];
    }
    while (left < mid) scratch[dest++] = values[left++];
    while (right < hi) scratch[dest++] = values[right++];
    memcpy(values + lo, scratch + lo, (hi - lo) * sizeof *values);
}
static void merge_sort(int *values, int *scratch, size_t lo, size_t hi, size_t origin) {
    if (hi - lo < 2) return;
    size_t mid = lo + (hi - lo) / 2;
    merge_sort(values, scratch, lo, mid, origin);
    merge_sort(values, scratch, mid, hi, origin);
    merge(values, scratch, lo, mid, hi);
    if (sort_observer) sort_observer(LOCAL_MERGE, origin, lo, mid, hi, values);
}
void kernel(const Job *job, Range r) {
    if (job->task == SORT) {
        memcpy(job->out + r.lo, job->a + r.lo, (r.hi - r.lo) * sizeof(int));
        merge_sort(job->out, job->scratch, r.lo, r.hi, r.lo);
        if (sort_observer) sort_observer(CHUNK_DONE, r.lo, r.lo, r.lo, r.hi, job->out);
        return;
    }
    for (size_t i = r.lo; i < r.hi; ++i) {
        for (size_t j = 0; j < job->n; ++j) {
            int sum = 0;
            for (size_t k = 0; k < job->n; ++k)
                sum += job->a[i * job->n + k] * job->bt[j * job->n + k];
            job->out[i * job->n + j] = sum;
        }
    }
    if (on_matrix_block) on_matrix_block(job,r);
}
/* After workers finish, merge adjacent sorted runs in balanced rounds. */
void finish_sort(const Job *job, int workers) {
    if (job->task != SORT) return;
    size_t total = (size_t)workers;
    for (size_t step = 1; step < total; step *= 2) {
        for (size_t i = 0; i + step < total; i += 2 * step) {
            size_t end = i + 2 * step < total ? i + 2 * step : total;
            Range left = partition(job->n, workers, (int)i);
            Range right = partition(job->n, workers, (int)(i + step));
            Range last = partition(job->n, workers, (int)end - 1);
            merge(job->out, job->scratch, left.lo, right.lo, last.hi);
            if (sort_observer) sort_observer(FINAL_MERGE, left.lo, left.lo, right.lo, last.hi, job->out);
        }
    }
}
