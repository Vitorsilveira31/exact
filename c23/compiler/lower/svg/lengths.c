// contract/lower/src/svg/lengths.rs
#include "../lower.h"

static struct slice lengths_length_text(const struct expr *value, struct slice_expr_ref_pair_list bindings,
                                        size_t *budget);
static bool lengths_check_length_fragment(struct slice name, const struct expr *value, struct slice prefix,
                                          struct slice suffix, struct slice_expr_ref_pair_list bindings,
                                          size_t *budget, struct lower_error *error);
static bool lengths_check_length_choices(struct slice name, const struct expr *value, struct slice prefix,
                                         struct slice suffix, struct slice_expr_ref_pair_list bindings,
                                         size_t *budget, struct lower_error *error);
static bool lengths_check_length_text(struct slice name, struct slice text, struct syntax_span span,
                                      struct lower_error *error);
static struct ast_attr_list_option lengths_coerce(struct slice tag, bool in_svg, struct ast_attr_list attrs);
static bool lengths_each_visit(const struct expr *value, struct slice_expr_ref_pair_list *bindings,
                               size_t *budget,
                               bool (*check)(void *context, struct slice, struct syntax_span,
                                             struct lower_error *error),
                               void *context, struct lower_error *error);
static struct slice lengths_trim_unknown(struct slice text);
static uint32_t lengths_letters_end(struct slice text, bool dashes);
static bool lengths_refuse(struct slice name, struct slice value, struct syntax_span span,
                           struct lower_error *error);
static struct slice_list lengths_words(struct slice text);
static bool lengths_is_absolute_unit(struct slice word);
static bool lengths_parses_f64(struct slice text);
static bool lengths_completes(struct slice known, struct slice unit, bool open_start, bool open_end);
static bool lengths_unitless(const struct ast_attr *a, bool svg);

// lengths.rs:19-67
static bool lengths_each_visit(const struct expr *value, struct slice_expr_ref_pair_list *bindings,
                               size_t *budget,
                               bool (*check)(void *context, struct slice, struct syntax_span,
                                             struct lower_error *error),
                               void *context, struct lower_error *error) {
    if (*budget == 0)
        return true;
    (*budget)--;
    switch (value->kind) {
    case EXPR_STR:
        return check(context, value->str.text, value->str.span, error);
    case EXPR_TERNARY:
        TRY(lengths_each_visit(value->ternary.yes, bindings, budget, check, context, error));
        return lengths_each_visit(value->ternary.no, bindings, budget, check, context, error);
    case EXPR_MATCH: {
        PUSH(bindings, {value->match.var, nullptr});
        bool some = lengths_each_visit(value->match.some, bindings, budget, check, context, error);
        (void)POP(bindings);
        TRY(some);
        return lengths_each_visit(value->match.none, bindings, budget, check, context, error);
    }
    case EXPR_TYPED:
        return lengths_each_visit(value->typed.value, bindings, budget, check, context, error);
    case EXPR_LET: {
        PUSH(bindings, {value->let.name, value->let.value});
        bool body = lengths_each_visit(value->let.body, bindings, budget, check, context, error);
        (void)POP(bindings);
        return body;
    }
    case EXPR_IDENT: {
        bool found = false;
        uint32_t i = bindings->count;
        while (i > 0 && !found) {
            i--;
            found = slice_equal(bindings->at[i].first, value->ident.name);
        }
        if (!found || !bindings->at[i].second)
            return true;
        struct slice_expr_ref_pair_list earlier = SUBLIST(*bindings, 0, i);
        return lengths_each_visit(bindings->at[i].second, &earlier, budget, check, context, error);
    }
    default:
        return true;
    }
}

// lengths.rs:13-69
bool lengths_each_literal(const struct expr *value,
                          bool (*check)(void *context, struct slice, struct syntax_span,
                                        struct lower_error *error),
                          void *context, struct lower_error *error) {
    size_t budget = 4096;
    struct slice_expr_ref_pair_list bindings = {};
    return lengths_each_visit(value, &bindings, &budget, check, context, error);
}

