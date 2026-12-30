// kernel/style/src/style/calc/parse.rs
#include "../../style.h"

#define UNITLESS                                                                                             \
    TEXT("a number where a length goes inside calc(), min(), max() or clamp() takes a unit, as CSS "         \
         "requires, zero too: 0px, 15px")
#define NOT_A_LENGTH                                                                                         \
    TEXT("calc(), min(), max() and clamp() take px (or rem, in, cm, mm, q, pt, pc, ch, lh) lengths, "        \
         "percentages, env(safe-area-inset-*), env(viewport-segment-* x y), env(titlebar-area-*), "          \
         "var(--exact-safe-area-inset-*), viewport lengths (vw, vh, vmin, vmax, svh, lvh, dvh, …), "         \
         "container lengths (cqw, cqh, cqi, cqb, cqmin, cqmax), numbers and e, pi, infinity and NaN")
#define FUNCTION                                                                                             \
    TEXT("inside a length the functions are calc(), min(), max(), clamp(), env() and "                       \
         "var(--exact-safe-area-inset-*)")
#define VAR_FALLBACK TEXT("var(--exact-safe-area-inset-*) takes no fallback: every host defines it")
#define CLAMP_ARITY TEXT("clamp() takes exactly three arguments: clamp(<min>, <value>, <max>)")
#define SYNTAX TEXT("a math function takes arguments separated by commas, inside balanced parentheses")
#define FALLBACK TEXT("an env() with a fallback is read once substituted, by the property it is a value of")

static struct f32_f32_pair_option parse_title_bar_fallback(struct slice text);

// The result of a parse that succeeded: a node and its type.
static bool calc_parsed(struct calc_node_parse_ty_pair *out, struct calc_node node, enum parse_ty ty) {
    *out = (struct calc_node_parse_ty_pair){node, ty};
    return true;
}

static struct calc_node calc_value_node(double value, struct calc_unit unit) {
    return (struct calc_node){.kind = CALC_NODE_VALUE, .value = {value, unit}};
}

// `env()` as a value supplied by a binding: the number in its unit.
static struct calc_node calc_input_node(struct calc_unit unit) {
    return (struct calc_node){.kind = CALC_NODE_ENV, .env = {.kind = ENV_TERM_INPUT, .input = unit}};
}

static uint32_t calc_f32_bits(float x) {
    uint32_t bits;
    memcpy(&bits, &x, sizeof bits);
    return bits;
}

// The viewport unit a CSS suffix names, lowercase.
static bool calc_viewport_unit(struct slice name, enum viewport_unit *out) {
    EACH (unit, VIEWPORT_UNIT_ALL) {
        if (slice_equal(viewport_unit_name(*unit), name)) {
            *out = *unit;
            return true;
        }
    }
    return false;
}

