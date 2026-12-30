// contract/lower/src/images.rs
#include "lower.h"

// images.rs:9-21
struct generated_prop_id_option images_hint(struct slice name) {
    EACH (hint, IMAGE_HINTS) {
        if (slice_equal(hint->first, name)) {
            enum generated_prop_id prop = generated_prop_id_from_wire(hint->second).value;
            if (!generated_prop_id_image_hint(prop).some)
                return (struct generated_prop_id_option){};
            return (struct generated_prop_id_option){true, prop};
        }
    }
    return (struct generated_prop_id_option){};
}

// A literal percentage, or one a choice may take.
static bool images_percent(const struct expr *e) {
    switch (e->kind) {
    case EXPR_STR:
        return slice_contains(e->str.text, TEXT("%"));
    case EXPR_TERNARY:
        return images_percent(e->ternary.yes) || images_percent(e->ternary.no);
    case EXPR_MATCH:
        return images_percent(e->match.some) || images_percent(e->match.none);
    case EXPR_LET:
        return images_percent(e->let.body);
    default:
        return false;
    }
}

// images.rs:25-49
bool images_check_box_in_text(struct ast_attr_list expanded, struct lower_error *error) {
    EACH (a, expanded) {
        if (slice_in(a->name, "min-width", "max-width", "min-height", "max-height")
            || (slice_in(a->name, "width", "height") && images_percent(&a->value))) {
            return error_err(
                TEXT("lower-attr-value"),
                format("`{}` on an `image` in a paragraph's text: its box takes a length `width` and "
                       "`height`, no percentage and no min or max size",
                       a->name),
                a->span, error);
        }
    }
    return true;
}

// images.rs:51-70
bool images_check_tag(struct slice tag, struct ast_attr_list attrs, struct lower_error *error) {
    if (!slice_is(tag, "image")) {
        EACH (a, attrs) {
            if (images_hint(a->name).some || slice_is(a->name, "-exact-safe-area-extend")) {
                return error_err(TEXT("lower-attr-tag"),
                                 format("`{}` belongs to `image`; put the attribute on an image", a->name),
                                 a->span, error);
            }
        }
    }
    return true;
}

// The literal values a value is, through `?:`, `match` and `let`, each one of the allowed texts.
static bool images_valid(const struct expr *e, struct slice_list allowed) {
    switch (e->kind) {
    case EXPR_STR:
        EACH (v, allowed) {
            if (slice_equal_ignore_case(e->str.text, *v))
                return true;
        }
        return false;
    case EXPR_TERNARY:
        return images_valid(e->ternary.yes, allowed) && images_valid(e->ternary.no, allowed);
    case EXPR_MATCH:
        return images_valid(e->match.some, allowed) && images_valid(e->match.none, allowed);
    case EXPR_TYPED:
        return images_valid(e->typed.value, allowed);
    case EXPR_LET:
        return images_valid(e->let.body, allowed);
    default:
        return false;
    }
}

// images.rs:72-103
bool images_check_value(enum generated_prop_id prop, struct slice_list allowed, const struct expr *value,
                        struct syntax_span span, struct lower_error *error) {
    if (!images_valid(value, allowed)) {
        return error_err(TEXT("lower-attr-value"),
                         format("`{}` takes {}; author one of these image hints or a choice of them",
                                generated_prop_id_name(prop), slice_join(allowed, TEXT(", "))),
                         span, error);
    }
    return true;
}
