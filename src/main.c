#include "animation.h"
#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <sched.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

enum mode { SERIAL, PROCESS, THREAD, ALL };
typedef struct {
    enum task task;
    enum mode mode;
    size_t n;
    int workers, trace, dump, example, animate;
    uint32_t seed;
} Options;
static void usage(FILE *f) {
    fputs("bench matrix [--size 1..2048] | bench sort [--count 1..10000000]\n"
          "  [--workers W] [--mode serial|process|thread|all] [--seed S]\n"
          "  [--trace] [--dump] [--example (2x2 matrix or 12 demo integers)]\n"
          "  [--animate (matrix 8 or sort 12 by default, maximum 16)]\n"
          "bench cpus\n", f);
}
static int number(const char *s, uint64_t max, uint64_t *out) {
    if (!*s || strspn(s, "0123456789") != strlen(s)) return -1;
    char *tail;
    errno = 0;
    unsigned long long x = strtoull(s, &tail, 10);
    if (*tail || errno || x > max) return -1;
    *out = x; return 0;
}
static int options(int argc, char **argv, Options *o) {
    if (argc < 2) return -1;
    if (!strcmp(argv[1], "matrix")) { o->task = MATRIX; o->n = 200; }
    else if (!strcmp(argv[1], "sort")) { o->task = SORT; o->n = 5000000; }
    else return -1;
    int size_given = 0;
    for (int i = 2; i < argc; ++i) {
        const char *key = argv[i];
        if (!strcmp(key, "--animate")) { o->animate = 1; continue; }
        if (!strcmp(key, "--trace")) { o->trace = 1; continue; }
        if (!strcmp(key, "--dump")) { o->dump = 1; continue; }
        if (!strcmp(key, "--example")) { o->example = 1; continue; }
        if (++i == argc) return -1;
        const char *value = argv[i];
        uint64_t n;
        if (!strcmp(key, "--mode")) {
            const char *names[] = {"serial","process","thread","all"};
            int m = 0;
            while (m < 4 && strcmp(value, names[m])) ++m;
            if (m == 4) return -1;
            o->mode = (enum mode)m;
        } else if (!strcmp(key, "--workers")) {
            if (number(value, INT_MAX, &n) || !n) return -1;
            o->workers = (int)n;
        } else if (!strcmp(key, "--seed")) {
            if (number(value, UINT32_MAX, &n)) return -1;
            o->seed = (uint32_t)n;
        } else if (!strcmp(key, o->task == MATRIX ? "--size" : "--count")) {
            if (number(value, o->task == MATRIX ? 2048 : 10000000, &n) || !n) return -1;
            o->n = (size_t)n; size_given = 1;
        } else return -1;
    }
    if (o->animate && !o->example && !size_given) o->n = o->task == MATRIX ? 8 : 12;
    if (o->example) {
        size_t sample_size = o->task == MATRIX ? 2 : 12;
        if (size_given && o->n != sample_size) return -1;
        o->n = sample_size;
    }
    if (o->animate && o->n > ANIMATION_MAX_ROWS) return -1;
    return o->dump && o->n > (o->task == MATRIX ? 16u : 128u) ? -1 : 0;
}
static uint32_t next_value(uint32_t *state) {
    *state = *state * UINT32_C(1664525) + UINT32_C(1013904223);
    return *state;
}
static double now(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_MONOTONIC, &t)) fatal("clock_gettime");
    return (double)t.tv_sec + t.tv_nsec * 1e-9;
}
static int execute(const Options *o, const Cpus *cpus) {
    size_t n = o->n, elements = o->task == MATRIX ? n*n : n;
    int w = o->workers;
    if (!w) w = (size_t)cpus->count < n ? cpus->count : (int)n;
    if (w > cpus->count || (size_t)w > n) {
        fprintf(stderr, "Workers must fit the available CPUs (%d) and work units (%zu).\n",
                cpus->count, n); return 1;
    }
    int *input = allocate(elements, sizeof(int));
    int *bt = o->task == MATRIX ? allocate(elements, sizeof(int)) : NULL;
    int *scratch = o->task == SORT ? allocate(elements, sizeof(int)) : NULL;
    int *reference = allocate(elements, sizeof(int)), *result = allocate(elements, sizeof(int));
    Trace *trace = allocate(w, sizeof *trace);
    uint32_t state = o->seed;
    for (size_t i = 0; i < elements; ++i) {
        if (o->task == MATRIX) {
            input[i] = o->example ? (int)i+1 : (int)((next_value(&state)>>8)%19)-9;
            bt[(i%n)*n+i/n] = o->example ? (int)i+5 : (int)((next_value(&state)>>8)%19)-9;
        } else if (o->example) {
            static const int sample[] = {38, 7, 24, 16, 3, 42, 31, 7, 19, 29, 2, 14};
            input[i] = sample[i];
        } else input[i] = (int)((next_value(&state)>>8)%200001)-100000;
    }
    const char *task = o->task == MATRIX ? "matrix" : "sort";
    Job job = {o->task, n, input, bt, reference, scratch};
    int failed = 0;
    printf("run task=%s n=%zu seed=%" PRIu32 " online=%d available=%d\n",
           task, n, o->seed, cpus->online, cpus->count);
    const char *names[] = {"serial","process","thread"};
    for (enum mode m = SERIAL; m <= THREAD; ++m) {
        if (m != SERIAL && o->mode != ALL && o->mode != m) continue;
        int workers = m == SERIAL ? 1 : w;
        int display = o->animate && (m != SERIAL || o->mode == SERIAL || o->mode == ALL);
        Animation animation;
        if (m != SERIAL) {
            job.out = result;
            /* A missed cell cannot silently inherit a correct previous result. */
            for (size_t i = 0; i < elements; ++i) result[i] = INT_MIN;
        }
        if (display && animation_begin(&animation, names[m], &job, workers)) {
            failed = 1; break;
        }
        double start = o->animate ? 0 : now();
        int err = 0;
        if (m == SERIAL) kernel(&job, (Range){0,n});
        else if (m == PROCESS) err = process_run(&job,w,cpus,trace);
        else err = thread_run(&job,w,cpus,trace);
        double elapsed = o->animate ? 0 : now()-start;
        if (display && animation_end(&animation)) err = -1;
        if (err) { failed = 1; break; }
        int equal = m == SERIAL || memcmp(reference, result, elements*sizeof(int)) == 0;
        printf("result mode=%s workers=%d ", names[m], workers);
        if (!o->animate) printf("seconds=%.9f ", elapsed);
        printf("verification=%s\n", m == SERIAL ? "reference" : equal ? "pass" : "FAIL");
        if (!equal) { failed = 1; break; }
        if (o->trace) {
            if (m == SERIAL) {
                int cpu = sched_getcpu();
                if (cpu < 0) fatal("sched_getcpu");
                printf("worker mode=serial id=0 pid=%ld tid=%ld cpu=%d\n",
                       (long)getpid(), (long)gettid(), cpu);
            } else {
                for (int i = 0; i < w; ++i)
                    printf("worker mode=%s id=%d pid=%ld tid=%ld cpu=%d\n", names[m], i,
                           (long)trace[i].pid, (long)trace[i].tid, trace[i].cpu);
                if (m == THREAD) printf("progress completed=%zu total=%zu\n", n,n);
            }
        }
    }
    if (!failed && o->dump) {
        printf("values");
        for (size_t i = 0; i < elements; ++i) printf(" %d", job.out[i]);
        putchar('\n');
    }
    free(trace); free(result); free(reference); free(scratch); free(bt); free(input);
    return failed;
}
int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1],"--help")) { usage(stdout); return 0; }
    Cpus cpus = {0};
    if (discover(&cpus)) fatal("detect CPUs");
    int rc;
    if (argc == 2 && !strcmp(argv[1],"cpus")) {
        printf("online=%d available=%d ids=",cpus.online,cpus.count);
        for (int i=0;i<cpus.count;++i) printf("%s%d",i ? "," : "",cpus.ids[i]);
        putchar('\n'); rc = 0;
    } else {
        Options o = {.mode = ALL, .seed = 42};
        if (options(argc, argv, &o)) { usage(stderr); rc = 2; }
        else rc = execute(&o, &cpus);
    }
    free(cpus.ids);
    return rc;
}
