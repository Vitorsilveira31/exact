// kernel/schema/src/enums.rs
#include "schema.h"

// enums.rs:52-58
enum generated_overflow generated_overflow_computed(enum generated_overflow self,
                                                    enum generated_overflow other) {
    bool other_scrolls = other != GENERATED_OVERFLOW_VISIBLE && other != GENERATED_OVERFLOW_CLIP;
    if (self == GENERATED_OVERFLOW_VISIBLE && other_scrolls)
        return GENERATED_OVERFLOW_AUTO;
    if (self == GENERATED_OVERFLOW_CLIP && other_scrolls)
        return GENERATED_OVERFLOW_HIDDEN;
    return self;
}

// enums.rs:63-82
struct u32_option generated_direction_image_edges(enum generated_direction self, struct slice value) {
    if (slice_is(slice_trim(value), "none"))
        return (struct u32_option){true, 0};
    bool ltr = self == GENERATED_DIRECTION_LTR;
    uint32_t edges = 0;
    struct slice_list words = slice_split_ascii_whitespace(value);
    EACH (word, words) {
        uint32_t bit = 0;
        if (slice_is(*word, "top"))
            bit = 1;
        else if (slice_is(*word, "bottom"))
            bit = 4;
        else if ((slice_is(*word, "end") && ltr) || (slice_is(*word, "start") && !ltr))
            bit = 2;
        else if ((slice_is(*word, "start") && ltr) || (slice_is(*word, "end") && !ltr))
            bit = 8;
        else
            return (struct u32_option){};
        if (edges & bit)
            return (struct u32_option){};
        edges |= bit;
    }
    if (!edges)
        return (struct u32_option){};
    return (struct u32_option){true, edges};
}

// enums.rs:117-119
bool white_space_preserves(enum white_space self) {
    return self == WHITE_SPACE_PRE || self == WHITE_SPACE_PRE_WRAP;
}

// enums.rs:179-188
struct text_decoration_line_option text_decoration_line_from_css(struct slice text) {
    struct slice_list words = slice_split_ascii_whitespace(slice_ascii_lower(text));
    SORT(&words, slice_order);
    if (words.count == 2 && slice_is(words.at[0], "line-through") && slice_is(words.at[1], "underline"))
        return (struct text_decoration_line_option){true, TEXT_DECORATION_LINE_UNDERLINE_LINE_THROUGH};
    if (words.count == 1)
        return text_decoration_line_from_name(words.at[0]);
    return (struct text_decoration_line_option){};
}

// enums.rs:206-216
struct scroll_snap_type_option scroll_snap_type_from_css(struct slice text) {
    struct slice_list words = slice_split_ascii_whitespace(slice_ascii_lower(text));
    if (words.count == 1 && slice_is(words.at[0], "none"))
        return (struct scroll_snap_type_option){true, SCROLL_SNAP_TYPE_NONE};
    bool axis_form = words.count == 1 || (words.count == 2 && slice_is(words.at[1], "proximity"));
    if (axis_form && slice_in(words.at[0], "x", "y", "both"))
        return scroll_snap_type_from_name(words.at[0]);
    if (words.count == 2 && slice_is(words.at[1], "mandatory"))
        return scroll_snap_type_from_name(format("{} mandatory", words.at[0]));
    return (struct scroll_snap_type_option){};
}

// enums.rs:241-249
struct scroll_snap_align_option scroll_snap_align_from_css(struct slice text) {
    struct slice_list words = slice_split_ascii_whitespace(slice_ascii_lower(text));
    if (words.count == 1)
        return scroll_snap_align_from_name(words.at[0]);
    if (words.count == 2 && slice_equal(words.at[0], words.at[1]))
        return scroll_snap_align_from_name(words.at[0]);
    if (words.count == 2)
        return scroll_snap_align_from_name(format("{} {}", words.at[0], words.at[1]));
    return (struct scroll_snap_align_option){};
}
