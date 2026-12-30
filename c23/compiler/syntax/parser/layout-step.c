// contract/syntax/src/parser/layout_step.rs
#include "../syntax.h"

static bool parser_layout_dimension(struct parser *self, struct slice *out, struct syntax_error *error);
static bool parser_offset_err(const struct parser *self, struct slice detail, struct syntax_error *error);
static bool parser_layout_offset(struct parser *self, struct f64_option *out, struct syntax_error *error);

// layout_step.rs:8-23
static bool parser_layout_dimension(struct parser *self, struct slice *out, struct syntax_error *error) {
    const struct token_kind *k = parser_peek_kind(self);
    if (k->kind == TOKEN_KIND_IDENT && slice_list_has(LAYOUT_MEASURES, k->ident)) {
        *out = k->ident;
        parser_next(self);
        return true;
    }
    return parser_err(self, TEXT("syntax-expected-step"),
                      format("`expect layout` needs a size (width, height), edge (left, right, top, bottom), "
                             "position (x, y), center (centerX, centerY) or text baseline, found {}",
                             parser_describe(parser_peek_kind(self))),
                      error);
}

// layout_step.rs:25-29
static bool parser_offset_err(const struct parser *self, struct slice detail, struct syntax_error *error) {
    return parser_err(self, TEXT("syntax-expected-step"),
                      format("`expect layout` {}; write `layout \"<id>\" <measure> + <points>` or "
                             "`layout \"<id>\" <measure> - <points>`",
                             detail),
                      error);
}

// layout_step.rs:31-54
static bool parser_layout_offset(struct parser *self, struct f64_option *out, struct syntax_error *error) {
    const struct token_kind *sign_kind = parser_peek_kind(self);
    if (sign_kind->kind != TOKEN_KIND_PUNCT || !slice_in(sign_kind->punct, "+", "-")) {
        *out = (struct f64_option){};
        return true;
    }
    struct slice sign = sign_kind->punct;
    parser_next(self);
    const struct token_kind *number = parser_peek_kind(self);
    if (number->kind != TOKEN_KIND_NUMBER)
        return parser_offset_err(
            self,
            format("offset after `{}` needs a non-negative number, found {}", sign, parser_describe(number)),
            error);
    double points = number->number;
    parser_next(self);
    const struct token_kind *found = parser_peek_kind(self);
    if ((found->kind == TOKEN_KIND_IDENT && !slice_is(found->ident, "within"))
        || (found->kind == TOKEN_KIND_PUNCT && slice_is(found->punct, "%")))
        return parser_offset_err(
            self, format("offset distance is in points, written bare; unexpected {}", parser_describe(found)),
            error);
    *out = (struct f64_option){true, slice_is(sign, "-") ? 0.0 - points : points};
    return true;
}

// layout_step.rs:56-62
// A testId in quotes, or the bare name of a remembered box.
bool parser_layout_box(struct parser *self, struct layout_box *out, struct syntax_error *error) {
    if (parser_peek_kind(self)->kind == TOKEN_KIND_IDENT) {
        struct slice_syntax_span_pair name = {};
        TRY(parser_ident(self, &name, error));
        *out = (struct layout_box){.kind = LAYOUT_BOX_REMEMBERED, .remembered = name.first};
        return true;
    }
    struct slice target;
    TRY(parser_str_lit(self, TEXT("a testId"), &target, error));
    *out = (struct layout_box){.kind = LAYOUT_BOX_LIVE, .live = target};
    return true;
}

// layout_step.rs:65-70
// After `remember layout`, read the node and the name.
bool parser_remember_layout(struct parser *self, struct syntax_span span, struct test_steps_step *out,
                            struct syntax_error *error) {
    struct slice target;
    TRY(parser_str_lit(self, TEXT("a testId"), &target, error));
    struct syntax_span as_span;
    TRY(parser_expect_word(self, TEXT("as"), &as_span, error));
    struct slice_syntax_span_pair name = {};
    TRY(parser_ident(self, &name, error));
    *out = (struct test_steps_step){.kind = TEST_STEPS_STEP_REMEMBER_LAYOUT,
                                    .remember_layout = {.target = target, .name = name.first, .span = span}};
    return true;
}

