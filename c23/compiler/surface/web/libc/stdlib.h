#ifndef EXACT_WEB_GAME_STDLIB_H
#define EXACT_WEB_GAME_STDLIB_H
#include <stddef.h>
void *malloc(size_t size);
void *calloc(size_t count, size_t size);
void *realloc(void *at, size_t size);
void free(void *at);
void qsort(void *at, size_t count, size_t stride, int (*order)(const void *, const void *));
#endif
