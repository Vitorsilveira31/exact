// contract/syntax/src/parser/steps.rs
#include "../syntax.h"

// steps.rs:364-376
bool parser_step_number(struct parser *self, struct slice what, double *out, struct syntax_error *error) {
    bool negative = parser_eat_punct(self, TEXT("-"));
    const struct token_kind *token = parser_peek_kind(self);
    if (token->kind == TOKEN_KIND_NUMBER) {
        double n = token->number;
        parser_next(self);
        *out = negative ? -n : n;
        return true;
    }
    return parser_err(self, TEXT("syntax-expected-step"),
                      format("expected {}, found {}", what, parser_describe(token)), error);
}

// steps.rs:378-394
bool parser_request_method(struct parser *self, struct slice *out, struct syntax_error *error) {
    const struct token_kind *token = parser_peek_kind(self);
    if (token->kind == TOKEN_KIND_IDENT && slice_in(token->ident, "GET", "POST", "PUT", "PATCH", "DELETE")) {
        *out = token->ident;
        parser_next(self);
        return true;
    }
    return parser_err(self, TEXT("syntax-expected-step"),
                      format("a request takes a method (GET, POST, PUT, PATCH or DELETE), found {}",
                             parser_describe(token)),
                      error);
}

// steps.rs:398-468
bool parser_request_step(struct parser *self, struct syntax_span span, struct test_steps_step *out,
                         struct syntax_error *error) {
    struct slice method, path;
    TRY(parser_request_method(self, &method, error));
    TRY(parser_launch_str(self, TEXT("request"), TEXT("a path under the app's server, as \"/items\","), &path,
                          error));
    if (!(slice_starts(path, TEXT("/")) || slice_starts(path, TEXT("http://"))
          || slice_starts(path, TEXT("https://")))) {
        *error = (struct syntax_error){
            TEXT("syntax-expected-step"),
            format("`request` takes a path under the app's server, starting with `/` (\"/items\"), or a "
                   "whole URL, "
                   "not {:?}",
                   path),
            span,
        };
        return false;
    }
    // Any JSON value; `as` and `expect`, the only other words after the path, are not JSON.
    const struct token_kind *next = parser_peek_kind(self);
    bool json = (next->kind == TOKEN_KIND_PUNCT && slice_in(next->punct, "{", "[", "-"))
                || next->kind == TOKEN_KIND_STR || next->kind == TOKEN_KIND_NUMBER
                || (next->kind == TOKEN_KIND_IDENT && slice_in(next->ident, "true", "false", "null"));
    struct slice_option body = {};
    if (json) {
        struct slice value;
        TRY(parser_json_value(self, false, &value, error));
        body = (struct slice_option){true, value};
    }
    struct slice_option persona = {};
    if (parser_at_ident(self, TEXT("as"))) {
        parser_next(self);
        const struct token_kind *word = parser_peek_kind(self);
        if ((word->kind == TOKEN_KIND_IDENT && word->ident.length)
            || (word->kind == TOKEN_KIND_STR && word->str.length)) {
            persona = (struct slice_option){true, word->kind == TOKEN_KIND_IDENT ? word->ident : word->str};
            parser_next(self);
        } else {
            return parser_err(self, TEXT("syntax-expected-step"),
                              format("`as` takes the name of the person who sends the request, as `as grace` "
                                     "(`as \"token-grace\"`), found {}",
                                     parser_describe(word)),
                              error);
        }
    }
    // LLP 1116.010 D3: `expect 409`, the status a refusal answers.
    struct u16_option status = {};
    if (parser_at_ident(self, TEXT("expect"))) {
        parser_next(self);
        const struct token_kind *code = parser_peek_kind(self);
        if (code->kind == TOKEN_KIND_NUMBER && code->number == trunc(code->number) && code->number >= 100.0
            && code->number <= 599.0) {
            status = (struct u16_option){true, (uint16_t)code->number};
            parser_next(self);
        } else {
            return parser_err(
                self, TEXT("syntax-expected-step"),
                format("`expect` takes the status the server must answer, as `expect 409`, found {}",
                       parser_describe(code)),
                error);
        }
    }
    *out = (struct test_steps_step){
        .kind = TEST_STEPS_STEP_REQUEST,
        .request =
            {
                .method = method,
                .path = path,
                .body = body,
                .persona = persona,
                .status = status,
                .span = span,
            },
    };
    return true;
}

