// contract/lower/src/style_names.rs
#include "lower.h"

static const struct slice_slice_pair RENAMED_TOKENS_1[] = {
    {TEXT("tint-color"), TEXT("-exact-tint-color")},
    {TEXT("exit-animation"), TEXT("-exact-exit-animation")},
    {TEXT("layout-transition"), TEXT("-exact-layout-transition")},
    {TEXT("drag-timeline"), TEXT("-exact-drag-timeline")},
    {TEXT("symbol-rendering"), TEXT("-exact-symbol-rendering")},
    {TEXT("symbol-palette"), TEXT("-exact-symbol-palette")},
    {TEXT("symbol-value"), TEXT("-exact-symbol-value")},
    {TEXT("symbol-effect"), TEXT("-exact-symbol-effect")},
    {TEXT("press-haptic"), TEXT("-exact-press-haptic")},
    {TEXT("content-transition"), TEXT("-exact-content-transition")},
    {TEXT("scroll-edge-effect"), TEXT("-exact-scroll-edge-effect")},
    {TEXT("hover-effect"), TEXT("-exact-hover-effect")},
    {TEXT("smart-invert"), TEXT("-exact-smart-invert")},
    {TEXT("spring("), TEXT("-exact-spring(")},
    {TEXT("-apple-continuous"), TEXT("-exact-continuous")},
    {TEXT("-apple-system-fill"), TEXT("-exact-fill")},
    {TEXT("platform-color("), TEXT("-exact-platform-color(")},
    {TEXT("underline-line-through"), TEXT("underline line-through")},
    {TEXT("clock("), TEXT("-exact-clock(")},
};
static const struct slice_slice_pair_list RENAMED_TOKENS = {(void *)RENAMED_TOKENS_1, 19, 0};

// Whether one of the rows is one of the ids.
static bool rows_any_of(struct generated_style_id_list rows, const enum generated_style_id *ids,
                        size_t count) {
    for (uint32_t i = 0; i < rows.count; i++)
        for (size_t j = 0; j < count; j++)
            if (rows.at[i] == ids[j])
                return true;
    return false;
}

// style_names.rs:428-440
struct slice_option style_names_press_refusal(struct generated_style_id_list rows, double n,
                                              struct slice name) {
    // @ref LLP 1061 D1 — a press that makes a node vanish or flip is a
    // typo, not a feel.
    enum generated_style_id scale = GENERATED_STYLE_ID_PRESS_SCALE;
    if (rows_any_of(rows, &scale, 1) && n <= 0.0)
        return (struct slice_option){
            true, format("`{}` takes a positive scale (0.97 is a button's, 1 is none)", name)};
    // @ref LLP 1061 D7 — a share of the node's own opacity.
    enum generated_style_id opacity = GENERATED_STYLE_ID_PRESS_OPACITY;
    if (rows_any_of(rows, &opacity, 1) && !(n >= 0.0 && n <= 1.0))
        return (struct slice_option){
            true,
            format("`{}` takes a share of the node's own opacity, from 0 to 1 (0.65 is iOS's dim, 1 is none)",
                   name)};
    return (struct slice_option){};
}

// style_names.rs:475-496
bool style_names_applies(size_t i, struct generated_style_id_list rows) {
    static const enum generated_style_id NAMES_OF_AUTHORS[] = {
        GENERATED_STYLE_ID_GRID_TEMPLATE_COLUMNS, GENERATED_STYLE_ID_GRID_TEMPLATE_ROWS,
        GENERATED_STYLE_ID_GRID_COLUMN,           GENERATED_STYLE_ID_GRID_ROW,
        GENERATED_STYLE_ID_FONT_FAMILY,           GENERATED_STYLE_ID_ANIMATION,
        GENERATED_STYLE_ID_ANIMATION_TIMELINE,    GENERATED_STYLE_ID_TIMELINE_SCOPE,
        GENERATED_STYLE_ID_DRAG_TIMELINE,         GENERATED_STYLE_ID_SCROLL_TIMELINE_NAME,
        GENERATED_STYLE_ID_VIEW_TIMELINE_NAME,
    };
    static const enum generated_style_id TRANSITIONS[] = {GENERATED_STYLE_ID_TRANSITION,
                                                          GENERATED_STYLE_ID_LAYOUT_TRANSITION};
    static const enum generated_style_id CORNER[] = {GENERATED_STYLE_ID_CORNER_SHAPE};
    static const enum generated_style_id DECORATION[] = {GENERATED_STYLE_ID_TEXT_DECORATION_LINE};
    static const enum generated_style_id TIMELINE[] = {GENERATED_STYLE_ID_ANIMATION_TIMELINE};

    struct slice old = RENAMED_TOKENS.at[i].first;
    if (slice_is(old, "-apple-continuous"))
        return rows_any_of(rows, CORNER, 1);
    if (slice_is(old, "underline-line-through"))
        return rows_any_of(rows, DECORATION, 1);
    if (slice_is(old, "clock("))
        return rows_any_of(rows, TIMELINE, 1);
    if (slice_is(old, "-apple-system-fill") || slice_is(old, "platform-color("))
        return !rows_any_of(rows, NAMES_OF_AUTHORS, sizeof NAMES_OF_AUTHORS / sizeof NAMES_OF_AUTHORS[0]);
    return rows_any_of(rows, TRANSITIONS, 2);
}

// Whether a byte is a character a style token continues with: an ASCII letter, digit, `-`, `_` or `#`.
static bool is_word_byte(char byte) {
    uint32_t code = (unsigned char)byte;
    return is_ascii_alphanumeric(code) || byte == '-' || byte == '_' || byte == '#';
}

// style_names.rs:500-531
struct slice_slice_pair_option style_names_renamed_token(struct slice value,
                                                         struct generated_style_id_list rows) {
    if (value.length < 6)
        return (struct slice_slice_pair_option){};
    if (slice_find(value, TEXT("-"), 0) == NONE && slice_find(value, TEXT("("), 0) == NONE)
        return (struct slice_slice_pair_option){};

    // A URL holds an author's reference. Its contents are never style tokens.
    struct slice lower = slice_ascii_lower(value);
    struct builder without_urls = {};
    uint32_t cursor = 0;
    for (uint32_t at = slice_find(lower, TEXT("url("), 0); at != NONE;
         at = slice_find(lower, TEXT("url("), cursor)) {
        uint32_t close = slice_find(lower, TEXT(")"), at);
        uint32_t end = close == NONE ? lower.length : close + 1;
        put(&without_urls, slice_range(lower, cursor, at));
        put_byte(&without_urls, ' ');
        cursor = end;
    }
    put(&without_urls, slice_from(lower, cursor));
    lower = built(&without_urls);

    for (size_t i = 0; i < RENAMED_TOKENS.count; i++) {
        if (!style_names_applies(i, rows))
            continue;
        struct slice old = RENAMED_TOKENS.at[i].first;
        bool ends_with_paren = slice_ends(old, TEXT("("));
        for (uint32_t at = slice_find(lower, old, 0); at != NONE;
             at = slice_find(lower, old, at + old.length)) {
            bool word_before = at > 0 && is_word_byte(lower.at[at - 1]);
            uint32_t after = at + old.length;
            bool word_after = after < lower.length && is_word_byte(lower.at[after]);
            if (!word_before && (ends_with_paren || !word_after))
                return (struct slice_slice_pair_option){true, RENAMED_TOKENS.at[i]};
        }
    }
    return (struct slice_slice_pair_option){};
}
