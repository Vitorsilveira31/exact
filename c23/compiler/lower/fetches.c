// contract/lower/src/fetches.rs
#include "lower.h"

static const struct slice FETCHES_METHODS_1[] = {TEXT("GET"), TEXT("POST"), TEXT("PUT"), TEXT("PATCH"),
                                                 TEXT("DELETE")};
const struct slice_list FETCHES_METHODS = {(void *)FETCHES_METHODS_1, 5, 0};
static const struct slice FORBIDDEN_1[] = {
    TEXT("accept-charset"),
    TEXT("accept-encoding"),
    TEXT("access-control-request-headers"),
    TEXT("access-control-request-method"),
    TEXT("connection"),
    TEXT("content-length"),
    TEXT("cookie"),
    TEXT("cookie2"),
    TEXT("date"),
    TEXT("dnt"),
    TEXT("expect"),
    TEXT("host"),
    TEXT("keep-alive"),
    TEXT("origin"),
    TEXT("referer"),
    TEXT("set-cookie"),
    TEXT("te"),
    TEXT("trailer"),
    TEXT("transfer-encoding"),
    TEXT("upgrade"),
    TEXT("via"),
};
static const struct slice_list FORBIDDEN = {(void *)FORBIDDEN_1, 21, 0};

// The keys a source's lines have written, each with the span of its line.
MAP(fetches_seen, struct slice, struct syntax_span, slice_order);

static bool fetches_secret_name(struct slice name);

// fetches.rs:67-69
struct lower_error fetches_fail(struct slice id, struct slice message, struct syntax_span span) {
    return (struct lower_error){id, message, span};
}

// fetches.rs:72-77
bool fetches_textual(const struct types_ty *ty) {
    switch (ty->kind) {
    case TYPES_TY_STRING:
    case TYPES_TY_NUMBER:
    case TYPES_TY_BOOL:
    case TYPES_TY_ENUM:
    case TYPES_TY_ID:
        return true;
    default:
        return false;
    }
}

// fetches.rs:80-100
bool fetches_expressions(struct slice template, struct slice_list *out, struct slice *error) {
    *out = (struct slice_list){};
    struct slice rest = template;
    for (;;) {
        uint32_t open = slice_find(rest, TEXT("{"), 0);
        uint32_t close = slice_find(rest, TEXT("}"), 0);
        if (open == NONE && close == NONE)
            return true;
        if (open != NONE && close != NONE && open < close) {
            struct slice inner = {rest.at + open + 1, close - open - 1};
            if (slice_contains(inner, TEXT("{"))) {
                *error = TEXT("a `{` opens an expression that never closes");
                return false;
            }
            PUSH(out, inner);
            rest = slice_from(rest, close + 1);
        } else if (open != NONE && close == NONE) {
            *error = TEXT("a `{` opens an expression that never closes");
            return false;
        } else {
            *error = TEXT("a `}` closes no expression");
            return false;
        }
    }
}

// fetches.rs:104-106
bool fetches_origin(struct slice url, struct slice *out, struct slice *error) {
    return url_normalize_http_origin(url, out, error);
}

// Whether the text holds a character that `char::is_control` accepts.
static bool fetches_has_control(struct slice text) {
    for (uint32_t i = 0; i < text.length;)
        if (is_control(next_code_point(text, &i)))
            return true;
    return false;
}

// fetches.rs:108-121
bool fetches_grant(struct slice url, bool serving, struct slice *out, struct slice *error) {
    if (!serving)
        return fetches_origin(url, out, error);
    if (!slice_starts(url, TEXT("/")) || slice_starts(url, TEXT("//")) || slice_contains(url, TEXT("\\"))
        || !slice_equal(slice_trim(url), url) || fetches_has_control(url)) {
        *error =
            TEXT("`origin serving` needs a root-relative URL beginning with a single slash and containing no "
                 "backslash or control character");
        return false;
    }
    *out = PLAN_SERVING_ORIGIN;
    return true;
}

