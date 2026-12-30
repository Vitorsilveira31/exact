// apps/surface-terminal/src/source.rs
#ifndef COMPILER_SURFACE_SOURCE_H
#define COMPILER_SURFACE_SOURCE_H
#include <stddef.h>
#include <stdint.h>

enum { SURFACE_KEPT = 10000, SURFACE_LINE_BYTES = 80, SURFACE_MESSAGE_BYTES = 65536, PACE_NS = 100000000 };
struct surface_line {
    char text[SURFACE_LINE_BYTES];
    bool failed;
};

struct surface_log {
    uint64_t count;
    struct surface_line lines[SURFACE_KEPT];
};

struct surface_source;
void surface_log_add(struct surface_log *log);
char *surface_log_title(uint64_t count, const char *name, size_t name_length, size_t *length);
#ifdef __wasm__
uint64_t surface_source_tick(struct surface_source *source, uint64_t now_ns);
#endif
struct surface_source *surface_source_new(void *owner, void (*wake)(void *),
                                          void (*send)(void *, const char *, size_t));
void surface_source_drop(struct surface_source *source);
void surface_source_write(struct surface_source *source, bool enabled, const char *name, size_t length);
const struct surface_log *surface_source_lock(struct surface_source *source);
void surface_source_unlock(struct surface_source *source);

static inline uint64_t surface_log_first(const struct surface_log *log) {
    return log->count > SURFACE_KEPT ? log->count - SURFACE_KEPT : 0;
}
#endif