// parse.rs:383-499
bool calc_value(struct calc *self, struct css_parser *p, size_t depth, struct calc_node_parse_ty_pair *out,
                struct css_error *error) {
    // The token's own text, after any white space and comments
    css_skip_whitespace(p);
    size_t start = css_position(p);
    struct css_token token;
    TRY(css_next(p, &token, error));
    struct slice text = css_slice_from(p, start);
    // The live number stands as `0` here. What follows it is its unit.
    struct slice_option input = {};
    if (self->pixel.some && self->pixel.value == start && text.length > 0 && text.at[0] == '0')
        input = (struct slice_option){true, slice_from(text, 1)};
    if (self->mode == PARSE_MODE_GRID && token.kind == CSS_DIMENSION
        && !slice_equal_ignore_case(token.text, TEXT("px"))
        && !slice_equal_ignore_case(token.text, TEXT("rem")))
        return parse_why(p, TEXT("grid calculations take only px, rem and %"), error);
    if (self->mode == PARSE_MODE_FONT && token.kind == CSS_DIMENSION
        && (slice_equal_ignore_case(token.text, TEXT("ch"))
            || slice_equal_ignore_case(token.text, TEXT("lh"))))
        return parse_why(
            p, TEXT("font calculations require a length independent of the element's font metrics"), error);
    switch (token.kind) {
    case CSS_FUNCTION: {
        struct slice name = slice_ascii_lower(token.text);
        // `env()` substitutes a length: no level of the calculation
        if (slice_is(name, "env") && self->mode != PARSE_MODE_GRID) {
            struct css_parser inner = css_enter(p);
            bool ok = calc_env(self, &inner, depth, out, error);
            return css_leave(p, &inner, ok, error);
        }
        if (slice_is(name, "var") && self->mode != PARSE_MODE_GRID) {
            struct css_parser inner = css_enter(p);
            bool ok = calc_var(self, &inner, out, error);
            return css_leave(p, &inner, ok, error);
        }
        if (slice_is(name, "calc")) {
            size_t inner_depth;
            TRY(calc_deeper(self, p, depth, &inner_depth, error));
            struct css_parser inner = css_enter(p);
            bool ok = calc_whole(self, &inner, inner_depth, out, error);
            return css_leave(p, &inner, ok, error);
        }
        if (slice_in(name, "min", "max", "clamp")) {
            size_t inner_depth;
            TRY(calc_deeper(self, p, depth, &inner_depth, error));
            self->comparisons += 1;
            struct css_parser inner = css_enter(p);
            bool ok = calc_function(self, &inner, name, inner_depth, out, error);
            ok = css_leave(p, &inner, ok, error);
            self->comparisons -= 1;
            return ok;
        }
        return parse_why(p, FUNCTION, error);
    }
    case CSS_PARENTHESIS_BLOCK: {
        size_t inner_depth;
        TRY(calc_deeper(self, p, depth, &inner_depth, error));
        struct css_parser inner = css_enter(p);
        bool ok = calc_whole(self, &inner, inner_depth, out, error);
        return css_leave(p, &inner, ok, error);
    }
    case CSS_NUMBER: {
        TRY(calc_count(self, p, error));
        if (input.some && input.value.length == 0)
            return calc_parsed(out, calc_input_node((struct calc_unit){CALC_UNIT_NUMBER}), PARSE_TY_NUMBER);
        return calc_parsed(out, calc_value_node(parse_number_of(text), (struct calc_unit){CALC_UNIT_NUMBER}),
                           PARSE_TY_NUMBER);
    }
    case CSS_PERCENTAGE: {
        TRY(calc_count(self, p, error));
        if (input.some && slice_is(input.value, "%"))
            return calc_parsed(out, calc_input_node((struct calc_unit){CALC_UNIT_PERCENT}), PARSE_TY_LENGTH);
        return calc_parsed(out, calc_value_node(parse_number_of(text), (struct calc_unit){CALC_UNIT_PERCENT}),
                           PARSE_TY_LENGTH);
    }
    case CSS_DIMENSION: {
        TRY(calc_count(self, p, error));
        bool input_unit = input.some && slice_equal(input.value, token.text);
        double n = parse_number_of(text);
        struct slice lower = slice_ascii_lower(token.text);
        struct f64_option px_per =
            slice_is(lower, "ch") ? (struct f64_option){true, CELLS_COLUMN} : svg_pixels_per_unit(lower);
        struct calc_unit unit = {};
        enum viewport_unit viewport;
        struct container_unit_option container = {};
        if (px_per.some) {
            if (input_unit && px_per.value != 1.) {
                struct calc_node px = calc_input_node((struct calc_unit){CALC_UNIT_PX});
                struct calc_node scale = calc_value_node(px_per.value, (struct calc_unit){CALC_UNIT_NUMBER});
                return calc_parsed(out,
                                   (struct calc_node){.kind = CALC_NODE_PRODUCT,
                                                      .product = LIST_OF(struct calc_node_list, px, scale)},
                                   PARSE_TY_LENGTH);
            }
            n = n * px_per.value;
            unit = (struct calc_unit){CALC_UNIT_PX};
        } else if (calc_viewport_unit(lower, &viewport)) {
            unit = (struct calc_unit){.kind = CALC_UNIT_VIEWPORT, .viewport = viewport};
        } else if ((container = container_unit_parse(lower)).some) {
            unit = (struct calc_unit){.kind = CALC_UNIT_CONTAINER, .container = container.value};
        } else if (slice_is(lower, "rem")) {
            unit = (struct calc_unit){CALC_UNIT_REM};
        } else if (slice_is(lower, "lh")) {
            unit = (struct calc_unit){CALC_UNIT_LH};
        } else if (slice_is(lower, "em")) {
            return parse_why(p, REFUSAL_RELATIVE, error);
        } else {
            return parse_why(p, NOT_A_LENGTH, error);
        }
        struct calc_node node = input_unit ? calc_input_node(unit) : calc_value_node(n, unit);
        return calc_parsed(out, node, PARSE_TY_LENGTH);
    }
    case CSS_IDENT: {
        TRY(calc_count(self, p, error));
        struct slice word = token.text;
        double constant;
        if (slice_equal_ignore_case(word, TEXT("e")))
            constant = M_E;
        else if (slice_equal_ignore_case(word, TEXT("pi")))
            constant = M_PI;
        else if (slice_equal_ignore_case(word, TEXT("infinity")))
            constant = INFINITY;
        else if (slice_equal_ignore_case(word, TEXT("-infinity")))
            constant = -INFINITY;
        else if (slice_equal_ignore_case(word, TEXT("nan")))
            constant = NAN;
        else if (slice_equal_ignore_case(word, TEXT("none")))
            return parse_why(p, REFUSAL_NONE, error);
        else
            return parse_why(p, NOT_A_LENGTH, error);
        return calc_parsed(out, calc_value_node(constant, (struct calc_unit){CALC_UNIT_NUMBER}),
                           PARSE_TY_NUMBER);
    }
    default:
        return parse_why(p, NOT_A_LENGTH, error);
    }
}

