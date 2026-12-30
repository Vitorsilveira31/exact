// contract/lower/src/shorthands.rs
#include "lower.h"

const struct generated_style_id_x2_x7 PAIRS = {{
    {{GENERATED_STYLE_ID_ROW_GAP, GENERATED_STYLE_ID_COLUMN_GAP}},
    {{GENERATED_STYLE_ID_OVERFLOW_X, GENERATED_STYLE_ID_OVERFLOW_Y}},
    {{GENERATED_STYLE_ID_OVERSCROLL_BEHAVIOR_X, GENERATED_STYLE_ID_OVERSCROLL_BEHAVIOR_Y}},
    {{GENERATED_STYLE_ID_PADDING_INLINE_START, GENERATED_STYLE_ID_PADDING_INLINE_END}},
    {{GENERATED_STYLE_ID_PADDING_TOP, GENERATED_STYLE_ID_PADDING_BOTTOM}},
    {{GENERATED_STYLE_ID_MARGIN_INLINE_START, GENERATED_STYLE_ID_MARGIN_INLINE_END}},
    {{GENERATED_STYLE_ID_MARGIN_TOP, GENERATED_STYLE_ID_MARGIN_BOTTOM}},
}};


// shorthands.rs:8-50
struct generated_style_id_list shorthands_rows(struct slice name) {
    if (slice_is(name, "border")) {
        static const enum generated_style_id ROWS[] = {
            GENERATED_STYLE_ID_BORDER_WIDTH_TOP,    GENERATED_STYLE_ID_BORDER_STYLE_TOP,
            GENERATED_STYLE_ID_BORDER_COLOR_TOP,    GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT,
            GENERATED_STYLE_ID_BORDER_STYLE_RIGHT,  GENERATED_STYLE_ID_BORDER_COLOR_RIGHT,
            GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM, GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM,
            GENERATED_STYLE_ID_BORDER_COLOR_BOTTOM, GENERATED_STYLE_ID_BORDER_WIDTH_LEFT,
            GENERATED_STYLE_ID_BORDER_STYLE_LEFT,   GENERATED_STYLE_ID_BORDER_COLOR_LEFT,
        };
        return LIST_AT(struct generated_style_id_list, ROWS);
    }
    if (slice_is(name, "border-top")) {
        static const enum generated_style_id ROWS[] = {GENERATED_STYLE_ID_BORDER_WIDTH_TOP,
                                                       GENERATED_STYLE_ID_BORDER_STYLE_TOP,
                                                       GENERATED_STYLE_ID_BORDER_COLOR_TOP};
        return LIST_AT(struct generated_style_id_list, ROWS);
    }
    if (slice_is(name, "border-right")) {
        static const enum generated_style_id ROWS[] = {GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT,
                                                       GENERATED_STYLE_ID_BORDER_STYLE_RIGHT,
                                                       GENERATED_STYLE_ID_BORDER_COLOR_RIGHT};
        return LIST_AT(struct generated_style_id_list, ROWS);
    }
    if (slice_is(name, "border-bottom")) {
        static const enum generated_style_id ROWS[] = {GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM,
                                                       GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM,
                                                       GENERATED_STYLE_ID_BORDER_COLOR_BOTTOM};
        return LIST_AT(struct generated_style_id_list, ROWS);
    }
    if (slice_is(name, "border-left")) {
        static const enum generated_style_id ROWS[] = {GENERATED_STYLE_ID_BORDER_WIDTH_LEFT,
                                                       GENERATED_STYLE_ID_BORDER_STYLE_LEFT,
                                                       GENERATED_STYLE_ID_BORDER_COLOR_LEFT};
        return LIST_AT(struct generated_style_id_list, ROWS);
    }
    if (slice_is(name, "text-decoration")) {
        static const enum generated_style_id ROWS[] = {GENERATED_STYLE_ID_TEXT_DECORATION_LINE};
        return LIST_AT(struct generated_style_id_list, ROWS);
    }
    // @ref LLP 1093 §1
    if (slice_is(name, "columns")) {
        static const enum generated_style_id ROWS[] = {GENERATED_STYLE_ID_COLUMN_WIDTH,
                                                       GENERATED_STYLE_ID_COLUMN_COUNT};
        return LIST_AT(struct generated_style_id_list, ROWS);
    }
    if (slice_is(name, "column-rule")) {
        static const enum generated_style_id ROWS[] = {GENERATED_STYLE_ID_COLUMN_RULE_WIDTH,
                                                       GENERATED_STYLE_ID_COLUMN_RULE_STYLE,
                                                       GENERATED_STYLE_ID_COLUMN_RULE_COLOR};
        return LIST_AT(struct generated_style_id_list, ROWS);
    }
    if (slice_is(name, "outline")) {
        static const enum generated_style_id ROWS[] = {GENERATED_STYLE_ID_OUTLINE_WIDTH,
                                                       GENERATED_STYLE_ID_OUTLINE_STYLE,
                                                       GENERATED_STYLE_ID_OUTLINE_COLOR};
        return LIST_AT(struct generated_style_id_list, ROWS);
    }
    if (slice_is(name, "column-count")) {
        static const enum generated_style_id ROWS[] = {GENERATED_STYLE_ID_COLUMN_COUNT};
        return LIST_AT(struct generated_style_id_list, ROWS);
    }
    if (slice_is(name, "column-rule-width")) {
        static const enum generated_style_id ROWS[] = {GENERATED_STYLE_ID_COLUMN_RULE_WIDTH};
        return LIST_AT(struct generated_style_id_list, ROWS);
    }
    // LLP 1115.000 D12.2: only what it writes; the style's weight and
    // leading are the kernel's, per platform (`fontShorthand`).
    if (slice_is(name, "font")) {
        static const enum generated_style_id ROWS[] = {GENERATED_STYLE_ID_FONT_STYLE,
                                                       GENERATED_STYLE_ID_FONT_SIZE};
        return LIST_AT(struct generated_style_id_list, ROWS);
    }
    // CSS Inline Layout 3 §4: one row holds both edges (`cap-alphabetic`
    // for CSS's `cap alphabetic`); `text-box` is trim, then edge.
    if (slice_is(name, "text-box-edge")) {
        static const enum generated_style_id ROWS[] = {GENERATED_STYLE_ID_TEXT_BOX_EDGE};
        return LIST_AT(struct generated_style_id_list, ROWS);
    }
    if (slice_is(name, "text-box")) {
        static const enum generated_style_id ROWS[] = {GENERATED_STYLE_ID_TEXT_BOX_TRIM,
                                                       GENERATED_STYLE_ID_TEXT_BOX_EDGE};
        return LIST_AT(struct generated_style_id_list, ROWS);
    }
    // CSS Inline Layout 3 §4: `alignment-baseline` and `baseline-shift`.
    if (slice_is(name, "vertical-align")) {
        static const enum generated_style_id ROWS[] = {GENERATED_STYLE_ID_VERTICAL_ALIGN,
                                                       GENERATED_STYLE_ID_BASELINE_SHIFT};
        return LIST_AT(struct generated_style_id_list, ROWS);
    }
    // @ref LLP 1057.003 D5 — Scroll-driven Animations 1 §2.2.4, §3.2.4.
    if (slice_is(name, "scroll-timeline")) {
        static const enum generated_style_id ROWS[] = {GENERATED_STYLE_ID_SCROLL_TIMELINE_NAME,
                                                       GENERATED_STYLE_ID_SCROLL_TIMELINE_AXIS};
        return LIST_AT(struct generated_style_id_list, ROWS);
    }
    if (slice_is(name, "view-timeline")) {
        static const enum generated_style_id ROWS[] = {GENERATED_STYLE_ID_VIEW_TIMELINE_NAME,
                                                       GENERATED_STYLE_ID_VIEW_TIMELINE_AXIS,
                                                       GENERATED_STYLE_ID_VIEW_TIMELINE_INSET};
        return LIST_AT(struct generated_style_id_list, ROWS);
    }
    UNREACHABLE("known shorthand");
}