// steps.rs:472-496
bool parser_state_path(struct parser *self, struct slice *out, struct syntax_error *error) {
    struct slice_syntax_span_pair name;
    TRY(parser_ident(self, &name, error));
    struct builder b = {};
    put(&b, name.first);
    while (parser_eat_punct(self, TEXT("."))) {
        put_byte(&b, '.');
        const struct token_kind *token = parser_peek_kind(self);
        if (token->kind == TOKEN_KIND_NUMBER && token->number == trunc(token->number) && token->number >= 0.0
            && token->number <= UINT32_MAX) {
            uint32_t index = (uint32_t)token->number;
            parser_next(self);
            put_format(&b, "{}", index);
        } else if (token->kind == TOKEN_KIND_IDENT) {
            struct slice_syntax_span_pair part;
            TRY(parser_ident(self, &part, error));
            put(&b, part.first);
        } else {
            return parser_err(
                self, TEXT("syntax-expected-name"),
                format("expected a field or a list index after `.`, found {}", parser_describe(token)),
                error);
        }
    }
    *out = built(&b);
    return true;
}

// steps.rs:501-547
bool parser_clock_until(struct parser *self, struct slice *out, struct syntax_error *error) {
    if (!parser_at_ident(self, TEXT("state")))
        return parser_err(self, TEXT("syntax-expected-step"),
                          TEXT("`clock until` takes `state <name> == <literal> within <ms>`"), error);
    parser_next(self);
    struct slice path;
    TRY(parser_state_path(self, &path, error));
    struct syntax_span ignored;
    TRY(parser_expect_punct(self, TEXT("=="), &ignored, error));
    struct lexer_token token = parser_next(self);
    const struct token_kind *kind = &token.kind;
    struct slice value;
    if (kind->kind == TOKEN_KIND_STR) {
        value = json_string(kind->str);
    } else if (kind->kind == TOKEN_KIND_NUMBER && isfinite(kind->number)) {
        value = format("{}", kind->number);
    } else if (kind->kind == TOKEN_KIND_PUNCT && slice_is(kind->punct, "-")
               && parser_peek_kind(self)->kind == TOKEN_KIND_NUMBER
               && isfinite(parser_peek_kind(self)->number)) {
        double n;
        TRY(parser_step_number(self, TEXT("a number"), &n, error));
        value = format("-{}", n);
    } else if (kind->kind == TOKEN_KIND_IDENT && slice_in(kind->ident, "true", "false", "null")) {
        value = kind->ident;
    } else {
        *error = (struct syntax_error){
            TEXT("syntax-expected-step"),
            format("`clock until state {} ==` takes a string, a number, true, false or null, not {}", path,
                   parser_describe(kind)),
            token.span,
        };
        return false;
    }
    if (!parser_at_ident(self, TEXT("within"))) {
        struct slice found = parser_describe(parser_peek_kind(self));
        return parser_err(
            self, TEXT("syntax-expected-step"),
            format(
                "expected `within <ms>` after `clock until state {} == {}`, found {}: the wall-clock bound",
                path, value, found),
            error);
    }
    parser_next(self);
    double ms;
    TRY(parser_step_number(self, TEXT("the bound in milliseconds"), &ms, error));
    if (ms != trunc(ms) || !(1.0 <= ms && ms <= 3600000.0))
        return parser_err(self, TEXT("syntax-expected-step"),
                          format("`within` takes whole milliseconds, up to an hour, not {}", ms), error);
    *out = format("until state {} == {} within {}", path, value, ms);
    return true;
}
