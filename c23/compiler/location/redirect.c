// location/src/redirect.rs
#include "location.h"

static bool redirect_table_rewrite_cow(struct redirect_redirect_list rules, struct slice raw,
                                       bool (*pattern)(void *context, struct slice, struct slice *out,
                                                       struct model_refusal *error),
                                       void *context, struct slice_u16_option_pair *out,
                                       struct model_refusal *error);
static bool redirect_valid_capture(struct slice name);
static struct model_refusal redirect_bad(struct slice detail);
static bool redirect_row_pattern(void *context, struct slice name, struct slice *out,
                                 struct model_refusal *error);

// redirect.rs:43-103
bool redirect_table_new(const struct model_routes *routes, struct redirect_redirect_list rules,
                        struct redirect_table *out, struct model_refusal *error) {
    struct slice_list_list patterns = {};
    EACH (rule, rules) {
        if (!(rule->status == 301 || rule->status == 302 || rule->status == 307 || rule->status == 308)
            || !slice_starts(rule->from_pattern, TEXT("/"))) {
            struct slice detail = rule->from_pattern;
            if (slice_starts(rule->from_pattern, TEXT("/")))
                detail = TEXT("redirect status");
            *error = redirect_bad(detail);
            return false;
        }
        struct slice_list segs = model_parts(rule->from_pattern);
        struct slice_set captures = {};
        EACH (seg, segs) {
            struct slice name;
            if (slice_strip_prefix(*seg, TEXT(":"), &name)
                && (!redirect_valid_capture(name) || !slice_set_add(&captures, name))) {
                *error = redirect_bad(rule->from_pattern);
                return false;
            }
        }
        struct slice key;
        if (!model_pattern_key(rule->from_pattern, rule->from_pattern, &key, error))
            return false;
        EACH (prev, patterns) {
            if (redirect_intersects(*prev, segs)) {
                *error = redirect_bad(rule->from_pattern);
                return false;
            }
        }
        struct model_route_list rows = model_routes_rows(routes);
        EACH (row, rows) {
            struct slice_list row_segs = model_parts(row->pattern);
            const struct static_pages *pages = model_routes_static_pages(routes, row->name);
            bool hits_pages = true;
            if (pages) {
                hits_pages = !static_pages_is_empty(pages);
                for (uint32_t i = 0; hits_pages && i < row_segs.count && i < segs.count; i++) {
                    struct slice r = row_segs.at[i], f = segs.at[i];
                    if (slice_starts(r, TEXT(":")) && !slice_starts(f, TEXT(":"))
                        && !static_pages_contains(pages, model_literal(f)))
                        hits_pages = false;
                }
            }
            if (hits_pages && redirect_intersects(row_segs, segs)) {
                *error = redirect_bad(rule->from_pattern);
                return false;
            }
        }
        const struct model_route *target;
        if (!model_routes_row(routes, rule->to_route, &target, error))
            return false;
        struct slice_set target_captures = {};
        struct slice_list target_segs = model_parts(target->pattern);
        EACH (part, target_segs) {
            struct slice name;
            if (slice_strip_prefix(*part, TEXT(":"), &name))
                slice_set_add(&target_captures, name);
        }
        struct slice_set mapped = {};
        EACH (pair, rule->param_map) {
            if (!slice_set_has(captures, pair->second) || !slice_set_has(target_captures, pair->first)
                || !slice_set_add(&mapped, pair->first)) {
                *error = redirect_bad(rule->from_pattern);
                return false;
            }
        }
        if (mapped.count != target_captures.count) {
            *error = redirect_bad(rule->to_route);
            return false;
        }
        PUSH(&patterns, segs);
    }
    *out = (struct redirect_table){routes, rules};
    return true;
}

// redirect.rs:107-119
bool redirect_table_resolve(const struct redirect_table *self, struct slice raw,
                            struct resolved_redirect *out, struct model_refusal *error) {
    struct slice_u16_option_pair rewritten;
    if (!redirect_table_rewrite_cow(self->rules, raw, redirect_row_pattern, (void *)self->routes, &rewritten,
                                    error))
        return false;
    struct model_location location;
    if (!model_routes_open_with_fragment(self->routes, rewritten.first, &location, error))
        return false;
    struct slice url;
    if (!model_routes_url_with_fragment(self->routes, &location, &url, error))
        return false;
    *out = (struct resolved_redirect){
        .url = url,
        .location = location,
        .redirected = rewritten.second.some,
        .status = rewritten.second,
    };
    return true;
}

