#include "bench.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

/* Deliver exactly the trace header or row/chunk payload, including short I/O. */
static int transfer(int fd, void *buffer, size_t bytes, int sending) {
    char *p = buffer;
    while (bytes) {
        ssize_t n = sending ? write(fd, p, bytes) : read(fd, p, bytes);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) { if (n == 0) errno = EIO; return -1; }
        bytes -= (size_t)n;
        p += n;
    }
    return 0;
}
static int close_fd(int fd) {
    if (close(fd) == 0) return 0;
    perror("close");
    return -1;
}
static int child_work(const Job *job, int workers, int id, const Cpus *cpus,
                      int fd, int reader, const int *earlier) {
    if (close_fd(reader)) return -1;
    for (int i = 0; i < id; ++i)
        if (close_fd(earlier[i])) return -1;
    Trace trace = {0};
    if (pin_worker(cpus, id, &trace)) return -1;
    Range r = partition(job->n, workers, id);
    size_t width = job->n;
    kernel(job, r);
    if (transfer(fd, &trace, sizeof trace, 1) ||
        transfer(fd, job->out + r.lo * width, (r.hi - r.lo) * width * sizeof(int), 1))
        return -1;
    return close_fd(fd);
}
int process_run(const Job *job, int workers, const Cpus *cpus, Trace *trace) {
    if (job->task != MATRIX) { errno = EINVAL; return -1; }
    int *readers = allocate(workers, sizeof *readers);
    pid_t *pids = allocate(workers, sizeof *pids);
    int started = 0, failed = 0;
    for (int i = 0; i < workers; ++i) {
        int ends[2];
        if (pipe(ends)) { perror("pipe"); failed = 1; break; }
        pid_t pid = fork();
        if (pid == 0) {
            if (child_work(job, workers, i, cpus, ends[1], ends[0], readers)) {
                perror("child worker"); _exit(1);
            }
            _exit(0);
        }
        if (pid < 0) {
            perror("fork");
            close_fd(ends[0]); close_fd(ends[1]); failed = 1; break;
        }
        readers[i] = ends[0]; pids[i] = pid; ++started;
        if (close_fd(ends[1])) { failed = 1; break; }
    }
    size_t width = job->n;
    for (int i = 0; i < started; ++i) {
        Range r = partition(job->n, workers, i);
        if (transfer(readers[i], &trace[i], sizeof trace[i], 0) ||
            transfer(readers[i], job->out + r.lo * width,
                     (r.hi - r.lo) * width * sizeof(int), 0)) {
            perror("read worker pipe"); failed = 1;
        }
        if (close_fd(readers[i])) failed = 1;
    }
    for (int i = 0; i < started; ++i) {
        int status;
        pid_t done;
        do { done = waitpid(pids[i], &status, 0); } while (done < 0 && errno == EINTR);
        if (done < 0) { perror("waitpid"); failed = 1; }
        else if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            fprintf(stderr, "Worker %d failed\n", i); failed = 1;
        }
    }
    free(pids); free(readers);
    return failed ? -1 : 0;
}
