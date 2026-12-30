// contract/syntax/src/parser/steps.rs
#include "../syntax.h"

static const struct slice TEST_HOSTS_1[] = {
    TEXT("web"), TEXT("macos"), TEXT("ios"), TEXT("tvos"), TEXT("linux"), TEXT("windows"), TEXT("android"),
};
static const struct slice_list TEST_HOSTS = {(void *)TEST_HOSTS_1, 7, 0};
static const struct slice STEPS_LAUNCH_1[] = {
    TEXT("size"),      TEXT("at"),     TEXT("open"),   TEXT("stored"), TEXT("epoch"),
    TEXT("time-zone"), TEXT("locale"), TEXT("seed"),   TEXT("fresh"),  TEXT("before"),
    TEXT("answer"),    TEXT("fail"),   TEXT("prefer"),
};
const struct slice_list STEPS_LAUNCH = {(void *)STEPS_LAUNCH_1, 13, 0};

static bool parser_test_hosts(struct parser *self, struct slice_list *out, struct syntax_error *error);

// steps.rs:34-43
static bool font_weight(double n, struct syntax_span span, uint16_t *out, struct syntax_error *error) {
    if (n - trunc(n) != 0.0 || !(n >= 1.0 && n <= 1000.0)) {
        *error = (struct syntax_error){
            TEXT("syntax-font-weight"),
            format("font face weight `{}` is not a whole number from 1 to 1000", n), span};
        return false;
    }
    *out = n;
    return true;
}

// steps.rs:32-82, the block of a `font` declaration: one face per line.
static bool font_face_item(void *context, struct parser *p, struct syntax_error *error) {
    struct font_face_decl_list *faces = context;
    struct lexer_token token = parser_next(p);
    if (token.kind.kind != TOKEN_KIND_NUMBER) {
        *error = (struct syntax_error){TEXT("syntax-font-weight"),
                                       TEXT("a font face starts with a whole CSS weight from 1 to 1000"),
                                       token.span};
        return false;
    }
    uint16_t low = 0;
    uint16_t high = 0;
    TRY(font_weight(token.kind.number, token.span, &low, error));
    high = low;
    const struct token_kind *kind = parser_peek_kind(p);
    if (kind->kind == TOKEN_KIND_NUMBER) {
        double n = kind->number;
        struct syntax_span span = parser_next(p).span;
        TRY(font_weight(n, span, &high, error));
        if (high < low) {
            *error = (struct syntax_error){
                TEXT("syntax-font-weight"),
                format("font face weight range `{} {}` runs backwards; write the lighter weight first", low,
                       high),
                span};
            return false;
        }
    }
    bool italic = parser_at_ident(p, TEXT("italic"));
    if (italic)
        parser_next(p);
    struct syntax_span eq_span;
    TRY(parser_expect_punct(p, TEXT("="), &eq_span, error));
    struct slice source;
    TRY(parser_str_lit(p, TEXT("a TTF or OTF source path"), &source, error));
    TRY(parser_newline(p, error));
    struct font_face_decl face = {.weight = {.some = true, .value.at = {low, high}},
                                  .italic = italic,
                                  .source = source,
                                  .span = token.span};
    PUSH(faces, face);
    return true;
}

// steps.rs:12-91
bool parser_font_decl(struct parser *self, struct font_decl *out, struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("font"), &span, error));
    struct syntax_span name_span = parser_peek(self)->span;
    struct slice name;
    TRY(parser_str_lit(self, TEXT("a declared family name"), &name, error));
    syntax_span_syntax_span_map_put(&self->names.names, span, name_span);
    if (parser_eat_punct(self, TEXT("="))) {
        struct slice source;
        TRY(parser_str_lit(self, TEXT("a TTF or OTF source path"), &source, error));
        TRY(parser_newline(self, error));
        struct font_face_decl face = {.source = source, .span = span};
        struct font_face_decl_list faces = {};
        PUSH(&faces, face);
        *out = (struct font_decl){name, faces, span};
        return true;
    }
    TRY(parser_eat_block_colon_newline(self, error));
    struct font_face_decl_list faces = {};
    TRY(parser_block(self, font_face_item, &faces, error));
    if (!faces.count) {
        *error = (struct syntax_error){TEXT("syntax-font-faces"),
                                       format("`font \"{}\"` needs at least one face", name), span};
        return false;
    }
    *out = (struct font_decl){name, faces, span};
    return true;
}

