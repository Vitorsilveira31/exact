// kernel/schema/src/decorations.rs
#include "schema.h"

static const struct slice ATOM_FACE_FIELDS_1[] = {
    TEXT("source"), TEXT("label"),           TEXT("icon"),      TEXT("title"),
    TEXT("color"),  TEXT("backgroundColor"), TEXT("direction"), TEXT("ariaLabel"),
};
const struct slice_list ATOM_FACE_FIELDS = {(void *)ATOM_FACE_FIELDS_1, 8, 0};

static struct decorations_edit_u32_u32_triple decorations_edit_between_with_lengths(struct slice before,
                                                                                    struct slice after);
static uint32_t decorations_utf16_len(struct slice value);

// decorations.rs:23-25
struct u32_option decorations_offset(double value) {
    if (!isfinite(value))
        return (struct u32_option){};
    // The saturating cast of Rust: negatives and fractions below one are 0, large values are the maximum.
    if (value <= 0)
        return (struct u32_option){true, 0};
    if (value >= 4294967296.0)
        return (struct u32_option){true, UINT32_MAX};
    return (struct u32_option){true, (uint32_t)value};
}

// decorations.rs:37-43
struct decorations_range_option decorations_range_clamped(struct decorations_range self, uint32_t length) {
    struct decorations_range range = {self.start < length ? self.start : length,
                                      self.end < length ? self.end : length};
    if (range.start < range.end)
        return (struct decorations_range_option){true, range};
    return (struct decorations_range_option){};
}

// The sum of two counts, at most the maximum.
static uint32_t decorations_sat_add(uint32_t a, uint32_t b) {
    return a > UINT32_MAX - b ? UINT32_MAX : a + b;
}

// The index of the character boundary at or before `index`, as `str::floor_char_boundary`.
static uint32_t decorations_floor_boundary(struct slice text, uint32_t index) {
    if (index >= text.length)
        return text.length;
    while (index > 0 && ((uint8_t)text.at[index] & 0xC0) == 0x80)
        index--;
    return index;
}

// The index of the character boundary at or after `index`, as `str::ceil_char_boundary`.
static uint32_t decorations_ceil_boundary(struct slice text, uint32_t index) {
    if (index > text.length)
        return text.length;
    while (index < text.length && ((uint8_t)text.at[index] & 0xC0) == 0x80)
        index++;
    return index;
}

// decorations.rs:92-132
static struct decorations_edit_u32_u32_triple decorations_edit_between_with_lengths(struct slice before,
                                                                                    struct slice after) {
    if (slice_equal(before, after)) {
        uint32_t len = decorations_utf16_len(before);
        return (struct decorations_edit_u32_u32_triple){{len, len, len}, len, len};
    }
    uint32_t shared = 0;
    while (shared < before.length && shared < after.length && before.at[shared] == after.at[shared])
        shared++;
    uint32_t prefix_bytes = decorations_floor_boundary(before, shared);
    uint32_t limit = before.length - prefix_bytes < after.length - prefix_bytes ? before.length - prefix_bytes
                                                                                : after.length - prefix_bytes;
    uint32_t suffix = 0;
    while (suffix < limit && before.at[before.length - 1 - suffix] == after.at[after.length - 1 - suffix])
        suffix++;
    uint32_t mid_b_end = decorations_ceil_boundary(before, before.length - suffix);
    uint32_t mid_a_end = after.length - (before.length - mid_b_end);
    uint32_t start = decorations_utf16_len(slice_to(before, prefix_bytes));
    uint32_t old_end =
        decorations_sat_add(start, decorations_utf16_len(slice_range(before, prefix_bytes, mid_b_end)));
    uint32_t new_end =
        decorations_sat_add(start, decorations_utf16_len(slice_range(after, prefix_bytes, mid_a_end)));
    uint32_t suffix_len = decorations_utf16_len(slice_from(before, mid_b_end));
    return (struct decorations_edit_u32_u32_triple){
        {start, old_end, new_end},
        decorations_sat_add(old_end, suffix_len),
        decorations_sat_add(new_end, suffix_len),
    };
}

// decorations.rs:136-145
uint32_t decorations_edit_boundary(struct decorations_edit self, uint32_t offset) {
    if (offset <= self.start)
        return offset;
    if (offset >= self.old_end) {
        int64_t moved = (int64_t)offset + self.new_end - self.old_end;
        if (moved < 0)
            return 0;
        return moved > UINT32_MAX ? UINT32_MAX : (uint32_t)moved;
    }
    return self.start;
}

// decorations.rs:147-153
struct decorations_range_option decorations_edit_range(struct decorations_edit self,
                                                       struct decorations_range range, uint32_t length) {
    struct decorations_range moved = {decorations_edit_boundary(self, range.start),
                                      decorations_edit_boundary(self, range.end)};
    return decorations_range_clamped(moved, length);
}

// decorations.rs:161-181
struct decorations_resolved decorations_resolve(const struct decorations *self, struct slice value) {
    bool provisional = !slice_equal(self->value, value);
    struct decorations_resolved resolved = {provisional, {}};
    if (self->spans.count == 0)
        return resolved;
    struct decorations_edit_u32_u32_triple between =
        decorations_edit_between_with_lengths(self->value, value);
    EACH (s, self->spans) {
        struct decorations_range_option range = decorations_range_clamped(s->range, between.second);
        if (provisional && range.some)
            range = decorations_edit_range(between.first, range.value, between.third);
        if (range.some)
            PUSH(&resolved.spans, {s->name, range.value});
    }
    return resolved;
}

// decorations.rs:184-194
static uint32_t decorations_utf16_len(struct slice value) {
    size_t units = 0;
    for (uint32_t i = 0; i < value.length; i++) {
        uint8_t b = (uint8_t)value.at[i];
        // Each leading byte starts a code unit. Four-byte scalars need a second one.
        units += (b & 0xC0) != 0x80;
        units += b >= 0xF0;
    }
    return units < UINT32_MAX ? (uint32_t)units : UINT32_MAX;
}
