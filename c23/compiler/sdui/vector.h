// Runtime records used by the SDUI leaves (LLP 1210.000 D6).
#ifndef COMPILER_SDUI_VECTOR_H
#define COMPILER_SDUI_VECTOR_H
#include "../vector/vector.h"
#include "../base/file.h"

struct leaf_reader {
    struct slice rest;
    bool failed;
};

static inline struct slice leaf_take(struct leaf_reader *r, uint32_t size) {
    if (r->failed || size > r->rest.length) {
        r->failed = true;
        return TEXT("");
    }
    struct slice value = slice_to(r->rest, size);
    r->rest = slice_from(r->rest, size);
    return value;
}

static inline uint8_t leaf_byte(struct leaf_reader *r) {
    struct slice bytes = leaf_take(r, 1);
    return r->failed ? 0 : (uint8_t)bytes.at[0];
}

static inline uint16_t leaf_word(struct leaf_reader *r) {
    uint16_t lo = leaf_byte(r);
    return lo | (uint16_t)leaf_byte(r) << 8;
}

static inline uint32_t leaf_dword(struct leaf_reader *r) {
    uint32_t lo = leaf_word(r);
    return lo | (uint32_t)leaf_word(r) << 16;
}

static inline float leaf_float(struct leaf_reader *r) {
    float value = bits_float(leaf_dword(r));
    if (!isfinite(value))
        r->failed = true;
    return value;
}

static inline struct slice leaf_label(struct leaf_reader *r) {
    uint16_t length = leaf_word(r);
    struct slice value = leaf_take(r, length);
    if (!valid_utf8(value.at, value.length))
        r->failed = true;
    return value;
}

static inline void leaf_put_word(struct u8_list *out, uint16_t n) {
    PUSH(out, (uint8_t)n);
    PUSH(out, (uint8_t)(n >> 8));
}

static inline void leaf_put_dword(struct u8_list *out, uint32_t n) {
    leaf_put_word(out, (uint16_t)n);
    leaf_put_word(out, (uint16_t)(n >> 16));
}

static inline void leaf_put_float(struct u8_list *out, float f) {
    leaf_put_dword(out, float_bits(f));
}

struct leaf_vector {
    uint16_t count;
    struct u8_list shapes;
};

static inline void leaf_line(struct record_seg_list *path, float x, float y) {
    if (!path->count)
        PUSH(path, (struct record_seg){.kind = RECORD_SEG_MOVE, .move = {x, y}});
    else
        PUSH(path, (struct record_seg){.kind = RECORD_SEG_LINE, .line = {x, y}});
}

void sdui_vector_shape(struct leaf_vector *record, struct record_geometry geometry,
                       uint32_t light, uint32_t dark, float stroke);
bool sdui_vector_encode(const struct leaf_vector *record, float width, float height,
                        struct slice label, struct u8_list *out);
bool sdui_validate_vector(struct slice bytes);
#endif