// lengths.rs:73-108
static struct slice lengths_length_text(const struct expr *value, struct slice_expr_ref_pair_list bindings,
                                        size_t *budget) {
    static const struct slice UNKNOWN = {"\0", 1};
    if (!*budget)
        return UNKNOWN;
    --*budget;
    switch (value->kind) {
    case EXPR_STR:
        return value->str.text;
    case EXPR_NUMBER:
        return shortest_text((struct shortest){value->number.value});
    case EXPR_IDENT:
        for (uint32_t i = bindings.count; i-- > 0;)
            if (slice_equal(bindings.at[i].first, value->ident.name))
                return lengths_length_text(bindings.at[i].second, SUBLIST(bindings, 0, i), budget);
        return UNKNOWN;
    case EXPR_TEMPLATE: {
        struct builder text = {};
        EACH (part, value->template.parts)
            put(&text, part->kind == TEMPLATE_PART_TEXT ? part->text : lengths_length_text(&part->expr, bindings, budget));
        return built(&text);
    }
    case EXPR_BINARY: {
        if (value->binary.op != BIN_OP_ADD)
            return UNKNOWN;
        struct slice_option known = keyframes_constant(value, (struct fn_decl_list){});
        if (known.some)
            return known.value;
        struct slice left = lengths_length_text(value->binary.left, bindings, budget);
        return format("{}{}", left, lengths_length_text(value->binary.right, bindings, budget));
    }
    case EXPR_LET:
        bindings = COPY(bindings);
        PUSH(&bindings, ((struct slice_expr_ref_pair){value->let.name, value->let.value}));
        return lengths_length_text(value->let.body, bindings, budget);
    case EXPR_TYPED:
        return lengths_length_text(value->typed.value, bindings, budget);
    default:
        return UNKNOWN;
    }
}

// lengths.rs:110-114
bool lengths_check_length(struct slice name, const struct expr *value, struct lower_error *error) {
    // Shared derives can expand exponentially. Stop static inspection after a
    // bounded number of visits; larger expressions stay unchecked like dynamic inputs.
    return lengths_check_length_fragment(name, value, TEXT(""), TEXT(""), (struct slice_expr_ref_pair_list){},
                                         &(size_t){4096}, error);
}

// lengths.rs:116-130
static bool lengths_check_length_fragment(struct slice name, const struct expr *value, struct slice prefix,
                                          struct slice suffix, struct slice_expr_ref_pair_list bindings,
                                          size_t *budget, struct lower_error *error) {
    TRY(lengths_check_length_choices(name, value, prefix, suffix, bindings, budget, error));
    struct slice text = format("{}{}{}", prefix, lengths_length_text(value, bindings, budget), suffix);
    return !*budget || lengths_check_length_text(name, text, expr_span(value), error);
}

