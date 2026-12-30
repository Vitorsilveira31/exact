// contract/lower/src/system_spacing.rs
#include "lower.h"

static bool system_spacing_is_gap(struct slice name);

// system_spacing.rs:7-9
static bool system_spacing_is_gap(struct slice name) {
    return slice_in(name, "gap", "row-gap", "column-gap");
}

// system_spacing.rs:12-15
bool system_spacing_only(const struct expr *value, struct slice_list words) {
    struct slice_syntax_span_pair_list_option all = shorthands_literals(value);
    if (!all.some)
        return false;
    EACH (item, all.value)
        if (!slice_list_has(words, slice_trim(item->first)))
            return false;
    return true;
}

// The last attribute named `name`, or null.
static const struct expr *system_spacing_last(struct ast_attr_list attrs, struct slice name) {
    const struct expr *found = nullptr;
    EACH (attr, attrs)
        if (slice_equal(attr->name, name))
            found = &attr->value;
    return found;
}

// system_spacing.rs:19-57
bool system_spacing_lower(struct slice tag, struct ast_attr_list attrs, struct syntax_span_option *site,
                          struct ast_attr_list_option *out, struct lower_error *error) {
    struct ast_attr_list_option settled = {};
    struct syntax_span_option first = {};
    const struct ast_attr *gap = nullptr;
    for (uint32_t at = 0; at < attrs.count; at++) {
        const struct ast_attr *attr = &attrs.at[at];
        bool padding = slice_starts(attr->name, TEXT("padding"));
        if (!(padding || system_spacing_is_gap(attr->name)))
            continue;
        struct expr value = expr_clone(&attr->value);
        bool settles = false;
        TRY(system_spacing_settle(&value, padding, &settles, error));
        if (settles) {
            if (!settled.some)
                settled = (struct ast_attr_list_option){true, ast_attr_list_clone(attrs)};
            settled.value.at[at].value = value;
            if (!first.some)
                first = (struct syntax_span_option){true, attr->span};
            if (!gap && !padding)
                gap = attr;
        }
    }
    if (site && first.some && !site->some)
        *site = first;
    if (gap) {
        const struct expr *display = system_spacing_last(attrs, TEXT("display"));
        bool flex = display ? system_spacing_only(display, LIST_OF(struct slice_list, TEXT("flex"),
                                                                   TEXT("inline-flex"), TEXT("none")))
                            : slice_in(tag, "column", "row");
        const struct expr *wrap = system_spacing_last(attrs, TEXT("flex-wrap"));
        bool one_line = (!wrap || system_spacing_only(wrap, LIST_OF(struct slice_list, TEXT("nowrap"))))
                        && !system_spacing_last(attrs, TEXT("flex-flow"));
        if (!(flex && one_line))
            return error_err(TEXT("lower-attr-value"),
                             format("`{}=\"{}\"` is the distance between the boxes of one `column` or one "
                                    "`row` that does not wrap. "
                                    "Put the boxes in a `column` or a `row` of their own, or write a number",
                                    gap->name, SPACING_NAME),
                             gap->span, error);
    }
    *out = settled;
    return true;
}

// Whether `text` has the word that asks for the system's distance.
static bool system_spacing_asks(struct slice text) {
    return slice_list_has(slice_split_ascii_whitespace(text), SPACING_NAME);
}

// system_spacing.rs:61-104
bool system_spacing_settle(struct expr *value, bool padding, bool *out, struct lower_error *error) {
    if (value->kind == EXPR_STR && padding && slice_equal(slice_trim(value->str.text), SPACING_NAME)) {
        struct syntax_span span = value->str.span;
        *value = (struct expr){.kind = EXPR_NUMBER, .number = {SPACING_PADDING, span}};
        *out = true;
        return true;
    }
    if (value->kind == EXPR_STR && system_spacing_asks(value->str.text)) {
        struct slice_list sides = {};
        EACH (word, slice_split_ascii_whitespace(value->str.text)) {
            if (padding && slice_equal(*word, SPACING_NAME))
                PUSH(&sides, format("{}px", SPACING_PADDING));
            else
                PUSH(&sides, *word);
        }
        value->str.text = slice_join(sides, TEXT(" "));
        *out = true;
        return true;
    }
    if (value->kind == EXPR_TEMPLATE) {
        EACH (part, value->template.parts) {
            if (part->kind == TEMPLATE_PART_TEXT && system_spacing_asks(part->text)) {
                const char *side = padding ? "padding-block" : "row-gap";
                return error_err(
                    TEXT("lower-attr-value"),
                    format("`{}` cannot stand in a template. Give it an attribute of its own: `{}=\"{}\"`",
                           SPACING_NAME, side, SPACING_NAME),
                    value->template.span, error);
            }
        }
        *out = false;
        return true;
    }
    if (value->kind == EXPR_TERNARY || value->kind == EXPR_MATCH) {
        struct expr *yes = value->kind == EXPR_TERNARY ? value->ternary.yes : value->match.some;
        struct expr *no = value->kind == EXPR_TERNARY ? value->ternary.no : value->match.none;
        bool from_yes = false, from_no = false;
        TRY(system_spacing_settle(yes, padding, &from_yes, error));
        TRY(system_spacing_settle(no, padding, &from_no, error));
        *out = from_yes || from_no;
        return true;
    }
    if (value->kind == EXPR_ENUM_MATCH) {
        bool any = false;
        EACH (arm, value->enum_match.arms) {
            bool one = false;
            TRY(system_spacing_settle(&arm->body, padding, &one, error));
            any |= one;
        }
        *out = any;
        return true;
    }
    if (value->kind == EXPR_LET)
        return system_spacing_settle(value->let.body, padding, out, error);
    if (value->kind == EXPR_TYPED)
        return system_spacing_settle(value->typed.value, padding, out, error);
    *out = false;
    return true;
}
