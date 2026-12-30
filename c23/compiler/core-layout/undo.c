// engine/core-layout/src/undo.rs
#include "core-layout.h"

enum : size_t { UNDO_CHUNK = 64 };

// undo.rs:68-70
size_t undo_log_len(const struct undo_log *self) {
    return self->full.count * UNDO_CHUNK + self->last.count;
}

// undo.rs:72-74
bool undo_log_is_empty(const struct undo_log *self) {
    return !self->full.count && !self->last.count;
}

// undo.rs:76-84
void undo_log_push(struct undo_log *self, struct driver_undo undo) {
    if (self->last.count == UNDO_CHUNK)
        PUSH(&self->full, REPLACE(&self->last, (struct driver_undo_list){}));
    PUSH(&self->last, undo);
}

// undo.rs:86-91
struct driver_undo_option undo_log_pop(struct undo_log *self) {
    if (!self->last.count) {
        struct driver_undo_list *chunk = POP(&self->full);
        if (!chunk)
            return (struct driver_undo_option){};
        self->last = *chunk;
    }
    struct driver_undo *undo = POP(&self->last);
    return undo ? (struct driver_undo_option){true, *undo} : (struct driver_undo_option){};
}

// undo.rs:93-98
void undo_log_settle(struct undo_log *self) {
    // Only the capacity of the chunk list changes, which nothing observes.
    (void)self;
}

// undo.rs:100-102
void undo_log_retire(struct undo_log self, const struct fragment_arena *arena) {
    // Releasing the records only gives their memory back.
    (void)self;
    (void)arena;
}