// layout_step.rs:73-142
// After `expect layout`, read the box, comparison and optional tolerance.
bool parser_expect_layout(struct parser *self, struct syntax_span span, struct test_steps_step *out,
                          struct syntax_error *error) {
    struct layout_box target;
    TRY(parser_layout_box(self, &target, error));
    struct slice dimension;
    TRY(parser_layout_dimension(self, &dimension, error));
    enum state_comparison comparison;
    if (parser_eat_punct(self, TEXT("==")))
        comparison = STATE_COMPARISON_EQUAL;
    else if (parser_eat_punct(self, TEXT("<=")))
        comparison = STATE_COMPARISON_AT_MOST;
    else if (parser_eat_punct(self, TEXT(">=")))
        comparison = STATE_COMPARISON_AT_LEAST;
    else
        return parser_offset_err(
            self, format("takes `==`, `<=` or `>=`, found {}", parser_describe(parser_peek_kind(self))),
            error);
    struct layout_operand value = {};
    if (parser_at_ident(self, TEXT("layout"))) {
        parser_next(self);
        value.kind = LAYOUT_OPERAND_BOX_MEASURE;
        TRY(parser_layout_box(self, &value.box_measure.target, error));
        TRY(parser_layout_dimension(self, &value.box_measure.dimension, error));
        TRY(parser_layout_offset(self, &value.box_measure.offset, error));
    } else {
        double n;
        TRY(parser_step_number(self, TEXT("a coordinate or size in viewport points"), &n, error));
        if (n < 0.0 && slice_in(dimension, "width", "height"))
            return parser_err(self, TEXT("syntax-expected-step"),
                              TEXT("`expect layout` compares a size of 0 or more"), error);
        value.kind = LAYOUT_OPERAND_POINTS;
        value.points = n;
    }
    struct f64_option tolerance = {};
    if (parser_at_ident(self, TEXT("within"))) {
        parser_next(self);
        double n;
        TRY(parser_step_number(self, TEXT("a nonnegative tolerance in points"), &n, error));
        if (n < 0.0)
            return parser_err(self, TEXT("syntax-expected-step"),
                              TEXT("layout tolerance must be nonnegative"), error);
        tolerance = (struct f64_option){true, n};
    }
    const struct token_kind *k = parser_peek_kind(self);
    if (k->kind == TOKEN_KIND_PUNCT && slice_in(k->punct, "+", "-")) {
        struct slice reason;
        if (value.kind == LAYOUT_OPERAND_POINTS)
            reason = TEXT("does not take an offset after a bare number");
        else if (value.box_measure.offset.some)
            reason = TEXT("takes at most one offset on a box measure before `within`");
        else
            reason = TEXT("accepts an offset before `within` on a right-hand box measure");
        return parser_offset_err(self, format("{}, found `{}`", reason, k->punct), error);
    }
    if (k->kind == TOKEN_KIND_IDENT)
        return parser_err(
            self, TEXT("syntax-expected-step"),
            format("`expect layout` compares in points, written bare; unexpected `{}`", k->ident), error);
    *out = (struct test_steps_step){.kind = TEST_STEPS_STEP_EXPECT_LAYOUT,
                                    .expect_layout = {.target = target,
                                                      .dimension = dimension,
                                                      .comparison = comparison,
                                                      .value = value,
                                                      .tolerance = tolerance,
                                                      .span = span}};
    return true;
}

