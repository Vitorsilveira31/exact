// kernel/style/src/style/calc/parse.rs
#include "../../style.h"

#define NOT_A_LENGTH                                                                                         \
    TEXT("calc(), min(), max() and clamp() take px (or rem, in, cm, mm, q, pt, pc, ch, lh) lengths, "        \
         "percentages, env(safe-area-inset-*), env(viewport-segment-* x y), env(titlebar-area-*), "          \
         "var(--exact-safe-area-inset-*), viewport lengths (vw, vh, vmin, vmax, svh, lvh, dvh, …), "         \
         "container lengths (cqw, cqh, cqi, cqb, cqmin, cqmax), numbers and e, pi, infinity and NaN")
#define SYNTAX TEXT("a math function takes arguments separated by commas, inside balanced parentheses")

static bool parse_declaration_value(struct css_parser *p, size_t depth, bool top, struct fail *error);

// The fail of a refusal by its reason.
static bool why_fail(struct slice why, struct fail *error) {
    *error = (struct fail){.kind = FAIL_WHY, .why = why};
    return false;
}

// The text of one token of an `env()` variable: the name as CSS decodes it while `named` is false, an
// index as its number, anything else as written.
static struct slice env_word(const struct css_token *token, bool named) {
    if (token->kind == CSS_IDENT && !named)
        return token->text;
    if (token->kind == CSS_NUMBER && token->is_integer && token->int_value >= 0)
        return format("{}", token->int_value);
    struct builder b = {};
    css_put_token(&b, token);
    return built(&b);
}

// The end of a block read by `inner`. The rest of the block is skipped, and a refusal inside it is the
// refusal of the block (`parse_nested_block(…).map_err(fail)`).
static bool finish_block(struct css_parser *p, struct css_parser *inner, bool ok, struct fail why,
                         struct fail *error) {
    struct css_error failure = {};
    if (!ok)
        failure = css_custom(BOX(why));
    if (css_leave(p, inner, ok, &failure))
        return true;
    *error = parse_fail(failure);
    return false;
}

// parse.rs:759-812
bool parse_env_parts(struct css_parser *p, size_t depth, struct env_term_slice_option_pair *out,
                     struct fail *error) {
    // The variable's name, as CSS decodes it, and its indices, from their
    // tokens: never joined as text and split again, so an escaped space or
    // no-break space stays in the name it belongs to
    struct slice_option name = {};
    struct slice_list indices = {};
    struct css_parser inner = css_until(p, CSS_BEFORE_COMMA);
    struct css_token token;
    struct css_error failure;
    while (css_next(&inner, &token, &failure)) {
        struct slice word = env_word(&token, name.some);
        if (name.some)
            PUSH(&indices, word);
        else
            name = (struct slice_option){true, word};
    }
    if (!css_end_until(p, &inner, true, &failure))
        return why_fail(SYNTAX, error);
    if (!name.some) {
        *error = fail_from_env_refusal(ENV_REFUSAL_UNKNOWN_VARIABLE);
        return false;
    }

    struct title_bar_var_option title_bar = title_bar_var_from_name(name.value);
    struct env_term term;
    if (title_bar.some && !indices.count) {
        term = (struct env_term){.kind = ENV_TERM_TITLE_BAR, .title_bar = title_bar.value};
    } else {
        struct dimension named;
        enum env_refusal refusal;
        if (!env_named(name.value, indices, &named, &refusal)) {
            *error = fail_from_env_refusal(refusal);
            return false;
        }
        switch (named.kind) {
        case DIMENSION_ENV:
            term = (struct env_term){.kind = ENV_TERM_INSET, .inset = named.env.edge};
            break;
        case DIMENSION_SEGMENT:
            term = (struct env_term){
                .kind = ENV_TERM_SEGMENT,
                .segment = {named.segment.first, named.segment.second, named.segment.third}};
            break;
        case DIMENSION_REGION:
            term = (struct env_term){.kind = ENV_TERM_REGION,
                                     .region = {named.region.first, named.region.second}};
            break;
        default:
            return why_fail(NOT_A_LENGTH, error);
        }
    }

    struct slice_option fallback = {};
    struct css_token next;
    if (css_next(p, &next, &failure)) {
        if (next.kind != CSS_COMMA)
            return why_fail(SYNTAX, error);
        size_t start = css_position(p);
        TRY(parse_declaration_value(p, depth, true, error));
        fallback = (struct slice_option){true, slice_trim_of(css_slice_from(p, start), TEXT("\t\n\f\r "))};
    }
    *out = (struct env_term_slice_option_pair){term, fallback};
    return true;
}

// The block of an `env()` function, read by `parse_env_parts` one level deeper.
static bool nested_env(struct css_parser *p, size_t depth, struct fail *error) {
    struct css_parser inner = css_enter(p);
    struct env_term_slice_option_pair unused;
    struct fail why = {};
    bool ok = parse_env_parts(&inner, depth + 1, &unused, &why);
    return finish_block(p, &inner, ok, why, error);
}