// shorthands.rs:52-162
bool shorthands_component(const struct expr *value, struct slice name, size_t index, struct expr *out,
                          struct lower_error *error) {
    // A longhand whose keywords the row does not hold: a literal keyword
    // becomes its number, anything else is the row's own value.
    const struct expr *v = style_syntax_style_input(value);
    bool longhand = slice_in(name, "column-count", "column-rule-width");
    // An unset arm of a conditional class clears each expanded longhand.
    if (v->kind == EXPR_NONE) {
        *out = expr_clone(v);
        return true;
    }
    if (v->kind == EXPR_STR && longhand)
        return shorthands_columns_longhand(name, v->str.text, v->str.span, out, error);
    if (v->kind == EXPR_STR && slice_is(name, "vertical-align")) {
        struct expr_x2 pair;
        TRY(shorthands_vertical_align(v->str.text, v->str.span, &pair, error));
        *out = pair.at[index];
        return true;
    }
    if (v->kind == EXPR_NUMBER && slice_is(name, "vertical-align")) {
        if (index == 0)
            *out = (struct expr){EXPR_STR, .str = {TEXT("baseline"), v->number.span}};
        else
            *out = (struct expr){EXPR_NUMBER, .number = {v->number.value, v->number.span}};
        return true;
    }
    if (v->kind == EXPR_STR && slice_is(name, "font")) {
        struct expr_x2 pair;
        TRY(shorthands_font(v->str.text, v->str.span, &pair, error));
        *out = pair.at[index];
        return true;
    }
    if (v->kind == EXPR_STR && slice_ends(name, TEXT("-timeline"))) {
        struct slice_list parts = {};
        TRY(shorthands_timeline(name, v->str.text, v->str.span, &parts, error));
        *out = (struct expr){EXPR_STR, .str = {parts.at[index], v->str.span}};
        return true;
    }
    if (v->kind == EXPR_NUMBER && slice_is(name, "font")) {
        struct expr_x2 ignored;
        TRY(shorthands_font(TEXT(""), v->number.span, &ignored, error));
        *out = expr_clone(v);
        return true;
    }
    if (v->kind == EXPR_NUMBER && slice_is(name, "column-count") && v->number.value < 1.0)
        return error_err(TEXT("lower-attr-value"), TEXT("`column-count` is a positive integer or `auto`"),
                         v->number.span, error);
    if (longhand && v->kind != EXPR_TERNARY && v->kind != EXPR_MATCH && v->kind != EXPR_LET) {
        *out = expr_clone(v);
        return true;
    }
    if (v->kind == EXPR_STR && slice_is(name, "columns")) {
        struct expr_x2 pair;
        TRY(shorthands_columns(v->str.text, v->str.span, &pair, error));
        *out = pair.at[index];
        return true;
    }
    if (v->kind == EXPR_STR && (slice_is(name, "text-box-edge") || slice_is(name, "text-box"))) {
        // `text-box-edge`'s one row is the shorthand's second.
        size_t i = slice_is(name, "text-box-edge") ? 1 : index;
        struct slice_x2 pair;
        TRY(shorthands_text_box(name, v->str.text, v->str.span, &pair, error));
        *out = (struct expr){EXPR_STR, .str = {pair.at[i], v->str.span}};
        return true;
    }
    if (v->kind == EXPR_TERNARY) {
        struct expr yes, no;
        TRY(shorthands_component(v->ternary.yes, name, index, &yes, error));
        TRY(shorthands_component(v->ternary.no, name, index, &no, error));
        *out = (struct expr){EXPR_TERNARY, .ternary = {BOX(expr_clone(v->ternary.condition)), BOX(yes),
                                                       BOX(no), v->ternary.span}};
        return true;
    }
    if (v->kind == EXPR_MATCH) {
        struct expr some, none;
        TRY(shorthands_component(v->match.some, name, index, &some, error));
        TRY(shorthands_component(v->match.none, name, index, &none, error));
        *out = (struct expr){EXPR_MATCH, .match = {BOX(expr_clone(v->match.subject)), v->match.var, BOX(some),
                                                   BOX(none), v->match.span}};
        return true;
    }
    if (v->kind == EXPR_LET) {
        struct expr body;
        TRY(shorthands_component(v->let.body, name, index, &body, error));
        *out = (struct expr){EXPR_LET,
                             .let = {v->let.name, BOX(expr_clone(v->let.value)), BOX(body), v->let.span}};
        return true;
    }
    if (v->kind == EXPR_STR) {
        if (slice_is(name, "text-decoration")) {
            struct slice decoration;
            TRY(shorthands_decoration(v->str.text, v->str.span, &decoration, error));
            *out = (struct expr){EXPR_STR, .str = {decoration, v->str.span}};
            return true;
        }
        struct expr_x3 parts;
        TRY(shorthands_border(name, v->str.text, v->str.span, &parts, error));
        *out = parts.at[index % 3];
        return true;
    }
    // A number where CSS writes a shorthand string (for example, `border=0`).
    // Names the literal, not the attribute: it may be one arm of a choice.
    if (v->kind == EXPR_NUMBER) {
        double n = v->number.value;
        // `n as f32` is finite below 2^128 - 2^103 (the halfway point to infinity).
        bool width = slice_starts(name, TEXT("border")) && n >= 0.0 && n < 0x1p128 - 0x1p103;
        struct slice like;
        if (width && n == 0.0)
            like = TEXT(", so write `\"0\"`");
        else if (width)
            like = format(", as CSS writes it: `\"{}px solid -exact-separator\"`", n);
        else
            like = TEXT(", as CSS writes it");
        return error_err(TEXT("lower-css-shorthand"),
                         format("`{}`: `{}` is a number, and a CSS shorthand is a string{}", name, n, like),
                         v->number.span, error);
    }
    struct slice hint = {};
    if (slice_is(name, "border"))
        hint = TEXT(
            "; write the longhands (`border-width=1 border-style=\"solid\" border-color=...`) or an inline "
            "literal choice (`border=(cond ? \"1px solid #...\" : \"1px solid #...\")`)");
    else if (slice_in(name, "border-top", "border-right", "border-bottom", "border-left"))
        hint = format("; write `{}-width=1 {}-style=\"solid\" {}-color=...` or an inline literal choice "
                      "(`{}=(cond ? \"1px solid #...\" : \"1px solid #...\")`)",
                      name, name, name, name);
    else if (slice_is(name, "column-rule"))
        hint = TEXT(
            "; write `column-rule-width=... column-rule-style=\"solid\" column-rule-color=...` or an inline "
            "literal choice");
    return error_err(
        TEXT("lower-css-shorthand"),
        format("`{}` takes a literal CSS shorthand or a choice of literals; computed strings cannot be "
               "split into longhands{}",
               name, hint),
        expr_span(v), error);
}