// layout_step.rs:144-173
// `await keyboard overlap` or `await keyboard no overlap`.
bool parser_await_step(struct parser *self, struct syntax_span span, struct test_steps_step *out,
                       struct syntax_error *error) {
    if (!parser_at_ident(self, TEXT("keyboard")))
        return parser_err(self, TEXT("syntax-expected-step"),
                          TEXT("`await` takes `keyboard overlap` or `keyboard no overlap`"), error);
    parser_next(self);
    bool overlap;
    if (parser_at_ident(self, TEXT("overlap"))) {
        parser_next(self);
        overlap = true;
    } else if (parser_at_ident(self, TEXT("no"))) {
        parser_next(self);
        if (!parser_at_ident(self, TEXT("overlap")))
            return parser_err(self, TEXT("syntax-expected-step"),
                              TEXT("`await keyboard no` takes `overlap`: write `await keyboard no overlap`"),
                              error);
        parser_next(self);
        overlap = false;
    } else {
        return parser_err(self, TEXT("syntax-expected-step"),
                          TEXT("`await keyboard` takes `overlap` or `no overlap`"), error);
    }
    *out = (struct test_steps_step){.kind = TEST_STEPS_STEP_AWAIT_KEYBOARD,
                                    .await_keyboard = {.overlap = overlap, .span = span}};
    return true;
}

// layout_step.rs:214-233
bool layout_step_known(const struct layout_box *target, struct slice_syntax_span_map saved,
                       struct syntax_span span, struct syntax_error *error) {
    if (target->kind != LAYOUT_BOX_REMEMBERED || slice_syntax_span_map_has(saved, target->remembered))
        return true;
    struct slice_list names = {};
    EACH (entry, saved)
        PUSH(&names, format("`{}`", entry->key));
    struct slice listed = names.count ? slice_join(names, TEXT(", ")) : TEXT("none");
    *error = (struct syntax_error){
        TEXT("syntax-expected-step"),
        format(
            "no layout is remembered as `{}` before this line; remembered: {}. Use `remember layout \"<id>\" "
            "as {}` earlier in this test, or quote a testId",
            target->remembered, listed, target->remembered),
        span};
    return false;
}

// layout_step.rs:178-210
static bool layout_step_during(const struct during_op *op, struct slice_syntax_span_map *saved,
                               struct syntax_error *error);

static bool layout_step_walk(struct test_steps_step_list steps, struct slice_syntax_span_map *saved,
                             struct syntax_error *error) {
    EACH (step, steps) {
        switch (step->kind) {
        case TEST_STEPS_STEP_REMEMBER_LAYOUT: {
            struct slice name = step->remember_layout.name;
            struct syntax_span span = step->remember_layout.span;
            const struct syntax_span *first = slice_syntax_span_map_get(*saved, name);
            if (first)
                return parser_duplicate(TEXT("layout"), name, span, *first, error);
            slice_syntax_span_map_put(saved, name, span);
            break;
        }
        case TEST_STEPS_STEP_EXPECT_LAYOUT:
            TRY(layout_step_known(&step->expect_layout.target, *saved, step->expect_layout.span, error));
            if (step->expect_layout.value.kind == LAYOUT_OPERAND_BOX_MEASURE)
                TRY(layout_step_known(&step->expect_layout.value.box_measure.target, *saved,
                                      step->expect_layout.span, error));
            break;
        case TEST_STEPS_STEP_PERF:
            TRY(layout_step_walk(step->perf.steps, saved, error));
            break;
        case TEST_STEPS_STEP_DRAG:
            EACH (op, step->drag.during)
                TRY(layout_step_during(op, saved, error));
            EACH (leg, step->drag.path)
                EACH (op, leg->during)
                    TRY(layout_step_during(op, saved, error));
            break;
        default:
            break;
        }
    }
    return true;
}

static bool layout_step_during(const struct during_op *op, struct slice_syntax_span_map *saved,
                               struct syntax_error *error) {
    if (op->kind != DURING_OP_EXPECT)
        return true;
    return layout_step_walk((struct test_steps_step_list){.at = op->expect, .count = 1, .room = 1}, saved,
                            error);
}

// layout_step.rs:177-212
bool layout_step_check(struct test_steps_step_list steps, struct syntax_error *error) {
    struct slice_syntax_span_map saved = {};
    return layout_step_walk(steps, &saved, error);
}