// The block of a function or a bracket, read by `parse_declaration_value` one level deeper.
static bool nested_declaration(struct css_parser *p, size_t depth, struct fail *error) {
    struct css_parser inner = css_enter(p);
    struct fail why = {};
    bool ok = parse_declaration_value(&inner, depth + 1, false, &why);
    return finish_block(p, &inner, ok, why, error);
}

// parse.rs:819-862
// Read a `<declaration-value>` to the end of its block (CSS Syntax 3 §7.2): no bad string or URL,
// no closing bracket without its opener, and at the top no `;` or `!`; nested at most `MAX_DEPTH`
// deep, so the work is bounded. Empty is one too. A `rem` or `em` length is refused: a fallback
// is read where no font size is known.
static bool parse_declaration_value(struct css_parser *p, size_t depth, bool top, struct fail *error) {
    struct css_token token;
    struct css_error failure;
    while (css_next_including_whitespace_and_comments(p, &token, &failure)) {
        if (token.kind == CSS_DIMENSION
            && (slice_equal_ignore_case(token.text, TEXT("rem"))
                || slice_equal_ignore_case(token.text, TEXT("em"))))
            return why_fail(RELATIVE_FALLBACK, error);
        if (top && (token.kind == CSS_SEMICOLON || (token.kind == CSS_DELIM && token.delim == '!')))
            return why_fail(SYNTAX, error);
        switch (token.kind) {
        case CSS_BAD_STRING:
        case CSS_BAD_URL:
        case CSS_CLOSE_PARENTHESIS:
        case CSS_CLOSE_SQUARE_BRACKET:
        case CSS_CLOSE_CURLY_BRACKET:
            return why_fail(SYNTAX, error);
        case CSS_FUNCTION:
            if (slice_equal_ignore_case(token.text, TEXT("env"))) {
                // A fallback's own `env()` names a variable too
                if (depth == STYLE_CALC_MAX_DEPTH)
                    return why_fail(SYNTAX, error);
                TRY(nested_env(p, depth, error));
                break;
            }
            [[fallthrough]];
        case CSS_PARENTHESIS_BLOCK:
        case CSS_SQUARE_BRACKET_BLOCK:
        case CSS_CURLY_BRACKET_BLOCK:
            if (depth == STYLE_CALC_MAX_DEPTH)
                return why_fail(SYNTAX, error);
            TRY(nested_declaration(p, depth, error));
            break;
        default:
            break;
        }
    }
    return true;
}

// parse.rs:866-877
bool parse_space(struct css_parser *p) {
    bool white = false;
    for (;;) {
        struct css_state before = css_state(p);
        struct css_token token;
        struct css_error failure;
        if (!css_next_including_whitespace(p, &token, &failure) || token.kind != CSS_WHITE_SPACE) {
            css_reset(p, before);
            return white;
        }
        white = true;
    }
}

// parse.rs:880-886
struct calc_node parse_one_or(struct calc_node_list items,
                              struct calc_node (*many)(void *context, struct calc_node_list), void *context) {
    if (items.count == 1)
        return *POP(&items);
    return many(context, items);
}

// parse.rs:889-891
double parse_number_of(struct slice text) {
    struct f64_size_pair_option number = parse_number(slice_trim_start_of(text, TEXT("\t\n\f\r ")));
    return number.some ? number.value.first : NAN;
}

// The end of the run of ASCII digits that starts at `k`.
static size_t digits_from(struct slice text, size_t k) {
    while (k < text.length && is_ascii_digit(text.at[k]))
        k++;
    return k;
}

// parse.rs:897-925
struct f64_size_pair_option parse_number(struct slice text) {
    size_t sign = (text.length && (text.at[0] == '+' || text.at[0] == '-')) ? 1 : 0;
    size_t end = digits_from(text, sign);
    if (end < text.length && text.at[end] == '.') {
        size_t fraction = digits_from(text, end + 1);
        if (fraction == end + 1)
            return (struct f64_size_pair_option){};
        end = fraction;
    } else if (end == sign) {
        return (struct f64_size_pair_option){};
    }
    if (end < text.length && (text.at[end] == 'e' || text.at[end] == 'E')) {
        size_t at = end + 1;
        if (at < text.length && (text.at[at] == '+' || text.at[at] == '-'))
            at++;
        if (at < text.length && is_ascii_digit(text.at[at]))
            end = digits_from(text, at);
    }
    // A zero as written is the unsigned zero, `-0` too (§10.9.2)
    double n;
    struct parse_float_error failure;
    if (!num_parse_f64(slice_to(text, end), &n, &failure))
        return (struct f64_size_pair_option){};
    n += 0.0;
    n = n < -DBL_MAX ? -DBL_MAX : n > DBL_MAX ? DBL_MAX : n;
    return (struct f64_size_pair_option){.some = true, .value = {n, end}};
}