// parse.rs:502-506
bool calc_whole(struct calc *self, struct css_parser *p, size_t depth, struct calc_node_parse_ty_pair *out,
                struct css_error *error) {
    // A sum that is the whole of a block: `calc()`'s or parentheses'.
    TRY(calc_sum(self, p, depth, out, error));
    return css_expect_exhausted(p, error);
}

// parse.rs:510-569
bool calc_function(struct calc *self, struct css_parser *p, struct slice name, size_t depth,
                   struct calc_node_parse_ty_pair *out, struct css_error *error) {
    // The arguments of `min(`, `max(` or `clamp(`, all of one type; `none`
    // stands for `clamp()`'s first or third.
    bool clamp = slice_is(name, "clamp");
    if (css_is_exhausted(p))
        return parse_why(p, clamp ? CLAMP_ARITY : REFUSAL_EMPTY, error);
    // `min` and `max` keep their arguments; `clamp` keeps its three positions, `none` as an empty one.
    struct calc_node_list items = {};
    struct calc_node_option_x3 slots = {};
    uint32_t count = 0;
    bool has_ty = false;
    enum parse_ty ty = PARSE_TY_NUMBER;
    for (;;) {
        struct css_error ignored = {};
        struct css_state start = css_state(p);
        bool none = css_expect_ident_matching(p, TEXT("none"), &ignored);
        if (!none)
            css_reset(p, start);
        if (none) {
            if (!clamp || count == 1)
                return parse_why(p, REFUSAL_NONE, error);
            if (count < 3)
                slots.at[count] = (struct calc_node_option){};
        } else {
            struct calc_node_parse_ty_pair arg = {};
            TRY(calc_sum(self, p, depth, &arg, error));
            if (has_ty && ty != arg.second)
                return parse_why(p, UNITLESS, error);
            has_ty = true;
            ty = arg.second;
            if (clamp) {
                if (count < 3)
                    slots.at[count] = (struct calc_node_option){true, arg.first};
            } else {
                PUSH(&items, arg.first);
            }
        }
        count++;
        struct css_token separator = {};
        if (!css_next(p, &separator, &ignored))
            break;
        if (separator.kind != CSS_COMMA)
            return parse_why(p, SYNTAX, error);
    }
    if (clamp && count != 3)
        return parse_why(p, CLAMP_ARITY, error);
    if (!has_ty)
        return parse_why(p, REFUSAL_NONE, error);
    struct calc_node node;
    if (slice_is(name, "min"))
        node = (struct calc_node){.kind = CALC_NODE_MIN, .min = items};
    else if (slice_is(name, "max"))
        node = (struct calc_node){.kind = CALC_NODE_MAX, .max = items};
    else
        node = (struct calc_node){.kind = CALC_NODE_CLAMP, .clamp = BOX(slots)};
    return calc_parsed(out, node, ty);
}

