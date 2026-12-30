// contract/lower/src/box_transform.rs
#include "lower.h"

#define SAME                                                                                                 \
    TEXT("Give each stop the same functions in the same order, or `none`. A function that a stop does not "  \
         "need takes its neutral value, as `scaleY(1)` or `skewX(0deg)`")
#define UNREADABLE                                                                                           \
    TEXT("the value is a string the compiler cannot read; choose between literals, or bind `translate`, "    \
         "`rotate` or `scale` instead")
static const struct slice BOX_TRANSFORM_ROWS_1[] = {TEXT("translate"), TEXT("rotate"), TEXT("scale")};
const struct slice_list BOX_TRANSFORM_ROWS = {(void *)BOX_TRANSFORM_ROWS_1, 3, 0};

static void lower_lowerer_note_lists(struct lower_lowerer *self, struct slice_syntax_span_pair_list lists);
static bool box_transform_has_unit(struct slice text, struct slice_list units);
static bool box_transform_is_length(struct slice text);
static bool box_transform_is_angle(struct slice text);

struct transitions_scan {
    struct transition_property property;
    bool names;
};

static bool box_transform_transitions_visit(void *context, struct slice text, struct syntax_span span,
                                            struct lower_error *error) {
    (void)span;
    (void)error;
    struct transitions_scan *scan = context;
    struct transitions list = {};
    struct parse_error parse_error = {};
    if (!transitions_parse(text, &list, &parse_error))
        list = (struct transitions){};
    EACH (t, list.value)
        scan->names |= transition_property_equal(t->property, scan->property);
    return true;
}

// box_transform.rs:35-91
bool box_transform_lower(struct slice tag, bool in_svg, struct ast_attr_list attrs, bool animated,
                         struct ast_attr_list_option *out, struct lower_error *error) {
    // The elements `check_svg` counts as SVG.
    if (svg_is_element(tag) || slice_is(tag, "svg") || (slice_is(tag, "text") && in_svg)) {
        *out = (struct ast_attr_list_option){};
        return true;
    }
    uint32_t index = 0;
    while (index < attrs.count
           && !(slice_is(attrs.at[index].name, "transform") && !native_leftover(tag, &attrs.at[index])))
        index++;
    if (index == attrs.count) {
        *out = (struct ast_attr_list_option){};
        return true;
    }
    const struct ast_attr *transform = &attrs.at[index];
    struct ast_attr_list rewritten = ast_attr_list_clone(attrs);
    bool whole = animated;
    for (uint32_t i = 0; i < attrs.count && !whole; i++)
        whole = slice_list_has(BOX_TRANSFORM_ROWS, attrs.at[i].name);
    whole = whole
            || box_transform_transitions(attrs,
                                         (struct transition_property){.kind = TRANSITION_PROPERTY_TRANSFORM});
    struct expr_x3 rows = {};
    struct slice split_error = {};
    if (!whole && box_transform_split(&transform->value, &rows, &split_error)) {
        REMOVE(&rewritten, index, 1);
        for (uint32_t row = 0; row < 3; row++) {
            if (rows.at[row].kind == EXPR_NONE)
                continue;
            INSERT(&rewritten, index,
                   ((struct ast_attr){BOX_TRANSFORM_ROWS.at[row], rows.at[row], transform->span,
                                      transform->written}));
        }
        *out = (struct ast_attr_list_option){true, rewritten};
        return true;
    }
    struct transform_list_list lists = {};
    struct expr value = {};
    struct slice clause = {};
    if (!box_transform_list(&transform->value, &lists, &value, &clause))
        return error_err(TEXT("lower-attr-tag"), format("{}; here {}", BOX_TRANSFORM_REFUSAL, clause),
                         transform->span, error);
    rewritten.at[index].value = value;
    bool moves =
        box_transform_transitions(attrs, (struct transition_property){.kind = TRANSITION_PROPERTY_TRANSFORM})
        || box_transform_transitions(attrs, (struct transition_property){.kind = TRANSITION_PROPERTY_ALL});
    RETAIN(l, &lists, l->value.count > 0);
    bool differs = false;
    EACH (l, lists)
        differs |= !transform_list_matches(l, lists.at);
    if (moves && differs)
        return error_err(
            TEXT("lower-attr-value"),
            format("this `transition` moves between `transform`s that name different functions. {}", SAME),
            transform->span, error);
    *out = (struct ast_attr_list_option){true, rewritten};
    return true;
}

