// kernel/style/src/style/scale.rs
#include "../style.h"

static const struct slice_metrics_column_pair COLUMNS_1[] = {
    {TEXT("ios"), METRICS_COLUMN_IOS},           {TEXT("mac"), METRICS_COLUMN_MAC},
    {TEXT("neutral"), METRICS_COLUMN_NEUTRAL},   {TEXT("material"), METRICS_COLUMN_MATERIAL},
    {TEXT("terminal"), METRICS_COLUMN_TERMINAL},
};
const struct slice_metrics_column_pair_list COLUMNS = {(void *)COLUMNS_1, 5, 0};

static bool scale_is_length_item(struct slice item);

// Whether a byte belongs to a word: an ASCII letter or digit, `.`, `_` or `-`.
static bool scale_word_byte(char c) {
    return is_ascii_alphanumeric((uint8_t)c) || c == '.' || c == '_' || c == '-';
}

// The next word of `text` at or after `*from`: its span, and `*from` moved past it. False when none is left.
static bool scale_word_next(struct slice text, uint32_t *from, uint32_t *start, uint32_t *end) {
    uint32_t i = *from;
    while (i < text.length && !scale_word_byte(text.at[i]))
        i++;
    if (i == text.length)
        return false;
    *start = i;
    while (i < text.length && scale_word_byte(text.at[i]))
        i++;
    *end = i;
    *from = i;
    return true;
}

// scale.rs:17-19
struct slice_list scale_names(void) {
    struct slice_list out = {};
    EACH (r, SCALE)
        PUSH(&out, r->name);
    return out;
}

// scale.rs:22-24
const struct scale_row *scale_row(struct slice name) {
    EACH (r, SCALE)
        if (slice_equal(r->name, name))
            return r;
    return nullptr;
}

// scale.rs:27-29
bool scale_is_base(struct slice name) {
    return scale_row(name) != nullptr;
}

// scale.rs:32-41
struct scale_cell scale_cell(const struct scale_row *row, enum metrics_column column) {
    switch (column) {
    // No web column: every web build draws the neutral look.
    case METRICS_COLUMN_WEB:
    case METRICS_COLUMN_NEUTRAL:
        return row->neutral;
    case METRICS_COLUMN_IOS:
        return row->ios;
    case METRICS_COLUMN_MAC:
        return row->macos;
    case METRICS_COLUMN_MATERIAL:
        return row->material;
    case METRICS_COLUMN_TERMINAL:
        return row->terminal;
    }
    UNREACHABLE("every column has a cell");
}

// scale.rs:44-46
struct scale_value_option scale_of(struct slice name, enum metrics_column column) {
    const struct scale_row *row = scale_row(name);
    if (!row)
        return (struct scale_value_option){};
    return (struct scale_value_option){true, scale_cell(row, column).value};
}

// scale.rs:50-56
struct slice scale_css(struct scale_value value) {
    switch (value.kind) {
    case SCALE_VALUE_PX:
        return format("{}px", shortest_text((struct shortest){value.px}));
    case SCALE_VALUE_CELLS:
        return format("{}ch", shortest_text((struct shortest){value.cells}));
    case SCALE_VALUE_FULL:
        return format("{}px", shortest_text((struct shortest){RADIUS_FULL}));
    }
    UNREACHABLE("every value kind has a text");
}

// scale.rs:59-61
struct slice_option scale_text(struct slice name) {
    struct scale_value_option value = scale_of(name, metrics_column());
    if (!value.some)
        return (struct slice_option){};
    return (struct slice_option){true, scale_css(value.value)};
}

// scale.rs:64-66
bool scale_has_base(struct slice expr) {
    uint32_t from = 0, start = 0, end = 0;
    while (scale_word_next(expr, &from, &start, &end))
        if (scale_is_base(slice_range(expr, start, end)))
            return true;
    return false;
}

// scale.rs:72-80
struct slice_list scale_named_in(struct slice expr) {
    struct slice_list out = {};
    uint32_t from = 0, start = 0, end = 0;
    while (scale_word_next(expr, &from, &start, &end)) {
        const struct scale_row *row = scale_row(slice_range(expr, start, end));
        if (row && !slice_list_has(out, row->name))
            PUSH(&out, row->name);
    }
    return out;
}

// scale.rs:83-86
struct slice_list scale_words(struct slice text) {
    struct slice_list out = {};
    uint32_t from = 0, start = 0, end = 0;
    while (scale_word_next(text, &from, &start, &end))
        PUSH(&out, slice_range(text, start, end));
    return out;
}

// scale.rs:90-100
bool scale_spaced(struct slice text) {
    uint32_t depth = 0;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t c = next_code_point(text, &i);
        if (c == '(')
            depth++;
        else if (c == ')' && depth > 0)
            depth--;
        if (depth == 0 && is_whitespace(c))
            return true;
    }
    return false;
}