// parse.rs:573-653
bool calc_var(struct calc *self, struct css_parser *p, struct calc_node_parse_ty_pair *out,
              struct css_error *error) {
    // Only owner expressions accept a typed fallback. A measured zero always
    // wins over the fallback. The plain kernel has no keyboard obstruction.
    TRY(calc_count(self, p, error));
    struct css_error ignored = {};
    struct slice name = {};
    if (!css_expect_ident(p, &name, &ignored))
        return parse_why(p, VAR, error);
    struct f32_option fallback = {};
    if (!css_is_exhausted(p)) {
        if (self->mode != PARSE_MODE_OWNER && self->mode != PARSE_MODE_WITHOUT_KEYBOARD)
            return parse_why(p, VAR_FALLBACK, error);
        TRY(css_expect_comma(p, error));
        self->owner_read = true;
        struct css_token token = {};
        TRY(css_next(p, &token, error));
        if (token.kind == CSS_NUMBER && token.value == 0)
            fallback = (struct f32_option){true, 0.f};
        else if (token.kind == CSS_DIMENSION && isfinite(token.value)
                 && slice_equal_ignore_case(token.text, TEXT("px")))
            fallback = (struct f32_option){true, token.value};
        else
            return parse_why(p, VAR_FALLBACK, error);
    }
    struct slice rest = {};
    struct env_edge_option edge = {};
    struct region_env_edge_pair_option region = {};
    struct bool_env_edge_pair_option window = {};
    struct inline_inset_bool_pair_option inline_ = {};
    struct calc_node node;
    if (slice_strip_prefix(name, LOCAL_PREFIX, &rest) && (edge = env_edge_from_name(rest)).some) {
        node =
            (struct calc_node){.kind = CALC_NODE_ENV, .env = {.kind = ENV_TERM_LOCAL, .local = edge.value}};
    } else if (slice_strip_prefix(name, TEXT("-"), &rest) && (region = region_from_name(rest)).some) {
        self->owner_read = true;
        switch (self->mode) {
        case PARSE_MODE_OWNER:
            node = (struct calc_node){.kind = CALC_NODE_ENV,
                                      .env = {.kind = ENV_TERM_LOCAL_REGION,
                                              .local_region = {region.value.first, region.value.second}}};
            break;
        case PARSE_MODE_WITHOUT_KEYBOARD:
            node = (struct calc_node){.kind = CALC_NODE_ENV,
                                      .env = {.kind = ENV_TERM_LOCAL, .local = region.value.second}};
            break;
        default:
            return parse_why(p, VAR, error);
        }
    } else if ((window = env_window_inset(name)).some) {
        self->owner_read = true;
        switch (self->mode) {
        case PARSE_MODE_OWNER:
            node = (struct calc_node){
                .kind = CALC_NODE_ENV,
                .env = {.kind = ENV_TERM_WINDOW_INSET,
                        .window_inset = {window.value.first, window.value.second,
                                         fallback.some
                                             ? (struct u32_option){true, calc_f32_bits(fallback.value)}
                                             : (struct u32_option){}}}};
            break;
        case PARSE_MODE_WITHOUT_KEYBOARD:
            if (!fallback.some)
                return parse_why(p, VAR, error);
            node = calc_value_node(fallback.value, (struct calc_unit){CALC_UNIT_PX});
            break;
        default:
            return parse_why(p, VAR, error);
        }
    } else if (slice_strip_prefix(name, TEXT("--"), &rest) && (inline_ = inline_inset_parse(rest)).some) {
        self->owner_read = true;
        switch (self->mode) {
        case PARSE_MODE_OWNER:
            node = (struct calc_node){
                .kind = CALC_NODE_ENV,
                .env = {.kind = ENV_TERM_INLINE,
                        .inline_ = {inline_.value.first, inline_.value.second,
                                    fallback.some ? (struct u32_option){true, calc_f32_bits(fallback.value)}
                                                  : (struct u32_option){}}}};
            break;
        case PARSE_MODE_WITHOUT_KEYBOARD:
            if (!fallback.some)
                return parse_why(p, VAR, error);
            node = calc_value_node(fallback.value, (struct calc_unit){CALC_UNIT_PX});
            break;
        default:
            return parse_why(p, VAR, error);
        }
    } else if (slice_list_has(BAR_INSETS, name)) {
        self->owner_read = true;
        switch (self->mode) {
        case PARSE_MODE_OWNER:
            node =
                (struct calc_node){.kind = CALC_NODE_ENV,
                                   .env = {.kind = ENV_TERM_BAR, .bar = slice_equal(name, BAR_INSETS.at[1])}};
            break;
        case PARSE_MODE_WITHOUT_KEYBOARD:
            node = calc_value_node(0., (struct calc_unit){CALC_UNIT_PX});
            break;
        default:
            return parse_why(p, VAR, error);
        }
    } else if (slice_equal(name, KEYBOARD_BOTTOM)) {
        self->owner_read = true;
        switch (self->mode) {
        case PARSE_MODE_OWNER:
            node = (struct calc_node){.kind = CALC_NODE_ENV, .env = {.kind = ENV_TERM_KEYBOARD_BOTTOM}};
            break;
        case PARSE_MODE_WITHOUT_KEYBOARD:
            node = calc_value_node(0., (struct calc_unit){CALC_UNIT_PX});
            break;
        default:
            return parse_why(p, VAR, error);
        }
    } else {
        return parse_why(p, VAR, error);
    }
    return calc_parsed(out, node, PARSE_TY_LENGTH);
}