// box_transform.rs:94-105
bool box_transform_transitions(struct ast_attr_list attrs, struct transition_property property) {
    struct transitions_scan scan = {property, false};
    struct lower_error ignored = {};
    EACH (a, attrs)
        if (slice_is(a->name, "transition")
            && !lengths_each_literal(&a->value, box_transform_transitions_visit, &scan, &ignored))
            UNREACHABLE("the visit refuses nothing");
    return scan.names;
}

struct animates_scan {
    struct lower_lowerer *self;
    bool animates;
};

static bool box_transform_animates_visit(void *context, struct slice text, struct syntax_span span,
                                         struct lower_error *error) {
    (void)span;
    (void)error;
    struct animates_scan *scan = context;
    struct animations list = {};
    struct parse_error parse_error = {};
    if (!animations_parse(text, &list, &parse_error))
        list = (struct animations){};
    EACH (a, list.value)
        scan->animates |= slice_set_has(scan->self->transform_keyframes, a->name);
    return true;
}

// box_transform.rs:110-122
bool lower_lowerer_animates_transform(struct lower_lowerer *self, struct ast_attr_list attrs) {
    struct animates_scan scan = {self, false};
    struct lower_error ignored = {};
    EACH (a, attrs)
        if (slice_in(a->name, "animation", "-exact-exit-animation")
            && !lengths_each_literal(&a->value, box_transform_animates_visit, &scan, &ignored))
            UNREACHABLE("the visit refuses nothing");
    return scan.animates;
}

// box_transform.rs:125-130
void lower_lowerer_note_keyframes(struct lower_lowerer *self, struct slice name,
                                  struct slice_syntax_span_pair_list lists) {
    if (lists.count) {
        slice_set_add(&self->transform_keyframes, name);
        lower_lowerer_note_lists(self, lists);
    }
}

struct transform_lists {
    struct slice_syntax_span_pair_list *lists;
    struct syntax_span span;
};

static bool box_transform_note_visit(void *context, struct slice text, struct syntax_span at,
                                     struct lower_error *error) {
    (void)at;
    (void)error;
    struct transform_lists *note = context;
    PUSH(note->lists, ((struct slice_syntax_span_pair){text, note->span}));
    return true;
}

// box_transform.rs:133-141
void lower_lowerer_note_transform(struct lower_lowerer *self, const struct expr *value,
                                  struct syntax_span span) {
    struct slice_syntax_span_pair_list lists = {};
    struct transform_lists note = {&lists, span};
    struct lower_error ignored = {};
    if (!lengths_each_literal(value, box_transform_note_visit, &note, &ignored))
        UNREACHABLE("the visit refuses nothing");
    lower_lowerer_note_lists(self, lists);
}

static bool box_transform_is_skew_name(struct slice name) {
    return slice_starts(name, TEXT("skew")) || slice_is(name, "matrix");
}

// box_transform.rs:145-155
// Record the first `transform`, which only the web draws: the list with a function that has no
// row, or else the first list.
static void lower_lowerer_note_lists(struct lower_lowerer *self, struct slice_syntax_span_pair_list lists) {
    struct sites *sites = self->sites;
    if (!sites || sites->transform.some)
        return;
    struct syntax_span_slice_option_pair_option odd = {};
    for (uint32_t i = 0; i < lists.count && !odd.some; i++) {
        struct slice_list names =
            slice_split(slice_replace(lists.at[i].first, TEXT("("), TEXT(" ")), TEXT(" "));
        for (uint32_t j = 0; j < names.count; j++) {
            if (box_transform_is_skew_name(names.at[j])) {
                odd = (struct syntax_span_slice_option_pair_option){
                    true, {lists.at[i].second, {true, names.at[j]}}};
                break;
            }
        }
    }
    if (odd.some)
        sites->transform = odd;
    else if (lists.count)
        sites->transform = (struct syntax_span_slice_option_pair_option){true, {lists.at[0].second, {}}};
}

