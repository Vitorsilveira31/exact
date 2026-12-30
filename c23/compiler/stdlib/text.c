// engine/stdlib/src/text.rs
#include "stdlib.h"
#include "../../engine/unicode.h"

static bool text_is_js_space(uint32_t c);

// text.rs:11-26
// ECMA-262's WhiteSpace and LineTerminator: what `String.prototype.trim` strips. Not Rust's
// `White_Space`, which adds U+0085 and drops U+FEFF. @ref LLP 1054.000.005 D1
static bool text_is_js_space(uint32_t c) {
    return (c >= 0x9 && c <= 0xd) || c == ' ' || c == 0xa0 || c == 0x1680 || (c >= 0x2000 && c <= 0x200a)
           || c == 0x2028 || c == 0x2029 || c == 0x202f || c == 0x205f || c == 0x3000 || c == 0xfeff;
}

// text.rs:30-39
size_t text_length(struct slice text) {
    size_t units = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        uint8_t b = text.at[i];
        units += ((b & 0xc0) != 0x80) + (b >= 0xf0);
    }
    return units;
}

// text.rs:43-45
struct slice text_trim(struct slice text) {
    uint32_t start = 0;
    while (start < text.length) {
        uint32_t next = start;
        if (!text_is_js_space(next_code_point(text, &next)))
            break;
        start = next;
    }
    uint32_t end = text.length;
    while (end > start) {
        uint32_t from = end - 1;
        while (from > start && (text.at[from] & 0xc0) == 0x80)
            from--;
        uint32_t at = from;
        if (!text_is_js_space(next_code_point(text, &at)))
            break;
        end = from;
    }
    return (struct slice){text.at + start, end - start};
}

// text.rs:49-61
// The first `count` extended grapheme clusters of `text`, spelled as they are in it (LLP 1088). A
// fraction truncates, and NaN or a negative count takes none.
struct slice text_first_graphemes(struct slice text, double count) {
    // A NaN or negative count takes none; a count past the range of `size_t` takes all.
    uint64_t left = 0;
    if (count >= 18446744073709551615.0)
        left = UINT64_MAX;
    else if (count > 0)
        left = (uint64_t)count;
    struct grapheme_state state = {};
    for (uint32_t at = 0; at < text.length;) {
        uint32_t before = at;
        if (grapheme_advance(&state, next_code_point(text, &at))) {
            if (!left)
                return slice_to(text, before);
            left--;
        }
    }
    return text;
}

// text.rs:64-76
struct slice_list text_graphemes(struct slice text) {
    struct slice_list clusters = {};
    for (uint32_t start = 0; start < text.length;) {
        uint32_t end = grapheme_end(text, start);
        PUSH(&clusters, slice_range(text, start, end));
        start = end;
    }
    return clusters;
}

// text.rs:86-98
struct slice_option text_lowercase_bounded(struct slice text, size_t max_bytes) {
    struct slice lowered = slice_lower(text);
    if (lowered.length > max_bytes)
        return (struct slice_option){};
    return (struct slice_option){true, lowered};
}

// text.rs:104-116
struct slice_option text_uppercase_bounded(struct slice text, size_t max_bytes) {
    struct slice upper = slice_upper(text);
    if (upper.length > max_bytes)
        return (struct slice_option){};
    return (struct slice_option){true, upper};
}
