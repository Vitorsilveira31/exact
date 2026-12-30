// contract/syntax/src/parser/media_session.rs
#include "../syntax.h"

static const struct slice MEDIA_SESSION_ACTIONS_1[] = {
    TEXT("play"),   TEXT("pause"),         TEXT("seekbackward"), TEXT("seekforward"),
    TEXT("seekto"), TEXT("previoustrack"), TEXT("nexttrack"),    TEXT("stop"),
};
const struct slice_list MEDIA_SESSION_ACTIONS = {(void *)MEDIA_SESSION_ACTIONS_1, 8, 0};
static const struct slice MEDIA_SESSION_FIELDS_1[] = {
    TEXT("owner"), TEXT("title"), TEXT("artist"), TEXT("album"), TEXT("artwork"), TEXT("playbackState"),
};
const struct slice_list MEDIA_SESSION_FIELDS = {(void *)MEDIA_SESSION_FIELDS_1, 6, 0};

static bool parser_media_action(struct parser *self, struct slice_syntax_span_pair *out,
                                struct syntax_error *error);

// media_session.rs:32-46
// The action, by `ACTIONS`' names, as a quoted string.
static bool parser_media_action(struct parser *self, struct slice_syntax_span_pair *out,
                                struct syntax_error *error) {
    struct syntax_span at = parser_peek(self)->span;
    struct slice action;
    TRY(parser_str_lit(self, TEXT("a media session action, as \"seekforward\""), &action, error));
    if (!slice_list_has(MEDIA_SESSION_ACTIONS, action)) {
        *error = (struct syntax_error){TEXT("syntax-expected-step"),
                                       format("`{}` is not a media session action: {}", action,
                                              slice_join(MEDIA_SESSION_ACTIONS, TEXT(", "))),
                                       at};
        return false;
    }
    *out = (struct slice_syntax_span_pair){action, at};
    return true;
}

// media_session.rs:51-82
// After `tap "target"`, at `mediasession`: the action, then its
// seconds: required for `seekto` (the `seekTime`), optional for a seek
// (its `seekOffset`; absent, the element's own), refused otherwise.
bool parser_tap_media_session(struct parser *self, struct tap_form *out, struct syntax_error *error) {
    parser_next(self);
    struct slice_syntax_span_pair media = {};
    TRY(parser_media_action(self, &media, error));
    struct slice action = media.first;
    struct syntax_span at = media.second;
    const struct token_kind *k = parser_peek_kind(self);
    bool given = k->kind == TOKEN_KIND_NUMBER || (k->kind == TOKEN_KIND_PUNCT && slice_is(k->punct, "-"));
    if (given && !slice_starts(action, TEXT("seek")))
        return parser_err(self, TEXT("syntax-expected-step"),
                          format("`mediasession \"{}\"` takes no seconds", action), error);
    struct f64_option seconds = {};
    if (given) {
        double n;
        TRY(parser_step_number(self, TEXT("seconds"), &n, error));
        seconds = (struct f64_option){true, n};
    }
    if (!seconds.some && slice_is(action, "seekto")) {
        *error = (struct syntax_error){TEXT("syntax-expected-step"),
                                       TEXT("`mediasession \"seekto\"` takes the time to seek to, in "
                                            "seconds: `mediasession \"seekto\" 600`"),
                                       at};
        return false;
    }
    if (seconds.some && !(isfinite(seconds.value) && seconds.value >= 0.0)) {
        *error = (struct syntax_error){
            TEXT("syntax-expected-step"),
            format("`mediasession \"{}\"` takes seconds of 0 or more, not {}", action, seconds.value), at};
        return false;
    }
    *out = (struct tap_form){.kind = TAP_FORM_MEDIA_SESSION, .media_session = {action, seconds}};
    return true;
}

// media_session.rs:86-114
// After `expect mediasession`: `has`/`missing "action"`, or a field
// `==` a string (`none` for no owner).
bool parser_expect_media_session(struct parser *self, struct syntax_span span, struct test_steps_step *out,
                                 struct syntax_error *error) {
    if (parser_at_ident(self, TEXT("has")) || parser_at_ident(self, TEXT("missing"))) {
        bool present = parser_at_ident(self, TEXT("has"));
        parser_next(self);
        struct slice_syntax_span_pair media = {};
        TRY(parser_media_action(self, &media, error));
        *out = (struct test_steps_step){
            .kind = TEST_STEPS_STEP_EXPECT_MEDIA_SESSION_ACTION,
            .expect_media_session_action = {.action = media.first, .present = present, .span = span}};
        return true;
    }
    const struct token_kind *k = parser_peek_kind(self);
    if (k->kind != TOKEN_KIND_IDENT || !slice_list_has(MEDIA_SESSION_FIELDS, k->ident))
        return parser_err(self, TEXT("syntax-expected-step"),
                          TEXT("`expect mediasession title == \"…\"` (owner, title, artist, album, artwork, "
                               "playbackState), or `has \"seekto\"` / `missing \"seekto\"`"),
                          error);
    struct slice field = k->ident;
    parser_next(self);
    struct syntax_span equals;
    TRY(parser_expect_punct(self, TEXT("=="), &equals, error));
    struct slice_option value = {};
    k = parser_peek_kind(self);
    if (k->kind == TOKEN_KIND_IDENT && slice_is(k->ident, "none") && slice_is(field, "owner")) {
        parser_next(self);
    } else {
        struct slice text;
        TRY(parser_str_lit(self, TEXT("a string"), &text, error));
        value = (struct slice_option){true, text};
    }
    *out = (struct test_steps_step){.kind = TEST_STEPS_STEP_EXPECT_MEDIA_SESSION,
                                    .expect_media_session = {.field = field, .value = value, .span = span}};
    return true;
}
