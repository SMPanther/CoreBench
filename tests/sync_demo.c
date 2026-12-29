/* Reproduce a lost update without introducing undefined C data races.
   Only the unprotected mode splits an increment across a rendezvous. */
#include "bench.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>

typedef struct {
    atomic_int value;
    int safe;
    pthread_mutex_t mutex;
    pthread_barrier_t both_read;
} Demo;
static void *increment(void *arg) {
    Demo *d = arg;
    if (d->safe) pthread_check(pthread_mutex_lock(&d->mutex), "demo lock");
    int old = atomic_load(&d->value);
    if (!d->safe) {
        int rc = pthread_barrier_wait(&d->both_read);
        if (rc != PTHREAD_BARRIER_SERIAL_THREAD) pthread_check(rc, "demo barrier");
    }
    atomic_store(&d->value, old + 1);
    if (d->safe) pthread_check(pthread_mutex_unlock(&d->mutex), "demo unlock");
    return NULL;
}
int main(void) {
    Demo d;
    atomic_init(&d.value, 0);
    pthread_check(pthread_mutex_init(&d.mutex,NULL),"demo mutex init");
    pthread_check(pthread_barrier_init(&d.both_read,NULL,2),"demo barrier init");
    int failed = 0;
    for (d.safe = 0; d.safe <= 1; ++d.safe) {
        atomic_store(&d.value, 0);
        pthread_t ids[2];
        for (int i = 0; i < 2; ++i)
            pthread_check(pthread_create(&ids[i],NULL,increment,&d),"demo create");
        for (int i = 0; i < 2; ++i)
            pthread_check(pthread_join(ids[i],NULL),"demo join");
        int value = atomic_load(&d.value);
        printf("mutex=%s expected=2 observed=%d\n", d.safe ? "on" : "off", value);
        if (value != (d.safe ? 2 : 1)) failed = 1;
    }
    pthread_check(pthread_barrier_destroy(&d.both_read),"demo barrier destroy");
    pthread_check(pthread_mutex_destroy(&d.mutex),"demo mutex destroy");
    return failed;
}
