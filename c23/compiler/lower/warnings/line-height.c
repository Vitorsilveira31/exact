// contract/lower/src/warnings/line_height.rs
#include "../lower.h"

// line_height.rs:14-39
void line_height_multiplier(struct ast_attr_list attrs, struct lower_error_list *out) {
    EACH (a, attrs) {
        if (!slice_is(a->name, "line-height"))
            continue;
        struct expr_ref_list stack = {};
        PUSH(&stack, &a->value);
        const struct expr **top;
        while ((top = POP(&stack))) {
            const struct expr *value = *top;
            double n;
            switch (value->kind) {
            case EXPR_NUMBER:
                n = value->number.value;
                break;
            case EXPR_TERNARY:
                PUSH(&stack, value->ternary.no);
                PUSH(&stack, value->ternary.yes);
                continue;
            case EXPR_MATCH:
                PUSH(&stack, value->match.none);
                PUSH(&stack, value->match.some);
                continue;
            default:
                continue;
            }
            if (n >= IMPLAUSIBLE && isfinite(n)) {
                struct lower_error error = {
                    .id = TEXT("lower-line-height-multiplier"),
                    .message =
                        format("`line-height={}` is {} times the font size: a unitless line-height is a "
                               "multiplier, as in CSS; for {} points write `line-height=\"{}px\"`",
                               n, n, n, n),
                    .span = expr_span(value),
                };
                PUSH(out, error);
            }
        }
    }
}
