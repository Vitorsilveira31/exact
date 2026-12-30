// contract/lower/src/fields.rs
#include "lower.h"

static const struct slice FIELDS_TYPES_1[] = {
    TEXT("text"), TEXT("email"), TEXT("password"), TEXT("search"), TEXT("tel"), TEXT("url"), TEXT("number"),
};
const struct slice_list FIELDS_TYPES = {(void *)FIELDS_TYPES_1, 7, 0};

static bool fields_always_none(const struct expr *value);

// The last attribute named `name`, as `rev().find` gives it.
static const struct ast_attr *fields_last_attr(struct ast_attr_list attrs, struct slice name) {
    for (uint32_t i = attrs.count; i-- > 0;)
        if (slice_equal(attrs.at[i].name, name))
            return &attrs.at[i];
    return nullptr;
}

static int style_id_order(const void *a, const void *b) {
    enum generated_style_id x = *(const enum generated_style_id *)a;
    enum generated_style_id y = *(const enum generated_style_id *)b;
    return (x > y) - (x < y);
}

static bool style_ids_have(struct generated_style_id_list list, enum generated_style_id id) {
    EACH (row, list)
        if (*row == id)
            return true;
    return false;
}

// The first attribute that writes `row`, or the element's span when none does.
static struct syntax_span fields_row_span(struct ast_attr_list attrs, enum generated_style_id row,
                                          struct syntax_span span) {
    EACH (a, attrs) {
        struct attr_target_option target = tags_attr(a->name);
        if (!target.some)
            continue;
        bool writes = false;
        if (target.value.kind == ATTR_TARGET_STYLES)
            writes = style_ids_have(target.value.styles, row);
        else if (target.value.kind == ATTR_TARGET_SHORTHAND)
            writes = style_ids_have(shorthands_rows(a->name), row);
        if (writes)
            return a->span;
    }
    return span;
}

// fields.rs:25-32
bool fields_typed(const struct expr *value) {
    switch (value->kind) {
    case EXPR_STR:
        EACH (type, FIELDS_TYPES)
            if (slice_equal_ignore_case(value->str.text, *type))
                return true;
        return false;
    case EXPR_TERNARY:
        return fields_typed(value->ternary.yes) && fields_typed(value->ternary.no);
    case EXPR_LET:
        return fields_typed(value->let.body);
    default:
        return false;
    }
}

// fields.rs:35-44
bool fields_field(struct slice tag, struct ast_attr_list attrs) {
    if (slice_is(tag, "textarea")) {
        const struct ast_attr *markup = fields_last_attr(attrs, TEXT("markup"));
        return !markup || (markup->value.kind == EXPR_STR && slice_is(markup->value.str.text, "none"));
    }
    if (slice_is(tag, "input")) {
        const struct ast_attr *type = fields_last_attr(attrs, TEXT("type"));
        return !type || fields_typed(&type->value);
    }
    return false;
}

// fields.rs:46-58
static bool fields_always_none(const struct expr *value) {
    switch (value->kind) {
    case EXPR_STR:
        return slice_is(value->str.text, "none");
    case EXPR_TERNARY:
        return fields_always_none(value->ternary.yes) && fields_always_none(value->ternary.no);
    case EXPR_MATCH:
        return fields_always_none(value->match.some) && fields_always_none(value->match.none);
    case EXPR_LET:
        return fields_always_none(value->let.body);
    case EXPR_TYPED:
        return fields_always_none(value->typed.value);
    default:
        return false;
    }
}

// fields.rs:62-68
struct slice_option fields_placeholder_refusal(struct slice name, struct slice tag,
                                               struct slice_option control) {
    bool field = (control.some && slice_is(control.value, "field")) || slice_is(tag, "textarea");
    if (!slice_starts(name, TEXT("::placeholder ")) || field)
        return (struct slice_option){};
    struct slice what = control.some && slice_is(tag, "input")
                            ? format("an `input` of type `{}`", control.value)
                            : format("`{}`", tag);
    return (struct slice_option){true,
                                 format("`::placeholder` colours a text field's placeholder (an `input` of a "
                                        "text type, a `textarea`); {} has none",
                                        what)};
}

// fields.rs:72-87
struct slice_option fields_placeholder_hint(struct slice name) {
    struct slice property = {};
    if (slice_strip_prefix(name, TEXT("::placeholder "), &property))
        return (struct slice_option){
            true, format("; `::placeholder` admits only `color` for now, not `{}`", property)};
    if (!slice_in(name, "placeholder-color", "-exact-placeholder-color", "placeholderColor",
                  "placeholderTextColor"))
        return (struct slice_option){};
    return (struct slice_option){
        true, format("; a placeholder's colour is {}",
                     TEXT("`::placeholder` on its own line "
                          "under the field (or in a `style`), then `color=\"#6b7280\"` indented "
                          "beneath it, CSS's `::placeholder { color }`"))};
}