// steps.rs:93-107
bool parser_str_lit(struct parser *self, struct slice what, struct slice *out, struct syntax_error *error) {
    const struct token_kind *kind = parser_peek_kind(self);
    if (kind->kind == TOKEN_KIND_STR) {
        *out = kind->str;
        parser_bump(self);
        return true;
    }
    return parser_err(self, TEXT("syntax-expected-string"),
                      format("expected {} in quotes, found {}", what, parser_describe(kind)), error);
}

// One step of a test's block, or of a `burst` or `perf` block, pushed as it is read.
static bool step_item(void *context, struct parser *p, struct syntax_error *error) {
    struct test_steps_step_list *steps = context;
    struct test_steps_step step;
    TRY(parser_step(p, &step, error));
    PUSH(steps, step);
    return true;
}

// Faults and preferences may also change between steps; the other launch lines lead the test.
static bool mid_test_kind(enum test_steps_step_kind kind) {
    switch (kind) {
    case TEST_STEPS_STEP_ANSWER_EVENTS:
    case TEST_STEPS_STEP_ANSWER_FETCH:
    case TEST_STEPS_STEP_FAIL_FETCH:
    case TEST_STEPS_STEP_ANSWER_CALL:
    case TEST_STEPS_STEP_FAIL_CALL:
    case TEST_STEPS_STEP_FAIL_SECRET:
    case TEST_STEPS_STEP_PREFER:
        return true;
    default:
        return false;
    }
}

// steps.rs:111-175
bool parser_test_decl(struct parser *self, struct test_decl *out, struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("test"), &span, error));
    struct slice name;
    TRY(parser_str_lit(self, TEXT("the test's name"), &name, error));
    struct slice_list hosts = {};
    TRY(parser_test_hosts(self, &hosts, error));
    TRY(parser_eat_block_colon_newline(self, error));
    struct test_steps_step_list steps = {};
    TRY(parser_block(self, step_item, &steps, error));
    struct test_steps_step_list_test_steps_step_list_pair split = test_steps_step_split_launch(steps);
    struct test_steps_step_list launch = split.first;
    struct test_steps_step_list rest = split.second;
    // Faults and preferences may also change between steps.
    const struct test_steps_step *late = nullptr;
    EACH (s, rest)
        if (steps_is_launch(s) && !mid_test_kind(s->kind)) {
            late = s;
            break;
        }
    if (late) {
        *error = (struct syntax_error){
            TEXT("syntax-expected-step"),
            format("`{}` leads a test's steps: its session opens with it, before any other step",
                   steps_launch_word(late)),
            test_steps_step_span(late)};
        return false;
    }
    for (uint32_t i = 0; i < launch.count; i++) {
        const struct test_steps_step *a = &launch.at[i];
        struct test_steps_step_list before = SUBLIST(launch, 0, i);
        if (a->kind == TEST_STEPS_STEP_STORED_SECRET) {
            bool opened = false;
            EACH (b, before)
                opened |= b->kind == TEST_STEPS_STEP_AT;
            if (opened) {
                *error = (struct syntax_error){TEXT("syntax-expected-step"),
                                               TEXT("Put `stored secret` before the opening path."),
                                               test_steps_step_span(a)};
                return false;
            }
        }
        EACH (b, before)
            if (steps_same_launch(a, b))
                return parser_duplicate(TEXT("launch line"), steps_launch_word(a), test_steps_step_span(a),
                                        test_steps_step_span(b), error);
    }
    for (uint32_t i = 0; i < steps.count; i++) {
        const struct test_steps_step *s = &steps.at[i];
        if (s->kind == TEST_STEPS_STEP_PERF)
            break;
        if (s->kind == TEST_STEPS_STEP_EXPECT_PERF) {
            *error = (struct syntax_error){
                TEXT("syntax-expected-step"),
                TEXT(
                    "`expect perf` reads the counts of a `perf` block before it, and this test has none yet"),
                s->expect_perf.span};
            return false;
        }
    }
    TRY(screenshot_check(steps, error));
    TRY(layout_step_check(steps, error));
    *out = (struct test_decl){name, hosts, steps, span};
    return true;
}

// steps.rs:177-197, the block of a `burst`: plain taps, edits and key presses.
static bool burst_refuse(struct syntax_span at, struct syntax_error *error) {
    *error = (struct syntax_error){TEXT("syntax-expected-step"),
                                   TEXT("`burst` takes only plain `tap`, `type` or `type … key` steps. Put "
                                        "waits and checks after the block."),
                                   at};
    return false;
}