// box_transform.rs:160-198
bool box_transform_list(const struct expr *value, struct transform_list_list *lists, struct expr *out,
                        struct slice *error) {
    const struct expr *v = style_syntax_style_input(value);
    switch (v->kind) {
    case EXPR_STR: {
        struct slice css = {};
        if (!box_transform_css(v->str.text, &css, error))
            return false;
        struct transform_list_option parsed = transform_list_parse(css);
        if (!parsed.some)
            UNREACHABLE("a checked list");
        PUSH(lists, parsed.value);
        *out = (struct expr){EXPR_STR, .str = {css, v->str.span}};
        return true;
    }
    case EXPR_NONE:
        *out = (struct expr){EXPR_NONE, .none = v->none};
        return true;
    case EXPR_TERNARY: {
        struct expr *yes = NEW(struct expr);
        struct expr *no = NEW(struct expr);
        if (!box_transform_list(v->ternary.yes, lists, yes, error))
            return false;
        if (!box_transform_list(v->ternary.no, lists, no, error))
            return false;
        *out = (struct expr){EXPR_TERNARY,
                             .ternary = {BOX(expr_clone(v->ternary.condition)), yes, no, v->ternary.span}};
        return true;
    }
    case EXPR_MATCH: {
        struct expr *some = NEW(struct expr);
        struct expr *none = NEW(struct expr);
        if (!box_transform_list(v->match.some, lists, some, error))
            return false;
        if (!box_transform_list(v->match.none, lists, none, error))
            return false;
        *out = (struct expr){EXPR_MATCH, .match = {BOX(expr_clone(v->match.subject)), v->match.var, some,
                                                   none, v->match.span}};
        return true;
    }
    case EXPR_LET: {
        struct expr *body = NEW(struct expr);
        if (!box_transform_list(v->let.body, lists, body, error))
            return false;
        *out =
            (struct expr){EXPR_LET, .let = {v->let.name, BOX(expr_clone(v->let.value)), body, v->let.span}};
        return true;
    }
    default:
        *error = UNREADABLE;
        return false;
    }
}

// box_transform.rs:204-210
struct slice_slice_option_pair box_transform_keyframe(struct slice name, struct slice value) {
    if (!slice_is(name, "transform"))
        return (struct slice_slice_option_pair){value, {}};
    struct slice css = {};
    struct slice why = {};
    if (box_transform_css(value, &css, &why))
        return (struct slice_slice_option_pair){css, {}};
    return (struct slice_slice_option_pair){value, {true, why}};
}

struct css_scan {
    struct builder out;
    uint32_t count;
};

static bool box_transform_any(struct slice text) {
    (void)text;
    return true;
}

static bool box_transform_css_visit(void *context, struct slice name, struct slice text,
                                    struct slice *error) {
    struct css_scan *scan = context;
    scan->count++;
    struct slice_list args = box_transform_arguments(text);
    struct slice lower = slice_ascii_lower(name);
    const char *takes = "";
    bool (*valid)(struct slice) = box_transform_any;
    if (slice_is(lower, "skew")) {
        takes = "one or two angles";
        valid = box_transform_is_angle;
    } else if (slice_in(lower, "skewx", "skewy")) {
        takes = "one angle";
        valid = box_transform_is_angle;
    } else if (slice_is(lower, "matrix")) {
        takes = "six numbers";
        valid = box_transform_is_number;
    } else {
        struct size_expr_pair fn = {};
        if (!box_transform_function(name, text, (struct syntax_span){}, &fn, error))
            return false;
        switch (fn.first) {
        case 0:
            takes = "lengths in `px`. For a percentage, put the `translate` property before the list, as "
                    "`translate=\"50% 0\"`";
            valid = box_transform_is_length;
            break;
        case 1:
            takes = "one angle";
            valid = box_transform_is_angle;
            break;
        default:
            takes = "numbers or percentages";
            valid = box_transform_any;
            break;
        }
    }
    bool counted = true;
    if (slice_in(lower, "skewx", "skewy"))
        counted = args.count == 1;
    else if (slice_is(lower, "skew"))
        counted = args.count == 1 || args.count == 2;
    else if (slice_is(lower, "matrix"))
        counted = args.count == 6;
    bool all_valid = true;
    for (uint32_t i = 0; i < args.count && all_valid; i++)
        all_valid = valid(args.at[i]);
    if (!counted || !all_valid) {
        *error = format("`{}({})` is invalid. `{}(…)` takes {}", name, text, name, takes);
        return false;
    }
    struct slice_list shown = {};
    for (uint32_t i = 0; i < args.count; i++) {
        struct slice a = args.at[i];
        if (slice_ends(a, TEXT("%"))) {
            double number = 0;
            struct slice ignored = {};
            if (!box_transform_factor(a, &number, &ignored))
                UNREACHABLE("a checked factor");
            PUSH(&shown, format("{}", number));
        } else {
            PUSH(&shown, a);
        }
    }
    struct slice joined = slice_join(shown, TEXT(", "));
    struct slice shown_name = slice_is(lower, "rotatez") ? TEXT("rotate") : name;
    put_format(&scan->out, "{}{}({})", scan->out.length ? TEXT(" ") : TEXT(""), shown_name, joined);
    return true;
}

