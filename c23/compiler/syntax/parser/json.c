// contract/syntax/src/parser/json.rs
#include "../syntax.h"

enum : size_t { MAX_JSON_DEPTH = 128 };

static bool parser_header_name(struct parser *self, struct slice *out, struct syntax_error *error);
static bool parser_json_value_into(struct parser *self, struct slice *out, bool expected, size_t depth,
                                   struct syntax_error *error);

// Append `piece` to the text `out`.
static void json_append(struct slice *out, struct slice piece) {
    *out = format("{}{}", *out, piece);
}

// Whether every byte of `text` is an HTTP token character.
static bool is_header_token(struct slice text) {
    const struct slice punctuation = TEXT("!#$%&'*+-.^_`|~");
    for (uint32_t i = 0; i < text.length; i++) {
        unsigned char c = text.at[i];
        bool punct = false;
        for (uint32_t j = 0; j < punctuation.length && !punct; j++)
            punct = punctuation.at[j] == (char)c;
        if (!punct && !is_ascii_alphanumeric(c))
            return false;
    }
    return true;
}

// Whether `value` has no control character other than a tab, and no DEL.
static bool is_header_value(struct slice value) {
    for (uint32_t i = 0; i < value.length; i++) {
        unsigned char c = value.at[i];
        if ((c < 32 && c != '\t') || c == 127)
            return false;
    }
    return true;
}

static bool is_redirect(uint16_t status) {
    return status == 301 || status == 302 || status == 303 || status == 307 || status == 308;
}

// The offset of one event: `at`, then whole milliseconds no earlier than `*last`.
static bool answer_event_offset(struct parser *self, uint32_t *last, uint32_t *out,
                                struct syntax_error *error) {
    struct syntax_span skipped;
    TRY(parser_expect_word(self, TEXT("at"), &skipped, error));
    struct lexer_token token = parser_next(self);
    uint32_t at = 0;
    bool whole = token.kind.kind == TOKEN_KIND_NUMBER
                 && slice_u32(parser_number_spelling(self, token.span), &at) && at >= *last;
    if (!whole) {
        *error = (struct syntax_error){
            TEXT("syntax-expected-step"),
            format("expected whole milliseconds from {} to 4294967295 in delivery order", *last), token.span};
        return false;
    }
    *last = at;
    *out = at;
    return true;
}

// json.rs:13-22
bool parser_fetch_filter(struct parser *self, struct slice word, struct slice_slice_option_pair *out,
                         struct syntax_error *error) {
    struct slice prefix;
    TRY(parser_launch_str(self, word, TEXT("the URL prefix a fetch starts with"), &prefix, error));
    struct slice_option method = {};
    if (parser_at_ident(self, TEXT("method"))) {
        parser_next(self);
        struct slice method_text;
        TRY(parser_request_method(self, &method_text, error));
        method = (struct slice_option){true, method_text};
    }
    *out = (struct slice_slice_option_pair){prefix, method};
    return true;
}

// json.rs:24-35
static bool parser_header_name(struct parser *self, struct slice *out, struct syntax_error *error) {
    struct syntax_span skipped;
    TRY(parser_expect_word(self, TEXT("header"), &skipped, error));
    struct slice name;
    TRY(parser_str_lit(self, TEXT("an HTTP header name"), &name, error));
    if (!name.length || !is_header_token(name))
        return parser_err(self, TEXT("syntax-expected-step"), TEXT("expected a valid HTTP header name"),
                          error);
    *out = name;
    return true;
}

// json.rs:37-70
bool parser_expect_fetch(struct parser *self, struct syntax_span span, struct test_steps_step *out,
                         struct syntax_error *error) {
    struct slice_slice_option_pair filter;
    TRY(parser_fetch_filter(self, TEXT("expect fetch"), &filter, error));
    struct fetch_check check = {};
    struct syntax_span skipped;
    if (parser_at_ident(self, TEXT("has"))) {
        parser_next(self);
        struct slice header;
        TRY(parser_header_name(self, &header, error));
        check = (struct fetch_check){FETCH_CHECK_HAS_HEADER, .has_header = header};
    } else if (parser_at_ident(self, TEXT("times"))) {
        parser_next(self);
        TRY(parser_expect_punct(self, TEXT("=="), &skipped, error));
        struct lexer_token token = parser_next(self);
        uint32_t times = 0;
        bool whole = token.kind.kind == TOKEN_KIND_NUMBER
                     && slice_u32(parser_number_spelling(self, token.span), &times);
        if (!whole) {
            *error = (struct syntax_error){
                TEXT("syntax-expected-step"),
                TEXT("a request count must be a whole number from 0 to 4294967295"), token.span};
            return false;
        }
        check = (struct fetch_check){FETCH_CHECK_TIMES, .times = times};
    } else {
        return parser_err(self, TEXT("syntax-expected-step"),
                          TEXT("expected `times == N` or `has header \"name\"`"), error);
    }
    *out = (struct test_steps_step){
        TEST_STEPS_STEP_EXPECT_FETCH,
        .expect_fetch = {.assertion = {.prefix = filter.first, .method = filter.second, .check = check},
                         .span = span},
    };
    return true;
}

