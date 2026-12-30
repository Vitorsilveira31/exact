// contract/syntax/src/parser/fault_steps.rs
#include "../syntax.h"

static bool parser_call_failure(struct parser *self, struct call_failure *out, struct syntax_error *error);
static bool parser_release_count(struct parser *self, struct slice word, struct u32_option *out,
                                 struct syntax_error *error);
static bool parser_failure_kind_call_failure_kind(struct parser *self, struct slice allowed,
                                                  struct call_failure_kind_option (*named)(void *context,
                                                                                           struct slice),
                                                  void *context, enum call_failure_kind *out,
                                                  struct syntax_error *error);
static bool parser_failure_kind_fetch_failure(struct parser *self, struct slice allowed,
                                              struct fetch_failure_option (*named)(void *context,
                                                                                   struct slice),
                                              void *context, enum fetch_failure *out,
                                              struct syntax_error *error);
static bool parser_step_count(struct parser *self, struct slice word, struct slice what, uint32_t *out,
                              struct syntax_error *error);

static struct call_failure_kind_option named_call_failure_kind(void *context, struct slice word) {
    (void)context;
    return call_failure_kind_named(word);
}

static struct fetch_failure_option named_fetch_failure(void *context, struct slice word) {
    (void)context;
    return fetch_failure_named(word);
}

// fault_steps.rs:7-67
bool parser_fault_step(struct parser *self, struct slice word, struct syntax_span span,
                       struct test_steps_step *out, struct syntax_error *error) {
    if (slice_is(word, "fail") && parser_at_ident(self, TEXT("call"))) {
        parser_next(self);
        struct slice source;
        TRY(parser_launch_str(self, TEXT("fail call"), TEXT("the declared app source's name"), &source,
                              error));
        struct syntax_span as_span;
        TRY(parser_expect_word(self, TEXT("as"), &as_span, error));
        struct call_failure kind;
        TRY(parser_call_failure(self, &kind, error));
        uint32_t times;
        TRY(parser_step_count(self, TEXT("fail call"), TEXT("how many releases fail"), &times, error));
        *out = (struct test_steps_step){
            .kind = TEST_STEPS_STEP_FAIL_CALL,
            .fail_call = {.source = source, .kind = kind, .times = times, .span = span},
        };
        return true;
    }
    if (slice_is(word, "fail") && parser_at_ident(self, TEXT("secret"))) {
        parser_next(self);
        struct slice name;
        TRY(parser_launch_str(self, TEXT("fail secret"), TEXT("the declared secret's name"), &name, error));
        struct syntax_span as_span;
        TRY(parser_expect_word(self, TEXT("as"), &as_span, error));
        if (!parser_at_ident(self, TEXT("unavailable")))
            return parser_err(self, TEXT("syntax-expected-step"),
                              TEXT("`fail secret` takes `as unavailable`"), error);
        parser_next(self);
        *out = (struct test_steps_step){
            .kind = TEST_STEPS_STEP_FAIL_SECRET,
            .fail_secret = {.name = name, .span = span},
        };
        return true;
    }
    if (!parser_at_ident(self, TEXT("fetch"))) {
        struct slice families =
            slice_is(word, "fail") ? TEXT("`fetch`, `call` or `secret`") : TEXT("`fetch`");
        return parser_err(self, TEXT("syntax-expected-step"), format("`{}` takes {}", word, families), error);
    }
    parser_next(self);
    struct slice prefix;
    TRY(parser_launch_str(self, format("{} fetch", word), TEXT("the URL prefix a fetch starts with"), &prefix,
                          error));
    if (slice_is(word, "pass")) {
        *out = (struct test_steps_step){
            .kind = TEST_STEPS_STEP_PASS_FETCH,
            .pass_fetch = {.prefix = prefix, .span = span},
        };
        return true;
    }
    struct fetch_failure_option kind = {};
    if (parser_at_ident(self, TEXT("as"))) {
        parser_next(self);
        enum fetch_failure failure;
        TRY(parser_failure_kind_fetch_failure(self, FETCH_FAILURE_WORDS, named_fetch_failure, nullptr,
                                              &failure, error));
        kind = (struct fetch_failure_option){true, failure};
    }
    struct u32_option times = {};
    if (kind.some || parser_at_ident(self, TEXT("times"))) {
        uint32_t n = 0;
        TRY(parser_step_count(self, TEXT("fail fetch"), TEXT("how many releases fail"), &n, error));
        times = (struct u32_option){true, n};
    }
    *out = (struct test_steps_step){
        .kind = TEST_STEPS_STEP_FAIL_FETCH,
        .fail_fetch = {.prefix = prefix, .kind = kind, .times = times, .span = span},
    };
    return true;
}