// shorthands.rs:168-209
static bool timeline_refuse(struct slice name, struct slice why, struct syntax_span span,
                            struct lower_error *error) {
    struct slice example = slice_is(name, "view-timeline") ? TEXT("--card x 10px") : TEXT("--cols x");
    return error_err(TEXT("lower-css-shorthand"),
                     format("`{}`: {}; write a name, then an optional axis, e.g. `{}`", name, why, example),
                     span, error);
}

static bool timeline_is_axis(struct slice word) {
    return timeline_axis_from_name(slice_ascii_lower(word)).some;
}

// shorthands.rs:168-209
bool shorthands_timeline(struct slice name, struct slice text, struct syntax_span span,
                         struct slice_list *out, struct lower_error *error) {
    if (slice_contains(text, TEXT(",")))
        return timeline_refuse(name, TEXT("one timeline per node, not a list"), span, error);
    struct slice_list words = shorthands_words(text);
    if (!words.count)
        return timeline_refuse(name, TEXT("an empty value"), span, error);
    struct slice first = words.at[0];
    uint32_t rest_count = words.count - 1;
    LIST(axis_indices, uint32_t);
    struct axis_indices axes = {};
    for (uint32_t i = 0; i < rest_count; i++)
        if (timeline_is_axis(words.at[i + 1]))
            PUSH(&axes, i);
    // `<axis> || <inset>`: the axis before or after the inset.
    struct slice axis;
    if (!axes.count)
        axis = TEXT("block");
    else if (axes.count == 1 && (axes.at[0] == 0 || axes.at[0] == rest_count - 1))
        axis = slice_ascii_lower(words.at[axes.at[0] + 1]);
    else
        return timeline_refuse(name, TEXT("one axis, before or after the inset"), span, error);
    struct slice_list others = {};
    for (uint32_t i = 0; i < rest_count; i++)
        if (!axes.count || i != axes.at[0])
            PUSH(&others, words.at[i + 1]);
    struct slice_list result = {};
    PUSH(&result, first);
    PUSH(&result, axis);
    if (slice_is(name, "view-timeline") && others.count == 0)
        PUSH(&result, TEXT("auto"));
    else if (slice_is(name, "view-timeline") && (others.count == 1 || others.count == 2))
        PUSH(&result, slice_join(others, TEXT(" ")));
    else if (others.count)
        return timeline_refuse(name, TEXT("more than a name and an axis"), span, error);
    *out = result;
    return true;
}

