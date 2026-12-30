// exact-scene/out/shadow.rs
#include "../scene.h"

// The value of a base64 character, as `val` in `decode_base64`; false for any other byte.
static bool shadow_base64_digit(uint8_t b, uint32_t *value) {
    if (b >= 'A' && b <= 'Z') {
        *value = b - 'A';
    } else if (b >= 'a' && b <= 'z') {
        *value = b - 'a' + 26;
    } else if (b >= '0' && b <= '9') {
        *value = b - '0' + 52;
    } else if (b == '+') {
        *value = 62;
    } else if (b == '/') {
        *value = 63;
    } else {
        return false;
    }
    return true;
}

// Little-endian, as `from_le_bytes`.
static uint32_t shadow_read_u32_le(const uint8_t *at) {
    return (uint32_t)at[0] | ((uint32_t)at[1] << 8) | ((uint32_t)at[2] << 16) | ((uint32_t)at[3] << 24);
}

// shadow.rs:51-97
bool shadow_decode_base64(struct slice input, struct u8_list *out, struct slice *error) {
    if (input.length == 0 || input.length % 4 != 0) {
        *error = TEXT("invalid base64 shadow wire length");
        return false;
    }
    const uint8_t *bytes = (const uint8_t *)input.at;
    struct u8_list decoded = {};
    uint32_t chunks = input.length / 4;
    for (uint32_t idx = 0; idx < chunks; idx++) {
        const uint8_t *chunk = bytes + idx * 4;
        bool last = idx + 1 == chunks;
        uint32_t a = 0, b = 0, c = 0, d = 0;
        if (!shadow_base64_digit(chunk[0], &a)) {
            *error = TEXT("invalid base64 char");
            return false;
        }
        if (!shadow_base64_digit(chunk[1], &b)) {
            *error = TEXT("invalid base64 char");
            return false;
        }
        bool has_c = chunk[2] != '=';
        if (has_c) {
            if (!shadow_base64_digit(chunk[2], &c)) {
                *error = TEXT("invalid base64 char");
                return false;
            }
        } else if (!last || chunk[3] != '=') {
            *error = TEXT("misplaced base64 padding");
            return false;
        }
        bool has_d = chunk[3] != '=';
        if (has_d) {
            if (!shadow_base64_digit(chunk[3], &d)) {
                *error = TEXT("invalid base64 char");
                return false;
            }
        } else if (!last) {
            *error = TEXT("misplaced base64 padding");
            return false;
        }
        uint32_t n = (a << 18) | (b << 12) | (c << 6) | d;
        PUSH(&decoded, (uint8_t)((n >> 16) & 0xff));
        if (has_c)
            PUSH(&decoded, (uint8_t)((n >> 8) & 0xff));
        if (has_d)
            PUSH(&decoded, (uint8_t)(n & 0xff));
    }
    *out = decoded;
    return true;
}

// shadow.rs:139-190
bool shadow_decode_bytes(struct u8_list bytes, struct scene_shadow_shadow_layer_list *out,
                         struct slice *error) {
    if (bytes.count < SHADOW_HEADER_BYTES) {
        *error = TEXT("truncated shadow header");
        return false;
    }
    if (memcmp(bytes.at, SHADOW_MAGIC.at, SHADOW_MAGIC.count) != 0) {
        *error = TEXT("invalid shadow magic");
        return false;
    }
    if (bytes.at[4] != SHADOW_VERSION) {
        *error = TEXT("unsupported shadow version");
        return false;
    }
    uint32_t count = bytes.at[5];
    if (count == 0 || count > SHADOW_MAX_LAYERS + MAX_DROPS) {
        *error = TEXT("invalid shadow layer count");
        return false;
    }
    size_t expected = SHADOW_HEADER_BYTES + count * SHADOW_LAYER_BYTES;
    if (bytes.count != expected) {
        *error = TEXT("shadow wire length mismatch");
        return false;
    }
    struct scene_shadow_shadow_layer_list layers = {};
    size_t off = SHADOW_HEADER_BYTES;
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t *row = bytes.at + off;
        uint8_t flags = row[0];
        if (flags != 0 && flags != SHADOW_FLAG_INSET && flags != SHADOW_FLAG_DROP
            && flags != SHADOW_FLAG_GLYPH) {
            *error = TEXT("unknown shadow layer flags");
            return false;
        }
        float offset_x = bits_float(shadow_read_u32_le(row + 1));
        float offset_y = bits_float(shadow_read_u32_le(row + 5));
        float blur = bits_float(shadow_read_u32_le(row + 9));
        float spread = bits_float(shadow_read_u32_le(row + 13));
        uint32_t light_rgba = shadow_read_u32_le(row + 17);
        uint32_t dark_rgba = shadow_read_u32_le(row + 21);
        if (!isfinite(offset_x) || !isfinite(offset_y) || !isfinite(blur) || !isfinite(spread) || blur < 0) {
            *error = TEXT("non-finite or negative shadow geometry");
            return false;
        }
        struct scene_shadow_shadow_layer layer = {
            .inset = (flags & SHADOW_FLAG_INSET) != 0,
            .drop = flags == SHADOW_FLAG_DROP || flags == SHADOW_FLAG_GLYPH,
            .glyph = flags == SHADOW_FLAG_GLYPH,
            .offset_x = offset_x,
            .offset_y = offset_y,
            .blur = blur,
            .spread = spread,
            .light_rgba = light_rgba,
            .dark_rgba = dark_rgba,
        };
        PUSH(&layers, layer);
        off += SHADOW_LAYER_BYTES;
    }
    if (!shadow_valid_layers(layers)) {
        *error = TEXT("invalid shadow layers");
        return false;
    }
    *out = layers;
    return true;
}

// shadow.rs:192-194
bool shadow_decode_base64_wire(struct slice wire, struct scene_shadow_shadow_layer_list *out,
                               struct slice *error) {
    struct u8_list bytes = {};
    if (!shadow_decode_base64(wire, &bytes, error))
        return false;
    return shadow_decode_bytes(bytes, out, error);
}
