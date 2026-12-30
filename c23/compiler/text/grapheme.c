// text/engine/src/grapheme.rs
#include "text.h"

// The first boundary that is not before `byte`: the index of the partition point of a sorted list.
static size_t bounds_first_at_or_after(struct size_list bounds, size_t byte) {
    size_t low = 0, high = bounds.count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (bounds.at[mid] < byte)
            low = mid + 1;
        else
            high = mid;
    }
    return low;
}

// grapheme.rs:21-26
size_t grapheme_bounds_len(const struct grapheme_bounds *self) {
    if (self->kind == GRAPHEME_BOUNDS_EVERY_BYTE)
        return self->every_byte + 1;
    return self->explicit.count;
}

// grapheme.rs:28-33
struct size_list grapheme_bounds_iter(const struct grapheme_bounds *self) {
    if (self->kind == GRAPHEME_BOUNDS_EXPLICIT)
        return self->explicit;
    struct size_list out = {};
    for (size_t i = 0; i < self->every_byte + 1; i++)
        PUSH(&out, i);
    return out;
}

// grapheme.rs:36-41
size_t grapheme_bounds_ceil(const struct grapheme_bounds *self, size_t byte) {
    if (self->kind == GRAPHEME_BOUNDS_EVERY_BYTE)
        return byte;
    size_t index = bounds_first_at_or_after(self->explicit, byte);
    if (index == self->explicit.count)
        UNREACHABLE("grapheme boundary index out of range");
    return self->explicit.at[index];
}

// grapheme.rs:44-49
bool grapheme_bounds_contains(const struct grapheme_bounds *self, size_t byte) {
    if (self->kind == GRAPHEME_BOUNDS_EVERY_BYTE)
        return byte <= self->every_byte;
    size_t index = bounds_first_at_or_after(self->explicit, byte);
    return index < self->explicit.count && self->explicit.at[index] == byte;
}

// grapheme.rs:66-101
struct grapheme_bounds grapheme_boundary_steps_compact(struct slice text, size_t scalars,
                                                       struct bool_option known_ascii,
                                                       struct work_work *work) {
    (void)scalars;
    bool ascii = known_ascii.some ? known_ascii.value : work_is_ascii(text, work);
    // CRLF is the only ASCII pair without a boundary.
    if (ascii) {
        bool has_cr = false;
        for (uint32_t i = 0; i < text.length && !has_cr; i++)
            has_cr = text.at[i] == '\r';
        if (!has_cr)
            return (struct grapheme_bounds){.kind = GRAPHEME_BOUNDS_EVERY_BYTE, .every_byte = text.length};
    }
    struct grapheme_state state = {};
    struct size_list bounds = {};
    for (uint32_t i = 0; i < text.length;) {
        uint32_t at = i, c = next_code_point(text, &i);
        if (grapheme_state_advance(&state, c))
            PUSH(&bounds, at);
    }
    PUSH(&bounds, text.length);
    return (struct grapheme_bounds){.kind = GRAPHEME_BOUNDS_EXPLICIT, .explicit = bounds};
}
