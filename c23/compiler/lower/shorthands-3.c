// contract/lower/src/shorthands.rs
#include "lower.h"

static bool shorthands_may_clamp(const struct expr *value);
static bool shorthands_mode_conflict(const struct ast_attr *a, struct lower_error *error);

// shorthands.rs:702-709
bool shorthands_portable_literal(const struct expr *value, struct slice name, struct lower_error *error) {
    const struct expr *literal = style_syntax_style_input(value);
    switch (literal->kind) {
    case EXPR_STR:
        return true;
    case EXPR_TERNARY:
        return shorthands_portable_literal(literal->ternary.yes, name, error)
               && shorthands_portable_literal(literal->ternary.no, name, error);
    case EXPR_MATCH:
        return shorthands_portable_literal(literal->match.some, name, error)
               && shorthands_portable_literal(literal->match.none, name, error);
    case EXPR_LET:
        return shorthands_portable_literal(literal->let.body, name, error);
    default:
        return error_err(
            TEXT("lower-css-interaction"),
            format("`{}` takes a CSS keyword literal or a choice of literals so native support can be "
                   "checked; computed strings cannot be checked",
                   name),
            expr_span(value), error);
    }
}

// shorthands.rs:711-741
bool shorthands_check_writing_mode(struct ast_attr_list attrs, bool block_text, const struct ast_attr **out,
                                   struct lower_error *error) {
    *out = nullptr;
    const struct ast_attr *mode = nullptr;
    EACH_BACK (a, attrs)
        if (!mode && slice_is(a->name, "writing-mode"))
            mode = a;
    if (!mode)
        return true;
    if (!block_text)
        return error_err(
            TEXT("lower-attr-tag"),
            TEXT("Write `writing-mode` on the `text` block. Surrounding boxes flow horizontally and "
                 "inline runs follow the paragraph."),
            mode->span, error);
    struct slice_syntax_span_pair_list_option values = shorthands_literals(&mode->value);
    bool known = values.some;
    EACH (pair, values.value)
        if (!style_value_text_unsets(pair->first, GENERATED_STYLE_ID_WRITING_MODE)
            && !writing_mode_from_name(slice_trim(pair->first)).some)
            known = false;
    if (!known)
        return error_err(
            TEXT("lower-attr-value"),
            TEXT("Choose `horizontal-tb` or `vertical-rl` for `writing-mode`, including in each branch "
                 "of a computed value."),
            mode->span, error);
    bool vertical = false;
    EACH (pair, values.value)
        vertical |= slice_is(slice_trim(pair->first), "vertical-rl");
    *out = vertical ? mode : nullptr;
    return true;
}

// shorthands.rs:743-764
bool shorthands_check_vertical_spacing(struct ast_attr_list attrs, struct lower_error *error) {
    EACH (a, attrs) {
        struct slice_list parts = slice_split(a->name, TEXT("-"));
        if (parts.count < 2)
            continue;
        struct slice property = parts.at[0];
        struct slice axis = parts.at[1];
        if (!slice_in(property, "padding", "margin") || !slice_in(axis, "inline", "block"))
            continue;
        bool inline_axis = slice_is(axis, "inline");
        const char *start = inline_axis ? "top" : "right";
        const char *end = inline_axis ? "bottom" : "left";
        const char *join = parts.count > 2 ? "or" : "and";
        return error_err(TEXT("lower-attr-value"),
                         format("For vertical `writing-mode`, replace `{}` with `{}-{}` {} `{}-{}`.", a->name,
                                property, start, join, property, end),
                         a->span, error);
    }
    return true;
}

// shorthands.rs:766-776
static bool shorthands_may_clamp(const struct expr *value) {
    struct expr_ref_list leaves = {};
    struct slice_expr_ref_pair_list bound = {};
    theme_leaves(style_syntax_style_input(value), &bound, &leaves);
    EACH (leaf, leaves) {
        const struct expr *v = *leaf;
        if (v->kind == EXPR_STR) {
            if (!slice_is(slice_trim(v->str.text), "0")
                && !style_value_text_unsets(v->str.text, GENERATED_STYLE_ID_LINE_CLAMP))
                return true;
        } else if (v->kind != EXPR_NONE) {
            struct f64_option number = values_numeric_literal(v);
            if (!number.some || number.value != 0)
                return true;
        }
    }
    return false;
}