// Whether a byte is a letter, a digit or one of the other `tchar`s of RFC 9110 section 5.6.2.
static bool fetches_token_byte(uint8_t b) {
    struct slice special = TEXT("!#$%&'*+-.^_`|~");
    return is_ascii_alphanumeric(b) || slice_find(special, (struct slice){(const char *)&b, 1}, 0) != NONE;
}

// fetches.rs:124-129
bool fetches_token(struct slice name) {
    if (!name.length)
        return false;
    for (uint32_t i = 0; i < name.length; i++)
        if (!fetches_token_byte((uint8_t)name.at[i]))
            return false;
    return true;
}

// The text of a bare or quoted word.
static bool fetches_text(const struct source_word *word, struct slice *text) {
    if (word->kind == SOURCE_WORD_BARE) {
        *text = word->bare;
        return true;
    }
    if (word->kind == SOURCE_WORD_QUOTED) {
        *text = word->quoted;
        return true;
    }
    return false;
}

// The text of a line that has exactly one word, and that word is bare or quoted.
static bool fetches_one(const struct source_line *line, struct slice *text) {
    return line->words.count == 1 && fetches_text(&line->words.at[0], text);
}

// fetches.rs:132-146
struct slice_syntax_span_pair_list fetches_header_secrets(const struct source_decl *decl) {
    struct slice_syntax_span_pair_list out = {};
    EACH (line, decl->lines) {
        if (!slice_is(line->key, "header") || line->words.count < 2)
            continue;
        struct slice value = {};
        if (!fetches_text(&line->words.at[1], &value))
            continue;
        struct slice_list exprs = {};
        struct slice why = {};
        if (!fetches_expressions(value, &exprs, &why))
            continue;
        EACH (expr, exprs) {
            struct slice secret = {};
            if (slice_strip_prefix(*expr, TEXT("secret:"), &secret))
                PUSH(&out, {secret, line->span});
        }
    }
    return out;
}

// fetches.rs:149-154
// A kept secret's name, as `secret.keep` takes one.
static bool fetches_secret_name(struct slice name) {
    if (name.length < 1 || name.length > 64)
        return false;
    for (uint32_t i = 0; i < name.length; i++) {
        char c = name.at[i];
        bool letter = c >= 'a' && c <= 'z';
        bool digit = c >= '0' && c <= '9';
        if (!letter && !digit && c != '.' && c != '_' && c != '-')
            return false;
    }
    return true;
}

// The index of the first parameter of the declaration that is called `name`.
static bool fetches_param(const struct source_decl *decl, struct slice name, uint32_t *index) {
    for (uint32_t i = 0; i < decl->params.count; i++)
        if (slice_equal(decl->params.at[i].name, name)) {
            *index = i;
            return true;
        }
    return false;
}

// fetches.rs:176-208: the check of a `{…}` in a URL or a header value.
static bool fetches_template(const struct source_decl *decl, struct types_ty_list params, struct slice text,
                             bool secrets, struct slice *error) {
    struct slice_list exprs = {};
    struct slice why = {};
    if (!fetches_expressions(text, &exprs, &why)) {
        *error = why;
        return false;
    }
    EACH (e, exprs) {
        struct slice secret = {};
        if (slice_strip_prefix(*e, TEXT("secret:"), &secret)) {
            if (!secrets) {
                *error = format(
                    "`{{{}}}`: a kept secret goes in a header, never the URL, which the journal names", *e);
                return false;
            }
            if (!fetches_secret_name(secret)) {
                *error = format("`{{{}}}`: a secret's name is 1 to 64 of `a-z 0-9 . _ -`", *e);
                return false;
            }
            continue;
        }
        uint32_t i = 0;
        if (!fetches_param(decl, *e, &i)) {
            struct slice_list names = {};
            EACH (p, decl->params)
                PUSH(&names, format("`{}`", p->name));
            *error = format("`{{{}}}` names no parameter of `{}` ({})", *e, decl->name,
                            names.count ? slice_join(names, TEXT(", ")) : TEXT("it has none"));
            return false;
        }
        if (!fetches_textual(&params.at[i])) {
            *error = format(
                "`{{{}}}` is a `{}`; a parameter written into a URL or a header is a `string`, `number` "
                "or `bool` (a record goes in `body json`)",
                *e, types_ty_text(&params.at[i]));
            return false;
        }
    }
    return true;
}

