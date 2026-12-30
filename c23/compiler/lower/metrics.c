// contract/lower/src/metrics.rs
#include "lower.h"

// metrics.rs:15-22
struct slice metrics_grouped(struct slice name) {
    struct slice written = format("-exact-grouped-{}", name);
    if (!metrics_named(written))
        panic(format("{} is no metric of the schema", written));
    return written;
}

// metrics.rs:27-33
bool metrics_names(const struct expr *e) {
    switch (e->kind) {
    case EXPR_STR:
        return metrics_sheet(e->str.text).some;
    case EXPR_TERNARY:
        return metrics_names(e->ternary.yes) || metrics_names(e->ternary.no);
    default:
        return false;
    }
}

// metrics.rs:37-46
bool metrics_refuse_authored(const struct ast_attr *a, const struct expr *value, struct syntax_span span,
                             struct lower_error *error) {
    if (value->kind == EXPR_STR && a->written && metrics_sheet(value->str.text).some)
        return error_err(
            TEXT("lower-attr-value"),
            format("`{}=\"{}\"`: `{}` is a metric of the platform's own look, which the compiler "
                   "writes and an author does not; write the value you mean (a number, a text "
                   "style such as `-exact-body`, a colour role)",
                   a->name, value->str.text, value->str.text),
            span, error);
    return true;
}
