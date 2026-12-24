/* Module-only test. Compile with -DWORKER=process_run or -DWORKER=thread_run. */
#include "bench.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

int main(int argc, char **argv) {
    if (argc != 3 || (strcmp(argv[1], "matrix") && strcmp(argv[1], "sort"))) return 2;
    char *end;
    long size = strtol(argv[2], &end, 10);
    if (*end || size < 1 || size > 1000) return 2;
    size_t n = (size_t)size;
    int matrix = !strcmp(argv[1], "matrix");
    size_t count = matrix ? n*n : n;
    Cpus cpus = {0};
    if (discover(&cpus)) fatal("discover");
    int workers = cpus.count < 3 ? cpus.count : 3;
    if ((size_t)workers > n) workers = (int)n;
    int *input = allocate(count, sizeof(int)), *aux = allocate(count, sizeof(int));
    int *result = allocate(count, sizeof(int));
    Trace *trace = allocate(workers, sizeof *trace);
    for (size_t i = 0; i < count; ++i) {
        input[i] = matrix ? (int)(i % 37) - 18 : (int)((n-i)/2);
        if (matrix) aux[i] = i/n == i%n;
        result[i] = -1000;
    }
    Job job = {matrix ? MATRIX : SORT, n, input, matrix ? aux : NULL,
               result, matrix ? NULL : aux};
    int rc = WORKER(&job, workers, &cpus, trace);
    int ok = rc == 0;
    if (ok) {
        for (size_t i = 0; i < count; ++i) {
            int expected = matrix ? input[i] : (int)((i+1)/2);
            if (result[i] != expected) { ok = 0; break; }
        }
        for (int i = 0; i < workers; ++i) {
            printf("worker=%d pid=%ld tid=%ld cpu=%d\n", i, (long)trace[i].pid,
                   (long)trace[i].tid, trace[i].cpu);
            if (trace[i].cpu != cpus.ids[i]) ok = 0;
        }
    }
    int status;
    pid_t pending = waitpid(-1, &status, WNOHANG);
    int clean = pending < 0 && errno == ECHILD;
    printf("children_left=%s\n", clean ? "no" : "yes");
    free(trace); free(result); free(aux); free(input); free(cpus.ids);
    if (ok && clean) puts("PASS");
    return ok && clean ? 0 : 1;
}
