// kernel/schema/src/text.rs
#include "schema.h"

// text.rs:463-465
bool inline_edges_is_empty(struct inline_edges self) {
    return self.start == 0.0f && self.end == 0.0f;
}