// scale.rs:105-129
struct slice_option scale_substitute_with(struct slice expr,
                                          struct slice_option (*base)(void *context, struct slice),
                                          void *context) {
    struct builder out = {};
    uint32_t from = 0, last = 0, start = 0, end = 0;
    while (scale_word_next(expr, &from, &start, &end)) {
        struct slice word = slice_range(expr, start, end);
        put(&out, slice_range(expr, last, start));
        const struct scale_row *row = scale_row(word);
        if (row) {
            struct slice_option text = base(context, row->name);
            if (!text.some)
                return (struct slice_option){};
            struct slice trimmed = slice_trim(text.value);
            if (scale_spaced(trimmed)) {
                put_byte(&out, '(');
                put(&out, trimmed);
                put_byte(&out, ')');
            } else {
                put(&out, trimmed);
            }
        } else {
            put(&out, word);
        }
        last = end;
    }
    put(&out, slice_from(expr, last));
    return (struct slice_option){true, built(&out)};
}

// The CSS text of a base name's value in `column`, the argument of `scale_substitute`.
static struct slice_option scale_column_text(void *context, struct slice name) {
    const enum metrics_column *column = context;
    struct scale_value_option value = scale_of(name, *column);
    if (!value.some)
        return (struct slice_option){};
    return (struct slice_option){true, scale_css(value.value)};
}

// scale.rs:134-136
struct slice_option scale_substitute(struct slice expr, enum metrics_column column) {
    return scale_substitute_with(expr, scale_column_text, &column);
}

// scale.rs:140-152
struct f32_option scale_fold(struct slice text) {
    struct dimension_option parsed = {};
    struct parse_refused refused = {};
    if (!parse(text, &parsed, &refused) || !parsed.some)
        return (struct f32_option){};
    struct dimension length = dimension_in_rows(parsed.value);
    // At the largest length the calc saturates (`calc::LARGEST`): no length a row reads back.
    if (length.kind != DIMENSION_POINTS)
        return (struct f32_option){};
    float n = length.points;
    if (!isfinite(n) || (double)fabsf(n) >= LARGEST)
        return (struct f32_option){};
    return (struct f32_option){true, n};
}

// scale.rs:155-157
struct f32_option scale_evaluate(struct slice expr, enum metrics_column column) {
    struct slice_option text = scale_substitute(expr, column);
    if (!text.some)
        return (struct f32_option){};
    return scale_fold(text.value);
}

// scale.rs:163-176
// Whether a shadow's item is a length, as `fold_lengths` and the JS target read one (LLP 1121
// stage 12 B3): px (`4px`, unitless `0`), a bare base name, or a `calc()`, `min()`, `max()` or
// `clamp()`, in any case. Any other function, a colour's, is none, whatever its words.
static bool scale_is_length_item(struct slice item) {
    uint32_t paren = slice_find(item, TEXT("("), 0);
    if (paren != NONE) {
        struct slice function = slice_to(item, paren);
        return slice_is_ignore_case(function, "calc") || slice_is_ignore_case(function, "min")
               || slice_is_ignore_case(function, "max") || slice_is_ignore_case(function, "clamp");
    }
    if (slice_is(item, "0") || scale_is_base(item))
        return true;
    struct slice number = {};
    double value = 0;
    struct parse_float_error error = {};
    return slice_strip_suffix(item, TEXT("px"), &number) && num_parse_f64(number, &value, &error);
}

// Folds one item of a shadow text to px (see `scale_fold_lengths`) into `out`; false when it does not fold.
static bool scale_fold_length_item(struct slice part, struct builder *out,
                                   struct slice_option (*base)(void *context, struct slice), void *context) {
    // Only a length folds. Any other item (a colour, a platform colour whose asset is named `space.md`)
    // is kept whole, whatever its words: a base name inside one is the codec's to refuse.
    if (!scale_is_length_item(part) || !scale_has_base(part)) {
        put(out, part);
        return true;
    }
    // A bare base name is no math function: `calc()` makes it one.
    struct slice_option substituted = scale_substitute_with(part, base, context);
    if (!substituted.some)
        return false;
    struct f32_option px = scale_fold(format("calc({})", substituted.value));
    if (!px.some)
        return false;
    shortest32_put(out, (struct shortest32){px.value});
    put(out, TEXT("px"));
    return true;
}

// scale.rs:186-222
struct slice_option scale_fold_lengths(struct slice text,
                                       struct slice_option (*base)(void *context, struct slice),
                                       void *context) {
    struct builder out = {};
    uint32_t depth = 0, start = 0;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t at = i, c = next_code_point(text, &i);
        if (c == '(') {
            depth++;
        } else if (c == ')') {
            if (depth > 0)
                depth--;
        } else if (depth == 0 && (is_whitespace(c) || c == ',')) {
            if (!scale_fold_length_item(slice_range(text, start, at), &out, base, context))
                return (struct slice_option){};
            put_code_point(&out, c);
            start = i;
        }
    }
    if (!scale_fold_length_item(slice_from(text, start), &out, base, context))
        return (struct slice_option){};
    return (struct slice_option){true, built(&out)};
}