// parse.rs:658-686
bool calc_env(struct calc *self, struct css_parser *p, size_t depth, struct calc_node_parse_ty_pair *out,
              struct css_error *error) {
    // `env(<name> <index>*)`: the variable. One with a fallback makes the
    // whole value a substitution, which a row holds as written and reads
    // only once substituted ([`substitutes`]), never a tree.
    TRY(calc_count(self, p, error));
    struct env_term_slice_option_pair parts = {};
    struct fail failure = {};
    if (!parse_env_parts(p, depth, &parts, &failure)) {
        // Inside a comparison, or unlinked, as the comparison's refusal
        if (failure.kind == FAIL_ENV && self->comparisons > 0 && failure.env != ENV_REFUSAL_UNLINKED)
            failure = (struct fail){.kind = FAIL_WHY, .why = env_refusal_reason(failure.env)};
        *error = css_custom(BOX(failure));
        return false;
    }
    struct env_term term = parts.first;
    if (!parts.second.some)
        return calc_parsed(out, (struct calc_node){.kind = CALC_NODE_ENV, .env = term}, PARSE_TY_LENGTH);
    if (self->mode != PARSE_MODE_OWNER)
        return parse_why(p, FALLBACK, error);
    self->owner_read = true;
    // Core always supplies the safe area. A missing region inherits
    // that edge. Segments can be undefined. A title-bar area keeps a
    // px or percentage fallback for a host that reports none.
    switch (term.kind) {
    case ENV_TERM_INSET:
    case ENV_TERM_REGION:
        break;
    case ENV_TERM_TITLE_BAR: {
        struct f32_f32_pair_option bars = parse_title_bar_fallback(parts.second.value);
        if (!bars.some)
            return parse_why(p, FALLBACK, error);
        enum title_bar_var variable = term.title_bar;
        term = (struct env_term){
            .kind = ENV_TERM_TITLE_BAR_OR,
            .title_bar_or = {variable, calc_f32_bits(bars.value.first), calc_f32_bits(bars.value.second)}};
        break;
    }
    default:
        return parse_why(p, FALLBACK, error);
    }
    return calc_parsed(out, (struct calc_node){.kind = CALC_NODE_ENV, .env = term}, PARSE_TY_LENGTH);
}

// parse.rs:691-701
// A title-bar fallback a host can read without a font, `0`, px or a percentage, as `(percent,
// px)`.
static struct f32_f32_pair_option parse_title_bar_fallback(struct slice text) {
    struct css_parser p = css_parser_new(text);
    struct css_token token = {};
    struct css_error ignored = {};
    if (!css_next(&p, &token, &ignored))
        return (struct f32_f32_pair_option){};
    struct f32_f32_pair value;
    if (token.kind == CSS_NUMBER && token.value == 0)
        value = (struct f32_f32_pair){0.f, 0.f};
    else if (token.kind == CSS_DIMENSION && slice_equal_ignore_case(token.text, TEXT("px")))
        value = (struct f32_f32_pair){0.f, token.value};
    else if (token.kind == CSS_PERCENTAGE)
        value = (struct f32_f32_pair){token.value * 100.f, 0.f};
    else
        return (struct f32_f32_pair_option){};
    if (!isfinite(value.first) || !isfinite(value.second) || !css_is_exhausted(&p))
        return (struct f32_f32_pair_option){};
    return (struct f32_f32_pair_option){true, value};
}