// The first secret that a header value names, as the template parser read it.
static struct slice_option fetches_first_secret(struct slice_slice_pair_list headers) {
    EACH (header, headers) {
        struct slice_list exprs = {};
        struct slice why = {};
        if (!fetches_expressions(header->second, &exprs, &why))
            continue;
        EACH (e, exprs) {
            struct slice secret = {};
            if (slice_strip_prefix(*e, TEXT("secret:"), &secret))
                return (struct slice_option){true, secret};
        }
    }
    return (struct slice_option){};
}

// Whether a header of the fetch has this name, without regard to case.
static bool fetches_has_header(const struct fetch *fetch, struct slice name) {
    EACH (header, fetch->headers)
        if (slice_equal_ignore_case(header->first, name))
            return true;
    return false;
}

// Whether every comma-separated range of `value` is the media type `text/event-stream`.
static bool fetches_event_stream_only(struct slice value) {
    struct slice_list ranges = slice_split(value, TEXT(","));
    EACH (range, ranges) {
        struct slice media = *range;
        slice_split_once(*range, TEXT(";"), &media, nullptr);
        if (!slice_equal_ignore_case(slice_trim(media), TEXT("text/event-stream")))
            return false;
    }
    return true;
}

// Whether the text holds a carriage return, a line feed or a NUL.
static bool fetches_has_line_break(struct slice value) {
    for (uint32_t i = 0; i < value.length; i++) {
        char c = value.at[i];
        if (c == '\r' || c == '\n' || c == '\0')
            return true;
    }
    return false;
}

// The methods of a declaration, quoted and joined for a message.
static struct slice fetches_methods_text(void) {
    struct slice_list quoted = {};
    EACH (m, FETCHES_METHODS)
        PUSH(&quoted, format("`\"{}\"`", *m));
    return slice_join(quoted, TEXT(", "));
}

// Replaces the first occurrence of `from` in `a`, as Rust's `replacen(from, to, 1)` does.
static struct slice fetches_replace_first(struct slice a, struct slice from, struct slice to) {
    uint32_t at = slice_find(a, from, 0);
    if (at == NONE)
        return a;
    return format("{}{}{}", slice_to(a, at), to, slice_from(a, at + from.length));
}

// Records a refusal of the `source-line` id, at the span `at`.
static void fetches_bad(struct lower_error_list *errors, struct syntax_span at, struct slice why) {
    PUSH(errors, fetches_fail(TEXT("source-line"), why, at));
}

