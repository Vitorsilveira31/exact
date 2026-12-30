// kernel/style/src/style/calc/parse.rs
#include "../../style.h"

#define UNITLESS                                                                                             \
    TEXT("a number where a length goes inside calc(), min(), max() or clamp() takes a unit, as CSS "         \
         "requires, zero too: 0px, 15px")
#define SUM_SPACING                                                                                              \
    TEXT("`+` and `-` take white space on both sides, as CSS requires: calc(max(15px, "                      \
         "env(safe-area-inset-bottom)) + 44px)")
#define SYNTAX TEXT("a math function takes arguments separated by commas, inside balanced parentheses")
#define TOP_SUM                                                                                              \
    TEXT("a sum is a length only inside calc() or a comparison: calc(max(15px, "                             \
         "env(safe-area-inset-bottom)) + 44px)")
#define SIZE TEXT("one length holds at most 32 values")
static const struct slice PARSE_FUNCTIONS_1[] = {TEXT("calc"), TEXT("min"), TEXT("max"), TEXT("clamp")};
const struct slice_list PARSE_FUNCTIONS = {(void *)PARSE_FUNCTIONS_1, 4, 0};

static struct slice_option parse_top_function(struct slice text);
static struct calc_node_option parse_font_tree(struct slice text, enum generated_style_id id,
                                               struct size_option input);
static bool parse_tree(struct slice text, bool limited, enum parse_mode mode, struct size_option pixel,
                       struct calc_node *out, struct fail *error);

// parse.rs:66-68
struct fail fail_from_env_refusal(enum env_refusal e) {
    return (struct fail){.kind = FAIL_ENV, .env = e};
}

// parse.rs:83-90
// The function a text opens with, by its first token, lowercased.
static struct slice_option parse_top_function(struct slice text) {
    struct css_parser p = css_parser_new(text);
    struct css_token token;
    struct css_error ignored;
    if (!css_next(&p, &token, &ignored) || token.kind != CSS_FUNCTION)
        return (struct slice_option){};
    return (struct slice_option){true, slice_ascii_lower(token.text)};
}

// parse.rs:93-96
struct slice_option parse_math_function(struct slice text) {
    struct slice_option name = parse_top_function(text);
    if (!name.some || !slice_list_has(PARSE_FUNCTIONS, name.value))
        return (struct slice_option){};
    return name;
}

// parse.rs:100-102
bool parse_names_math(struct slice text) {
    struct slice_option name = parse_top_function(text);
    return name.some && (slice_in(name.value, "env", "var") || slice_list_has(PARSE_FUNCTIONS, name.value));
}

// parse.rs:106-108
bool parse_is_env(struct slice text) {
    struct slice_option name = parse_top_function(text);
    return name.some && slice_is(name.value, "env");
}

// parse.rs:112-116
bool parse_is_keyword(struct slice text, struct slice word) {
    struct css_parser p = css_parser_new(text);
    struct css_error error;
    return css_expect_ident_matching(&p, word, &error) && css_is_exhausted(&p);
}

// Whether a function's name is one of the math functions, ASCII case-insensitively.
static bool is_math_name(struct slice name) {
    EACH (f, PARSE_FUNCTIONS) {
        if (slice_equal_ignore_case(name, *f))
            return true;
    }
    return false;
}

// parse.rs:121-148
bool parse(struct slice text, struct dimension_option *out, struct parse_refused *error) {
    struct slice t = slice_trim_of(text, TEXT("\t\n\f\r "));
    if (!parse_names_math(t)) {
        struct css_parser p = css_parser_new(t);
        bool container = false;
        struct css_token token;
        struct css_error ignored;
        while (css_next(&p, &token, &ignored)) {
            if (token.kind == CSS_DIMENSION && container_unit_parse(token.text).some) {
                container = true;
            } else if ((token.kind == CSS_FUNCTION && is_math_name(token.text))
                       || token.kind == CSS_PARENTHESIS_BLOCK) {
                *error = (struct parse_refused){.kind = PARSE_REFUSED_COMPARISON, .comparison = TOP_SUM};
                return false;
            }
        }
        if (!container) {
            *out = (struct dimension_option){};
            return true;
        }
    }
    struct calc_node node;
    struct fail failure;
    if (!parse_calculation(t, true, PARSE_MODE_LENGTH, &node, &failure)) {
        if (failure.kind == FAIL_ENV)
            *error = (struct parse_refused){.kind = PARSE_REFUSED_ENV, .env = failure.env};
        else
            *error = (struct parse_refused){.kind = PARSE_REFUSED_COMPARISON, .comparison = failure.why};
        return false;
    }
    *out = (struct dimension_option){true, calc_dimension(simplify(node))};
    return true;
}

