// The web engine supplies memory operations and stable sorting to the worker.
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

void sort(void *at, uint32_t count, size_t stride, int (*order)(const void *, const void *));
void qsort(void *at, size_t count, size_t stride, int (*order)(const void *, const void *)) {
    sort(at, count, stride, order);
}

int strcmp(const char *a, const char *b) {
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return (unsigned char)*a - (unsigned char)*b;
}