// shorthands.rs:779-784
bool shorthands_clamped(struct slice tag, struct ast_attr_list attrs) {
    const struct ast_attr *clamp = nullptr;
    EACH_BACK (a, attrs)
        if (!clamp && slice_is(a->name, "line-clamp"))
            clamp = a;
    bool overflow = false;
    EACH (a, attrs)
        overflow |= slice_is(a->name, "text-overflow");
    return tags_paragraph(tag) && clamp && shorthands_may_clamp(&clamp->value) && !overflow;
}

// shorthands.rs:786-795
static bool shorthands_mode_conflict(const struct ast_attr *a, struct lower_error *error) {
    return error_err(
        TEXT("lower-attr-value"),
        format("Remove `{}` or `writing-mode` from this `text`. They cannot be combined.", a->name), a->span,
        error);
}

// shorthands.rs:801-805
struct slice_option shorthands_text_box_trim_refusal(struct slice name, struct slice tag, bool module) {
    if (!slice_in(name, "text-box-trim", "text-box") || tags_paragraph(tag) || module)
        return (struct slice_option){};
    return (struct slice_option){true, format("`{}` trims a `text`, not `{}`; write it on the `text` inside "
                                              "(`text-box-edge` may stay here: it is inherited)",
                                              name, tag)};
}

// Whether a `text` node is one of the tags that lower to a text block.
static bool is_text_tag(struct slice tag) {
    struct tag_option found = tags_tag(tag);
    return found.some && found.value.node_type == GENERATED_NODE_TYPE_TEXT;
}

// Whether a value may take one of its literals that `does` accepts. A value that is not a list of literals
// may take anything. `unset` clears a row to its initial value, as a choice that declares nothing does.
static bool shorthands_may(struct slice_syntax_span_pair_list_option values,
                           bool (*does)(const struct slice_syntax_span_pair *literal)) {
    if (!values.some)
        return true;
    EACH (literal, values.value)
        if (!slice_equal_ignore_case(slice_trim(literal->first), TEXT("unset")) && does(literal))
            return true;
    return false;
}

static bool literal_markdown(const struct slice_syntax_span_pair *literal) {
    return slice_is(slice_trim(literal->first), "markdown");
}

static bool literal_hyphens_auto(const struct slice_syntax_span_pair *literal) {
    return slice_is(slice_trim(literal->first), "auto");
}

static bool literal_balance(const struct slice_syntax_span_pair *literal) {
    return slice_is(slice_trim(literal->first), "balance");
}

static bool literal_not_clip(const struct slice_syntax_span_pair *literal) {
    return !slice_is(slice_trim(literal->first), "clip");
}

static bool literal_trim_not_none(const struct slice_syntax_span_pair *literal) {
    return !slice_is(slice_trim(literal->first), "none");
}

static bool literal_not_auto(const struct slice_syntax_span_pair *literal) {
    return !slice_is(slice_trim(literal->first), "auto");
}

static bool literal_not_auto_any_case(const struct slice_syntax_span_pair *literal) {
    return !slice_equal_ignore_case(slice_trim(literal->first), TEXT("auto"));
}

static bool literal_display_vertical(const struct slice_syntax_span_pair *literal) {
    return !slice_in(slice_trim(literal->first), "block", "none", "");
}

static bool literal_display_horizontal(const struct slice_syntax_span_pair *literal) {
    return slice_in(slice_trim(literal->first), "flex", "grid", "inline-flex", "inline-grid");
}

// A `text-box` literal whose trim is not `none`: `text-box` reads its first part as the trim.
static bool literal_text_box_trims(const struct slice_syntax_span_pair *literal) {
    struct slice_x2 parts = {};
    struct lower_error refusal = {};
    return !shorthands_text_box(TEXT("text-box"), literal->first, literal->second, &parts, &refusal)
           || !slice_is(parts.at[0], "none");
}

// Whether a word of `columns` is a number (`count`), or else a width. `auto` is neither.
static bool shorthands_has_word(struct slice text, bool count) {
    struct slice_list words = slice_split_whitespace(text);
    EACH (word, words) {
        double value = 0;
        bool number = slice_f64(*word, &value);
        if (!slice_equal_ignore_case(*word, TEXT("auto")) && number == count)
            return true;
    }
    return false;
}

