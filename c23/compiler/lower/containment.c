// contract/lower/src/containment.rs
#include "lower.h"

static const uint32_t WS_1[] = {0x9, 0xa, 0xc, 0xd, 0x20};
const struct scalar_list WS = {(void *)WS_1, 5, 0};

static bool containment_is_css_wide_refused(struct slice s);
static bool containment_rewrite_leaf(const struct expr *e, struct slice name, struct syntax_span span,
                                     struct expr *out, struct lower_error *error);
static bool containment_rewrite_str(struct slice raw, struct syntax_span expr_span, struct slice name,
                                    struct syntax_span span, struct expr *out, struct lower_error *error);
static struct slice_option containment_strip_auto_prefix(struct slice s);
static bool containment_has_top_level_whitespace(struct slice s);
static bool containment_parse_px_length(struct slice text, struct slice *out, struct slice *error);
static bool containment_is_other_length(struct slice text);
static bool containment_check_visibility_value(const struct expr *e, struct slice name,
                                               struct syntax_span span, struct lower_error *error);

// containment.rs:9-14
static bool containment_is_css_wide_refused(struct slice s) {
    return slice_equal_ignore_case(s, TEXT("inherit")) || slice_equal_ignore_case(s, TEXT("initial"))
           || slice_equal_ignore_case(s, TEXT("revert")) || slice_equal_ignore_case(s, TEXT("revert-layer"));
}

// containment.rs:23-65
static bool containment_check_visibility_value(const struct expr *e, struct slice name,
                                               struct syntax_span span, struct lower_error *error) {
    const struct expr *input = style_syntax_style_input(e);
    switch (input->kind) {
    case EXPR_STR: {
        struct slice raw = input->str.text;
        struct slice trimmed = slice_trim_of(raw, TEXT("\t\n\f\r "));
        if (slice_equal_ignore_case(trimmed, TEXT("hidden")))
            return error_err(TEXT("lower-attr-value"),
                             format("`{}=\"{}\"` is not implemented: it removes content from find-in-page "
                                    "and the accessibility tree. Write one of visible, auto",
                                    name, trimmed),
                             span, error);
        if (containment_is_css_wide_refused(trimmed))
            return error_err(TEXT("lower-attr-value"),
                             format("`{}=\"{}\"`: `{}` does not take CSS-wide keywords like `{}` here; write "
                                    "`visible` or `auto`",
                                    name, raw, name, trimmed),
                             span, error);
        return true;
    }
    case EXPR_NONE:
        return true;
    case EXPR_TERNARY:
        if (!containment_check_visibility_value(input->ternary.yes, name, expr_span(input->ternary.yes),
                                                error))
            return false;
        return containment_check_visibility_value(input->ternary.no, name, expr_span(input->ternary.no),
                                                  error);
    case EXPR_MATCH:
        if (!containment_check_visibility_value(input->match.some, name, expr_span(input->match.some), error))
            return false;
        return containment_check_visibility_value(input->match.none, name, expr_span(input->match.none),
                                                  error);
    case EXPR_LET:
        return containment_check_visibility_value(input->let.body, name, expr_span(input->let.body), error);
    default:
        return error_err(TEXT("lower-attr-value"),
                         format("`{}` takes a literal `\"visible\"` or `\"auto\"` (or a choice of literals); "
                                "non-literal expressions are not supported",
                                name),
                         span, error);
    }
}

// containment.rs:18-67
bool containment_check_content_visibility(const struct expr *value, struct slice name,
                                          struct syntax_span attr_span, struct lower_error *error) {
    return containment_check_visibility_value(value, name, attr_span, error);
}

// containment.rs:72-78
bool containment_check_contain_intrinsic_height_leaf(const struct expr *value, struct slice name,
                                                     struct syntax_span span, struct lower_error *error) {
    struct expr ignored;
    return containment_rewrite_leaf(value, name, span, &ignored, error);
}

// containment.rs:82-88
bool containment_contain_intrinsic_height_wire(const struct expr *value, struct slice name,
                                               struct syntax_span attr_span, struct expr *out,
                                               struct lower_error *error) {
    return containment_rewrite(value, name, attr_span, out, error);
}