// shorthands.rs:213-244
// `vertical-align`'s two rows (LLP 1011.002 D3): a keyword and no shift, or `baseline` raised by
// a length.
bool shorthands_vertical_align(struct slice text, struct syntax_span span, struct expr_x2 *out,
                                      struct lower_error *error) {
    struct slice word = slice_ascii_lower(slice_trim(text));
    if (slice_in(word, "baseline", "middle", "text-top", "text-bottom")) {
        out->at[0] = (struct expr){EXPR_STR, .str = {word, span}};
        out->at[1] = (struct expr){EXPR_NUMBER, .number = {0.0, span}};
        return true;
    }
    if (slice_in(word, "sub", "super", "top", "bottom", "center"))
        return error_err(TEXT("lower-css-shorthand"),
                         format("`vertical-align: {}` is not implemented; an image in text takes `baseline`, "
                                "`middle`, `text-top`, `text-bottom` or a length",
                                word),
                         span, error);
    struct style_props probe = {};
    struct style_value value = {.kind = STYLE_VALUE_TEXT, .text = word};
    struct style_value_error refusal = {};
    if (slice_contains(word, TEXT("%"))
        || !style_props_set_dynamic(&probe, GENERATED_STYLE_ID_BASELINE_SHIFT, &value, &refusal))
        return error_err(
            TEXT("lower-css-shorthand"),
            format("`vertical-align` takes `baseline`, `middle`, `text-top`, `text-bottom` or a length "
                   "such as `-0.2em`, not `{}`",
                   text),
            span, error);
    out->at[0] = (struct expr){EXPR_STR, .str = {TEXT("baseline"), span}};
    out->at[1] = (struct expr){EXPR_STR, .str = {word, span}};
    return true;
}