// parse.rs:150-152
struct calc_comparison_option parse_font_length(struct slice text, enum generated_style_id id) {
    struct calc_node_option tree = parse_font_tree(text, id, (struct size_option){});
    if (!tree.some)
        return (struct calc_comparison_option){};
    return (struct calc_comparison_option){true, calc_comparison_intern(tree.value)};
}

// parse.rs:172-180
static struct calc_node_option parse_font_tree(struct slice text, enum generated_style_id id,
                                               struct size_option input) {
    // A live amount needs a reader in every unit, a written one only in a function.
    if (!input.some && !parse_math_function(text).some)
        return (struct calc_node_option){};
    struct calc_node tree;
    struct fail ignored;
    if (!parse_tree(text, true, PARSE_MODE_FONT, input, &tree, &ignored))
        return (struct calc_node_option){};
    if (!calc_node_font_operands(&tree, id))
        return (struct calc_node_option){};
    return (struct calc_node_option){true, simplify(tree)};
}

// parse.rs:186-192
struct calc_comparison_option parse_grid(struct slice text, bool canonical) {
    struct calc_node node;
    struct fail ignored;
    if (!parse_calculation(text, !canonical, PARSE_MODE_GRID, &node, &ignored))
        return (struct calc_comparison_option){};
    struct calc_node tree = simplify(node);
    if (canonical && !wire_within_author_limits(&tree))
        return (struct calc_comparison_option){};
    return (struct calc_comparison_option){true, calc_comparison_intern(tree)};
}

// parse.rs:213-222
struct calc_node_option parse_owner_tree(struct slice text, bool bind_keyboard) {
    enum parse_mode mode = bind_keyboard ? PARSE_MODE_OWNER : PARSE_MODE_WITHOUT_KEYBOARD;
    struct calc_node node;
    struct fail ignored;
    if (!parse_calculation(text, true, mode, &node, &ignored))
        return (struct calc_node_option){};
    return (struct calc_node_option){true, simplify(node)};
}

// parse.rs:225-227
bool parse_calculation(struct slice text, bool limited, enum parse_mode mode, struct calc_node *out,
                       struct fail *error) {
    return parse_tree(text, limited, mode, (struct size_option){}, out, error);
}

// parse.rs:229-253
static bool parse_tree(struct slice text, bool limited, enum parse_mode mode, struct size_option pixel,
                       struct calc_node *out, struct fail *error) {
    struct css_parser p = css_parser_new(text);
    struct calc calc = {.limited = limited, .mode = mode, .pixel = pixel};
    struct calc_node_parse_ty_pair value;
    struct css_error css_failure;
    if (!calc_value(&calc, &p, 0, &value, &css_failure)) {
        *error = parse_fail(css_failure);
        return false;
    }
    struct css_token token;
    struct css_error ignored;
    if (css_next(&p, &token, &ignored)) {
        bool is_operator =
            token.kind == CSS_DELIM
            && (token.delim == '+' || token.delim == '-' || token.delim == '*' || token.delim == '/');
        if (is_operator)
            *error = (struct fail){.kind = FAIL_WHY, .why = TOP_SUM};
        else
            *error = (struct fail){.kind = FAIL_WHY, .why = SYNTAX};
        return false;
    }
    if (value.second != PARSE_TY_LENGTH) {
        *error = (struct fail){.kind = FAIL_WHY, .why = UNITLESS};
        return false;
    }
    bool owner = mode == PARSE_MODE_OWNER || mode == PARSE_MODE_WITHOUT_KEYBOARD;
    if (owner && !calc.owner_read && !pixel.some) {
        *error = (struct fail){.kind = FAIL_WHY, .why = VAR};
        return false;
    }
    *out = value.first;
    return true;
}

// parse.rs:258-266
struct fail parse_fail(struct css_error e) {
    if (e.kind == CSS_CUSTOM)
        return *(const struct fail *)e.custom;
    bool sign = e.kind == CSS_UNEXPECTED_TOKEN && e.token.kind == CSS_DELIM
                && (e.token.delim == '+' || e.token.delim == '-');
    return (struct fail){.kind = FAIL_WHY, .why = sign ? SUM_SPACING : SYNTAX};
}