// lengths.rs:134-215
static bool lengths_check_length_choices(struct slice name, const struct expr *value, struct slice prefix,
                                         struct slice suffix, struct slice_expr_ref_pair_list bindings,
                                         size_t *budget, struct lower_error *error) {
    if (!*budget)
        return true;
    --*budget;
    switch (value->kind) {
    case EXPR_TERNARY:
        TRY(lengths_check_length_fragment(name, value->ternary.yes, prefix, suffix, bindings, budget, error));
        return lengths_check_length_fragment(name, value->ternary.no, prefix, suffix, bindings, budget, error);
    case EXPR_MATCH:
        TRY(lengths_check_length_fragment(name, value->match.some, prefix, suffix, bindings, budget, error));
        return lengths_check_length_fragment(name, value->match.none, prefix, suffix, bindings, budget, error);
    case EXPR_IDENT:
        for (uint32_t i = bindings.count; i-- > 0;)
            if (slice_equal(bindings.at[i].first, value->ident.name))
                return lengths_check_length_choices(name, bindings.at[i].second, prefix, suffix,
                                                    SUBLIST(bindings, 0, i), budget, error);
        return true;
    case EXPR_LET:
        bindings = COPY(bindings);
        PUSH(&bindings, ((struct slice_expr_ref_pair){value->let.name, value->let.value}));
        return lengths_check_length_choices(name, value->let.body, prefix, suffix, bindings, budget, error);
    case EXPR_TYPED:
        return lengths_check_length_choices(name, value->typed.value, prefix, suffix, bindings, budget, error);
    case EXPR_TEMPLATE: {
        struct slice_list text = {};
        EACH (part, value->template.parts)
            PUSH(&text,
                 part->kind == TEMPLATE_PART_TEXT ? part->text : lengths_length_text(&part->expr, bindings, budget));
        for (uint32_t i = 0; i < text.count; i++)
            if (value->template.parts.at[i].kind == TEMPLATE_PART_EXPR)
                TRY(lengths_check_length_choices(
                    name, &value->template.parts.at[i].expr,
                    format("{}{}", prefix, slice_join(SUBLIST(text, 0, i), TEXT(""))),
                    format("{}{}", slice_join(SUBLIST(text, i + 1, text.count), TEXT("")), suffix), bindings, budget,
                    error));
        return true;
    }
    case EXPR_BINARY: {
        if (value->binary.op != BIN_OP_ADD)
            return true;
        const struct expr *a = value->binary.left, *b = value->binary.right;
        TRY(lengths_check_length_choices(name, a, prefix,
                                         format("{}{}", lengths_length_text(b, bindings, budget), suffix), bindings,
                                         budget, error));
        return lengths_check_length_choices(name, b, format("{}{}", prefix, lengths_length_text(a, bindings, budget)),
                                            suffix, bindings, budget, error);
    }
    default:
        return true;
    }
}

// `text` without the NUL characters and white space at either end: `trim_matches` with that predicate.
static struct slice lengths_trim_unknown(struct slice text) {
    bool found = false;
    uint32_t start = 0, end = 0;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t at = i, c = next_code_point(text, &i);
        if (c == 0 || is_whitespace(c))
            continue;
        if (!found) {
            start = at;
            found = true;
        }
        end = i;
    }
    return found ? slice_range(text, start, end) : (struct slice){};
}

// The length of `text` without the ASCII letters at its end, and without `-` too when `dashes`.
static uint32_t lengths_letters_end(struct slice text, bool dashes) {
    uint32_t end = text.length;
    while (end > 0) {
        uint32_t c = (unsigned char)text.at[end - 1];
        if (!is_ascii_letter(c) && !(dashes && c == '-'))
            break;
        end--;
    }
    return end;
}

static bool lengths_refuse(struct slice name, struct slice value, struct syntax_span span,
                           struct lower_error *error) {
    return error_err(TEXT("lower-svg-length"),
                     format("`{}` on SVG `{}` is refused: use user units (unitless), px, in, cm, mm, Q, pt, "
                            "pc or %, with no space before the unit",
                            value, name),
                     span, error);
}

// `text` split at each `,` and ASCII white space, as `str::split` does: empty pieces stay.
static struct slice_list lengths_words(struct slice text) {
    struct slice_list words = {};
    uint32_t start = 0;
    for (uint32_t i = 0; i <= text.length; i++) {
        if (i == text.length) {
            PUSH(&words, slice_range(text, start, i));
            break;
        }
        uint32_t c = (unsigned char)text.at[i];
        if (c == ',' || is_ascii_space(c)) {
            PUSH(&words, slice_range(text, start, i));
            start = i + 1;
        }
    }
    return words;
}

static bool lengths_is_absolute_unit(struct slice word) {
    EACH (unit, LENGTH_LENGTH_ABSOLUTE_UNITS) {
        if (slice_equal_ignore_case(word, unit->first))
            return true;
    }
    return false;
}

static bool lengths_parses_f64(struct slice text) {
    double value;
    struct parse_float_error error;
    return num_parse_f64(text, &value, &error);
}

static bool lengths_completes(struct slice known, struct slice unit, bool open_start, bool open_end) {
    if (open_start && open_end)
        return slice_contains(known, unit);
    if (open_start)
        return slice_ends(known, unit);
    if (open_end)
        return slice_starts(known, unit);
    return false;
}

