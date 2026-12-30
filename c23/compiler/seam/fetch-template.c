// data/seam/src/fetch_template.rs
#include "seam.h"

// fetch_template.rs:24-36
struct slice fetch_template_encode(struct slice text) {
    struct builder out = {};
    for (uint32_t i = 0; i < text.length; i++) {
        uint8_t byte = text.at[i];
        if (is_ascii_alphanumeric(byte) || byte == '-' || byte == '.' || byte == '_' || byte == '~') {
            put_byte(&out, (char)byte);
        } else {
            put_byte(&out, '%');
            put_byte(&out, "0123456789ABCDEF"[byte >> 4]);
            put_byte(&out, "0123456789ABCDEF"[byte & 15]);
        }
    }
    return built(&out);
}
