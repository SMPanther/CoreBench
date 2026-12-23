#ifndef BENCH_H
#define BENCH_H
#include <stddef.h>
#include <sys/types.h>

enum task { MATRIX, SORT };
typedef struct {
    enum task task;
    size_t n;                   /* matrix side or array length */
    const int *a, *bt;          /* bt holds transposed B */
    int *out, *scratch;         /* sort scratch is indexed like out */
} Job;
typedef struct { size_t lo, hi; } Range;
typedef struct { pid_t pid, tid; int cpu; } Trace;
typedef struct { int online, count, *ids; size_t mask_bytes; } Cpus;

void fatal(const char *what);
void pthread_check(int err, const char *what);
void *allocate(size_t count, size_t width);
int discover(Cpus *cpus);
int pin_worker(const Cpus *cpus, int id, Trace *trace);
Range partition(size_t n, int workers, int id);
void kernel(const Job *job, Range r);
void finish_sort(const Job *job, int workers);
int process_run(const Job *job, int workers, const Cpus *cpus, Trace *trace);
int thread_run(const Job *job, int workers, const Cpus *cpus, Trace *trace);
#endif
