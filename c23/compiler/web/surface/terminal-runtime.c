#include "terminal-runtime.h"
#include "../../../engine/base.h"

// The largest representable power-of-two class on wasm32 is 2 GiB.
static const size_t maximum = (size_t)1 << 31;

void *malloc(size_t size) {
    return size <= maximum ? heap_reallocate(nullptr, size) : nullptr;
}

void *calloc(size_t count, size_t size) {
    return size && count <= maximum / size ? heap_allocate(count * size) : nullptr;
}

void *realloc(void *at, size_t size) {
    return size <= maximum ? heap_reallocate(at, size) : nullptr;
}

void free(void *at) {
    heap_release(at);
}
