// contract/lower/src/controls/text_axis.rs
#include "../lower.h"

// The last attribute with this name.
static const struct ast_attr *text_axis_last(struct ast_attr_list attrs, struct slice name) {
    EACH_BACK (a, attrs) {
        if (slice_equal(a->name, name))
            return a;
    }
    return nullptr;
}

// Whether the attribute's value is the literal `word`.
static bool text_axis_says(const struct ast_attr *a, struct slice word) {
    return a->value.kind == EXPR_STR && slice_equal(a->value.str.text, word);
}

// Whether the attribute's value is the literal `text`, `url` or `email`, in any ASCII case.
static bool text_axis_plain_type(const struct ast_attr *a) {
    if (a->value.kind != EXPR_STR)
        return false;
    struct slice v = a->value.str.text;
    return slice_equal_ignore_case(v, TEXT("text")) || slice_equal_ignore_case(v, TEXT("url"))
           || slice_equal_ignore_case(v, TEXT("email"));
}

// text_axis.rs:7-38
bool text_axis_vertical(struct slice tag, struct ast_attr_list attrs, struct lower_error *error) {
    const struct ast_attr *axis = text_axis_last(attrs, TEXT("-exact-text-axis"));
    if (!axis)
        return true;
    const struct ast_attr *type = text_axis_last(attrs, TEXT("type"));
    const struct ast_attr *field_sizing = text_axis_last(attrs, TEXT("field-sizing"));
    struct slice id, message;
    if (!slice_is(tag, "input")) {
        id = TEXT("lower-attr-tag");
        message = TEXT("`-exact-text-axis` belongs to an `input`. A `textarea` wraps its lines without it");
    } else if (!text_axis_says(axis, TEXT("vertical"))) {
        id = TEXT("lower-attr-value");
        message = TEXT("`-exact-text-axis` takes the literal \"vertical\"");
    } else if (type && !text_axis_plain_type(type)) {
        id = TEXT("lower-attr-tag");
        message =
            TEXT("`-exact-text-axis` belongs to an `input` with the literal `type` \"text\", \"url\" or "
                 "\"email\", or none");
    } else if (!field_sizing || !text_axis_says(field_sizing, TEXT("content"))) {
        id = TEXT("lower-attr-value");
        message =
            TEXT("`-exact-text-axis=\"vertical\"` needs the literal `field-sizing=\"content\"`, which gives "
                 "the field the height of its lines. Limit it with `max-height`");
    } else {
        return true;
    }
    return error_err(id, message, axis->span, error);
}