static bool burst_item(void *context, struct parser *p, struct syntax_error *error) {
    struct test_steps_step_list *steps = context;
    struct syntax_span at = parser_peek(p)->span;
    if (!parser_at_ident(p, TEXT("tap")) && !parser_at_ident(p, TEXT("type")))
        return burst_refuse(at, error);
    struct test_steps_step step;
    TRY(parser_step(p, &step, error));
    bool plain = step.kind == TEST_STEPS_STEP_TYPE
                 || (step.kind == TEST_STEPS_STEP_TAP && step.tap.form.kind == TAP_FORM_PRESS
                     && !step.tap.modifiers.length)
                 || (step.kind == TEST_STEPS_STEP_KEY && !step.key.phase.some && !step.key.duration.some);
    if (!plain)
        return burst_refuse(at, error);
    PUSH(steps, step);
    return true;
}

// steps.rs:177-197
bool parser_burst(struct parser *self, struct syntax_span span, struct test_steps_step *out,
                  struct syntax_error *error) {
    TRY(parser_eat_block_colon_newline(self, error));
    struct test_steps_step_list steps = {};
    TRY(parser_required_block(self, span, TEXT("burst"), burst_item, &steps, error));
    *out = (struct test_steps_step){.kind = TEST_STEPS_STEP_BURST, .burst = {steps, span}};
    return true;
}

// steps.rs:199-233: the message for a step a `perf` block refuses, if the step is refused.
static bool perf_refusal(const struct test_steps_step *step, struct slice *message) {
    switch (step->kind) {
    case TEST_STEPS_STEP_SCREENSHOT_REGION:
        *message = TEXT("measure the work in `perf` and compare screenshots outside the block");
        return true;
    case TEST_STEPS_STEP_PERF:
    case TEST_STEPS_STEP_EXPECT_PERF:
        *message =
            TEXT("a `perf` block measures steps; its `expect perf` lines follow it, and blocks do not nest");
        return true;
    case TEST_STEPS_STEP_ROTATE:
        *message = TEXT("`rotate` waits for the scene on the wall clock, so it cannot run in a `perf` block");
        return true;
    case TEST_STEPS_STEP_FOLD:
        *message = TEXT(
            "`fold` waits for the simulator hinge on the wall clock, so it cannot run in a `perf` block");
        return true;
    case TEST_STEPS_STEP_AWAIT_KEYBOARD:
        *message = TEXT("`await keyboard` waits on the wall clock, so it cannot run in a `perf` block");
        return true;
    case TEST_STEPS_STEP_CLOCK: {
        // `clock +N real`, `clock held` and `clock until` let real time pass while the agent's clock stands.
        struct slice arg = step->clock.arg;
        if (slice_ends(arg, TEXT(" real")) || slice_is(arg, "held") || slice_starts(arg, TEXT("held "))
            || slice_starts(arg, TEXT("until "))) {
            *message = format(
                "`clock {}` lets the wall clock run, so the counts would depend on the machine's speed; "
                "step the agent's clock (`clock +N`, `clock data`, `clock settle`)",
                arg);
            return true;
        }
        break;
    }
    default:
        break;
    }
    struct slice word = steps_launch_word(step);
    if (!word.length)
        return false;
    *message = format("`{}` is a launch line and leads the test, not a `perf` block", word);
    return true;
}

// steps.rs:201-233
bool parser_perf_block(struct parser *self, struct syntax_span span, struct test_steps_step *out,
                       struct syntax_error *error) {
    TRY(parser_newline(self, error));
    struct test_steps_step_list steps = {};
    TRY(parser_required_block(self, span, TEXT("`perf`"), step_item, &steps, error));
    EACH (step, steps) {
        struct slice message;
        if (perf_refusal(step, &message)) {
            *error = (struct syntax_error){TEXT("syntax-expected-step"), message, test_steps_step_span(step)};
            return false;
        }
    }
    *out = (struct test_steps_step){.kind = TEST_STEPS_STEP_PERF, .perf = {steps, span}};
    return true;
}

