// exact-scene/out/exgl.rs
#include "../scene.h"

// exgl.rs:194-230
struct slice exgl_encode_base64(struct u8_list input) {
    static const char TABLE[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    struct builder out = {};
    uint32_t i = 0;
    for (; i + 3 <= input.count; i += 3) {
        uint32_t n = ((uint32_t)input.at[i] << 16) | ((uint32_t)input.at[i + 1] << 8) | input.at[i + 2];
        put_byte(&out, TABLE[(n >> 18) & 63]);
        put_byte(&out, TABLE[(n >> 12) & 63]);
        put_byte(&out, TABLE[(n >> 6) & 63]);
        put_byte(&out, TABLE[n & 63]);
    }
    uint32_t left = input.count - i;
    if (left == 1) {
        uint32_t n = (uint32_t)input.at[i] << 16;
        put_byte(&out, TABLE[(n >> 18) & 63]);
        put_byte(&out, TABLE[(n >> 12) & 63]);
        put_byte(&out, '=');
        put_byte(&out, '=');
    } else if (left == 2) {
        uint32_t n = ((uint32_t)input.at[i] << 16) | ((uint32_t)input.at[i + 1] << 8);
        put_byte(&out, TABLE[(n >> 18) & 63]);
        put_byte(&out, TABLE[(n >> 12) & 63]);
        put_byte(&out, TABLE[(n >> 6) & 63]);
        put_byte(&out, '=');
    }
    return built(&out);
}

// exgl.rs:401-401
// UNTRANSLATED: Base64Cursor's COLLECT is false in one use and true in another; the header has one bool.
