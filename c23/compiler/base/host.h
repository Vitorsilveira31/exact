// For the functions that a host calls.
#ifndef BASE_HOST_H
#define BASE_HOST_H
#if EXACT_COLLECTED
#include "../../engine/heap.h"

static inline bool host_call_begin(void) {
    heap_enter();
    return true;
}
static inline void host_call_end(const bool *) {
    heap_leave();
}
// The first statement of such a function. Memory is collected only while no thread is inside one.
#define HOST_CALL [[maybe_unused, gnu::cleanup(host_call_end)]] const bool host_call = host_call_begin()

// `release(object)` runs once, after the block at `at` was given back: `object` is the host's and the block owns it.
static inline void owns(const void *at, void (*release)(void *), void *object) {
    if (release)
        heap_owns(at, release, object);
}
// Gives back what only the host kept, when the outermost call ends.
static inline void collect_soon(void) {
    heap_ask();
}
#else
#define HOST_CALL static_assert(true)
static inline void owns(const void *, void (*)(void *), void *) {}
static inline void collect_soon(void) {}
#endif
#endif
