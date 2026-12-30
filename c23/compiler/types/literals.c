// contract/types/src/literals.rs
#include "types.h"

// The value of a bound written as text, 0 when it does not parse.
static double literals_bound(struct slice text) {
    double value = 0.0;
    return slice_f64(text, &value) ? value : 0.0;
}

// Whether the call's argument 2 is the string literal `style`.
static bool literals_style(struct expr_list args, const char *style) {
    return args.count > 1 && args.at[1].kind == EXPR_STR && slice_is(args.at[1].str.text, style);
}

// literals.rs:11-39
bool literals_literal_argument(struct slice name, size_t i, struct slice spec, const struct expr *arg,
                               struct type_error *error) {
    struct slice_list choices = slice_split(spec, TEXT(" | "));
    struct slice written = TEXT("an expression");
    if (arg->kind == EXPR_STR) {
        struct slice quoted = format("\"{}\"", arg->str.text);
        if (slice_list_has(choices, quoted))
            return true;
        written = format("`{}`", quoted);
    }
    struct slice_list shown = {};
    EACH (choice, choices)
        PUSH(&shown, format("`{}`", *choice));
    return sink_err(TEXT("type-format-style"),
                    format("{} is one of {}, written as a string literal; given {}", idioms_argument(name, i),
                           slice_join(shown, TEXT(", ")), written),
                    expr_span(arg), error);
}

// literals.rs:45-76
bool literals_digits_argument(struct slice name, size_t i, struct slice_slice_pair arg2,
                              const struct expr *arg, struct type_error *error) {
    struct slice written = TEXT("an expression");
    if (arg->kind == EXPR_NUMBER) {
        double v = arg->number.value;
        if (v - trunc(v) == 0.0 && literals_bound(arg2.first) <= v && v <= literals_bound(arg2.second))
            return true;
        written = format("`{}`", v);
    } else if (arg->kind == EXPR_UNARY && arg->unary.op == UN_OP_NEG
               && arg->unary.operand->kind == EXPR_NUMBER) {
        written = format("`-{}`", arg->unary.operand->number.value);
    }
    return sink_err(TEXT("type-literal-digits"),
                    format("{} is a whole number from {} to {}, written as a number literal; given {}",
                           idioms_argument(name, i), arg2.first, arg2.second, written),
                    expr_span(arg), error);
}

// literals.rs:79-88
struct f64_option literals_number_literal(const struct expr *e) {
    if (e->kind == EXPR_NUMBER)
        return (struct f64_option){true, e->number.value};
    if (e->kind == EXPR_UNARY && e->unary.op == UN_OP_NEG && e->unary.operand->kind == EXPR_NUMBER)
        return (struct f64_option){true, -e->unary.operand->number.value};
    return (struct f64_option){};
}

// literals.rs:91-103
bool literals_whole_count(struct slice name, size_t i, const struct expr *arg, struct type_error *error) {
    struct f64_option count = literals_number_literal(arg);
    if (count.some && count.value - trunc(count.value) != 0.0)
        return sink_err(TEXT("type-argument"),
                        format("{} is a count, so it is a whole number; given `{}`", idioms_argument(name, i),
                               count.value),
                        expr_span(arg), error);
    return true;
}

// literals.rs:109-143
bool literals_currency_code(struct expr_list args, struct syntax_span span, struct type_error *error) {
    if (literals_style(args, "file") && args.count > 2)
        return sink_err(
            TEXT("type-format-style"),
            TEXT("`formatNumber(bytes, \"file\")` takes no argument 3: the unit decides the fraction "
                 "digits, as in `999 KB`, `1.5 MB` and `1.23 GB`"),
            expr_span(&args.at[2]), error);
    if (args.count > 2 && args.at[2].kind == EXPR_NUMBER) {
        if (literals_style(args, "decimal") || literals_style(args, "percent"))
            return true;
        return sink_err(
            TEXT("type-format-style"),
            TEXT("argument 3 of `formatNumber` is a fraction digit count only with `\"decimal\"` or "
                 "`\"percent\"`. Use `formatNumber(n, \"compact\")` or pass an ISO 4217 code with "
                 "`\"currency\"`."),
            expr_span(&args.at[2]), error);
    }
    bool currency = literals_style(args, "currency");
    if (currency && args.count <= 2)
        return sink_err(
            TEXT("type-format-style"),
            TEXT("`formatNumber(n, \"currency\", code)` names its currency: an ISO 4217 code written as a "
                 "string literal, as in `formatNumber(total, \"currency\", \"USD\")`"),
            span, error);
    if (!currency && args.count > 2)
        return sink_err(
            TEXT("type-format-style"),
            TEXT("argument 3 of `formatNumber` is a currency's ISO 4217 code, written only with "
                 "`\"currency\"` (`formatNumber(total, \"currency\", \"USD\")`), or a fraction digit count "
                 "with `\"decimal\"` or `\"percent\"` (`formatNumber(n, \"percent\", 1)`). Omit it with "
                 "`\"compact\"`."),
            expr_span(&args.at[2]), error);
    return true;
}
