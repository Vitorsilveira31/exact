#include "base.h"
#ifdef EXACT_COLLECTED
#include "../../engine/heap.h"
#endif
#ifndef __wasm__
#include <stdio.h>
#include <stdlib.h>
#endif

struct arena *arena_begin(void) {
    struct arena *a = heap_allocate(sizeof *a);
    arena_open(a);
    return a;
}

static thread_local struct state {
    struct state *next;
    void *at;
    size_t size;
} *states;

void clear_at_end(void *at, size_t size) {
#ifdef EXACT_COLLECTED
    if (!arena_is_open()) {
        heap_root(at, size);
        return;
    }
#endif
    for (struct state *s = states; s; s = s->next)
        if (s->at == at) return;
    states = BOX((struct state){states, at, size});
}

void arena_end(struct arena *a) {
    for (; states; states = states->next) memset(states->at, 0, states->size);
    arena_close(a);
    arena_free(a);
    heap_release(a);
}

void *copied(const void *at, size_t size) { return size ? memcpy(allocate(size), at, size) : nullptr; }

// The arena keeps no record of owners.
#ifdef EXACT_COLLECTED
void mark_shared(const void *at) {
    if (at && !arena_is_open()) heap_share(at);
}
bool is_shared(const void *at) { return arena_is_open() || heap_is_shared(at); }
void *hold(void *at) {
    if (at) heap_hold(at);
    return at;
}
void let_go(void *at) { heap_let_go(at); }
#else
void mark_shared(const void *) {}
bool is_shared(const void *) { return true; }
void *hold(void *at) { return at; }
void let_go(void *) {}
#endif

#ifdef __wasm__
void panic(struct slice) { __builtin_trap(); }
#else
void panic(struct slice message) {
    fprintf(stderr, "%.*s\n", (int)message.length, message.at);
    abort();
}

void print(struct slice text) { fwrite(text.at, 1, text.length, stdout); }
void print_error(struct slice text) { fwrite(text.at, 1, text.length, stderr); }
#endif
