// exact-svg-parse/out/generated.rs
#include "../svg.h"

// generated.rs:1119-1384
struct ids_style_id_option ids_style_id_from_bit(uint32_t bit) {
    // The enum's values are the bits, in the order of the Rust match.
    if (bit > IDS_STYLE_ID_MARGIN_INLINE_END)
        return (struct ids_style_id_option){};
    return (struct ids_style_id_option){true, (enum ids_style_id)bit};
}