// containment.rs:90-124
bool containment_rewrite(const struct expr *e, struct slice name, struct syntax_span span, struct expr *out,
                         struct lower_error *error) {
    const struct expr *leaf = style_syntax_style_input(e);
    switch (leaf->kind) {
    case EXPR_TERNARY: {
        struct expr yes, no;
        if (!containment_rewrite(leaf->ternary.yes, name, expr_span(leaf->ternary.yes), &yes, error))
            return false;
        if (!containment_rewrite(leaf->ternary.no, name, expr_span(leaf->ternary.no), &no, error))
            return false;
        *out = (struct expr){.kind = EXPR_TERNARY,
                             .ternary = {.condition = BOX(expr_clone(leaf->ternary.condition)),
                                         .yes = BOX(yes),
                                         .no = BOX(no),
                                         .span = leaf->ternary.span}};
        return true;
    }
    case EXPR_MATCH: {
        struct expr some, none;
        if (!containment_rewrite(leaf->match.some, name, expr_span(leaf->match.some), &some, error))
            return false;
        if (!containment_rewrite(leaf->match.none, name, expr_span(leaf->match.none), &none, error))
            return false;
        *out = (struct expr){.kind = EXPR_MATCH,
                             .match = {.subject = BOX(expr_clone(leaf->match.subject)),
                                       .var = leaf->match.var,
                                       .some = BOX(some),
                                       .none = BOX(none),
                                       .span = leaf->match.span}};
        return true;
    }
    case EXPR_LET: {
        struct expr body;
        if (!containment_rewrite(leaf->let.body, name, expr_span(leaf->let.body), &body, error))
            return false;
        *out = (struct expr){.kind = EXPR_LET,
                             .let = {.name = leaf->let.name,
                                     .value = BOX(expr_clone(leaf->let.value)),
                                     .body = BOX(body),
                                     .span = leaf->let.span}};
        return true;
    }
    default:
        return containment_rewrite_leaf(leaf, name, span, out, error);
    }
}

// containment.rs:126-163
static bool containment_rewrite_leaf(const struct expr *e, struct slice name, struct syntax_span span,
                                     struct expr *out, struct lower_error *error) {
    if (e->kind == EXPR_NONE) {
        *out = (struct expr){.kind = EXPR_NONE, .none = e->none};
        return true;
    }
    if (e->kind == EXPR_BOOL)
        return error_err(
            TEXT("lower-attr-value"),
            format("`{}={}` — a style value is a string (`\"none\"` or `\"auto <n>px\"`), not a bool", name,
                   e->bool_.value),
            span, error);
    struct f64_option number = values_numeric_literal(e);
    if (number.some) {
        if (number.value < 0.0)
            return error_err(TEXT("lower-attr-value"),
                             format("`{}={}`: write `none` or `auto <n>px` with a non-negative pixel length",
                                    name, number.value),
                             span, error);
        return error_err(
            TEXT("lower-attr-value"),
            format("`{}={}`: write `auto {}px` (`auto <n>px`) or `none`; without `auto` a browser forgets a "
                   "row's real height and a reloaded page restores its scroll position wrongly",
                   name, number.value, number.value),
            span, error);
    }
    if (e->kind == EXPR_STR)
        return containment_rewrite_str(e->str.text, e->str.span, name, span, out, error);
    return error_err(TEXT("lower-attr-value"),
                     format("`{}` takes a literal `none` or `auto <n>px` (or a choice of literals); "
                            "non-literal expressions are not supported",
                            name),
                     span, error);
}