static bool literal_number_word(const struct slice_syntax_span_pair *literal) {
    return shorthands_has_word(literal->first, true);
}

static bool literal_width_word(const struct slice_syntax_span_pair *literal) {
    return shorthands_has_word(literal->first, false);
}

// shorthands.rs:814-926
bool shorthands_check_text_box(struct slice tag, struct slice_option parent_tag, struct ast_attr_list attrs,
                               bool vertical, struct lower_error *error) {
    // The effective trim, columns and display, as the declarations in order leave them: a literal, or each
    // literal a choice may take, is read for what it projects; any other bound value may trim, make columns or
    // lay the text out as flex or grid. Any column count or width other than `auto` makes a multi-column
    // container, a count of one included (its overflow makes more columns).
    const struct ast_attr *trim = nullptr, *count = nullptr, *width = nullptr, *display = nullptr;
    const struct ast_attr *markup = nullptr, *hyphens = nullptr, *balance = nullptr, *overflow = nullptr;
    const struct ast_attr *clamp = nullptr;
    EACH (a, attrs) {
        struct slice_syntax_span_pair_list_option values = shorthands_literals(&a->value);
        if (slice_is(a->name, "markup"))
            markup = shorthands_may(values, literal_markdown) ? a : nullptr;
        else if (slice_is(a->name, "hyphens"))
            hyphens = shorthands_may(values, literal_hyphens_auto) ? a : nullptr;
        else if (slice_in(a->name, "text-wrap", "text-wrap-style"))
            balance = shorthands_may(values, literal_balance) ? a : nullptr;
        else if (slice_is(a->name, "text-overflow"))
            overflow = shorthands_may(values, literal_not_clip) ? a : nullptr;
        else if (slice_is(a->name, "line-clamp") && vertical)
            clamp = shorthands_may_clamp(&a->value) ? a : nullptr;
        else if (slice_is(a->name, "text-box"))
            trim = shorthands_may(values, literal_text_box_trims) ? a : nullptr;
        else if (slice_is(a->name, "text-box-trim"))
            trim = shorthands_may(values, literal_trim_not_none) ? a : nullptr;
        else if (slice_is(a->name, "columns")) {
            count = shorthands_may(values, literal_number_word) ? a : nullptr;
            width = shorthands_may(values, literal_width_word) ? a : nullptr;
        } else if (slice_is(a->name, "column-count"))
            count = shorthands_may(values, literal_not_auto_any_case) ? a : nullptr;
        else if (slice_is(a->name, "column-width"))
            width = shorthands_may(values, literal_not_auto) ? a : nullptr;
        else if (slice_is(a->name, "display"))
            display = shorthands_may(values, vertical ? literal_display_vertical : literal_display_horizontal)
                          ? a
                          : nullptr;
    }
    if (vertical) {
        const struct ast_attr *conflicts[] = {trim,    count,    width, markup, hyphens,
                                              balance, overflow, clamp, display};
        for (size_t i = 0; i < sizeof conflicts / sizeof *conflicts; i++)
            if (conflicts[i])
                return shorthands_mode_conflict(conflicts[i], error);
    }
    if (!trim || !is_text_tag(tag))
        return true;
    // A node inside any text node (a paragraph, or its `strong` or `em`
    // run) is a run of the paragraph.
    if (parent_tag.some && is_text_tag(parent_tag.value))
        return error_err(
            TEXT("lower-attr-tag"),
            format("`{}` on an inline `text` run: Exact trims a paragraph, not a run's own box; set it on "
                   "the paragraph",
                   trim->name),
            trim->span, error);
    const struct ast_attr *columns = count ? count : width;
    if (columns)
        return error_err(
            TEXT("lower-attr-tag"),
            format("`{}` with `{}`: CSS trims the first and last lines of every column, which Exact does "
                   "not draw yet; put the columns on a `view` around the `text`",
                   trim->name, columns->name),
            trim->span, error);
    if (display)
        return error_err(
            TEXT("lower-attr-tag"),
            format("`{}` with `{}`: CSS does not trim a flex or grid container's text, which Exact's "
                   "native hosts would trim; put the flex or grid on a `view` around the `text`",
                   trim->name, display->name),
            trim->span, error);
    return true;
}