// shorthands.rs:246-259
struct slice_list shorthands_words(struct slice text) {
    struct slice_list out = {};
    int32_t depth = 0;
    uint32_t start = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        char c = text.at[i];
        if (c == '(')
            depth++;
        if (c == ')')
            depth--;
        if (is_ascii_space((unsigned char)c) && depth == 0) {
            if (i > start)
                PUSH(&out, slice_range(text, start, i));
            start = i + 1;
        }
    }
    if (text.length > start)
        PUSH(&out, slice_range(text, start, text.length));
    return out;
}

// A border's width word: a named width, or a nonnegative px or pt length, or zero.
static bool border_width_word(struct slice word, struct slice lower) {
    if (slice_in(lower, "thin", "medium", "thick") || relative_named_length(word).some)
        return true;
    struct slice number = lower;
    struct slice rest;
    if (slice_strip_suffix(lower, TEXT("px"), &rest) || slice_strip_suffix(lower, TEXT("pt"), &rest))
        number = rest;
    struct f32_option x = num_css_f32(number);
    return x.some && x.value >= 0.0f
           && (x.value == 0.0f || slice_ends(lower, TEXT("x")) || slice_ends(lower, TEXT("t")));
}

static bool takes_length(void *context, enum theme_kind kind, bool unused) {
    (void)context;
    (void)unused;
    return kind == THEME_KIND_LENGTH;
}