// box_transform.rs:213-266
bool box_transform_css(struct slice text, struct slice *out, struct slice *error) {
    struct css_scan scan = {};
    if (!box_transform_each(text, box_transform_css_visit, &scan, error))
        return false;
    if (scan.count > MAX) {
        *error = format("the list has {} functions, and a box takes at most {}", scan.count, MAX);
        return false;
    }
    struct transform_list_option list = {true, {}};
    if (scan.out.length)
        list = transform_list_parse(built(&scan.out));
    if (list.some && transform_list_is_finite(&list.value)) {
        *out = transform_list_css(&list.value);
        return true;
    }
    *error = format("`{}` has a number out of range", text);
    return false;
}

// box_transform.rs:268-270
bool box_transform_is_number(struct slice text) {
    return num_css_f64(text).some;
}

// box_transform.rs:273-279
// A length or an angle has a unit, except zero.
static bool box_transform_has_unit(struct slice text, struct slice_list units) {
    struct slice lower = slice_ascii_lower(text);
    struct f64_option value = num_css_f64(lower);
    if (value.some && value.value == 0.0)
        return true;
    for (uint32_t i = 0; i < units.count; i++) {
        struct slice number = {};
        if (slice_strip_suffix(lower, units.at[i], &number) && box_transform_is_number(number))
            return true;
    }
    return false;
}

// box_transform.rs:281-283
static bool box_transform_is_length(struct slice text) {
    return box_transform_has_unit(text, LIST_OF(struct slice_list, TEXT("px")));
}

// box_transform.rs:285-287
static bool box_transform_is_angle(struct slice text) {
    return box_transform_has_unit(
        text, LIST_OF(struct slice_list, TEXT("deg"), TEXT("grad"), TEXT("rad"), TEXT("turn")));
}

struct split_ternary {
    struct expr *condition;
    struct syntax_span span;
};

struct split_match {
    struct expr *subject;
    struct slice var;
    struct syntax_span span;
};

static struct expr box_transform_build_ternary(void *context, struct expr *yes, struct expr *no) {
    const struct split_ternary *ctx = context;
    return (struct expr){EXPR_TERNARY, .ternary = {BOX(expr_clone(ctx->condition)), yes, no, ctx->span}};
}

static struct expr box_transform_build_match(void *context, struct expr *some, struct expr *none) {
    const struct split_match *ctx = context;
    return (struct expr){EXPR_MATCH,
                         .match = {BOX(expr_clone(ctx->subject)), ctx->var, some, none, ctx->span}};
}

// A choice's arm, where CSS `none` clears the rotation without a stacking context (LLP 1172.012).
static struct expr *box_transform_arm(struct expr e, bool rotate) {
    if (rotate && e.kind == EXPR_NONE)
        e = (struct expr){EXPR_STR, .str = {TEXT("none"), e.none}};
    return BOX(e);
}

// box_transform.rs:294-334
bool box_transform_split(const struct expr *value, struct expr_x3 *out, struct slice *error) {
    const struct expr *v = style_syntax_style_input(value);
    switch (v->kind) {
    case EXPR_STR:
        return box_transform_literal(v->str.text, v->str.span, out, error);
    case EXPR_NONE:
        for (uint32_t row = 0; row < 3; row++)
            out->at[row] = (struct expr){EXPR_NONE, .none = v->none};
        return true;
    case EXPR_TERNARY: {
        struct expr_x3 yes = {};
        struct expr_x3 no = {};
        if (!box_transform_split(v->ternary.yes, &yes, error)
            || !box_transform_split(v->ternary.no, &no, error))
            return false;
        struct split_ternary ctx = {v->ternary.condition, v->ternary.span};
        *out = box_transform_choices(yes, no, v->ternary.span, box_transform_build_ternary, &ctx);
        return true;
    }
    case EXPR_MATCH: {
        struct expr_x3 some = {};
        struct expr_x3 none = {};
        if (!box_transform_split(v->match.some, &some, error)
            || !box_transform_split(v->match.none, &none, error))
            return false;
        struct split_match ctx = {v->match.subject, v->match.var, v->match.span};
        *out = box_transform_choices(some, none, v->match.span, box_transform_build_match, &ctx);
        return true;
    }
    case EXPR_LET: {
        struct expr_x3 body = {};
        if (!box_transform_split(v->let.body, &body, error))
            return false;
        *out = body;
        for (uint32_t row = 0; row < 3; row++) {
            if (body.at[row].kind == EXPR_NONE)
                continue;
            out->at[row] = (struct expr){EXPR_LET, .let = {v->let.name, BOX(expr_clone(v->let.value)),
                                                           BOX(body.at[row]), v->let.span}};
        }
        return true;
    }
    default:
        *error = UNREADABLE;
        return false;
    }
}