// fault_steps.rs:69-102
static bool is_error_code(struct slice code) {
    if (code.length < 1 || code.length > 64)
        return false;
    for (uint32_t i = 0; i < code.length; i++)
        if (code.at[i] < 0x21 || code.at[i] > 0x7e)
            return false;
    return true;
}

static bool parser_call_failure(struct parser *self, struct call_failure *out, struct syntax_error *error) {
    if (!parser_at_ident(self, TEXT("error"))) {
        struct slice choices = format("{} or error \"<code>\"", CALL_FAILURE_KIND_WORDS);
        enum call_failure_kind kind;
        TRY(parser_failure_kind_call_failure_kind(self, choices, named_call_failure_kind, nullptr, &kind,
                                                  error));
        *out = (struct call_failure){.kind = CALL_FAILURE_KIND, .kind_ = kind};
        return true;
    }
    parser_next(self);
    const struct token_kind *token = parser_peek_kind(self);
    if (token->kind != TOKEN_KIND_STR)
        return parser_err(self, TEXT("syntax-expected-step"),
                          format("`as error` takes a quoted code. For a failure without a code, choose {}",
                                 CALL_FAILURE_KIND_WORDS),
                          error);
    struct slice code = token->str;
    if (!is_error_code(code)) {
        struct slice why = TEXT("An error code takes 1 to 64 printable ASCII characters without spaces.");
        struct slice joined = slice_replace(code, TEXT(" "), TEXT("_"));
        if (is_error_code(joined))
            why = format("{} Try {:?}.", why, joined);
        return parser_err(self, TEXT("syntax-expected-step"), why, error);
    }
    *out = (struct call_failure){.kind = CALL_FAILURE_ERROR, .error = code};
    parser_next(self);
    return true;
}

// `emit "testId" event [with JSON]`, after `emit`. A deferred one ends with its name.
// fault_steps.rs:105-135
bool parser_emit_step(struct parser *self, bool defer, struct syntax_span span, struct test_steps_step *out,
                      struct syntax_error *error) {
    struct slice target;
    TRY(parser_launch_str(self, TEXT("emit"), TEXT("the view's testId"), &target, error));
    struct slice_syntax_span_pair event;
    TRY(parser_ident(self, &event, error));
    struct slice_option payload = {};
    if (parser_at_ident(self, TEXT("with"))) {
        parser_next(self);
        struct slice json;
        TRY(parser_json_value(self, false, &json, error));
        if (json.length > 65536)
            return parser_err(self, TEXT("syntax-expected-step"), TEXT("`emit` takes at most 64 KiB of JSON"),
                              error);
        payload = (struct slice_option){true, json};
    }
    struct slice_option held = {};
    if (defer) {
        struct syntax_span as_span;
        TRY(parser_expect_word(self, TEXT("as"), &as_span, error));
        struct slice_syntax_span_pair name;
        TRY(parser_ident(self, &name, error));
        held = (struct slice_option){true, name.first};
    }
    bool refused = false;
    if (!defer)
        TRY(parser_expect_refusal_suffix(self, &refused, error));
    *out = (struct test_steps_step){
        .kind = TEST_STEPS_STEP_EMIT,
        .emit = {.target = target,
                 .event = event.first,
                 .payload = payload,
                 .held = held,
                 .refused = refused,
                 .span = span},
    };
    return true;
}