// lengths.rs:217-284
static bool lengths_check_length_text(struct slice name, struct slice text, struct syntax_span span,
                                      struct lower_error *error) {
    struct slice_list keywords = {};
    struct generated_prop_id_option prop = generated_prop_id_from_name(name);
    if (prop.some) {
        struct attribute_length_option grammar = attribute_length_of(prop.value);
        if (grammar.some)
            keywords = grammar.value.keywords;
    }
    if (slice_list_has(keywords, lengths_trim_unknown(text)))
        return true;
    struct slice before, after;
    if (slice_split_once(text, TEXT("("), &before, &after)) {
        before = slice_trim_end(before);
        uint32_t start = lengths_letters_end(before, true);
        return lengths_refuse(name, format("{}()", slice_from(before, start)), span, error);
    }
    struct slice_list words = lengths_words(text);
    EACH (word, words) {
        // Apart from its number a unit is no length (CSS Values 4 §6), and draws at 0.
        if (slice_is(*word, "%") || lengths_is_absolute_unit(*word))
            return lengths_refuse(name, format(" {}", *word), span, error);
        struct slice_list fragments = slice_split(*word, TEXT("\0"));
        bool after_unknown = false;
        for (uint32_t f = 0; f < fragments.count; f++) {
            struct slice fragment = fragments.at[f];
            uint32_t start = lengths_letters_end(fragment, false);
            bool open_start = after_unknown && start == 0;
            bool open_end = f + 1 < fragments.count;
            after_unknown = true;
            struct slice unit = slice_from(fragment, start);
            if (unit.length == 0 || length_length_parse(format("1{}", unit)).some)
                continue;
            // A trailing e can become an exponent only across unknown text.
            if (open_end && (slice_is(unit, "e") || slice_is(unit, "E"))
                && (open_start || lengths_parses_f64(slice_to(fragment, start))))
                continue;
            struct slice lower = slice_ascii_lower(unit);
            bool completes = false;
            EACH (known, LENGTH_LENGTH_ABSOLUTE_UNITS) {
                if (lengths_completes(known->first, lower, open_start, open_end)) {
                    completes = true;
                    break;
                }
            }
            EACH (known, keywords) {
                if (lengths_completes(*known, lower, open_start, open_end)) {
                    completes = true;
                    break;
                }
            }
            if (completes)
                continue;
            return lengths_refuse(name, slice_from(fragment, start), span, error);
        }
    }
    return true;
}

// lengths.rs:289-297
struct ast_attr_list_option lengths_coerce_lengths(struct slice tag, bool in_svg,
                                                   struct ast_attr_list attrs) {
    // Only an SVG element's attributes are SVG lengths: on a box or a
    // native module's tag (LLP 1024 D8) a same-named attribute is left as
    // written (`mode=` on `exact-fixture` is the module's, not feBlend's).
    if (!(svg_is_element(tag) || slice_is(tag, "svg") || (slice_is(tag, "text") && in_svg)))
        return (struct ast_attr_list_option){};
    return lengths_coerce(tag, in_svg, attrs);
}

// lengths.rs:301-329
struct slice_slice_pair_list lengths_authored_names(struct slice tag, bool in_svg) {
    static const struct slice_slice_pair TEXT_NAMES[] = {
        {TEXT("textX"), TEXT("x")},
        {TEXT("textY"), TEXT("y")},
        {TEXT("textDx"), TEXT("dx")},
        {TEXT("textDy"), TEXT("dy")},
    };
    static const struct slice_slice_pair FE_NAMES[] = {
        {TEXT("feDx"), TEXT("dx")},       {TEXT("feDy"), TEXT("dy")},
        {TEXT("feScale"), TEXT("scale")}, {TEXT("feRadius"), TEXT("radius")},
        {TEXT("feOrder"), TEXT("order")},
    };
    static const struct slice_slice_pair LIGHT_NAMES[] = {
        {TEXT("lightX"), TEXT("x")},
        {TEXT("lightY"), TEXT("y")},
        {TEXT("lightZ"), TEXT("z")},
    };
    struct slice_slice_pair_list out = {};
    if (slice_is(tag, "tspan") || (slice_is(tag, "text") && in_svg))
        EXTEND(&out, LIST_AT(struct slice_slice_pair_list, TEXT_NAMES));
    else if (slice_list_has(FE, tag))
        EXTEND(&out, LIST_AT(struct slice_slice_pair_list, FE_NAMES));
    if (slice_list_has(FE, tag) && slice_ends(tag, TEXT("Light")))
        EXTEND(&out, LIST_AT(struct slice_slice_pair_list, LIGHT_NAMES));
    return out;
}

