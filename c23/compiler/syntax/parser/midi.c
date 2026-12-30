// contract/syntax/src/parser/midi.rs
#include "../syntax.h"

// A whole number from a token, written as `format!("{:0width$}", *n as u64)`: zero-padded to `width`.
static struct slice padded_number(double n, size_t width) {
    uint64_t value = n >= 18446744073709551616.0 ? UINT64_MAX : (uint64_t)n;
    struct slice digits = format("{}", value);
    struct builder b = {};
    for (size_t i = digits.length; i < width; i++)
        put_byte(&b, '0');
    put(&b, digits);
    return built(&b);
}

// The whole numbers that a word may start with: `fract() == 0.0` holds only for finite values.
static bool whole_number(double n) {
    return isfinite(n) && n == trunc(n) && n >= 0.0;
}

// midi.rs:11-65
bool parser_midi_bytes(struct parser *self, struct slice usage, struct u8_list *out,
                       struct syntax_error *error) {
    struct u8_list bytes = {};
    for (;;) {
        struct lexer_token first = *parser_peek(self);
        struct slice word;
        if (first.kind.kind == TOKEN_KIND_NUMBER && whole_number(first.kind.number))
            word = padded_number(first.kind.number, first.span.end_col - first.span.col);
        else if (first.kind.kind == TOKEN_KIND_IDENT)
            word = first.kind.ident;
        else
            break;
        parser_next(self);
        struct syntax_span end = first.span;
        for (;;) {
            struct lexer_token t = *parser_peek(self);
            bool touches = t.span.line == end.line && t.span.col == end.end_col;
            struct slice piece;
            if (t.kind.kind == TOKEN_KIND_NUMBER && touches && whole_number(t.kind.number))
                piece = padded_number(t.kind.number, t.span.end_col - t.span.col);
            else if (t.kind.kind == TOKEN_KIND_IDENT && touches)
                piece = t.kind.ident;
            else
                break;
            word = format("{}{}", word, piece);
            end = t.span;
            parser_next(self);
        }
        if (slice_is(word, "at")) {
            // `at N` follows the bytes in `expect midi`.
            self->pos--;
            parser_refresh_last_content(self);
            break;
        }
        uint32_t value = 0;
        if (word.length != 2 || !slice_u32_radix(word, 16, &value)) {
            *error = (struct syntax_error){
                TEXT("syntax-expected-step"),
                format("`{}` is not a byte: each is two hex digits, {}", word, usage),
                first.span,
            };
            return false;
        }
        PUSH(&bytes, (uint8_t)value);
    }
    if (!bytes.count)
        return parser_err(self, TEXT("syntax-expected-step"),
                          format("expected a byte, two hex digits: {}", usage), error);
    *out = bytes;
    return true;
}

// midi.rs:69-95
bool parser_tap_midi(struct parser *self, struct syntax_span span, struct test_steps_step *out,
                     struct syntax_error *error) {
    struct slice usage = TEXT("as in `tap midi \"keys\" 90 3c 64`");
    parser_next(self);
    struct slice input;
    TRY(parser_str_lit(self, TEXT("the input's id"), &input, error));
    if (parser_at_ident(self, TEXT("clock"))) {
        parser_next(self);
        double bpm, ms;
        TRY(parser_step_number(self, TEXT("the clock's tempo, beats a minute"), &bpm, error));
        TRY(parser_step_number(self, TEXT("how long it ticks, milliseconds"), &ms, error));
        if (!(bpm > 0.0 && ms >= 0.0))
            return parser_err(
                self, TEXT("syntax-expected-step"),
                TEXT("`tap midi \"<input>\" clock <bpm> <ms>` takes a tempo above 0 and a length"), error);
        TRY(parser_newline(self, error));
        *out = (struct test_steps_step){
            .kind = TEST_STEPS_STEP_MIDI,
            .midi = {.step = {.kind = MIDI_STEP_TAP_CLOCK, .tap_clock = {input, bpm, ms}}, .span = span},
        };
        return true;
    }
    struct u8_list data = {};
    TRY(parser_midi_bytes(self, usage, &data, error));
    TRY(parser_newline(self, error));
    *out = (struct test_steps_step){
        .kind = TEST_STEPS_STEP_MIDI,
        .midi = {.step = {.kind = MIDI_STEP_TAP, .tap = {input, data}}, .span = span},
    };
    return true;
}

