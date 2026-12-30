// engine/origin-state/src/lib.rs
#include "origin-state.h"

// lib.rs:787-789
bool origin_state_origin_state_superseded(struct origin_state_origin_state *self, uint64_t read) {
    return read <= self->reads && !(self->reading.some && self->reading.value.first == read);
}
