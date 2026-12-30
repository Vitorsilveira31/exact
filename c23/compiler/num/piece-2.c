// num/src/piece.rs
#include "num.h"

// piece.rs:73-73
void offset_push_to(ptrdiff_t self, struct builder *out) {
    i64_push_to((int64_t)self, out);
}
