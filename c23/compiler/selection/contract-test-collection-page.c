// engine/core-fetch/src/select/paged.rs and paged/link.rs
#include "contract-test-collection-served.h"
#include "../base/outside.h"
#include "../core-fetch/core-fetch.h"
#include "../loader/loader.h"

static bool take(struct slice *input, char c) {
    if (!input->length || input->at[0] != c)
        return false;
    *input = slice_from(*input, 1);
    return true;
}

static void space(struct slice *input) {
    *input = slice_trim_start_of(*input, TEXT(" \t"));
}

static bool token(struct slice *input, struct slice *out) {
    uint32_t n = 0;
    while (n < input->length) {
        unsigned char c = input->at[n];
        if (!c || (!is_ascii_alphanumeric(c) && !strchr("!#$%&'*+-.^_`|~", c)))
            break;
        n++;
    }
    *out = slice_to(*input, n);
    *input = slice_from(*input, n);
    return n != 0;
}

static bool parameter(struct slice *input, struct slice *out) {
    if (!take(input, '"'))
        return token(input, out);
    struct builder value = {};
    while (!take(input, '"')) {
        take(input, '\\');
        if (!input->length)
            return false;
        unsigned char c = input->at[0];
        if ((c < 32 && c != '\t') || c == 127)
            return false;
        put_byte(&value, (char)c);
        *input = slice_from(*input, 1);
    }
    *out = built(&value);
    return true;
}

static bool link(struct slice *input, struct slice *url, bool *next, struct slice_option *anchor) {
    if (!take(input, '<') || !slice_split_once(*input, TEXT(">"), url, input))
        return false;
    for (uint32_t i = 0; i < url->length; i++) {
        unsigned char c = url->at[i];
        if (c <= 32 || c >= 127 || strchr("<>\"\\^`{|}", c))
            return false;
        if (c == '%' && (url->length - i < 3 || !is_ascii_hex(url->at[i + 1]) || !is_ascii_hex(url->at[i + 2])))
            return false;
    }
    space(input);
    bool rel = false;
    while (take(input, ';')) {
        space(input);
        struct slice name, value = {};
        if (!token(input, &name))
            return false;
        space(input);
        if (take(input, '=')) {
            space(input);
            if (!parameter(input, &value))
                return false;
        }
        if (slice_is_ignore_case(name, "rel") && !rel) {
            if (!value.length)
                return false;
            rel = true;
            struct slice_list words = slice_split_ascii_whitespace(value);
            EACH (word, words)
                *next |= slice_is_ignore_case(*word, "next");
        } else if (slice_is_ignore_case(name, "anchor") && !anchor->some) {
            *anchor = (struct slice_option){true, value};
        }
        space(input);
    }
    return !input->length || take(input, ',');
}

static struct plan_value bad_link(struct test_served *s) {
    return contract_test_page_failure(s, TEXT("MalformedLink"), TEXT("send a Link like </items?p=2>; rel=next"));
}

static struct slice absolute(struct parsed_url url) {
    struct slice port = url.port.some ? format(":{}", url.port.value) : TEXT("");
    struct slice query = url.query.some ? format("?{}", url.query.value) : TEXT("");
    return format("{}://{}{}{}{}", url.is_https ? TEXT("https") : TEXT("http"), url.host, port, url.path, query);
}