// `defer` and `release`, for a view's event and for the replies to a mutation, to
// HTTP requests or to calls.
// fault_steps.rs:139-198
bool parser_defer_step(struct parser *self, struct slice word, struct syntax_span span,
                       struct test_steps_step *out, struct syntax_error *error) {
    bool defer = slice_is(word, "defer");
    if (parser_at_ident(self, TEXT("send"))) {
        parser_next(self);
        struct slice_syntax_span_pair slot;
        TRY(parser_ident(self, &slot, error));
        if (defer)
            *out = (struct test_steps_step){
                .kind = TEST_STEPS_STEP_DEFER_SEND,
                .defer_send = {.slot = slot.first, .span = span},
            };
        else
            *out = (struct test_steps_step){
                .kind = TEST_STEPS_STEP_RELEASE_SEND,
                .release_send = {.slot = slot.first, .span = span},
            };
        return true;
    }
    if (parser_at_ident(self, TEXT("emit"))) {
        parser_next(self);
        if (defer)
            return parser_emit_step(self, true, span, out, error);
        struct slice_syntax_span_pair name;
        TRY(parser_ident(self, &name, error));
        bool refused = false;
        TRY(parser_expect_refusal_suffix(self, &refused, error));
        *out = (struct test_steps_step){
            .kind = TEST_STEPS_STEP_RELEASE_EMIT,
            .release_emit = {.name = name.first, .refused = refused, .span = span},
        };
        return true;
    }
    if (parser_at_ident(self, TEXT("call"))) {
        parser_next(self);
        struct slice source;
        TRY(parser_launch_str(self, format("{} call", word), TEXT("the declared app source's name"), &source,
                              error));
        if (defer) {
            *out = (struct test_steps_step){
                .kind = TEST_STEPS_STEP_DEFER_CALL,
                .defer_call = {.source = source, .span = span},
            };
            return true;
        }
        struct u32_option times = {};
        TRY(parser_release_count(self, TEXT("release call"), &times, error));
        *out = (struct test_steps_step){
            .kind = TEST_STEPS_STEP_RELEASE_CALL,
            .release_call = {.source = source, .times = times, .span = span},
        };
        return true;
    }
    if (!parser_at_ident(self, TEXT("fetch")))
        return parser_err(self, TEXT("syntax-expected-step"),
                          format("`{}` takes `send`, `fetch`, `call` or `emit`", word), error);
    parser_next(self);
    struct slice_slice_option_pair filter;
    TRY(parser_fetch_filter(self, format("{} fetch", word), &filter, error));
    if (defer) {
        *out = (struct test_steps_step){
            .kind = TEST_STEPS_STEP_DEFER_FETCH,
            .defer_fetch = {.prefix = filter.first, .method = filter.second, .span = span},
        };
        return true;
    }
    struct u32_option times = {};
    TRY(parser_release_count(self, TEXT("release fetch"), &times, error));
    *out = (struct test_steps_step){
        .kind = TEST_STEPS_STEP_RELEASE_FETCH,
        .release_fetch = {.prefix = filter.first, .method = filter.second, .times = times, .span = span},
    };
    return true;
}

// fault_steps.rs:200-206
static bool parser_release_count(struct parser *self, struct slice word, struct u32_option *out,
                                 struct syntax_error *error) {
    if (!parser_at_ident(self, TEXT("times"))) {
        *out = (struct u32_option){};
        return true;
    }
    uint32_t n = 0;
    TRY(parser_step_count(self, word, TEXT("how many replies to deliver"), &n, error));
    *out = (struct u32_option){true, n};
    return true;
}

// fault_steps.rs:208-223
static bool parser_failure_kind_call_failure_kind(struct parser *self, struct slice allowed,
                                                  struct call_failure_kind_option (*named)(void *context,
                                                                                           struct slice),
                                                  void *context, enum call_failure_kind *out,
                                                  struct syntax_error *error) {
    const struct lexer_token *next = parser_peek(self);
    if (next->kind.kind == TOKEN_KIND_IDENT) {
        struct call_failure_kind_option kind = named(context, next->kind.ident);
        if (kind.some) {
            parser_next(self);
            *out = kind.value;
            return true;
        }
    }
    return parser_err(self, TEXT("syntax-expected-step"),
                      format("unknown failure kind {}; choose {}", parser_describe(&next->kind), allowed),
                      error);
}

// fault_steps.rs:208-223
static bool parser_failure_kind_fetch_failure(struct parser *self, struct slice allowed,
                                              struct fetch_failure_option (*named)(void *context,
                                                                                   struct slice),
                                              void *context, enum fetch_failure *out,
                                              struct syntax_error *error) {
    const struct lexer_token *next = parser_peek(self);
    if (next->kind.kind == TOKEN_KIND_IDENT) {
        struct fetch_failure_option kind = named(context, next->kind.ident);
        if (kind.some) {
            parser_next(self);
            *out = kind.value;
            return true;
        }
    }
    return parser_err(self, TEXT("syntax-expected-step"),
                      format("unknown failure kind {}; choose {}", parser_describe(&next->kind), allowed),
                      error);
}

// fault_steps.rs:225-235
static bool parser_step_count(struct parser *self, struct slice word, struct slice what, uint32_t *out,
                              struct syntax_error *error) {
    struct syntax_span times_span;
    TRY(parser_expect_word(self, TEXT("times"), &times_span, error));
    double n = 0;
    TRY(parser_step_number(self, format("{}, a positive whole number", what), &n, error));
    if (n != trunc(n) || !(n >= 1.0 && n <= 4294967295.0))
        return parser_err(self, TEXT("syntax-expected-step"),
                          format("`{} … times` takes a positive whole number", word), error);
    *out = (uint32_t)n;
    return true;
}