// parse.rs:931-980
bool parse_nonnegative_row(enum generated_style_id style) {
    switch (style) {
    case GENERATED_STYLE_ID_WIDTH:
    case GENERATED_STYLE_ID_HEIGHT:
    case GENERATED_STYLE_ID_MIN_WIDTH:
    case GENERATED_STYLE_ID_MIN_HEIGHT:
    case GENERATED_STYLE_ID_MAX_WIDTH:
    case GENERATED_STYLE_ID_MAX_HEIGHT:
    case GENERATED_STYLE_ID_FLEX_BASIS:
    case GENERATED_STYLE_ID_COLUMN_WIDTH:
    case GENERATED_STYLE_ID_PADDING_TOP:
    case GENERATED_STYLE_ID_PADDING_RIGHT:
    case GENERATED_STYLE_ID_PADDING_BOTTOM:
    case GENERATED_STYLE_ID_PADDING_LEFT:
    case GENERATED_STYLE_ID_PADDING_INLINE_START:
    case GENERATED_STYLE_ID_PADDING_INLINE_END:
    case GENERATED_STYLE_ID_FLEX_GROW:
    case GENERATED_STYLE_ID_FLEX_SHRINK:
    case GENERATED_STYLE_ID_ROW_GAP:
    case GENERATED_STYLE_ID_COLUMN_GAP:
    case GENERATED_STYLE_ID_COLUMN_RULE_WIDTH:
    case GENERATED_STYLE_ID_OUTLINE_WIDTH:
    case GENERATED_STYLE_ID_BORDER_WIDTH_TOP:
    case GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT:
    case GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_WIDTH_LEFT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT:
    case GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT:
    case GENERATED_STYLE_ID_BORDER_SPACING:
    case GENERATED_STYLE_ID_FONT_SIZE:
    case GENERATED_STYLE_ID_LINE_HEIGHT:
    case GENERATED_STYLE_ID_SHAPE_MARGIN:
    case GENERATED_STYLE_ID_STROKE_WIDTH:
    case GENERATED_STYLE_ID_HIT_SLOP_TOP:
    case GENERATED_STYLE_ID_HIT_SLOP_RIGHT:
    case GENERATED_STYLE_ID_HIT_SLOP_BOTTOM:
    case GENERATED_STYLE_ID_HIT_SLOP_LEFT:
    case GENERATED_STYLE_ID_SCROLL_PADDING_TOP:
    case GENERATED_STYLE_ID_SCROLL_PADDING_RIGHT:
    case GENERATED_STYLE_ID_SCROLL_PADDING_BOTTOM:
    case GENERATED_STYLE_ID_SCROLL_PADDING_LEFT:
    case GENERATED_STYLE_ID_R:
    case GENERATED_STYLE_ID_RX:
    case GENERATED_STYLE_ID_RY:
        return true;
    default:
        return false;
    }
}

// parse.rs:986-1027
bool parse_signed(enum generated_style_id style, struct dimension value, bool math, struct dimension *out,
                  struct style_value_error *error) {
    bool negative = (value.kind == DIMENSION_POINTS && value.points < 0)
                    || (value.kind == DIMENSION_PERCENT && value.percent < 0)
                    || (value.kind == DIMENSION_VIEWPORT && value.viewport.value < 0);
    if (!negative && !math && value.kind == DIMENSION_COMPARE) {
        const struct calc_node *node = calc_comparison_node(&value.compare);
        negative = node && node->kind == CALC_NODE_VALUE && node->value.unit.kind == CALC_UNIT_CONTAINER
                   && node->value.value < 0;
    }
    if (negative && math && parse_nonnegative_row(style)) {
        if (value.kind == DIMENSION_PERCENT)
            *out = (struct dimension){.kind = DIMENSION_PERCENT, .percent = 0};
        else if (value.kind == DIMENSION_VIEWPORT)
            *out = (struct dimension){.kind = DIMENSION_VIEWPORT, .viewport = {value.viewport.unit, 0}};
        else
            *out = (struct dimension){.kind = DIMENSION_POINTS, .points = 0};
        return true;
    }
    if (negative && !math && parse_nonnegative_row(style)) {
        *error = (struct style_value_error){
            .kind = STYLE_VALUE_ERROR_WRONG_KIND,
            .wrong_kind = {style, TEXT("nonnegative length or percentage (a negative "
                                       "calc() clamps to 0)")}};
        return false;
    }
    bool radius = style == GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT
                  || style == GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT
                  || style == GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT
                  || style == GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT;
    if (radius && (!dimension_is_finite(&value) || negative)) {
        *error = (struct style_value_error){
            .kind = STYLE_VALUE_ERROR_WRONG_KIND,
            .wrong_kind = {style, TEXT("nonnegative finite length or percentage")}};
        return false;
    }
    *out = value;
    return true;
}
