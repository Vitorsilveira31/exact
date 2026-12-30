// contract/syntax/src/parser/steps.rs
#include "../syntax.h"

// steps.rs:1328-1349
struct slice steps_launch_word(const struct test_steps_step *step) {
    switch (step->kind) {
    case TEST_STEPS_STEP_PREFER:
        return TEXT("prefer");
    case TEST_STEPS_STEP_SIZE:
        return TEXT("size");
    case TEST_STEPS_STEP_AT:
        return TEXT("at");
    case TEST_STEPS_STEP_STORED:
        return TEXT("stored");
    case TEST_STEPS_STEP_STORED_SECRET:
        return TEXT("stored secret");
    case TEST_STEPS_STEP_EPOCH:
        return TEXT("epoch");
    case TEST_STEPS_STEP_TIME_ZONE:
        return TEXT("time-zone");
    case TEST_STEPS_STEP_LOCALE:
        return TEXT("locale");
    case TEST_STEPS_STEP_SEED:
        return TEXT("seed");
    case TEST_STEPS_STEP_FRESH:
        return TEXT("fresh");
    case TEST_STEPS_STEP_BEFORE_DATA:
        return TEXT("before data");
    case TEST_STEPS_STEP_ANSWER_EVENTS:
        return TEXT("answer events");
    case TEST_STEPS_STEP_ANSWER_FETCH:
        return TEXT("answer fetch");
    case TEST_STEPS_STEP_FAIL_FETCH:
        return TEXT("fail fetch");
    case TEST_STEPS_STEP_ANSWER_CALL:
        return TEXT("answer call");
    case TEST_STEPS_STEP_FAIL_CALL:
        return TEXT("fail call");
    case TEST_STEPS_STEP_FAIL_SECRET:
        return TEXT("fail secret");
    default:
        return TEXT("");
    }
}

// steps.rs:1352-1354
bool steps_is_launch(const struct test_steps_step *step) {
    return steps_launch_word(step).length > 0;
}

// steps.rs:1359-1365: the prefix and method a fetch line selects by; false for any other step.
static bool fetch_selector(const struct test_steps_step *step, struct slice *prefix,
                           struct slice_option *method) {
    if (step->kind == TEST_STEPS_STEP_ANSWER_FETCH) {
        *prefix = step->answer_fetch.prefix;
        *method = step->answer_fetch.method;
        return true;
    }
    if (step->kind == TEST_STEPS_STEP_FAIL_FETCH) {
        *prefix = step->fail_fetch.prefix;
        *method = (struct slice_option){};
        return true;
    }
    return false;
}

// steps.rs:1369-1374: the source a call line selects by; false for any other step.
static bool call_selector(const struct test_steps_step *step, struct slice *source) {
    if (step->kind == TEST_STEPS_STEP_FAIL_CALL) {
        *source = step->fail_call.source;
        return true;
    }
    if (step->kind == TEST_STEPS_STEP_ANSWER_CALL) {
        *source = step->answer_call.source;
        return true;
    }
    return false;
}

// steps.rs:1381-1384: the name that tells two lines of one kind apart; null for a kind that has none.
static const struct slice *launch_name(const struct test_steps_step *step) {
    switch (step->kind) {
    case TEST_STEPS_STEP_PREFER:
        return &step->prefer.name;
    case TEST_STEPS_STEP_STORED_SECRET:
        return &step->stored_secret.name;
    case TEST_STEPS_STEP_ANSWER_EVENTS:
        return &step->answer_events.resource;
    case TEST_STEPS_STEP_STORED:
        return &step->stored.name;
    default:
        return nullptr;
    }
}

// steps.rs:1358-1390
bool steps_same_launch(const struct test_steps_step *a, const struct test_steps_step *b) {
    struct slice prefix_a = {}, prefix_b = {};
    struct slice_option method_a = {}, method_b = {};
    if (fetch_selector(a, &prefix_a, &method_a) && fetch_selector(b, &prefix_b, &method_b))
        return slice_equal(prefix_a, prefix_b) && method_a.some == method_b.some
               && (!method_a.some || slice_equal(method_a.value, method_b.value));
    if (a->kind == TEST_STEPS_STEP_FAIL_SECRET && b->kind == TEST_STEPS_STEP_FAIL_SECRET)
        return slice_equal(a->fail_secret.name, b->fail_secret.name);
    struct slice call_a = {}, call_b = {};
    if (call_selector(a, &call_a) && call_selector(b, &call_b))
        return slice_equal(call_a, call_b);
    const struct slice *name_a = launch_name(a), *name_b = launch_name(b);
    if (name_a && name_b && a->kind == b->kind)
        return slice_equal(*name_a, *name_b);
    struct slice word = steps_launch_word(a);
    return word.length > 0 && slice_equal(word, steps_launch_word(b));
}

// steps.rs:1393-1404: `YYYY-MM-DD`, alone or before a `T`.
bool steps_iso_date(struct slice s) {
    if (s.length < 10)
        return false;
    for (uint32_t i = 0; i < 10; i++) {
        bool ok = (i == 4 || i == 7) ? s.at[i] == '-' : is_ascii_digit((unsigned char)s.at[i]);
        if (!ok)
            return false;
    }
    return s.length == 10 || s.at[10] == 'T';
}

// steps.rs:1407-1417
bool parser_expect_refusal_suffix(struct parser *self, bool *out, struct syntax_error *error) {
    if (!parser_at_ident(self, TEXT("expect"))) {
        *out = false;
        return true;
    }
    parser_next(self);
    if (!parser_at_ident(self, TEXT("refusal")))
        return parser_err(self, TEXT("syntax-expected-step"), TEXT("use `expect refusal`"), error);
    parser_next(self);
    *out = true;
    return true;
}