// redirect.rs:122-129
bool redirect_table_rewrite(struct redirect_redirect_list rules, struct slice raw,
                            bool (*pattern)(void *context, struct slice, struct slice *out,
                                            struct model_refusal *error),
                            void *context, struct slice_u16_option_pair *out, struct model_refusal *error) {
    struct slice_u16_option_pair rewritten;
    if (!redirect_table_rewrite_cow(rules, raw, pattern, context, &rewritten, error))
        return false;
    *out = rewritten;
    return true;
}

// redirect.rs:131-189
static bool redirect_table_rewrite_cow(struct redirect_redirect_list rules, struct slice raw,
                                       bool (*pattern)(void *context, struct slice, struct slice *out,
                                                       struct model_refusal *error),
                                       void *context, struct slice_u16_option_pair *out,
                                       struct model_refusal *error) {
    uint32_t end = 0;
    while (end < raw.length && raw.at[end] != '?' && raw.at[end] != '#')
        end++;
    struct slice path = slice_to(raw, end), suffix = slice_from(raw, end);
    *out = (struct slice_u16_option_pair){.first = raw};
    if (!slice_starts(path, TEXT("/")) || slice_starts(path, TEXT("//")) || slice_contains(path, TEXT("\\")))
        return true;
    struct slice_list incoming = {};
    EACH (part, model_parts(path)) {
        struct slice text;
        TRY(codec_unescape_cow(*part, &text, error));
        PUSH(&incoming, text);
    }
    EACH (rule, rules) {
        struct slice_list from = model_parts(rule->from_pattern);
        bool matched = from.count == incoming.count;
        for (uint32_t i = 0; matched && i < from.count; i++)
            matched = slice_starts(from.at[i], TEXT(":"))
                          ? model_valid_path_text(incoming.at[i])
                          : slice_equal(model_literal(from.at[i]), incoming.at[i]);
        if (!matched)
            continue;
        struct slice target;
        TRY(pattern(context, rule->to_route, &target, error));
        struct builder next = {};
        EACH (segment, model_parts(target)) {
            put_byte(&next, '/');
            struct slice name;
            if (!slice_strip_prefix(*segment, TEXT(":"), &name)) {
                url_push_literal(*segment, &next);
                continue;
            }
            const struct slice *source = nullptr;
            EACH (pair, rule->param_map)
                if (!source && slice_equal(pair->first, name))
                    source = &pair->second;
            if (!source) {
                *error = model_refuse(REASON_MISSING, name, TEXT("map required redirect parameter"));
                return false;
            }
            const struct slice *value = nullptr;
            for (uint32_t i = 0; !value && i < from.count; i++) {
                struct slice capture;
                if (slice_strip_prefix(from.at[i], TEXT(":"), &capture) && slice_equal(capture, *source))
                    value = &incoming.at[i];
            }
            if (!value) {
                *error = model_refuse(REASON_MISSING, *source, TEXT("capture source parameter"));
                return false;
            }
            codec_push_escaped(*value, &next);
        }
        if (!next.length)
            put_byte(&next, '/');
        put(&next, suffix);
        *out = (struct slice_u16_option_pair){built(&next), {true, rule->status}};
        return true;
    }
    return true;
}

// redirect.rs:192-197
static bool redirect_valid_capture(struct slice name) {
    if (!name.length)
        return false;
    uint8_t first = name.at[0];
    if (!(is_ascii_letter(first) || first == '_' || first == '$'))
        return false;
    for (uint32_t i = 1; i < name.length; i++) {
        uint8_t b = name.at[i];
        if (!(is_ascii_alphanumeric(b) || b == '_' || b == '$'))
            return false;
    }
    return true;
}

// redirect.rs:199-204
bool redirect_intersects(struct slice_list a, struct slice_list b) {
    if (a.count != b.count)
        return false;
    for (uint32_t i = 0; i < a.count; i++) {
        struct slice x = a.at[i], y = b.at[i];
        if (!(slice_starts(x, TEXT(":")) || slice_starts(y, TEXT(":"))
              || slice_equal(model_literal(x), model_literal(y))))
            return false;
    }
    return true;
}

// The refusal of a rule that conflicts with another rule or with a declared route.
static struct model_refusal redirect_bad(struct slice detail) {
    return model_refuse(
        REASON_TABLE, detail,
        TEXT("declare disjoint redirects targeting declared routes with valid parameter mappings"));
}

// The pattern of a declared route, for the redirect's target.
static bool redirect_row_pattern(void *context, struct slice name, struct slice *out,
                                 struct model_refusal *error) {
    const struct model_route *row;
    if (!model_routes_row(context, name, &row, error))
        return false;
    *out = row->pattern;
    return true;
}