// shorthands.rs:261-377
bool shorthands_border(struct slice name, struct slice text, struct syntax_span span, struct expr_x3 *out,
                       struct lower_error *error) {
    struct slice_option width = {};
    struct slice_option style = {};
    struct slice_option color = {};
    struct slice_list pieces = shorthands_words(text);
    EACH (piece, pieces) {
        struct slice word = *piece;
        struct slice lower = slice_ascii_lower(word);
        // A border paints `inset`; a column rule does not (LLP 1093 §1).
        bool rule = slice_is(name, "column-rule");
        if (slice_in(lower, "none", "hidden", "solid")
            || (!rule && slice_in(lower, "inset", "dotted", "dashed"))) {
            if (style.some)
                return error_err(TEXT("lower-css-shorthand"),
                                 format("`{}` has more than one line style", name), span, error);
            style = (struct slice_option){true, lower};
        } else if (slice_in(lower, "double", "groove", "ridge", "outset", "dotted", "dashed", "inset")) {
            struct slice supported =
                rule ? TEXT("none, hidden and solid") : TEXT("none, hidden, solid, inset, dotted and dashed");
            return error_err(
                TEXT("lower-css-shorthand"),
                format("CSS line style `{}` in `{}` is not implemented by native painters; supported "
                       "styles are {}",
                       word, name, supported),
                span, error);
        } else if (border_width_word(word, lower)) {
            // @ref LLP 1115.000 D10.3 — one device pixel, by name.
            struct slice value = lower;
            if (slice_is(lower, "thin"))
                value = TEXT("1px");
            else if (slice_is(lower, "medium"))
                value = TEXT("3px");
            else if (slice_is(lower, "thick"))
                value = TEXT("5px");
            if (width.some)
                return error_err(TEXT("lower-css-shorthand"),
                                 format("`{}` has more than one line width", name), span, error);
            width = (struct slice_option){true, value};
        } else {
            struct style_props probe = {};
            struct style_value word_value = {.kind = STYLE_VALUE_TEXT, .text = word};
            struct style_value_error refusal = {};
            if (!style_props_set_dynamic(&probe, GENERATED_STYLE_ID_BORDER_COLOR_TOP, &word_value,
                                         &refusal)) {
                // @ref LLP 1116.014 D1 — a role meant is named first.
                struct role_edit_option role = edits_role_hint(word, true);
                if (role.some) {
                    uint32_t at = slice_find(text, word, 0);
                    struct role_edit edit = role_edit_shifted(role.value, at == NONE ? 0 : at);
                    return error_err(TEXT("lower-css-shorthand"), role_edit_lead(&edit, name, text), span,
                                     error);
                }
                // A dotted word no token has, in a colour row's words (LLP 1121 stage 12 B3); a base name or a
                // length token is a length, which the refusal below names.
                bool length = scale_is_base(word) || theme_measure(word, takes_length, nullptr).some;
                if (scan_dotted_name(word) && theme_bound() && !theme_names(word) && !length)
                    return error_err(TEXT("forma-unknown-token"),
                                     format("`{}=\"{}\"`: `{}` is no token of this app's design and no role",
                                            name, text, word),
                                     span, error);
                return error_err(
                    TEXT("lower-css-shorthand"),
                    format("`{}` is not an admitted `{}` width, style or color; widths are nonnegative "
                           "px/pt lengths, `-exact-hairline` or thin/medium/thick",
                           word, name),
                    span, error);
            }
            if (color.some)
                return error_err(TEXT("lower-css-shorthand"), format("`{}` has more than one color", name),
                                 span, error);
            color = (struct slice_option){true, word};
        }
    }
    if (!slice_trim(text).length)
        return error_err(TEXT("lower-css-shorthand"), format("`{}` needs a width, style or color", name),
                         span, error);
    struct slice width_text = width.some ? width.value : TEXT("3px");
    struct expr width_expr;
    if (relative_named_length(width_text).some) {
        width_expr = (struct expr){EXPR_STR, .str = {width_text, span}};
    } else {
        struct slice digits = width_text;
        struct slice rest;
        if (slice_strip_suffix(width_text, TEXT("px"), &rest)
            || slice_strip_suffix(width_text, TEXT("pt"), &rest))
            digits = rest;
        double value;
        if (!slice_f64(digits, &value))
            UNREACHABLE("a checked border width is a number");
        if (slice_ends(width_text, TEXT("pt")))
            value = value * (4.0 / 3.0);
        width_expr = (struct expr){EXPR_NUMBER, .number = {value, span}};
    }
    out->at[0] = width_expr;
    out->at[1] = (struct expr){EXPR_STR, .str = {style.some ? style.value : TEXT("none"), span}};
    out->at[2] = (struct expr){EXPR_STR, .str = {color.some ? color.value : TEXT("currentcolor"), span}};
    return true;
}