// Walks the text of a length for `env()` variables and their fallbacks; `found` is set when one has
// a fallback. `top` is the text itself, where `;` and `!` are refused.
static bool parse_substitutes_walk(struct css_parser *p, size_t depth, bool top, bool *found,
                                   struct fail *error) {
    struct css_token token = {};
    struct css_error ignored = {};
    while (css_next_including_whitespace_and_comments(p, &token, &ignored)) {
        if (token.kind == CSS_FUNCTION && slice_equal_ignore_case(token.text, TEXT("env"))) {
            struct css_parser inner = css_enter(p);
            struct env_term_slice_option_pair parts = {};
            struct fail nested = {};
            bool ok = parse_env_parts(&inner, depth, &parts, &nested);
            struct css_error block = {};
            if (!ok)
                block = css_custom(BOX(nested));
            if (!css_leave(p, &inner, ok, &block)) {
                *error = parse_fail(block);
                return false;
            }
            *found |= parts.second.some;
        } else if (top && (token.kind == CSS_SEMICOLON || (token.kind == CSS_DELIM && token.delim == '!'))) {
            *error = (struct fail){.kind = FAIL_WHY, .why = SYNTAX};
            return false;
        } else if (token.kind == CSS_BAD_STRING || token.kind == CSS_BAD_URL
                   || token.kind == CSS_CLOSE_PARENTHESIS || token.kind == CSS_CLOSE_SQUARE_BRACKET
                   || token.kind == CSS_CLOSE_CURLY_BRACKET) {
            *error = (struct fail){.kind = FAIL_WHY, .why = SYNTAX};
            return false;
        } else if (token.kind == CSS_FUNCTION || token.kind == CSS_PARENTHESIS_BLOCK
                   || token.kind == CSS_SQUARE_BRACKET_BLOCK || token.kind == CSS_CURLY_BRACKET_BLOCK) {
            if (depth == STYLE_CALC_MAX_DEPTH) {
                *error = (struct fail){.kind = FAIL_WHY, .why = REFUSAL_DEPTH};
                return false;
            }
            struct css_parser inner = css_enter(p);
            struct fail nested = {};
            bool ok = parse_substitutes_walk(&inner, depth + 1, false, found, &nested);
            struct css_error block = {};
            if (!ok)
                block = css_custom(BOX(nested));
            if (!css_leave(p, &inner, ok, &block)) {
                *error = parse_fail(block);
                return false;
            }
        }
    }
    return true;
}

// parse.rs:708-755
bool parse_substitutes(struct slice text, bool *out, struct parse_refused *error) {
    // Whether a length text holds an `env()` with a fallback, so CSS
    // Environment Variables 1 §3 substitutes it before the property's grammar
    // reads it: the text is held as written, only its syntax checked now (each
    // `env()` names a variable, each fallback is a `<declaration-value>`, and
    // the whole is one too), nested at most `MAX_DEPTH` deep.
    struct css_parser p = css_parser_new(text);
    bool found = false;
    struct fail failure = {};
    if (parse_substitutes_walk(&p, 0, true, &found, &failure)) {
        *out = found;
        return true;
    }
    // A fallback's `rem` or `em` is refused as itself; syntax nothing
    // substitutes is the parse's to refuse, with its reason
    if (failure.kind == FAIL_WHY && slice_equal(failure.why, RELATIVE_FALLBACK)) {
        *error = (struct parse_refused){.kind = PARSE_REFUSED_COMPARISON, .comparison = failure.why};
        return false;
    }
    if (!found) {
        *out = false;
        return true;
    }
    if (failure.kind == FAIL_ENV) {
        *error = (struct parse_refused){.kind = PARSE_REFUSED_ENV, .env = failure.env};
        return false;
    }
    *error = (struct parse_refused){.kind = PARSE_REFUSED_COMPARISON, .comparison = failure.why};
    return false;
}
