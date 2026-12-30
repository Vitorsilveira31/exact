// contract/syntax/src/part.rs
#include "syntax.h"

// part.rs:6-8
struct slice part_attr(struct slice part, struct slice property) {
    return format("{} {}", part, property);
}