// json.rs:72-127
bool parser_answer_events(struct parser *self, struct syntax_span span, struct test_steps_step *out,
                          struct syntax_error *error) {
    struct syntax_span skipped;
    TRY(parser_expect_word(self, TEXT("events"), &skipped, error));
    struct slice resource;
    TRY(parser_launch_str(self, TEXT("answer events"), TEXT("the stream resource name"), &resource, error));
    TRY(parser_expect_word(self, TEXT("with"), &skipped, error));
    TRY(parser_expect_punct(self, TEXT("["), &skipped, error));
    parser_skip_newlines(self);
    struct u32_stream_event_pair_list events = {};
    uint32_t last = 0;
    while (!parser_eat_punct(self, TEXT("]"))) {
        if (events.count) {
            TRY(parser_expect_punct(self, TEXT(","), &skipped, error));
            parser_skip_newlines(self);
        }
        uint32_t at = 0;
        TRY(answer_event_offset(self, &last, &at, error));
        struct slice json;
        TRY(parser_json_value(self, true, &json, error));
        if (json.length > 65536)
            return parser_err(self, TEXT("syntax-expected-step"),
                              TEXT("each event takes at most 64 KiB of JSON"), error);
        PUSH(&events, {at, {.kind = STREAM_EVENT_VALUE, .value = json}});
        parser_skip_newlines(self);
    }
    if (parser_at_ident(self, TEXT("close")) || parser_at_ident(self, TEXT("error"))) {
        enum stream_event_kind end =
            parser_at_ident(self, TEXT("close")) ? STREAM_EVENT_CLOSE : STREAM_EVENT_ERROR;
        parser_next(self);
        uint32_t at = 0;
        TRY(answer_event_offset(self, &last, &at, error));
        PUSH(&events, {at, {.kind = end}});
    }
    *out = (struct test_steps_step){
        TEST_STEPS_STEP_ANSWER_EVENTS,
        .answer_events = {.resource = resource, .events = events, .span = span},
    };
    return true;
}

// json.rs:129-187
bool parser_answer_fetch(struct parser *self, struct syntax_span span, struct test_steps_step *out,
                         struct syntax_error *error) {
    if (parser_at_ident(self, TEXT("stream")))
        return parser_err(self, TEXT("syntax-expected-step"),
                          TEXT("The Exact 2 `answer stream` fixture prevents this file from running. "
                               "Use `answer events` to schedule values on a declared stream. "
                               "Use `answer fetch` to answer separate requests one at a time. "
                               "Run an independent test in its own file with `exact test FILE`."),
                          error);
    struct syntax_span skipped;
    TRY(parser_expect_word(self, TEXT("fetch"), &skipped, error));
    struct slice_slice_option_pair filter;
    TRY(parser_fetch_filter(self, TEXT("answer fetch"), &filter, error));
    TRY(parser_expect_word(self, TEXT("with"), &skipped, error));
    double number = 0.0;
    TRY(parser_step_number(self, TEXT("a final HTTP response status"), &number, error));
    if (number - trunc(number) != 0.0 || !(number >= 200.0 && number <= 599.0)
        || is_redirect((uint16_t)number))
        return parser_err(self, TEXT("syntax-expected-step"),
                          TEXT("answer fetch needs a final status from 200 to 599 excluding redirects"),
                          error);
    uint16_t status = (uint16_t)number;
    struct slice_slice_pair_list headers = {};
    while (parser_at_ident(self, TEXT("header"))) {
        struct slice name;
        TRY(parser_header_name(self, &name, error));
        struct slice value;
        TRY(parser_str_lit(self, TEXT("an HTTP header value"), &value, error));
        if (!is_header_value(value))
            return parser_err(self, TEXT("syntax-expected-step"),
                              TEXT("answer fetch needs a valid HTTP header value"), error);
        PUSH(&headers, {slice_ascii_lower(name), value});
    }
    enum token_kind_kind kind = parser_peek_kind(self)->kind;
    struct slice body = {};
    struct slice content_type = TEXT("application/json");
    if (kind == TOKEN_KIND_NEWLINE || kind == TOKEN_KIND_EOF || kind == TOKEN_KIND_STR) {
        if (kind == TOKEN_KIND_STR)
            TRY(parser_str_lit(self, TEXT("a response body"), &body, error));
        content_type = TEXT("text/plain; charset=utf-8");
    } else {
        TRY(parser_json_value(self, true, &body, error));
    }
    bool no_body_status = status == 204 || status == 205 || status == 304;
    if (body.length > MAX_REPLY || (no_body_status && body.length))
        return parser_err(
            self, TEXT("syntax-expected-step"),
            TEXT("answer fetch takes a body of at most 8 MiB and an empty body for status 204, 205 or "
                 "304"),
            error);
    bool has_content_type = false;
    EACH (header, headers)
        has_content_type |= slice_is(header->first, "content-type");
    if (!has_content_type)
        PUSH(&headers, {TEXT("content-type"), content_type});
    *out = (struct test_steps_step){
        TEST_STEPS_STEP_ANSWER_FETCH,
        .answer_fetch = {.prefix = filter.first,
                         .method = filter.second,
                         .status = status,
                         .headers = headers,
                         .body = body,
                         .span = span},
    };
    return true;
}