// lengths.rs:331-342
bool lengths_check_authored_names(struct slice tag, bool in_svg, struct ast_attr_list attrs,
                                  struct lower_error *error) {
    struct slice_slice_pair_list names = lengths_authored_names(tag, in_svg);
    EACH (pair, names) {
        EACH (a, attrs) {
            if (slice_equal(a->name, pair->first)) {
                *error = lint_attr_refusal(tag, a, (struct slice_option){true, pair->second});
                return false;
            }
        }
    }
    return true;
}

static bool lengths_unitless(const struct ast_attr *a, bool svg) {
    return svg && slice_in(a->name, "x", "y", "rx", "ry", "cx", "cy", "r", "width", "height")
           && a->value.kind == EXPR_STR && num_css_f64(slice_trim(a->value.str.text)).some;
}

// lengths.rs:344-404
static struct ast_attr_list_option lengths_coerce(struct slice tag, bool in_svg, struct ast_attr_list attrs) {
    struct slice_slice_pair_list names = lengths_authored_names(tag, in_svg);
    if (names.count) {
        struct ast_attr_list renamed = {};
        EACH (a, attrs) {
            struct ast_attr out = ast_attr_clone(a);
            EACH (pair, names) {
                if (slice_equal(pair->second, a->name)) {
                    out.name = pair->first;
                    break;
                }
            }
            PUSH(&renamed, out);
        }
        struct ast_attr_list_option coerced = slice_list_has(FE, tag)
                                                  ? lengths_coerce(TEXT("g"), in_svg, renamed)
                                                  : lengths_coerce(TEXT(""), false, renamed);
        return (struct ast_attr_list_option){true, coerced.some ? coerced.value : renamed};
    }
    bool svg = svg_is_element(tag) || slice_is(tag, "svg");
    // A geometry property's presentation attribute is a unitless number
    // (`y="46"`), which CSS's grammar for the row would refuse.
    bool any = false;
    EACH (a, attrs) {
        if (lengths_unitless(a, svg) || (svg_is_length_prop(a->name) && a->value.kind != EXPR_STR)) {
            any = true;
            break;
        }
    }
    if (!any)
        return (struct ast_attr_list_option){};
    struct ast_attr_list out = {};
    EACH (a, attrs) {
        if (lengths_unitless(a, svg)) {
            struct f64_option n = num_css_f64(slice_trim(a->value.str.text));
            struct ast_attr attr = ast_attr_clone(a);
            attr.value =
                (struct expr){.kind = EXPR_NUMBER, .number = {n.some ? n.value : 0.0, a->value.str.span}};
            PUSH(&out, attr);
            continue;
        }
        if (!svg_is_length_prop(a->name)) {
            PUSH(&out, ast_attr_clone(a));
            continue;
        }
        struct ast_attr attr = ast_attr_clone(a);
        switch (a->value.kind) {
        case EXPR_STR:
            break;
        case EXPR_NUMBER:
            attr.value = (struct expr){
                .kind = EXPR_STR,
                .str = {shortest_text((struct shortest){a->value.number.value}), a->value.number.span}};
            break;
        default:
            attr.value = (struct expr){
                .kind = EXPR_TEMPLATE,
                .template = {LIST_OF(struct template_part_list,
                                     (struct template_part){.kind = TEMPLATE_PART_EXPR,
                                                            .expr = expr_clone(&a->value)}),
                             a->span},
            };
            break;
        }
        PUSH(&out, attr);
    }
    return (struct ast_attr_list_option){true, out};
}
