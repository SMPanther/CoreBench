#include "bench.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    int a[] = {1, 2, 3, 4}, bt[] = {5, 7, 6, 8}, result[4], scratch[4];
    const int product[] = {19, 22, 43, 50};
    Job job = {MATRIX, 2, a, bt, result, NULL};
    kernel(&job, (Range){0, 2});
    assert(memcmp(result, product, sizeof product) == 0);
    int items[] = {7, -2, 7, 0};
    const int sorted[] = {-2, 0, 7, 7};
    job = (Job){SORT, 4, items, NULL, result, scratch};
    kernel(&job, (Range){0, 4});
    assert(memcmp(result, sorted, sizeof sorted) == 0);
    puts("PASS: known product and signed sort with duplicates");
}