// box_transform.rs:339-361
// Rotation pairs the angle and axis in one string choice (LLP 1172.012).
// CSS `none` clears both without establishing a stacking context. Omit
// the pair entirely when neither arm rotates.
struct expr_x3 box_transform_choices(struct expr_x3 left, struct expr_x3 right, struct syntax_span span,
                                     struct expr (*build)(void *context, struct expr *, struct expr *),
                                     void *context) {
    struct expr_x3 out = {};
    for (uint32_t row = 0; row < 3; row++) {
        struct expr a = left.at[row];
        struct expr b = right.at[row];
        bool rotate = slice_is(BOX_TRANSFORM_ROWS.at[row], "rotate");
        if (a.kind == EXPR_NONE && b.kind == EXPR_NONE)
            out.at[row] = (struct expr){EXPR_NONE, .none = span};
        else if (a.kind == EXPR_STR && b.kind == EXPR_STR && slice_equal(a.str.text, b.str.text))
            out.at[row] = a;
        else if (a.kind == EXPR_NUMBER && b.kind == EXPR_NUMBER && a.number.value == b.number.value)
            out.at[row] = a;
        else
            out.at[row] = build(context, box_transform_arm(a, rotate), box_transform_arm(b, rotate));
    }
    return out;
}

struct literal_scan {
    struct expr_x3 rows;
    struct syntax_span span;
    bool has_last;
    size_t last;
};

static bool box_transform_literal_visit(void *context, struct slice name, struct slice text,
                                        struct slice *error) {
    struct literal_scan *scan = context;
    struct size_expr_pair fn = {};
    if (!box_transform_function(name, text, scan->span, &fn, error))
        return false;
    if (scan->has_last && scan->last >= fn.first) {
        *error = (struct slice){};
        return false;
    }
    scan->has_last = true;
    scan->last = fn.first;
    scan->rows.at[fn.first] = fn.second;
    return true;
}

// box_transform.rs:365-378
bool box_transform_literal(struct slice text, struct syntax_span span, struct expr_x3 *out,
                           struct slice *error) {
    struct literal_scan scan = {.span = span};
    for (uint32_t row = 0; row < 3; row++)
        scan.rows.at[row] = (struct expr){EXPR_NONE, .none = span};
    if (!box_transform_each(text, box_transform_literal_visit, &scan, error))
        return false;
    *out = scan.rows;
    return true;
}

// box_transform.rs:381-398
bool box_transform_each(struct slice text,
                        bool (*visit)(void *context, struct slice, struct slice, struct slice *error),
                        void *context, struct slice *error) {
    struct slice rest = slice_trim(text);
    if (slice_equal_ignore_case(rest, TEXT("none")))
        return true;
    while (rest.length) {
        uint32_t open = slice_find(rest, TEXT("("), 0);
        if (open == NONE) {
            *error = format("`{}` is not a transform function", rest);
            return false;
        }
        struct slice name = slice_trim(slice_to(rest, open));
        uint32_t close = slice_find(rest, TEXT(")"), open);
        if (close == NONE) {
            *error = format("`{}(` has no closing parenthesis", name);
            return false;
        }
        if (!visit(context, name, slice_range(rest, open + 1, close), error))
            return false;
        rest = slice_trim_start(slice_from(rest, close + 1));
    }
    return true;
}

// A word for a function argument: not empty, and no white space.
static bool box_transform_is_one_word(struct slice s) {
    if (!s.length)
        return false;
    for (uint32_t i = 0; i < s.length;) {
        if (is_whitespace(next_code_point(s, &i)))
            return false;
    }
    return true;
}

// box_transform.rs:403-411
struct slice_list box_transform_arguments(struct slice text) {
    struct slice_list args = slice_split(text, TEXT(","));
    for (uint32_t i = 0; i < args.count; i++)
        args.at[i] = slice_trim_of(args.at[i], TEXT(" \t\n\f\r"));
    for (uint32_t i = 0; i < args.count; i++) {
        if (!box_transform_is_one_word(args.at[i]))
            return (struct slice_list){};
    }
    return args;
}

