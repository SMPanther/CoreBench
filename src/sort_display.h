#ifndef COREBENCH_SORT_DISPLAY_H
#define COREBENCH_SORT_DISPLAY_H
#include "bench.h"

void begin_sort_events(int writer);
int render_sort(int reader, const char *mode, const Job *job, int workers);
#endif
