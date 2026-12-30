// markdown/src/lib.rs
#include "markdown.h"

// lib.rs:95-97
struct range range_new(uint32_t start, uint32_t end) {
    return (struct range){start, end};
}
