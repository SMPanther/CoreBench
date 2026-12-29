#include "bench.h"
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct {
    const Job *job;
    const Cpus *cpus;
    int workers;
    size_t completed;
    pthread_mutex_t lock;
} Team;
typedef struct { Team *team; int id, err; Trace *trace; } Worker;

static void *run_worker(void *arg) {
    Worker *w = arg;
    Team *team = w->team;
    if (pin_worker(team->cpus, w->id, w->trace)) w->err = errno;
    else {
        Range r = partition(team->job->n, team->workers, w->id);
        kernel(team->job, r);
        pthread_check(pthread_mutex_lock(&team->lock), "mutex lock");
        team->completed += r.hi - r.lo;
        pthread_check(pthread_mutex_unlock(&team->lock), "mutex unlock");
    }
    return NULL;
}
int thread_run(const Job *job, int workers, const Cpus *cpus, Trace *trace) {
    if (job->task != MATRIX) { errno = EINVAL; return -1; }
    Team team = {.job = job, .cpus = cpus, .workers = workers};
    pthread_t *ids = allocate(workers, sizeof *ids);
    Worker *args = allocate(workers, sizeof *args);
    int started = 0, failed = 0;
    pthread_check(pthread_mutex_init(&team.lock, NULL), "mutex init");
    for (int i = 0; i < workers; ++i) {
        args[i] = (Worker){.team = &team, .id = i, .trace = &trace[i]};
        int err = pthread_create(&ids[i], NULL, run_worker, &args[i]);
        if (err) { errno = err; perror("pthread_create"); failed = 1; break; }
        ++started;
    }
    for (int i = 0; i < started; ++i) {
        pthread_check(pthread_join(ids[i], NULL), "pthread_join");
        if (args[i].err) { errno = args[i].err; perror("thread affinity"); failed = 1; }
    }
    if (team.completed != job->n) { fprintf(stderr, "Incomplete progress count\n"); failed = 1; }
    pthread_check(pthread_mutex_destroy(&team.lock), "mutex destroy");
    free(args); free(ids);
    return failed ? -1 : 0;
}