// midi.rs:98-128
bool parser_expect_midi(struct parser *self, struct syntax_span span, struct test_steps_step *out,
                        struct syntax_error *error) {
    struct slice usage = TEXT("as in `expect midi sent \"synth\" 90 3c 64 at 500`");
    bool present;
    if (parser_at_ident(self, TEXT("sent")))
        present = true;
    else if (parser_at_ident(self, TEXT("missing")))
        present = false;
    else
        return parser_err(self, TEXT("syntax-expected-step"),
                          format("`expect midi` takes `sent` or `missing`, {}", usage), error);
    parser_next(self);
    struct slice output;
    TRY(parser_str_lit(self, TEXT("the output's id"), &output, error));
    struct u8_list data = {};
    TRY(parser_midi_bytes(self, usage, &data, error));
    struct f64_option at = {};
    if (parser_at_ident(self, TEXT("at"))) {
        parser_next(self);
        double n;
        TRY(parser_step_number(self, TEXT("its time, runner milliseconds"), &n, error));
        at = (struct f64_option){true, n};
    }
    *out = (struct test_steps_step){
        .kind = TEST_STEPS_STEP_MIDI,
        .midi =
            {
                .step = {.kind = MIDI_STEP_EXPECT,
                         .expect = {.output = output, .data = data, .at = at, .present = present}},
                .span = span,
            },
    };
    return true;
}

// The names of a comma-separated list: each trimmed, the empty ones left out.
static struct slice_list prefer_names(struct slice text) {
    struct slice_list names = {};
    EACH (piece, slice_split(text, TEXT(","))) {
        struct slice name = slice_trim(*piece);
        if (name.length)
            PUSH(&names, name);
    }
    return names;
}

// midi.rs:132-191
bool parser_prefer_midi(struct parser *self, struct syntax_span span, struct test_steps_step *out,
                        struct syntax_error *error) {
    struct slice usage =
        TEXT("`prefer midi.state granted midi.outputs \"synth\" midi.inputs \"keys, pads\"`");
    struct slice_option state = {};
    struct slice_list_option inputs = {};
    struct slice_list_option outputs = {};
    while (parser_at_ident(self, TEXT("midi"))) {
        parser_next(self);
        struct syntax_span dot;
        TRY(parser_expect_punct(self, TEXT("."), &dot, error));
        struct slice_syntax_span_pair fact;
        TRY(parser_ident(self, &fact, error));
        bool twice = false;
        if (slice_is(fact.first, "state")) {
            struct slice_syntax_span_pair word;
            TRY(parser_ident(self, &word, error));
            if (!slice_in(word.first, "prompt", "granted", "denied", "unavailable")) {
                *error = (struct syntax_error){
                    TEXT("syntax-expected-step"),
                    format("`midi.state` is prompt, granted, denied or unavailable, not `{}`", word.first),
                    word.second,
                };
                return false;
            }
            twice = state.some;
            state = (struct slice_option){true, word.first};
        } else if (slice_is(fact.first, "inputs")) {
            struct slice text;
            TRY(parser_str_lit(self, TEXT("the inputs' names, comma-separated"), &text, error));
            twice = inputs.some;
            inputs = (struct slice_list_option){true, prefer_names(text)};
        } else if (slice_is(fact.first, "outputs")) {
            struct slice text;
            TRY(parser_str_lit(self, TEXT("the outputs' names, comma-separated"), &text, error));
            twice = outputs.some;
            outputs = (struct slice_list_option){true, prefer_names(text)};
        } else {
            *error = (struct syntax_error){
                TEXT("syntax-expected-step"),
                format("`prefer` sets `midi.state`, `midi.inputs` and `midi.outputs`, not `midi.{}`: {}",
                       fact.first, usage),
                fact.second,
            };
            return false;
        }
        if (twice) {
            *error = (struct syntax_error){
                TEXT("syntax-expected-step"),
                format("`midi.{}` is given twice", fact.first),
                fact.second,
            };
            return false;
        }
    }
    if (!state.some && !inputs.some && !outputs.some)
        return parser_err(self, TEXT("syntax-expected-step"),
                          format("`prefer` in a test sets MIDI's facts: {}", usage), error);
    TRY(parser_newline(self, error));
    *out = (struct test_steps_step){
        .kind = TEST_STEPS_STEP_MIDI,
        .midi =
            {
                .step = {.kind = MIDI_STEP_PREFER,
                         .prefer = {.state = state, .inputs = inputs, .outputs = outputs}},
                .span = span,
            },
    };
    return true;
}
