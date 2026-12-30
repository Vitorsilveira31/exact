// kernel/schema/src/enums.rs
#include "schema.h"

// enums.rs:23-25
void id_hasher_write_u32(struct id_hasher *self, uint32_t value) {
    id_hasher_write_u64(self, value);
}

// enums.rs:29-31
void id_hasher_write_u64(struct id_hasher *self, uint64_t value) {
    self->value = ((self->value << 5) | (self->value >> 59)) ^ value;
    self->value *= 0x517cc1b727220a95ull;
}

// enums.rs:88-98
enum text_align text_align_physical(enum text_align self, enum generated_direction direction) {
    if ((self == TEXT_ALIGN_START && direction == GENERATED_DIRECTION_LTR)
        || (self == TEXT_ALIGN_END && direction == GENERATED_DIRECTION_RTL))
        return TEXT_ALIGN_LEFT;
    if ((self == TEXT_ALIGN_START && direction == GENERATED_DIRECTION_RTL)
        || (self == TEXT_ALIGN_END && direction == GENERATED_DIRECTION_LTR))
        return TEXT_ALIGN_RIGHT;
    return self;
}

// enums.rs:106-111
struct slice hyphens_shown(enum hyphens self, struct slice text) {
    if (self != HYPHENS_NONE || !slice_contains(text, TEXT("\xc2\xad")))
        return text;
    // A soft hyphen (U+00AD) becomes U+034F, which has the same length in both encodings.
    struct builder b = {};
    uint32_t from = 0;
    for (uint32_t i = 0; i + 1 < text.length; i++) {
        if ((uint8_t)text.at[i] != 0xc2 || (uint8_t)text.at[i + 1] != 0xad)
            continue;
        put(&b, slice_range(text, from, i));
        put(&b, TEXT("\xcd\x8f"));
        i++;
        from = i + 1;
    }
    put(&b, slice_from(text, from));
    return built(&b);
}