// containment.rs:165-267
static bool containment_rewrite_str(struct slice raw, struct syntax_span expr_span, struct slice name,
                                    struct syntax_span span, struct expr *out, struct lower_error *error) {
    struct slice trimmed = slice_trim_of(raw, TEXT("\t\n\f\r "));
    if (!trimmed.length)
        return error_err(
            TEXT("lower-attr-value"),
            format("`{}=\"{}\"` is empty: expected `none` or `auto <n>px` (for example `\"auto 36px\"`)",
                   name, raw),
            span, error);
    if (slice_equal_ignore_case(trimmed, TEXT("unset"))) {
        *out = (struct expr){.kind = EXPR_STR, .str = {TEXT("unset"), expr_span}};
        return true;
    }
    if (containment_is_css_wide_refused(trimmed))
        return error_err(TEXT("lower-attr-value"),
                         format("`{}=\"{}\"`: `{}` does not take CSS-wide keywords like `{}` here; write "
                                "`none` or `auto <n>px`",
                                name, raw, name, trimmed),
                         span, error);
    if (slice_equal_ignore_case(trimmed, TEXT("none"))) {
        *out = (struct expr){.kind = EXPR_STR, .str = {TEXT("auto"), expr_span}};
        return true;
    }
    if (slice_equal_ignore_case(trimmed, TEXT("auto")))
        return error_err(TEXT("lower-attr-value"),
                         format("`{}=\"{}\"`: write `auto <n>px` (for example `\"auto 36px\"`) or `none`; "
                                "`auto` alone needs a pixel fallback height",
                                name, raw),
                         span, error);
    struct slice_option after_auto = containment_strip_auto_prefix(trimmed);
    if (after_auto.some) {
        struct slice rest = after_auto.value;
        if (!rest.length || slice_equal_ignore_case(rest, TEXT("auto"))
            || slice_equal_ignore_case(rest, TEXT("none")) || slice_equal_ignore_case(rest, TEXT("unset"))
            || containment_is_css_wide_refused(rest))
            return error_err(TEXT("lower-attr-value"),
                             format("`{}=\"{}\"`: expected a non-negative pixel length after `auto` (`auto "
                                    "<n>px`, for example `\"auto 36px\"`), or `none`",
                                    name, raw),
                             span, error);
        if (containment_has_top_level_whitespace(rest))
            return error_err(
                TEXT("lower-attr-value"),
                format(
                    "`{}=\"{}\"`: write one value, `none` or `auto <n>px`; no two-value spelling is admitted",
                    name, raw),
                span, error);
        struct slice wire_px, why;
        if (containment_parse_px_length(rest, &wire_px, &why)) {
            *out = (struct expr){.kind = EXPR_STR, .str = {wire_px, expr_span}};
            return true;
        }
        return error_err(TEXT("lower-attr-value"), format("`{}=\"{}\"`: {}", name, raw, why), span, error);
    }
    if (containment_has_top_level_whitespace(trimmed))
        return error_err(
            TEXT("lower-attr-value"),
            format("`{}=\"{}\"`: write one value, `none` or `auto <n>px`; no two-value spelling is admitted",
                   name, raw),
            span, error);
    struct slice unused, unused_error;
    if (containment_parse_px_length(trimmed, &unused, &unused_error))
        return error_err(
            TEXT("lower-attr-value"),
            format("`{}=\"{}\"`: write `auto {}` (`auto <n>px`) or `none`; without `auto` a browser forgets "
                   "a row's real height and a reloaded page restores its scroll position wrongly",
                   name, raw, trimmed),
            span, error);
    if (containment_is_other_length(trimmed))
        return error_err(TEXT("lower-attr-value"),
                         format("`{}=\"{}\"`: write `auto <n>px` or `none`; without `auto` a browser forgets "
                                "a row's real height and a reloaded page restores its scroll position "
                                "wrongly, and only pixel lengths are admitted",
                                name, raw),
                         span, error);
    return error_err(
        TEXT("lower-attr-value"),
        format(
            "`{}=\"{}\"` is not a valid `{}`: expected `none` or `auto <n>px` (for example `\"auto 36px\"`)",
            name, raw, name),
        span, error);
}

// containment.rs:269-280
static struct slice_option containment_strip_auto_prefix(struct slice s) {
    if (s.length >= 4 && slice_equal_ignore_case(slice_to(s, 4), TEXT("auto")) && s.length > 4
        && is_ascii_space((unsigned char)s.at[4]))
        return (struct slice_option){true, slice_trim_of(slice_from(s, 4), TEXT("\t\n\f\r "))};
    return (struct slice_option){};
}

// containment.rs:282-293
static bool containment_has_top_level_whitespace(struct slice s) {
    uint32_t depth = 0;
    for (uint32_t i = 0; i < s.length; i++) {
        unsigned char b = s.at[i];
        if (b == '(') {
            depth++;
        } else if (b == ')') {
            depth = depth > 0 ? depth - 1 : 0;
        } else if (depth == 0 && is_ascii_space(b)) {
            return true;
        }
    }
    return false;
}

// containment.rs:297-325
// Admit only `<number>px` (non-negative, finite) so font-relative and other units are never
// silently resolved to fixed pixels by the dimension codec.
static bool containment_parse_px_length(struct slice text, struct slice *out, struct slice *error) {
    struct slice lower = slice_ascii_lower(text);
    struct slice num;
    if (slice_strip_suffix(lower, TEXT("px"), &num) && intersect_css_number(num)) {
        double n;
        if (slice_f64(num, &n) && isfinite(n) && isfinite((float)n)) {
            if (n < 0.0) {
                *error = TEXT("fallback height must be non-negative; write `auto <n>px` or `none`");
                return false;
            }
            env_link();
            struct style_props probe = {};
            struct style_value value = {.kind = STYLE_VALUE_TEXT, .text = lower};
            struct style_value_error refusal = {};
            if (style_props_set_dynamic(&probe, GENERATED_STYLE_ID_CONTAIN_INTRINSIC_HEIGHT, &value,
                                        &refusal)) {
                *out = lower;
                return true;
            }
        }
    }
    *error =
        TEXT("fallback height takes pixels only; write `auto <n>px` (for example `\"auto 36px\"`) or `none`");
    return false;
}

// containment.rs:327-333
static bool containment_is_other_length(struct slice text) {
    env_link();
    struct style_props probe = {};
    struct style_value value = {.kind = STYLE_VALUE_TEXT, .text = text};
    struct style_value_error refusal = {};
    return style_props_set_dynamic(&probe, GENERATED_STYLE_ID_COLUMN_WIDTH, &value, &refusal);
}