// fetches.rs:157-457
bool fetches_check(const struct source_decl *decl, struct types_ty_list params, struct fetch *out,
                   struct lower_error_list *error) {
    struct slice name = decl->name;
    struct lower_error_list errors = {};
    struct fetches_seen seen = {};
    struct fetch fetch = {};
    EACH (p, decl->params)
        PUSH(&fetch.params, p->name);
    struct slice message = source_form_word(SOURCE_FORM_SOCKET);
    struct slice refusal_word = source_form_word(SOURCE_FORM_REFUSAL);
    struct slice live_word = source_form_word(SOURCE_FORM_LIVE);
    struct slice timeout_word = source_form_word(SOURCE_FORM_TIMEOUT);
    struct slice paged_word = source_form_word(SOURCE_FORM_PAGED);
    bool socket = source_decl_is_socket(decl);
    bool serving = false;
    EACH (l, decl->lines)
        if (slice_is(l->key, "origin"))
            serving = true;
    struct slice_option method = {};

    // The lines, in order.
    EACH (line, decl->lines) {
        struct syntax_span at = line->span;
        struct slice key = line->key;
        if (!slice_is(key, "header")) {
            bool fresh = false;
            struct syntax_span *slot = fetches_seen_entry(&seen, key, &fresh);
            struct syntax_span first = *slot;
            *slot = at;
            if (!fresh) {
                fetches_bad(
                    &errors, at,
                    format("`{}` is written twice in `source {}` (first on line {})", key, name, first.line));
                continue;
            }
        }
        if (slice_equal(key, message)) {
            // The socket method addresses a declared source by name.
            struct slice_option target = source_decl_socket_target(decl);
            if (target.some) {
                fetch.url = target.value;
                method = (struct slice_option){true, message};
            } else {
                fetches_bad(&errors, at, TEXT("Name the stream source after `socket`, as in `socket book`."));
            }
        } else if (slice_is(key, "origin")) {
            struct slice word = {};
            if (!(fetches_one(line, &word) && slice_equal(word, PLAN_SERVING_ORIGIN)))
                fetches_bad(
                    &errors, at,
                    TEXT("Use `origin serving` with a root-relative URL, or write an absolute URL without an "
                         "origin line."));
        } else if (slice_is(key, "url")) {
            struct slice url = {};
            if (fetches_one(line, &url)) {
                if (slice_contains(url, TEXT("#")))
                    fetches_bad(&errors, at,
                                TEXT("the URL has no fragment (`#…`): a fragment never reaches the server"));
                // Both transports use the same authority syntax and default ports.
                struct slice destination = {};
                struct slice why = {};
                bool ok;
                if (socket && !serving) {
                    struct slice http =
                        fetches_replace_first(slice_ascii_lower(url), TEXT("ws"), TEXT("http"));
                    ok = fetches_origin(http, &destination, &why);
                    if (ok)
                        destination = fetches_replace_first(destination, TEXT("http"), TEXT("ws"));
                } else {
                    ok = fetches_grant(url, serving, &destination, &why);
                }
                struct slice template_why = {};
                bool template_ok = fetches_template(decl, params, url, false, &template_why);
                if (!ok)
                    fetches_bad(&errors, at, why);
                else if (!template_ok)
                    fetches_bad(&errors, at, template_why);
                else
                    fetch.origin = destination;
                fetch.url = url;
            } else {
                fetches_bad(
                    &errors, at,
                    TEXT("`url` takes the URL in quotes: `url \"https://api.example.com/items/{id}\"`"));
            }
        } else if (slice_is(key, "method")) {
            struct slice m = {};
            if (fetches_one(line, &m) && slice_list_has(FETCHES_METHODS, m))
                method = (struct slice_option){true, m};
            else
                fetches_bad(&errors, at,
                            format("`method` is one of {}, in capitals", fetches_methods_text()));
        } else if (slice_is(key, "header")) {
            struct slice field = {};
            struct slice value = {};
            if (line->words.count == 2 && fetches_text(&line->words.at[0], &field)
                && fetches_text(&line->words.at[1], &value)) {
                struct slice lower = slice_ascii_lower(field);
                struct slice why = {};
                if (!fetches_token(field)) {
                    fetches_bad(&errors, at, format("`{}` is not a header name", field));
                } else if (!(socket && slice_is(lower, "sec-websocket-protocol"))
                           && (slice_list_has(FORBIDDEN, lower) || slice_starts(lower, TEXT("proxy-"))
                               || slice_starts(lower, TEXT("sec-")))) {
                    fetches_bad(
                        &errors, at,
                        format("`{}` is a header the browser sets itself and drops from a request; leave it "
                               "to the host",
                               field));
                } else if (fetches_has_header(&fetch, field)) {
                    fetches_bad(&errors, at, format("the header `{}` is written twice", field));
                } else if (slice_is(lower, "sec-websocket-protocol") && !fetches_token(value)) {
                    fetches_bad(
                        &errors, at,
                        format("Give `{}` one subprotocol name, such as \"graphql-transport-ws\".", field));
                } else if (decl->profile == SOURCE_PROFILE_SHAPE && slice_is(lower, "accept")
                           && fetches_event_stream_only(value)) {
                    fetches_bad(
                        &errors, at,
                        format("`source {}` expects one JSON response. This Accept header requests an event "
                               "stream. Use a JSON endpoint for this source.",
                               name));
                } else if (!fetches_template(decl, params, value, true, &why)) {
                    fetches_bad(&errors, at, why);
                } else if (fetches_has_line_break(value)) {
                    fetches_bad(&errors, at, format("the header `{}`'s value has a line break", field));
                }
                PUSH(&fetch.headers, {field, value});
            } else {
                fetches_bad(
                    &errors, at,
                    TEXT("`header` takes a name and a value, each in quotes: `header \"Authorization\" "
                         "\"Bearer {secret:api.token}\"`"));
            }
        } else if (slice_is(key, "body")) {
            struct slice word = {};
            if (fetches_one(line, &word) && slice_is(word, "json"))
                fetch.body = TEXT("json");
            else
                fetches_bad(
                    &errors, at,
                    TEXT(
                        "`body json` sends the parameters as one JSON object; it is the only body a declared "
                        "source sends"));
        } else if (slice_is(key, "graphql")) {
            struct slice document = {};
            if (fetches_one(line, &document) && slice_trim(document).length > 0) {
                fetch.body = TEXT("graphql");
                fetch.document = document;
            } else {
                fetches_bad(
                    &errors, at,
                    TEXT(
                        "`graphql` takes the operation in quotes: `graphql \"query($id: ID!) { node(id: $id) "
                        "{ id } }\"`"));
            }
        } else if (slice_equal(key, refusal_word)) {
            if (decl->profile != SOURCE_PROFILE_SHAPE) {
                fetches_bad(&errors, at, TEXT("Use `refusal` only on an HTTP source that returns JSON."));
            } else {
                struct slice_option field = {};
                struct slice why = {};
                if (source_line_refusal_field(line, false, &field, &why))
                    fetch.refusal = field;
                else
                    fetches_bad(&errors, at, why);
            }
        } else if (slice_equal(key, live_word)) {
            if (line->words.count)
                fetches_bad(&errors, at,
                            TEXT("Write `live` alone on its line. Exact chooses when to ask again."));
            else if (decl->profile != SOURCE_PROFILE_SHAPE)
                fetches_bad(&errors, at, TEXT("Use `live` only on an HTTP source that returns JSON."));
            fetch.live = (struct syntax_span_option){true, at};
        } else if (slice_equal(key, timeout_word)) {
            if (decl->profile != SOURCE_PROFILE_SHAPE) {
                fetches_bad(&errors, at, TEXT("Use `timeout` only on an HTTP source that returns JSON."));
            } else {
                struct u32_option ms = {};
                struct slice why = {};
                if (source_line_timeout_ms(line, false, &ms, &why))
                    fetch.timeout = ms;
                else
                    fetches_bad(&errors, at, why);
            }
        } else if (slice_is(key, "pointer")) {
            struct slice p = {};
            if (fetches_one(line, &p) && collections_pointer_ok(p))
                fetch.pointer = p;
            else
                fetches_bad(
                    &errors, at,
                    TEXT("`pointer` takes a JSON Pointer in quotes (RFC 6901): `\"/data/items\"`, `\"\"` for "
                         "the whole reply; `~` is written `~0` and `/` in a key `~1`"));
        } else if (slice_equal(key, paged_word) || slice_is(key, "max-pages")) {
            // Paging is read from the paged envelope after the lines.
        } else if (slice_is(key, "parallel") || slice_is(key, "concurrency")) {
            PUSH(&errors,
                 fetches_fail(
                     TEXT("lower-collection-next-parallel"),
                     format("remove `{}`: request the next page after the current page is accepted", key),
                     at));
        } else {
            fetches_bad(
                &errors, at,
                format("`{}` is no line of a `source`: it takes `url`, `socket`, `origin serving`, `method`, "
                       "`header`, `body json`, `graphql`, `pointer`, `refusal`, `live` and `timeout`",
                       key));
        }
    }

    // The keys that the whole request must have.
    if (fetches_seen_has(seen, message)) {
        bool other = false;
        EACH (e, seen)
            if (!slice_equal(e->key, message) && !slice_is(e->key, "body"))
                other = true;
        if (!slice_is(fetch.body, "json") || other || fetch.headers.count)
            PUSH(&errors,
                 fetches_fail(
                     TEXT("source-line"),
                     format("Use only `socket` and `body json` on `{}`. Remove `url`, `method`, `header` and "
                            "other HTTP options.",
                            name),
                     decl->span));
    } else if (!fetches_seen_has(seen, TEXT("url"))) {
        PUSH(&errors,
             fetches_fail(TEXT("source-line"), format("`source {}` needs a `url` line", name), decl->span));
    }
    struct paging_option paging = {};
    struct lower_error paging_error = {};
    if (fetches_paging(decl, &fetch, method, &paging, &paging_error))
        fetch.paging = paging;
    else
        PUSH(&errors, paging_error);
    if (fetches_seen_has(seen, TEXT("graphql"))
        && (fetches_seen_has(seen, TEXT("method")) || fetches_seen_has(seen, TEXT("body")))) {
        PUSH(
            &errors,
            fetches_fail(
                TEXT("source-line"),
                format("`source {}` is a GraphQL operation, a `POST` of its document and variables: it takes "
                       "no `method` or `body`",
                       name),
                decl->span));
    }

    // The method: a GraphQL operation is a `POST`; a body cannot go with a `GET`.
    if (slice_is(fetch.body, "graphql")) {
        fetch.method = TEXT("POST");
    } else if (method.some && slice_is(fetch.body, "json") && slice_is(method.value, "GET")) {
        PUSH(&errors,
             fetches_fail(TEXT("source-line"),
                          format("`source {}` sends a body, which a `GET` cannot: name its `method`", name),
                          decl->span));
        fetch.method = method.value;
    } else if (!method.some && slice_is(fetch.body, "json")) {
        PUSH(&errors,
             fetches_fail(
                 TEXT("source-line"),
                 format("`source {}` sends a body: name its `method` (`\"POST\"`, `\"PUT\"`, `\"PATCH\"`)",
                        name),
                 decl->span));
        fetch.method = TEXT("POST");
    } else if (method.some) {
        fetch.method = method.value;
    } else {
        fetch.method = TEXT("GET");
    }
    bool asks = slice_is(fetch.body, "graphql")
                    ? launch_set_is_readonly_graphql_document(fetch.document)
                    : slice_is(fetch.method, "GET") || slice_is(fetch.method, "POST");
    if (fetch.live.some && !asks)
        PUSH(&errors,
             fetches_fail(
                 TEXT("source-line"),
                 format("Remove `live` from `source {}`. Exact sends a live request again and again, so it "
                        "takes a `GET`, a `POST` that only reads, or a GraphQL query.",
                        name),
                 fetch.live.value));
    fetch.secret = fetches_first_secret(fetch.headers);

    // A remote X3RS source streams binary frames from an HTTPS origin (or loopback) and asks for them by `Accept`.
    if (decl->profile == SOURCE_PROFILE_REMOTE_X3RS) {
        bool is_https = slice_starts(fetch.origin, TEXT("https://"));
        bool is_loopback = slice_starts(fetch.origin, TEXT("http://127.0.0.1"))
                           || slice_starts(fetch.origin, TEXT("http://localhost"))
                           || slice_starts(fetch.origin, TEXT("http://[::1]"));
        if (fetch.origin.length && !is_https && !is_loopback)
            PUSH(
                &errors,
                fetches_fail(
                    TEXT("source-remote-https"),
                    format("`source {} as remote X3RS` requires an `https://` origin (or literal loopback in "
                           "dev/test), got `{}`",
                           name, fetch.origin),
                    decl->span));
        if (fetches_seen_has(seen, TEXT("graphql")) || fetches_seen_has(seen, TEXT("pointer")))
            PUSH(&errors,
                 fetches_fail(
                     TEXT("source-line"),
                     format("`source {} as remote X3RS` streams binary X3RS frames and takes no `graphql` or "
                            "`pointer` line",
                            name),
                     decl->span));
        if (!fetches_has_header(&fetch, TEXT("accept")))
            PUSH(&fetch.headers, {TEXT("Accept"), TEXT("application/vnd.exact.x3rs+bin")});
    }
    if (!errors.count) {
        *out = fetch;
        return true;
    }
    *error = errors;
    return false;
}
