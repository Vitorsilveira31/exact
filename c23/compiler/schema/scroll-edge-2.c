// kernel/schema/src/scroll_edge.rs
#include "schema.h"

// scroll_edge.rs:34-37
struct u32_u32_u32_triple scroll_edge_effect_unpack_style(uint16_t code) {
    uint32_t wide = code;
    return (struct u32_u32_u32_triple){wide & 3, (wide >> 2) & 63, (wide >> 8) & 63};
}