// box_transform.rs:414-422
bool box_transform_factor(struct slice a, double *out, struct slice *error) {
    struct slice n = a;
    double k = 1.0;
    if (slice_strip_suffix(a, TEXT("%"), &n))
        k = 0.01;
    struct f64_option value = num_css_f64(n);
    if (!value.some) {
        *error = format("`scale({})` is not a number", a);
        return false;
    }
    *out = value.value * k;
    return true;
}

// box_transform.rs:425-431
struct expr box_transform_factors(double x, double y, struct syntax_span span) {
    if (x == y)
        return (struct expr){EXPR_NUMBER, .number = {x, span}};
    return (struct expr){EXPR_STR, .str = {format("{} {}", x, y), span}};
}

static bool box_transform_takes(struct slice name, struct slice text, const char *expected,
                                struct slice *error) {
    *error = format("`{}({})` is invalid. `{}(…)` takes {}", name, text, name, expected);
    return false;
}

// box_transform.rs:436-474
bool box_transform_function(struct slice name, struct slice text, struct syntax_span span,
                            struct size_expr_pair *out, struct slice *error) {
    struct slice_list args = box_transform_arguments(text);
    struct slice lower = slice_ascii_lower(name);
    size_t index = 0;
    struct expr value = {};
    if (slice_is(lower, "translate") && args.count == 1) {
        value = (struct expr){EXPR_STR, .str = {args.at[0], span}};
    } else if (slice_is(lower, "translate") && args.count == 2) {
        value = (struct expr){EXPR_STR, .str = {format("{} {}", args.at[0], args.at[1]), span}};
    } else if (slice_is(lower, "translatex") && args.count == 1) {
        value = (struct expr){EXPR_STR, .str = {args.at[0], span}};
    } else if (slice_is(lower, "translatey") && args.count == 1) {
        value = (struct expr){EXPR_STR, .str = {format("0 {}", args.at[0]), span}};
    } else if (slice_is(lower, "translate")) {
        return box_transform_takes(
            name, text, "one or two lengths or percentages, with a comma between arguments", error);
    } else if (slice_in(lower, "translatex", "translatey")) {
        return box_transform_takes(name, text, "one length or percentage", error);
    } else if (slice_in(lower, "rotate", "rotatez") && args.count == 1) {
        index = 1;
        value = (struct expr){EXPR_STR, .str = {args.at[0], span}};
    } else if (slice_in(lower, "rotate", "rotatez")) {
        return box_transform_takes(name, text, "one angle", error);
    } else if (slice_is(lower, "scale") && args.count == 1) {
        double x = 0;
        if (!box_transform_factor(args.at[0], &x, error))
            return false;
        index = 2;
        value = box_transform_factors(x, x, span);
    } else if (slice_is(lower, "scale") && args.count == 2) {
        double x = 0;
        double y = 0;
        if (!box_transform_factor(args.at[0], &x, error) || !box_transform_factor(args.at[1], &y, error))
            return false;
        index = 2;
        value = box_transform_factors(x, y, span);
    } else if (slice_is(lower, "scalex") && args.count == 1) {
        double x = 0;
        if (!box_transform_factor(args.at[0], &x, error))
            return false;
        index = 2;
        value = box_transform_factors(x, 1.0, span);
    } else if (slice_is(lower, "scaley") && args.count == 1) {
        double y = 0;
        if (!box_transform_factor(args.at[0], &y, error))
            return false;
        index = 2;
        value = box_transform_factors(1.0, y, span);
    } else if (slice_is(lower, "scale")) {
        return box_transform_takes(name, text, "one or two factors, with a comma between arguments", error);
    } else if (slice_in(lower, "scalex", "scaley")) {
        return box_transform_takes(name, text, "one factor", error);
    } else if (slice_in(lower, "matrix", "matrix3d", "skew", "skewx", "skewy")) {
        *error = format("`{}(…)` has no individual property", name);
        return false;
    } else if (slice_in(lower, "translatez", "translate3d", "scalez", "scale3d", "rotatex", "rotatey",
                        "rotate3d", "perspective")) {
        *error = format("`{}(…)` is a 3D function", name);
        return false;
    } else {
        *error = format("`{}(…)` is not a transform function", name);
        return false;
    }
    out->first = index;
    out->second = value;
    return true;
}