// parse.rs:269-271
bool parse_why(const struct css_parser *p, struct slice why, struct css_error *error) {
    (void)p;
    struct fail failure = {.kind = FAIL_WHY, .why = why};
    *error = css_custom(BOX(failure));
    return false;
}

// parse.rs:287-298
bool calc_count(struct calc *self, const struct css_parser *p, struct css_error *error) {
    self->values += 1;
    size_t limit = self->limited ? CALC_MAX_VALUES : WIRE_MAX_NODES;
    if (self->values > limit)
        return parse_why(p, SIZE, error);
    return true;
}

// parse.rs:301-311
bool calc_deeper(const struct calc *self, const struct css_parser *p, size_t depth, size_t *out,
                 struct css_error *error) {
    size_t limit = self->limited ? STYLE_CALC_MAX_DEPTH : MAX_LEVELS;
    if (depth >= limit)
        return parse_why(p, REFUSAL_DEPTH, error);
    *out = depth + 1;
    return true;
}

static struct calc_node sum_node(void *context, struct calc_node_list items) {
    (void)context;
    return (struct calc_node){.kind = CALC_NODE_SUM, .sum = items};
}

static struct calc_node product_node(void *context, struct calc_node_list items) {
    (void)context;
    return (struct calc_node){.kind = CALC_NODE_PRODUCT, .product = items};
}

// parse.rs:315-349
bool calc_sum(struct calc *self, struct css_parser *p, size_t depth, struct calc_node_parse_ty_pair *out,
              struct css_error *error) {
    struct calc_node_parse_ty_pair first;
    if (!calc_product(self, p, depth, &first, error))
        return false;
    enum parse_ty ty = first.second;
    struct calc_node_list items = {};
    PUSH(&items, first.first);
    for (;;) {
        struct css_state before = css_state(p);
        bool spaced = parse_space(p);
        struct css_token token;
        struct css_error ignored;
        bool next = css_next_including_whitespace(p, &token, &ignored);
        bool signed_number =
            next && (token.kind == CSS_NUMBER || token.kind == CSS_DIMENSION || token.kind == CSS_PERCENTAGE)
            && token.has_sign;
        if (signed_number)
            return parse_why(p, SUM_SPACING, error);
        bool plus = next && token.kind == CSS_DELIM && token.delim == '+';
        bool minus = next && token.kind == CSS_DELIM && token.delim == '-';
        if (!plus && !minus) {
            css_reset(p, before);
            break;
        }
        if (!spaced || !parse_space(p))
            return parse_why(p, SUM_SPACING, error);
        struct calc_node_parse_ty_pair rhs;
        if (!calc_product(self, p, depth, &rhs, error))
            return false;
        if (rhs.second != ty)
            return parse_why(p, UNITLESS, error);
        struct calc_node term = rhs.first;
        if (minus)
            term = (struct calc_node){.kind = CALC_NODE_NEGATE, .negate = BOX(rhs.first)};
        PUSH(&items, term);
    }
    *out = (struct calc_node_parse_ty_pair){parse_one_or(items, sum_node, NULL), ty};
    return true;
}

// parse.rs:353-379
bool calc_product(struct calc *self, struct css_parser *p, size_t depth, struct calc_node_parse_ty_pair *out,
                  struct css_error *error) {
    struct calc_node_parse_ty_pair first;
    if (!calc_value(self, p, depth, &first, error))
        return false;
    enum parse_ty ty = first.second;
    struct calc_node_list items = {};
    PUSH(&items, first.first);
    for (;;) {
        struct css_state before = css_state(p);
        struct css_token token;
        struct css_error ignored;
        if (!css_next(p, &token, &ignored) || token.kind != CSS_DELIM
            || (token.delim != '*' && token.delim != '/')) {
            css_reset(p, before);
            break;
        }
        bool divide = token.delim == '/';
        struct calc_node_parse_ty_pair rhs;
        if (!calc_value(self, p, depth, &rhs, error))
            return false;
        if (rhs.second != PARSE_TY_NUMBER) {
            if (ty != PARSE_TY_NUMBER || divide)
                return parse_why(p, PRODUCT, error);
            ty = PARSE_TY_LENGTH;
        }
        struct calc_node term = rhs.first;
        if (divide)
            term = (struct calc_node){.kind = CALC_NODE_INVERT, .invert = BOX(rhs.first)};
        PUSH(&items, term);
    }
    *out = (struct calc_node_parse_ty_pair){parse_one_or(items, product_node, NULL), ty};
    return true;
}
