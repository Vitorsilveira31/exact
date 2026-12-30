// apps/surface-terminal/src/source.rs. The browser gives each surface its own worker.
#include "terminal-runtime.h"
#include "../../surface/source.h"

struct surface_source {
    void *owner;
    void (*wake)(void *);
    void (*send)(void *, const char *, size_t);
    uint64_t due;
    bool enabled;
    size_t name_length;
    char name[SURFACE_MESSAGE_BYTES];
    struct surface_log log;
};

struct surface_source *surface_source_new(void *owner, void (*wake)(void *),
                                          void (*send)(void *, const char *, size_t)) {
    struct surface_source *source = calloc(1, sizeof *source);
    if (!source)
        return nullptr;
    source->owner = owner;
    source->wake = wake;
    source->send = send;
    return source;
}

void surface_source_drop(struct surface_source *source) {
    free(source);
}

void surface_source_write(struct surface_source *source, bool enabled, const char *name, size_t length) {
    source->enabled = enabled;
    source->due = 0;
    source->name_length = length;
    if (enabled && length && length <= sizeof source->name)
        memcpy(source->name, name, length);
}

const struct surface_log *surface_source_lock(struct surface_source *source) {
    return &source->log;
}

void surface_source_unlock(struct surface_source *) {}

// The worker suspends its clock callbacks when hidden. Rebuild only the scrollback
// that can still be seen, keeping the same deadlines and line numbers.
uint64_t surface_source_tick(struct surface_source *source, uint64_t now_ns) {
    if (!source->enabled)
        return 0;
    if (!source->due)
        source->due = now_ns + PACE_NS;
    if (now_ns < source->due)
        return source->due;
    uint64_t steps = (now_ns - source->due) / PACE_NS + 1;
    source->due += steps * PACE_NS;
    struct surface_log *log = &source->log;
    uint64_t first = log->count ? log->count + 1 : SURFACE_KEPT;
    uint64_t end = first + steps - 1;
    if (end - log->count > SURFACE_KEPT)
        log->count = end - SURFACE_KEPT;
    while (log->count < end)
        surface_log_add(log);
    source->wake(source->owner);

    // gpu/surface/src/link.rs accepts at most 64 messages before the next drain.
    uint64_t count = (first + 99) / 100 * 100;
    for (unsigned i = 0; count <= end && i < 64; ++i, count += 100) {
        size_t length;
        char *title = surface_log_title(count, source->name, source->name_length, &length);
        if (!title)
            break;
        source->send(source->owner, title, length);
        free(title);
    }
    return source->due;
}