static struct plan_value next_link(struct test_served *s, struct slice_slice_pair_list headers,
                                   struct slice_option *next) {
    struct slice_option reference = {};
    struct parsed_url_option base = parsed_url_parse(s->url);
    EACH (h, headers) {
        if (!slice_is_ignore_case(h->first, "link"))
            continue;
        struct slice input = h->second;
        while ((input = slice_trim_start_of(input, TEXT(" \t,"))).length) {
            struct slice url;
            bool follows = false;
            struct slice_option anchor = {};
            if (!link(&input, &url, &follows, &anchor))
                return bad_link(s);
            if (!follows)
                continue;
            if (!base.some)
                return contract_test_page_failure(s, TEXT("InvalidRequestUrl"), TEXT("the page's request URL cannot be read"));
            if (anchor.some) {
                struct parsed_url_option context = cache_resolve_uri_reference(&base.value, anchor.value);
                if (!context.some || !parsed_url_matches(&base.value, absolute(context.value)))
                    continue;
            }
            if (reference.some)
                return contract_test_page_failure(s, TEXT("MultipleNextLinks"), TEXT("send one next Link"));
            reference = (struct slice_option){true, url};
        }
    }
    if (!reference.some)
        return (struct plan_value){.kind = PLAN_VALUE_OPTION};
    if (slice_contains(reference.value, TEXT("#")))
        return contract_test_page_failure(s, TEXT("FragmentNext"), TEXT("remove the next Link fragment"));
    struct parsed_url_option resolved = cache_resolve_uri_reference(&base.value, reference.value);
    struct web_url first, target;
    struct slice ignored;
    if (!resolved.some || !web_url_parse(s->first.url, &first, &ignored)
        || !web_url_parse(absolute(resolved.value), &target, &ignored))
        return bad_link(s);
    struct slice origin = web_url_origin(&first);
    struct slice other = web_url_origin(&target);
    if (!slice_equal(origin, other))
        return contract_test_page_failure(s, TEXT("CrossOriginNext"),
            format("the next page at {} leaves {}; send a next Link on the first request's scheme, host and port",
                   other, origin));
    slice_set_add(&s->seen, first.text);
    *next = (struct slice_option){true, target.text};
    return (struct plan_value){.kind = PLAN_VALUE_OPTION};
}

struct plan_value contract_test_page_next(struct test_served *s, const struct api_reply *reply,
                                         const struct json *root) {
    struct slice_option next = {};
    struct slice token;
    struct slice_slice_pair_option cursor = paging_body_cursor(s->paging);
    if (cursor.some) {
        const struct json *v = contract_test_pointer(root, cursor.value.first);
        if (!v || v->kind == JSON_NULL || (v->kind == JSON_STRING && !v->string.length))
            return (struct plan_value){.kind = PLAN_VALUE_OPTION};
        if (v->kind != JSON_STRING || v->string.length > 4096) {
            struct slice kind = v->kind == JSON_BOOL ? TEXT("boolean") : v->kind == JSON_OBJECT ? TEXT("object")
                : v->kind == JSON_ARRAY ? TEXT("array") : v->kind == JSON_STRING ? TEXT("string over 4096 bytes")
                : TEXT("number");
            return contract_test_page_failure(s, TEXT("CursorShape"),
                format("the next page's cursor at `{}` must be text or null, got {}", cursor.value.first, kind));
        }
        token = v->string;
        struct builder url = {};
        put(&url, s->first.url);
        struct slice query;
        if (!slice_split_once(s->first.url, TEXT("?"), nullptr, &query))
            put_byte(&url, '?');
        else if (query.length && !slice_ends(query, TEXT("&")))
            put_byte(&url, '&');
        core_fetch_encode_into(cursor.value.second, &url);
        put_byte(&url, '=');
        core_fetch_encode_into(token, &url);
        next = (struct slice_option){true, built(&url)};
    } else {
        struct plan_value failure = next_link(s, reply->response.headers, &next);
        if (failure.option || !next.some)
            return failure;
        token = next.value;
    }
    if (s->page >= s->paging->max_pages)
        return contract_test_page_failure(s, TEXT("PageCapExceeded"),
            format("page {} names a next page past `max-pages {}`; raise `max-pages` or serve larger pages",
                   s->page, s->paging->max_pages));
    if (!slice_set_add(&s->seen, token))
        return contract_test_page_failure(s, TEXT("RepeatedNextCursor"),
            format("page {} names a next page this load already followed; serve a cursor that advances", s->page));
    s->next = next;
    return (struct plan_value){.kind = PLAN_VALUE_OPTION};
}
