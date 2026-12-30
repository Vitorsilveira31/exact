// contract/lower/src/live_time.rs
#include "lower.h"

static bool live_time_has(struct ast_attr_list attrs, const char *name) {
    EACH (a, attrs)
        if (slice_is(a->name, name))
            return true;
    return false;
}

// The numeric literal of the first attribute named `name`, if it has one.
static struct f64_option live_time_literal(struct ast_attr_list attrs, const char *name) {
    EACH (a, attrs)
        if (slice_is(a->name, name))
            return values_numeric_literal(&a->value);
    return (struct f64_option){};
}

// live_time.rs:10-82
bool live_time_check(struct slice tag, struct ast_attr_list attrs, struct syntax_span span,
                     struct lower_error *error) {
    EACH (a, attrs) {
        bool clock = slice_in(a->name, "datetime", "format");
        if ((clock && !slice_is(tag, "time"))
            || (slice_in(a->name, "start", "end") && !slice_is(tag, "progress")))
            return error_err(TEXT("lower-attr-tag"),
                             format("`{}` on `{}` belongs to {}", a->name, tag,
                                    clock ? TEXT("`time`") : TEXT("an interval `progress`")),
                             a->span, error);
        if (slice_is(a->name, "datetime") && a->value.kind == EXPR_STR)
            return error_err(TEXT("lower-time-instant"), INSTANT_REFUSAL, a->span, error);
        if (slice_is(a->name, "format")
            && !(a->value.kind == EXPR_STR && slice_list_has(TIME_FORMATS, a->value.str.text)))
            return error_err(TEXT("lower-time-format"),
                             format("`format` is a named presentation: {}", slice_join(TIME_FORMATS, TEXT(", "))),
                             a->span, error);
    }
    if (slice_is(tag, "time") && !live_time_has(attrs, "datetime"))
        return error_err(TEXT("lower-time-instant"),
                         TEXT("`time` needs `datetime`, an instant in epoch milliseconds"), span, error);
    if (slice_is(tag, "progress") && (live_time_has(attrs, "start") || live_time_has(attrs, "end"))
        && (!live_time_has(attrs, "start") || !live_time_has(attrs, "end") || live_time_has(attrs, "value")
            || live_time_has(attrs, "max")))
        return error_err(TEXT("lower-progress-interval"),
                         TEXT("write `progress start=… end=…` or `progress value=… max=…`"), span, error);
    if (slice_is(tag, "progress")) {
        struct f64_option start = live_time_literal(attrs, "start");
        struct f64_option end = live_time_literal(attrs, "end");
        if (start.some && end.some && end.value <= start.value)
            return error_err(TEXT("lower-progress-interval"),
                             TEXT("write `progress start=… end=…` with `end` after `start`"), span, error);
    }
    return true;
}