// steps.rs:236-280
bool parser_expect_perf(struct parser *self, struct syntax_span span, struct test_steps_step *out,
                        struct syntax_error *error) {
    const struct token_kind *kind = parser_peek_kind(self);
    if (kind->kind != TOKEN_KIND_IDENT || !slice_in(kind->ident, "query", "built", "evaluated"))
        return parser_err(
            self, TEXT("syntax-expected-step"),
            format("`expect perf` counts `query <resource>`, `built \"<testId or component>\"` or "
                   "`evaluated \"<testId or component>\"`, found {}",
                   parser_describe(kind)),
            error);
    struct slice subject = kind->ident;
    parser_next(self);
    struct slice target;
    if (slice_is(subject, "query")) {
        struct slice_syntax_span_pair ident;
        TRY(parser_ident(self, &ident, error));
        target = ident.first;
    } else {
        TRY(parser_str_lit(self, TEXT("a testId or a component's name"), &target, error));
    }
    bool at_most = parser_eat_punct(self, TEXT("<="));
    if (!at_most) {
        struct syntax_span eq_span;
        TRY(parser_expect_punct(self, TEXT("=="), &eq_span, error));
    }
    kind = parser_peek_kind(self);
    bool whole = kind->kind == TOKEN_KIND_NUMBER && kind->number >= 0.0
                 && kind->number - trunc(kind->number) == 0.0 && kind->number <= UINT32_MAX;
    if (!whole)
        return parser_err(
            self, TEXT("syntax-expected-step"),
            format("`expect perf` compares with a whole count, found {}", parser_describe(kind)), error);
    uint32_t value = kind->number;
    parser_next(self);
    *out = (struct test_steps_step){.kind = TEST_STEPS_STEP_EXPECT_PERF,
                                    .expect_perf = {subject, target, at_most, value, span}};
    return true;
}

// steps.rs:283-316
// `on web, macos` after a test's name: the hosts the driver runs it on.
static bool parser_test_hosts(struct parser *self, struct slice_list *out, struct syntax_error *error) {
    struct slice_list hosts = {};
    if (!parser_at_ident(self, TEXT("on"))) {
        *out = hosts;
        return true;
    }
    parser_next(self);
    for (;;) {
        const struct token_kind *kind = parser_peek_kind(self);
        if (kind->kind != TOKEN_KIND_IDENT || !slice_list_has(TEST_HOSTS, kind->ident))
            return parser_err(self, TEXT("syntax-expected"),
                              format("expected a host ({}), found {}", slice_join(TEST_HOSTS, TEXT(", ")),
                                     parser_describe(kind)),
                              error);
        struct slice host = kind->ident;
        struct syntax_span span = parser_next(self).span;
        if (slice_list_has(hosts, host)) {
            *error =
                (struct syntax_error){TEXT("syntax-expected"), format("`{}` is named twice", host), span};
            return false;
        }
        PUSH(&hosts, host);
        if (!parser_eat_punct(self, TEXT(","))) {
            *out = hosts;
            return true;
        }
    }
}

// steps.rs:319-333
bool parser_launch_str(struct parser *self, struct slice word, struct slice what, struct slice *out,
                       struct syntax_error *error) {
    const struct token_kind *kind = parser_peek_kind(self);
    if (kind->kind == TOKEN_KIND_STR && kind->str.length) {
        *out = kind->str;
        parser_next(self);
        return true;
    }
    return parser_err(self, TEXT("syntax-expected-step"),
                      format("`{}` takes {} in quotes, found {}", word, what, parser_describe(kind)), error);
}

// steps.rs:337-361
bool parser_viewport(struct parser *self, struct slice word, struct f64_f64_pair *out,
                     struct syntax_error *error) {
    double width;
    TRY(parser_step_number(self, TEXT("the viewport's width, as 1200x800"), &width, error));
    const struct token_kind *kind = parser_peek_kind(self);
    uint32_t height_whole = 0;
    if (kind->kind != TOKEN_KIND_IDENT || !slice_starts(kind->ident, TEXT("x"))
        || !slice_u32(slice_from(kind->ident, 1), &height_whole))
        return parser_err(self, TEXT("syntax-expected-step"),
                          format("`{}` takes a viewport as 1200x800, found {}", word, parser_describe(kind)),
                          error);
    parser_next(self);
    double height = height_whole;
    if (width - trunc(width) != 0.0 || width < 1.0 || height < 1.0)
        return parser_err(self, TEXT("syntax-expected-step"),
                          format("`{}` takes whole points, as 1200x800", word), error);
    *out = (struct f64_f64_pair){width, height};
    return true;
}
