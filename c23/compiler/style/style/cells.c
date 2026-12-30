// kernel/style/src/style/cells.rs
#include "../style.h"


// Rust's `trim_ascii`: the ASCII white space at both ends.
static struct slice cells_trim_ascii(struct slice a) {
    uint32_t start = 0, end = a.length;
    while (start < end && is_ascii_space((unsigned char)a.at[start]))
        start++;
    while (end > start && is_ascii_space((unsigned char)a.at[end - 1]))
        end--;
    return slice_range(a, start, end);
}

// cells.rs:61-66
struct dimension dimension_in_rows(struct dimension self) {
    if (self.kind == DIMENSION_COMPARE) {
        struct dimension_option rows = calc_comparison_in_rows(&self.compare);
        if (rows.some)
            return rows.value;
    }
    return self;
}

// cells.rs:92-103
struct f32_option cells_parse(struct slice text) {
    text = cells_trim_ascii(text);
    if (text.length < 2 || !slice_is_boundary(text, text.length - 2))
        return (struct f32_option){};
    struct slice number = slice_to(text, text.length - 2);
    struct slice unit = slice_range(text, text.length - 2, text.length);
    float scale;
    if (slice_equal_ignore_case(unit, TEXT("ch")))
        scale = CELLS_COLUMN;
    else if (slice_equal_ignore_case(unit, TEXT("lh")))
        scale = CELLS_ROW;
    else
        return (struct f32_option){};
    struct f32_option px = style_parse_css_f32(number);
    if (!px.some)
        return (struct f32_option){};
    return (struct f32_option){true, px.value * scale};
}

// cells.rs:107-109
// The length of a terminal's row `id`, where an `lh` is a row of cells, in the row's range.
struct dimension_option cells_terminal_length(enum generated_style_id id, struct dimension length) {
    struct dimension out = {};
    struct style_value_error ignored = {};
    if (!parse_signed(id, dimension_in_rows(length), true, &out, &ignored))
        return (struct dimension_option){};
    return (struct dimension_option){true, out};
}

// cells.rs:114-146
bool cells_admits_lines(enum generated_style_id id) {
    switch (id) {
    case GENERATED_STYLE_ID_WIDTH:
    case GENERATED_STYLE_ID_HEIGHT:
    case GENERATED_STYLE_ID_MIN_WIDTH:
    case GENERATED_STYLE_ID_MIN_HEIGHT:
    case GENERATED_STYLE_ID_MAX_WIDTH:
    case GENERATED_STYLE_ID_MAX_HEIGHT:
    case GENERATED_STYLE_ID_FLEX_BASIS:
    case GENERATED_STYLE_ID_TOP:
    case GENERATED_STYLE_ID_RIGHT:
    case GENERATED_STYLE_ID_BOTTOM:
    case GENERATED_STYLE_ID_LEFT:
    case GENERATED_STYLE_ID_INSET_BLOCK_START:
    case GENERATED_STYLE_ID_INSET_BLOCK_END:
    case GENERATED_STYLE_ID_INSET_INLINE_START:
    case GENERATED_STYLE_ID_INSET_INLINE_END:
    case GENERATED_STYLE_ID_PADDING_TOP:
    case GENERATED_STYLE_ID_PADDING_RIGHT:
    case GENERATED_STYLE_ID_PADDING_BOTTOM:
    case GENERATED_STYLE_ID_PADDING_LEFT:
    case GENERATED_STYLE_ID_PADDING_INLINE_START:
    case GENERATED_STYLE_ID_PADDING_INLINE_END:
    case GENERATED_STYLE_ID_MARGIN_INLINE_START:
    case GENERATED_STYLE_ID_MARGIN_INLINE_END:
    case GENERATED_STYLE_ID_MARGIN_TOP:
    case GENERATED_STYLE_ID_MARGIN_RIGHT:
    case GENERATED_STYLE_ID_MARGIN_BOTTOM:
    case GENERATED_STYLE_ID_MARGIN_LEFT:
        return true;
    default:
        return false;
    }
}

// cells.rs:151-184
bool cells_of(enum generated_style_id id, const struct style_value *value, struct style_value_option *out,
              struct style_value_error *error) {
    if (value->kind != STYLE_VALUE_TEXT) {
        *out = (struct style_value_option){};
        return true;
    }
    struct f32_option parsed = cells_parse(value->text);
    if (!parsed.some) {
        *out = (struct style_value_option){};
        return true;
    }
    float px = parsed.value;
    if (!relative_admits_relative(id)) {
        *error = (struct style_value_error){
            STYLE_VALUE_ERROR_WRONG_KIND,
            .wrong_kind = {id, relative_pixels_only(id) ? TEXT("px: `ch` and `lh` are not built on this row")
                                                        : TEXT("no length: `ch` and `lh` are lengths")},
        };
        return false;
    }
    if (px < 0 && parse_nonnegative_row(id)) {
        *error = (struct style_value_error){
            STYLE_VALUE_ERROR_WRONG_KIND,
            .wrong_kind = {id, TEXT("a nonnegative length")},
        };
        return false;
    }
    struct slice text = cells_trim_ascii(value->text);
    char last = text.at[text.length - 2];
    bool lines = last == 'l' || last == 'L';
    if (lines && px != 0 && cells_admits_lines(id)) {
        *out = (struct style_value_option){
            true,
            {STYLE_VALUE_TEXT, .text = format("calc({})", text)},
        };
        return true;
    }
    struct style_value result = {STYLE_VALUE_NUMBER, .number = px};
    if (generated_style_id_codec(id) == STYLE_CODEC_LINE_HEIGHT)
        result = (struct style_value){
            STYLE_VALUE_TEXT,
            .text = format("{}px", shortest_text((struct shortest){px})),
        };
    *out = (struct style_value_option){true, result};
    return true;
}
