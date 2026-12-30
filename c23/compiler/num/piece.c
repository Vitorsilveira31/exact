// num/src/piece.rs
#include "num.h"

static void piece_push_i64(struct builder *out, int64_t v);

// piece.rs:62-62
void u32_push_to(uint32_t self, struct builder *out) {
    piece_push_u64(out, self);
}

// piece.rs:73-73
void i64_push_to(int64_t self, struct builder *out) {
    piece_push_i64(out, self);
}

// piece.rs:76-79
void shortest_push_to(struct shortest self, struct builder *out) {
    // Writing to a `String` cannot fail.
    shortest_write(self, out);
}

// piece.rs:88-91
void piece_push_u64(struct builder *out, uint64_t v) {
    put_unsigned(out, v);
}

// piece.rs:93-98
static void piece_push_i64(struct builder *out, int64_t v) {
    if (v < 0)
        put_byte(out, '-');
    piece_push_u64(out, v < 0 ? 0 - (uint64_t)v : (uint64_t)v);
}
