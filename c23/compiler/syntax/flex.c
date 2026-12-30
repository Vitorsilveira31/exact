// contract/syntax/src/flex.rs
#include "syntax.h"

static const struct slice FLEX_LONGHANDS_1[] = {TEXT("flex-grow"), TEXT("flex-shrink"), TEXT("flex-basis")};
const struct slice_list FLEX_LONGHANDS = {(void *)FLEX_LONGHANDS_1, 3, 0};

struct flex_parts {
    double grow, shrink;
    struct slice basis;
};

static struct f64_option flex_number(struct slice word) {
    struct f64_option number = num_css_f64(word);
    return number.some && number.value >= 0.0 ? number : (struct f64_option){};
}

// The parts of a `flex` text that names factors and a basis rather than a keyword.
static bool flex_factors(struct slice text, struct syntax_span span, struct flex_parts *parts,
                         struct syntax_span *error) {
    struct slice_list words = {};
    int32_t depth = 0;
    uint32_t start = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        if (text.at[i] == '(')
            depth++;
        if (text.at[i] == ')')
            depth--;
        if (is_ascii_space(text.at[i]) && depth == 0) {
            if (i > start)
                PUSH(&words, slice_range(text, start, i));
            start = i + 1;
        }
    }
    if (text.length > start)
        PUSH(&words, slice_from(text, start));

    struct f64_list factors = {};
    struct size_list factor_positions = {};
    struct slice_option basis = {};
    for (uint32_t position = 0; position < words.count; position++) {
        struct f64_option number = flex_number(words.at[position]);
        if (number.some) {
            PUSH(&factors, number.value);
            PUSH(&factor_positions, position);
        } else if (basis.some) {
            *error = span;
            return false;
        } else {
            basis = (struct slice_option){true, words.at[position]};
        }
    }
    // A third unitless zero is a zero length, not a factor.
    if (factors.count == 3 && factors.at[2] == 0.0 && !basis.some) {
        POP(&factors);
        POP(&factor_positions);
        basis = (struct slice_option){true, TEXT("0px")};
    }
    if (factors.count > 2 || (factors.count == 0 && !basis.some) || depth != 0
        || (factor_positions.count == 2 && factor_positions.at[1] != factor_positions.at[0] + 1)) {
        *error = span;
        return false;
    }
    parts->grow = factors.count ? factors.at[0] : 1.0;
    parts->shrink = factors.count > 1 ? factors.at[1] : 1.0;
    parts->basis = basis.some ? basis.value : TEXT("0%");
    return true;
}

static bool flex_parse(struct slice text, struct syntax_span span, struct flex_parts *parts,
                       struct syntax_span *error) {
    struct slice word = slice_trim(text);
    if (slice_equal_ignore_case(word, TEXT("none")))
        *parts = (struct flex_parts){0.0, 0.0, TEXT("auto")};
    else if (slice_equal_ignore_case(word, TEXT("auto")))
        *parts = (struct flex_parts){1.0, 1.0, TEXT("auto")};
    else if (slice_equal_ignore_case(word, TEXT("initial")) || slice_equal_ignore_case(word, TEXT("unset")))
        *parts = (struct flex_parts){0.0, 1.0, TEXT("auto")};
    else
        return flex_factors(word, span, parts, error);
    return true;
}

// Replaces `*place` by its longhand `index`.
static bool flex_longhand_in(struct expr *place, size_t index, struct syntax_span *error) {
    struct expr longhand = {};
    TRY(flex_component(place, index, &longhand, error));
    *place = longhand;
    return true;
}

// flex.rs:13-98
bool flex_component(const struct expr *value, size_t index, struct expr *out, struct syntax_span *error) {
    // An enum argument constrains its call, not the longhand.
    while (value->kind == EXPR_TYPED && value->typed.type.kind == TYPE_EXPR_ENUM)
        value = value->typed.value;
    struct expr result = expr_clone(value);
    switch (result.kind) {
    case EXPR_NONE:
        break;
    case EXPR_TERNARY:
        TRY(flex_longhand_in(result.ternary.yes, index, error));
        TRY(flex_longhand_in(result.ternary.no, index, error));
        break;
    case EXPR_MATCH:
        TRY(flex_longhand_in(result.match.some, index, error));
        TRY(flex_longhand_in(result.match.none, index, error));
        break;
    case EXPR_LET:
        TRY(flex_longhand_in(result.let.body, index, error));
        break;
    case EXPR_STR: {
        struct syntax_span span = result.str.span;
        struct flex_parts parts = {};
        TRY(flex_parse(result.str.text, span, &parts, error));
        if (index == 0)
            result = (struct expr){EXPR_NUMBER, .number = {parts.grow, span}};
        else if (index == 1)
            result = (struct expr){EXPR_NUMBER, .number = {parts.shrink, span}};
        else
            result = (struct expr){EXPR_STR, .str = {parts.basis, span}};
        break;
    }
    default:
        if (index == 1)
            result = (struct expr){EXPR_NUMBER, .number = {1.0, expr_span(value)}};
        else if (index == 2)
            result = (struct expr){EXPR_STR, .str = {TEXT("0%"), expr_span(value)}};
        break;
    }
    *out = result;
    return true;
}