// json.rs:191-195
bool parser_json_value(struct parser *self, bool expected, struct slice *out, struct syntax_error *error) {
    struct slice text = {};
    TRY(parser_json_value_into(self, &text, expected, 0, error));
    *out = text;
    return true;
}

// json.rs:198-253
// Append one JSON value to `out`, `depth` brackets inside the outermost.
static bool parser_json_value_into(struct parser *self, struct slice *out, bool expected, size_t depth,
                                   struct syntax_error *error) {
    struct lexer_token token = parser_next(self);
    const struct token_kind *k = &token.kind;
    bool opens = k->kind == TOKEN_KIND_PUNCT && (slice_is(k->punct, "{") || slice_is(k->punct, "["));
    if (opens) {
        if (depth >= MAX_JSON_DEPTH) {
            *error = (struct syntax_error){
                TEXT("syntax-json-depth"),
                format("a JSON value nests more than {} levels deep", MAX_JSON_DEPTH), token.span};
            return false;
        }
        bool object = slice_is(k->punct, "{");
        struct slice close = object ? TEXT("}") : TEXT("]");
        json_append(out, k->punct);
        bool first = true;
        parser_skip_newlines(self);
        while (!parser_eat_punct(self, close)) {
            struct syntax_span skipped;
            if (!first) {
                TRY(parser_expect_punct(self, TEXT(","), &skipped, error));
                json_append(out, TEXT(","));
                parser_skip_newlines(self);
            }
            first = false;
            if (object) {
                struct slice key;
                TRY(parser_str_lit(self, TEXT("a key"), &key, error));
                json_append(out, json_string(key));
                TRY(parser_expect_punct(self, TEXT(":"), &skipped, error));
                json_append(out, TEXT(":"));
                parser_skip_newlines(self);
            }
            TRY(parser_json_value_into(self, out, expected, depth + 1, error));
            parser_skip_newlines(self);
        }
        json_append(out, close);
        return true;
    }
    if (k->kind == TOKEN_KIND_STR) {
        json_append(out, json_string(k->str));
    } else if (k->kind == TOKEN_KIND_NUMBER && expected) {
        json_append(out, parser_number_spelling(self, token.span));
    } else if (k->kind == TOKEN_KIND_NUMBER) {
        json_append(out, format("{}", k->number));
    } else if (k->kind == TOKEN_KIND_PUNCT && slice_is(k->punct, "-")
               && parser_peek_kind(self)->kind == TOKEN_KIND_NUMBER) {
        json_append(out, TEXT("-"));
        TRY(parser_json_value_into(self, out, expected, depth, error));
    } else if (k->kind == TOKEN_KIND_IDENT && slice_in(k->ident, "true", "false", "null")) {
        json_append(out, k->ident);
    } else {
        *error = (struct syntax_error){TEXT("syntax-expected-step"),
                                       format("expected a JSON value (an object, a list, a string, a number, "
                                              "true, false or null), found {}",
                                              parser_describe(k)),
                                       token.span};
        return false;
    }
    return true;
}

// json.rs:257-269
struct slice json_string(struct slice s) {
    struct builder b = {};
    static const char HEX[] = "0123456789abcdef";
    put_byte(&b, '"');
    for (uint32_t i = 0; i < s.length;) {
        uint32_t c = next_code_point(s, &i);
        if (c == '"')
            put(&b, TEXT("\\\""));
        else if (c == '\\')
            put(&b, TEXT("\\\\"));
        else if (c < 0x20) {
            put(&b, TEXT("\\u00"));
            put_byte(&b, HEX[c >> 4]);
            put_byte(&b, HEX[c & 15]);
        } else
            put_code_point(&b, c);
    }
    put_byte(&b, '"');
    return built(&b);
}
