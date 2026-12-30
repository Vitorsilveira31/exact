// contract/syntax/src/parser/sounds.rs
#include "../syntax.h"

// sounds.rs:9-14
bool parser_sound_decl(struct parser *self, struct sound_decl *out, struct syntax_error *error) {
    struct syntax_span span;
    TRY(parser_expect_word(self, TEXT("sound"), &span, error));
    struct slice source;
    TRY(parser_str_lit(self, TEXT("a WAV source path under `assets/`"), &source, error));
    TRY(parser_newline(self, error));
    *out = (struct sound_decl){source, span};
    return true;
}

// sounds.rs:19-106
bool parser_expect_sound(struct parser *self, struct syntax_span span, struct test_steps_step *out,
                         struct syntax_error *error) {
    const struct slice usage =
        TEXT("`expect sound has \"assets/x.wav\"` or `missing`, then any of `at 0`, "
             "`gain 0.8`, `ends 125`, `playbackRate 2`, `pan -0.5` and `by cancelled`");
    bool present;
    if (parser_at_ident(self, TEXT("has"))) {
        parser_next(self);
        present = true;
    } else if (parser_at_ident(self, TEXT("missing"))) {
        parser_next(self);
        present = false;
    } else {
        return parser_err(self, TEXT("syntax-expected-step"), usage, error);
    }
    struct slice src;
    TRY(parser_str_lit(self, TEXT("a declared sound's path"), &src, error));
    struct f64_option at = {}, gain = {}, ends = {}, playback_rate = {}, pan = {};
    struct slice_option by = {};
    while (parser_peek_kind(self)->kind == TOKEN_KIND_IDENT) {
        struct slice word = parser_peek_kind(self)->ident;
        struct syntax_span clause = parser_peek(self)->span;
        parser_next(self);
        bool given;
        if (slice_in(word, "at", "gain", "ends", "playbackRate", "pan")) {
            // A pan to the left is a minus and a number.
            bool negative = slice_is(word, "pan") && parser_peek_kind(self)->kind == TOKEN_KIND_PUNCT
                            && slice_is(parser_peek_kind(self)->punct, "-");
            if (negative)
                parser_next(self);
            struct lexer_token token = parser_next(self);
            if (token.kind.kind != TOKEN_KIND_NUMBER) {
                *error = (struct syntax_error){
                    TEXT("syntax-expected-step"),
                    format("`{}` takes a number, found {}", word, parser_describe(&token.kind)), token.span};
                return false;
            }
            double n = token.kind.number;
            struct f64_option *slot = &ends;
            if (slice_is(word, "at"))
                slot = &at;
            else if (slice_is(word, "gain"))
                slot = &gain;
            else if (slice_is(word, "playbackRate"))
                slot = &playback_rate;
            else if (slice_is(word, "pan"))
                slot = &pan;
            given = slot->some;
            *slot = (struct f64_option){true, negative ? -n : n};
        } else if (slice_is(word, "by")) {
            struct slice_syntax_span_pair how = {};
            TRY(parser_ident(self, &how, error));
            if (!slice_in(how.first, "end", "group", "cut", "stop", "cancelled", "edit", "clock")) {
                *error = (struct syntax_error){
                    TEXT("syntax-expected-step"),
                    format("a voice ends by `end`, `group`, `cut`, `stop`, `cancelled`, `edit` or `clock`, "
                           "not `{}`",
                           how.first),
                    how.second};
                return false;
            }
            given = by.some;
            by = (struct slice_option){true, how.first};
        } else {
            *error =
                (struct syntax_error){TEXT("syntax-expected-step"),
                                      format("`expect sound` has no clause `{}`: {}", word, usage), clause};
            return false;
        }
        if (given) {
            *error = (struct syntax_error){TEXT("syntax-expected-step"), format("`{}` is given twice", word),
                                           clause};
            return false;
        }
    }
    *out = (struct test_steps_step){
        TEST_STEPS_STEP_EXPECT_SOUND,
        .expect_sound = {src, present, at, gain, ends, playback_rate, pan, by, span}};
    return true;
}