// fields.rs:90-113
bool fields_disables(enum generated_style_id id) {
    switch (id) {
    case GENERATED_STYLE_ID_BACKGROUND_COLOR:
    case GENERATED_STYLE_ID_BACKGROUND_IMAGE:
    case GENERATED_STYLE_ID_BORDER_WIDTH_TOP:
    case GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT:
    case GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_WIDTH_LEFT:
    case GENERATED_STYLE_ID_BORDER_STYLE_TOP:
    case GENERATED_STYLE_ID_BORDER_STYLE_RIGHT:
    case GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_STYLE_LEFT:
    case GENERATED_STYLE_ID_BORDER_COLOR_TOP:
    case GENERATED_STYLE_ID_BORDER_COLOR_RIGHT:
    case GENERATED_STYLE_ID_BORDER_COLOR_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_COLOR_LEFT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT:
        return true;
    default:
        return false;
    }
}

// fields.rs:120-131
const struct ast_attr *fields_textfield_elsewhere(struct ast_attr_list attrs) {
    const struct ast_attr *appearance = fields_last_attr(attrs, TEXT("appearance"));
    if (!appearance)
        return nullptr;
    const struct expr *value = &appearance->value;
    bool textfield =
        (value->kind == EXPR_STR && slice_is(value->str.text, "textfield"))
        || (value->kind == EXPR_TERNARY
            && ((value->ternary.yes->kind == EXPR_STR && slice_is(value->ternary.yes->str.text, "textfield"))
                || (value->ternary.no->kind == EXPR_STR
                    && slice_is(value->ternary.no->str.text, "textfield"))));
    return textfield ? appearance : nullptr;
}

// fields.rs:138-196
bool lower_lowerer_field_appearance(struct lower_lowerer *self, struct slice tag, struct ast_attr_list attrs,
                                    struct syntax_span span, struct bindings_row_list *bindings, bool *out,
                                    struct lower_error *error) {
    const struct ast_attr *appearance = fields_last_attr(attrs, TEXT("appearance"));
    bool native = fields_field(tag, attrs);
    struct slice_option explicit = {};
    if (native && appearance) {
        if (appearance->value.kind == EXPR_STR
            && slice_in(appearance->value.str.text, "auto", "none", "textfield"))
            explicit = (struct slice_option){true, appearance->value.str.text};
        else
            return error_err(
                TEXT("lower-appearance"),
                TEXT("a text field's `appearance` is a literal: `\"auto\"` (the platform's own field), "
                     "`\"textfield\"` (the same, without a number field's stepper) or `\"none\"` (the "
                     "bare box). To switch between them, write `if` with two fields"),
                appearance->span, error);
    }
    struct generated_style_id_list rows = {};
    EACH (b, *bindings) {
        if (b->kind != BINDING_KIND_STYLE)
            continue;
        struct generated_style_id_option id = generated_style_id_from_bit(b->id);
        if (id.some && fields_disables(id.value))
            PUSH(&rows, id.value);
    }
    SORT(&rows, style_id_order);
    DEDUP(&rows, style_id_order);
    if (explicit.some && (slice_is(explicit.value, "auto") || slice_is(explicit.value, "textfield"))) {
        EACH (row, rows) {
            struct slice name = vocab_style_longhand(*row).value;
            PUSH(&self->errors,
                 ((struct lower_error){
                     TEXT("lower-appearance"),
                     format("`{}`: a native field draws its own background, border and corners; to "
                            "draw your own, write `appearance=\"none\"`",
                            name),
                     fields_row_span(attrs, *row, span)}));
        }
    }
    // A non-native field's authored `none`, in every branch, already supplies its appearance. An implied row after
    // it would replace the author's bit (LLP 1115.000 D2).
    bool said = !native && appearance && appearance->written && fields_always_none(&appearance->value);
    if ((!native && !said) || (native && !explicit.some && rows.count)) {
        struct plan_code none = lower_lowerer_fixed(self, true, TEXT("none"));
        PUSH(bindings, lower_style_row(GENERATED_STYLE_ID_APPEARANCE, none, IMPLIED));
    }
    *out =
        native && !(explicit.some && slice_is(explicit.value, "none")) && (explicit.some || rows.count == 0);
    return true;
}
