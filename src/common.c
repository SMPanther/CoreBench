#include "bench.h"
#include <errno.h>
#include <limits.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/sysinfo.h>
#include <unistd.h>

void fatal(const char *what) { perror(what); exit(EXIT_FAILURE); }
void pthread_check(int err, const char *what) {
    if (err) { errno = err; fatal(what); }
}
void *allocate(size_t count, size_t width) {
    void *ptr = calloc(count, width);
    if (!ptr) fatal("calloc");
    return ptr;
}
int discover(Cpus *cpus) {
    cpus->online = get_nprocs();
    if (cpus->online < 1) { errno = EINVAL; return -1; }
    int bits = cpus->online;
    cpu_set_t *mask;
    for (;;) {
        cpus->mask_bytes = CPU_ALLOC_SIZE(bits);
        mask = CPU_ALLOC(bits);
        if (!mask) return -1;
        if (sched_getaffinity(0, cpus->mask_bytes, mask) == 0) break;
        int err = errno;
        CPU_FREE(mask);
        if (err != EINVAL || bits > INT_MAX / 2) { errno = err; return -1; }
        bits *= 2;
    }
    cpus->count = CPU_COUNT_S(cpus->mask_bytes, mask);
    if (!cpus->count) { CPU_FREE(mask); errno = EINVAL; return -1; }
    cpus->ids = allocate((size_t)cpus->count, sizeof *cpus->ids);
    int next = 0;
    for (size_t i = 0; i < cpus->mask_bytes * CHAR_BIT; ++i)
        if (CPU_ISSET_S(i, cpus->mask_bytes, mask)) cpus->ids[next++] = (int)i;
    CPU_FREE(mask);
    return 0;
}
int pin_worker(const Cpus *cpus, int id, Trace *trace) {
    size_t bytes = cpus->mask_bytes;
    cpu_set_t *mask = calloc(1, bytes);
    if (!mask) return -1;
    CPU_SET_S(cpus->ids[id], bytes, mask);
    int status = sched_setaffinity(0, bytes, mask);
    free(mask);
    if (status < 0) return -1;
    trace->pid = getpid();
    trace->tid = gettid();
    trace->cpu = sched_getcpu();
    return trace->cpu < 0 ? -1 : 0;
}

Range partition(size_t n, int workers, int id) {
    size_t base = n / workers, extra = n % workers, i = (size_t)id;
    size_t lo = i * base + (i < extra ? i : extra);
    return (Range){lo, lo + base + (i < extra)};
}
