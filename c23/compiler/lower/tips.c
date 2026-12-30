// contract/lower/src/tips.rs
#include "lower.h"

static const struct slice PARTS_1[] = {TEXT("tipMessage"), TEXT("tipImage"), TEXT("tipDone")};
const struct slice_list PARTS = {(void *)PARTS_1, 3, 0};

// The first attribute named `name`, or null.
static const struct ast_attr *tips_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return a;
    return nullptr;
}

// tips.rs:11-48
bool tips_check(struct lower_cx *cx, struct ast_attr_list attrs, struct syntax_span span,
                struct lower_error *error) {
    const struct ast_attr *tip = tips_attr(attrs, TEXT("tip"));
    if (!tip) {
        EACH (a, attrs)
            if (slice_list_has(PARTS, a->name))
                return error_err(TEXT("lower-tip-parts"),
                                 format("`{}` belongs beside a `tip`, the tip's title", a->name), a->span,
                                 error);
        return true;
    }
    if (!tips_attr(attrs, TEXT("id")))
        return error_err(
            TEXT("lower-tip-id"),
            TEXT("a tip needs its element's `id`: the platform remembers by it whether the person has seen "
                 "or done the tip, across launches and whatever the title's language"),
            tip ? tip->span : span, error);
    const struct ast_attr *image = tips_attr(attrs, TEXT("tipImage"));
    if (image) {
        EACH (source, symbols_literals(&image->value))
            if (source->length && !slice_starts(*source, TEXT("symbol:")))
                return error_err(
                    TEXT("lower-tip-image"),
                    format("`tipImage` takes a symbol, `symbol:<role>` or `symbol:sf/<name>`; given `{}`",
                           *source),
                    image->span, error);
        struct expr_option roles = symbols_roles(cx, &image->value);
        const struct expr *checked = roles.some ? &roles.value : &image->value;
        if (!symbols_check(cx, checked, image->span, error))
            return false;
    }
    return true;
}
