#ifndef EXACT_WEB_GAME_STRING_H
#define EXACT_WEB_GAME_STRING_H
#include <stddef.h>
void *memcpy(void *restrict dst, const void *restrict src, size_t count);
void *memmove(void *dst, const void *src, size_t count);
void *memset(void *dst, int byte, size_t count);
int memcmp(const void *a, const void *b, size_t count);
size_t strlen(const char *str);
int strcmp(const char *a, const char *b);
#endif
