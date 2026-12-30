// num/src/piece.rs
#include "num.h"

// piece.rs:62-62
void size_push_to(size_t self, struct builder *out) {
    piece_push_u64(out, self);
}

// piece.rs:62-62
void u64_push_to(uint64_t self, struct builder *out) {
    piece_push_u64(out, self);
}
