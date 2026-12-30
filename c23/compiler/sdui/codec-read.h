#ifndef EXACT_MOBILE_SDUI_READ_H
#define EXACT_MOBILE_SDUI_READ_H
#include "codec.h"

struct sdui_reader {
    struct slice input;
    int32_t error;
    enum sdui_profile profile;
    struct sdui_budget *budget;
};

static inline void refuse(struct sdui_reader *r, int32_t error) {
    if (!r->error)
        r->error = error;
}

static inline struct slice take(struct sdui_reader *r, uint32_t length) {
    if (r->error || length > r->input.length) {
        refuse(r, EXACT_SDUI_ERR_INVALID_DATA);
        return (struct slice){};
    }
    struct slice bytes = slice_to(r->input, length);
    r->input = slice_from(r->input, length);
    return bytes;
}

static inline uint64_t little(struct sdui_reader *r, uint32_t width) {
    struct slice bytes = take(r, width);
    uint64_t value = 0;
    for (uint32_t i = 0; i < bytes.length; ++i)
        value |= (uint64_t)(uint8_t)bytes.at[i] << (8 * i);
    return value;
}

static inline uint8_t byte(struct sdui_reader *r) {
    return (uint8_t)little(r, 1);
}

static inline uint16_t half(struct sdui_reader *r) {
    return (uint16_t)little(r, 2);
}

static inline uint32_t word(struct sdui_reader *r) {
    return (uint32_t)little(r, 4);
}

bool sdui_valid_style_ir(struct slice bytes);
#endif
