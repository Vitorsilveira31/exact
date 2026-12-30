// kernel/style/src/corner.rs
#include "style.h"

static const struct corner ROUND = {.kind = CORNER_SUPERELLIPSE, .superellipse = 1.0f};

// corner.rs:40-42
struct corner_shape corner_shape_default(void) {
    return (struct corner_shape){.value = {.at = {ROUND, ROUND, ROUND, ROUND}}};
}

// corner.rs:47-67
static const struct slice_corner_slice_triple CORNER_KEYWORDS_1[] = {
    {TEXT("round"), {.kind = CORNER_SUPERELLIPSE, .superellipse = 1.0f}, TEXT("css CSS Borders 4")},
    {TEXT("squircle"), {.kind = CORNER_SUPERELLIPSE, .superellipse = 2.0f}, TEXT("css CSS Borders 4")},
    {TEXT("bevel"), {.kind = CORNER_SUPERELLIPSE, .superellipse = 0.0f}, TEXT("css CSS Borders 4")},
    {TEXT("scoop"), {.kind = CORNER_SUPERELLIPSE, .superellipse = -1.0f}, TEXT("css CSS Borders 4")},
    {TEXT("square"), {.kind = CORNER_SUPERELLIPSE, .superellipse = INFINITY}, TEXT("css CSS Borders 4")},
    {TEXT("notch"), {.kind = CORNER_SUPERELLIPSE, .superellipse = -INFINITY}, TEXT("css CSS Borders 4")},
    {TEXT("-exact-continuous"), {.kind = CORNER_APPLE_CONTINUOUS}, TEXT("exact LLP 1077")},
};
const struct slice_corner_slice_triple_list CORNER_KEYWORDS = {(void *)CORNER_KEYWORDS_1, 7, 0};

#if EXACT_WASM
// corner.rs:14-15
thread_local struct corner_shape_option (*CORNER_LINKED)(struct slice);
#endif

// corner.rs:79-84
struct corner_shape_option corner_shape_parse(struct slice css) {
#if EXACT_WASM
    if (!CORNER_LINKED)
        return (struct corner_shape_option){};
    return CORNER_LINKED(css);
#else
    struct corner_shape shape = {};
    struct slice error = {};
    if (!corner_shape_check(css, &shape, &error))
        return (struct corner_shape_option){};
    return (struct corner_shape_option){.some = true, .value = shape};
#endif
}

// The byte offset of the first white space character of `a` (Unicode White_Space), or NONE.
static uint32_t corner_white_at(struct slice a) {
    for (uint32_t i = 0; i < a.length;) {
        uint32_t at = i, c = next_code_point(a, &i);
        if (is_whitespace(c))
            return at;
    }
    return NONE;
}

// corner.rs:87-115
bool corner_shape_check(struct slice css, struct corner_shape *out, struct slice *error) {
    struct corner values[4] = {ROUND, ROUND, ROUND, ROUND};
    uint32_t len = 0;
    struct slice rest = slice_trim(css);
    while (rest.length > 0) {
        struct slice word, after;
        uint32_t open = slice_find(rest, TEXT("("), 0);
        if (open != NONE && corner_white_at(slice_to(rest, open)) == NONE) {
            uint32_t close = slice_find(rest, TEXT(")"), 0);
            if (close == NONE) {
                *error = TEXT("superellipse( needs its )");
                return false;
            }
            word = slice_to(rest, close + 1);
            after = slice_from(rest, close + 1);
        } else {
            uint32_t space = corner_white_at(rest);
            if (space == NONE)
                space = rest.length;
            word = slice_to(rest, space);
            after = slice_from(rest, space);
        }
        struct corner parsed;
        if (!corner(word, &parsed, error))
            return false;
        // Validate every word before reporting a count error.
        if (len < 4)
            values[len] = parsed;
        len++;
        rest = slice_trim_start(after);
    }
    switch (len) {
    case 1:
        out->value = (struct corner_x4){{values[0], values[0], values[0], values[0]}};
        break;
    case 2:
        out->value = (struct corner_x4){{values[0], values[1], values[0], values[1]}};
        break;
    case 3:
        out->value = (struct corner_x4){{values[0], values[1], values[2], values[1]}};
        break;
    case 4:
        out->value = (struct corner_x4){{values[0], values[1], values[2], values[3]}};
        break;
    default:
        *error = TEXT("one to four corner shapes");
        return false;
    }
    return true;
}

// corner.rs:151-180
bool corner(struct slice word, struct corner *out, struct slice *error) {
    for (uint32_t i = 0; i < CORNER_KEYWORDS.count; i++) {
        const struct slice_corner_slice_triple *keyword = &CORNER_KEYWORDS.at[i];
        if (slice_equal_ignore_case(word, keyword->first)) {
            *out = keyword->second;
            return true;
        }
    }
    struct slice prefix = TEXT("superellipse(");
    if (word.length <= prefix.length || !slice_equal_ignore_case(slice_to(word, prefix.length), prefix)
        || word.at[word.length - 1] != ')') {
        *error =
            TEXT("round, squircle, square, bevel, scoop, notch, superellipse(<number>) or -exact-continuous");
        return false;
    }
    struct slice arg = slice_trim(slice_range(word, prefix.length, word.length - 1));
    float k;
    if (slice_equal_ignore_case(arg, TEXT("infinity"))) {
        k = INFINITY;
    } else if (slice_equal_ignore_case(arg, TEXT("-infinity"))) {
        k = -INFINITY;
    } else {
        // Through exact-num, never `str::parse`: std's float reader (its
        // tables) would ride every web core, since every style write can
        // reach this check.
        struct f32_option number = num_css_f32(arg);
        if (!number.some) {
            *error = TEXT("superellipse() takes a number, infinity or -infinity");
            return false;
        }
        k = number.value;
    }
    *out = (struct corner){.kind = CORNER_SUPERELLIPSE, .superellipse = k};
    return true;
}