// shorthands.rs:932-945
struct slice_syntax_span_pair_list_option shorthands_literals(const struct expr *e) {
    const struct expr *value = style_syntax_style_input(e);
    struct slice_syntax_span_pair_list out = {};
    switch (value->kind) {
    case EXPR_STR:
        PUSH(&out, {value->str.text, value->str.span});
        return (struct slice_syntax_span_pair_list_option){true, out};
    case EXPR_NONE:
        return (struct slice_syntax_span_pair_list_option){true, out};
    case EXPR_TERNARY:
    case EXPR_MATCH: {
        const struct expr *yes = value->kind == EXPR_TERNARY ? value->ternary.yes : value->match.some;
        const struct expr *no = value->kind == EXPR_TERNARY ? value->ternary.no : value->match.none;
        struct slice_syntax_span_pair_list_option first = shorthands_literals(yes);
        if (!first.some)
            return (struct slice_syntax_span_pair_list_option){};
        struct slice_syntax_span_pair_list_option second = shorthands_literals(no);
        if (!second.some)
            return (struct slice_syntax_span_pair_list_option){};
        EXTEND(&first.value, second.value);
        return first;
    }
    case EXPR_LET:
        return shorthands_literals(value->let.body);
    default:
        return (struct slice_syntax_span_pair_list_option){};
    }
}

static const struct slice LONGHAND_SIDES[] = {TEXT("top"), TEXT("right"), TEXT("bottom"), TEXT("left")};

// The four sides, each written as `before`, the side, then `after`.
static struct slice_list shorthands_sides_named(struct slice before, struct slice after) {
    struct slice_list out = {};
    for (size_t i = 0; i < sizeof LONGHAND_SIDES / sizeof *LONGHAND_SIDES; i++)
        PUSH(&out, format("{}{}{}", before, LONGHAND_SIDES[i], after));
    return out;
}

// shorthands.rs:962-979
struct slice_list shorthands_longhands(struct slice name) {
    if (slice_is(name, "border-radius"))
        return LIST_OF(struct slice_list, TEXT("border-top-left-radius"), TEXT("border-top-right-radius"),
                       TEXT("border-bottom-right-radius"), TEXT("border-bottom-left-radius"));
    if (slice_is(name, "inset"))
        return shorthands_sides_named(TEXT(""), TEXT(""));
    if (slice_is(name, "gap"))
        return LIST_OF(struct slice_list, TEXT("row-gap"), TEXT("column-gap"));
    if (slice_in(name, "overflow", "overscroll-behavior"))
        return LIST_OF(struct slice_list, format("{}-x", name), format("{}-y", name));
    if (slice_in(name, "padding-inline", "margin-inline"))
        return LIST_OF(struct slice_list, format("{}-start", name), format("{}-end", name));
    if (slice_is(name, "padding-block"))
        return LIST_OF(struct slice_list, TEXT("padding-top"), TEXT("padding-bottom"));
    if (slice_is(name, "margin-block"))
        return LIST_OF(struct slice_list, TEXT("margin-top"), TEXT("margin-bottom"));
    struct slice part = {};
    if (slice_strip_prefix(name, TEXT("border-"), &part))
        return shorthands_sides_named(TEXT("border-"), format("-{}", part));
    return shorthands_sides_named(format("{}-", name), TEXT(""));
}

// shorthands.rs:983-1011
bool shorthands_style_values(struct slice name, const struct expr *value,
                             struct generated_style_id_expr_pair_list *out, struct lower_error *error) {
    struct generated_style_id_expr_pair_list result = {};
    struct attr_target_option target = valued_attr_valued(name, value);
    if (target.some && target.value.kind == ATTR_TARGET_STYLES) {
        struct generated_style_id_list rows = target.value.styles;
        struct expr_list_option split = {};
        if (values_four_sided(rows) && !shorthands_sides(name, value, &split, error))
            return false;
        for (uint32_t i = 0; i < rows.count; i++) {
            struct expr row_value = split.some ? expr_clone(&split.value.at[i]) : expr_clone(value);
            PUSH(&result, {rows.at[i], row_value});
        }
    } else if (target.some && target.value.kind == ATTR_TARGET_SHORTHAND) {
        struct generated_style_id_list rows = shorthands_rows(name);
        for (uint32_t i = 0; i < rows.count; i++) {
            struct expr component = {};
            if (!shorthands_component(value, name, i, &component, error))
                return false;
            PUSH(&result, {rows.at[i], component});
        }
    }
    *out = result;
    return true;
}
