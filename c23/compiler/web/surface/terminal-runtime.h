// Freestanding surface workers use the engine's WebAssembly heap.
#ifndef COMPILER_WEB_SURFACE_TERMINAL_RUNTIME_H
#define COMPILER_WEB_SURFACE_TERMINAL_RUNTIME_H
#include <stddef.h>
#include <stdint.h>

void *malloc(size_t size);
void *calloc(size_t count, size_t size);
void *realloc(void *at, size_t size);
void free(void *at);
void *memcpy(void *restrict to, const void *restrict from, size_t size);
void *memmove(void *to, const void *from, size_t size);
void *memset(void *to, int byte, size_t size);
int memcmp(const void *a, const void *b, size_t size);
size_t strlen(const char *text);

struct surface_terminal;
// Absolute time on the worker clock. Zero means the source is resting.
uint64_t surface_terminal_tick(struct surface_terminal *terminal, uint64_t now_ns);
#endif
