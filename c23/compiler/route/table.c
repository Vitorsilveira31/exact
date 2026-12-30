// route/src/table.rs
#include "route.h"

static struct size_option route_table_match_parts_index(const struct route_table *self,
                                                        struct slice_list parts, void (*visit)(void *context),
                                                        void *context);

// A `&mut || {}` visitor: nothing to count.
static void visit_nothing(void *context) {
    (void)context;
}

// The text before the first `separator`, or all of the text.
static struct slice text_before(struct slice text, struct slice separator) {
    uint32_t at = slice_find(text, separator, 0);
    return at == NONE ? text : slice_to(text, at);
}

static bool check_reject(struct check_error *error, struct slice code, size_t route, struct slice message) {
    *error = (struct check_error){code, route, message};
    return false;
}

// table.rs:18-20
struct slice_list route_route_captures(const struct route_route *self) {
    return table_pattern_params(self->pattern);
}

// table.rs:26-39
struct slice_list route_table_param_names(const struct route_table *self) {
    struct slice_list names = {};
    struct slice_set seen = {};
    for (size_t i = 0; i < self->routes.count; i++) {
        const struct route_route *route = &self->routes.at[i];
        if (route->notfound)
            continue;
        EACH (name, route_route_captures(route))
            if (slice_set_add(&seen, *name))
                PUSH(&names, *name);
    }
    return names;
}

struct shadow_ctx {
    struct patterns *patterns;
    const struct route_route *route;
    size_t row;
};

// Whether an earlier pattern covers the route's pattern; if not, the pattern is recorded.
static bool shadow_or_insert(void *context, struct slice_list parts) {
    struct shadow_ctx *s = context;
    if (table_is_shadowed(s->patterns, parts, s->route->allowed_values))
        return true;
    table_insert_route_pattern(s->patterns, parts, s->route->allowed_values, s->row, visit_nothing, nullptr);
    return false;
}

// D2's static checks: parameter identifiers use the ASCII subset, and literals may hold Unicode.
// table.rs:44-158
bool route_table_check(const struct route_table *self, struct check_error *error) {
    if (!self->routes.count)
        return check_reject(error, TEXT("route-pattern"), 0, TEXT("a route table needs a root"));
    struct slice_set names = {};
    struct patterns patterns = patterns_default();
    bool notfound = false;
    for (size_t i = 0; i < self->routes.count; i++) {
        const struct route_route *route = &self->routes.at[i];
        if (!slice_set_add(&names, route->name))
            return check_reject(error, TEXT("route-duplicate"), i, format("duplicate route {}", route->name));
        if (!route->name.length
            || (route->notfound ? route->pattern.length || route->tab : !table_valid_pattern(route->pattern)))
            return check_reject(error, TEXT("route-pattern"), i,
                                format("invalid pattern for {}", route->name));
        if (route->notfound) {
            if (notfound)
                return check_reject(error, TEXT("route-shadowed"), i,
                                    TEXT("an earlier notfound already absorbs unmatched locations"));
            notfound = true;
        } else {
            struct slice normalized = location_canonical_cow(route->pattern);
            struct shadow_ctx shadow = {&patterns, route, i};
            if (table_with_segments_bool(normalized, shadow_or_insert, &shadow))
                return check_reject(error, TEXT("route-shadowed"), i,
                                    format("an earlier pattern fully shadows {}", route->name));
        }
        if (route->parent.some) {
            struct table_seen_size seen = {};
            table_seen_size_insert(&seen, i);
            struct size_option parent = route->parent;
            while (parent.some) {
                size_t p = parent.value;
                if (p >= self->routes.count || !table_seen_size_insert(&seen, p))
                    return check_reject(error, TEXT("route-parent-param"), i,
                                        format("invalid or cyclic parent of {}", route->name));
                const struct route_route *ancestor = &self->routes.at[p];
                bool foreign = false;
                EACH (name, route_route_captures(ancestor))
                    if (!table_pattern_has_param(route->pattern, *name)) {
                        foreign = true;
                        break;
                    }
                if (ancestor->notfound || foreign)
                    return check_reject(error, TEXT("route-parent-param"), i,
                                        format("{} cannot supply its parent's parameters", route->name));
                parent = ancestor->parent;
            }
        }
    }
    EACH (root, route_table_roots(self)) {
        const struct route_route *route = &self->routes.at[*root];
        if (route->notfound || route_route_captures(route).count)
            return check_reject(error, TEXT("route-pattern"), *root,
                                format("tab root {} needs a literal path", route->name));
    }
    if (!notfound && !patterns_first(&patterns, (struct slice_list){}, visit_nothing, nullptr).some)
        return check_reject(error, TEXT("route-root"), route_table_roots(self).at[0],
                            TEXT("the first tab's root must be `/`, or declare `notfound`"));
    return true;
}

// Match only declared patterns: a fallback never makes a literal valid.
// table.rs:161-168
struct match_option route_table_matches_pattern(const struct route_table *self, struct slice location) {
    struct slice url = location_canonical_cow(location);
    struct size_route_params_pair_option found =
        route_table_match_pattern_index(self, url, visit_nothing, nullptr);
    if (!found.some)
        return (struct match_option){};
    return (struct match_option){true, {self->routes.at[found.value.first].name, found.value.second}};
}

// Canonicalize, match segment for segment, and bind decoded strings. A trailing slash (except `/`)
// matches no pattern. Notfound is a fallback after all ordinary patterns, wherever its row was declared.
// table.rs:173-179
struct match_option route_table_matches(const struct route_table *self, struct slice location) {
    struct slice url = location_canonical_cow(location);
    struct size_route_params_pair_option found = route_table_match_index(self, url);
    if (!found.some)
        return (struct match_option){};
    return (struct match_option){true, {self->routes.at[found.value.first].name, found.value.second}};
}

// table.rs:181-183
struct size_route_params_pair_option route_table_match_index(const struct route_table *self,
                                                             struct slice url) {
    return route_table_match_index_with(self, url, visit_nothing, nullptr);
}

// table.rs:185-188
bool route_table_matches_any_canonical(const struct route_table *self, struct slice url) {
    if (route_table_match_pattern_index_only(self, url, visit_nothing, nullptr).some)
        return true;
    for (size_t i = 0; i < self->routes.count; i++)
        if (self->routes.at[i].notfound)
            return true;
    return false;
}

// table.rs:190-204
struct size_route_params_pair_option route_table_match_index_with(const struct route_table *self,
                                                                  struct slice url,
                                                                  void (*visit)(void *context),
                                                                  void *context) {
    struct size_route_params_pair_option found = route_table_match_pattern_index(self, url, visit, context);
    if (found.some)
        return found;
    for (size_t i = 0; i < self->routes.count; i++) {
        visit(context);
        if (self->routes.at[i].notfound)
            return (struct size_route_params_pair_option){true, {i, route_table_empty_params(self)}};
    }
    return (struct size_route_params_pair_option){};
}

struct match_visit {
    const struct route_table *self;
    void (*visit)(void *context);
    void *context;
};

struct match_bind {
    const struct route_table *self;
    struct slice_list parts;
};

static struct route_params bind_parts(void *context, struct slice_list pattern_parts) {
    const struct match_bind *b = context;
    return table_bind(route_table_empty_params(b->self), pattern_parts, b->parts);
}

static struct size_route_params_pair_option match_pattern_parts(void *context, struct slice_list parts) {
    const struct match_visit *v = context;
    struct size_option found = route_table_match_parts_index(v->self, parts, v->visit, v->context);
    if (!found.some)
        return (struct size_route_params_pair_option){};
    struct match_bind bind = {v->self, parts};
    struct slice pattern = location_canonical_cow(v->self->routes.at[found.value].pattern);
    struct route_params params = table_with_segments_route_params(pattern, bind_parts, &bind);
    return (struct size_route_params_pair_option){true, {found.value, params}};
}

// table.rs:206-223
struct size_route_params_pair_option route_table_match_pattern_index(const struct route_table *self,
                                                                     struct slice url,
                                                                     void (*visit)(void *context),
                                                                     void *context) {
    struct slice path = text_before(url, TEXT("?"));
    if (!slice_is(path, "/") && slice_ends(path, TEXT("/")))
        return (struct size_route_params_pair_option){};
    struct match_visit v = {self, visit, context};
    return table_with_segments_size_route_params_pair_option(path, match_pattern_parts, &v);
}

static struct size_option match_only_parts(void *context, struct slice_list parts) {
    const struct match_visit *v = context;
    return route_table_match_parts_index(v->self, parts, v->visit, v->context);
}

// table.rs:225-235
struct size_option route_table_match_pattern_index_only(const struct route_table *self, struct slice url,
                                                        void (*visit)(void *context), void *context) {
    struct slice path = text_before(url, TEXT("?"));
    if (!slice_is(path, "/") && slice_ends(path, TEXT("/")))
        return (struct size_option){};
    struct match_visit v = {self, visit, context};
    return table_with_segments_size_option(path, match_only_parts, &v);
}

// Whether a route's first ordinary segment differs from the request's first segment, and so cannot match.
static bool first_segment_differs(const struct route_route *route, struct slice_list parts) {
    struct slice rest = {};
    if (!parts.count || !slice_strip_prefix(route->pattern, TEXT("/"), &rest))
        return false;
    struct slice first = text_before(rest, TEXT("/"));
    if (slice_equal(first, parts.at[0]))
        return false;
    for (uint32_t i = 0; i < first.length; i++) {
        unsigned char b = first.at[i];
        if (!is_ascii_alphanumeric(b) && b != '-' && b != '_')
            return false;
    }
    return true;
}

// Whether a pattern's segment is a parameter that takes the value of the request segment.
static bool segment_takes(const struct route_route *route, struct slice segment, struct slice value) {
    if (!slice_starts(segment, TEXT(":")))
        return slice_equal(segment, value);
    if (!value.length)
        return false;
    if (!route->allowed_values.some)
        return true;
    struct slice decoded = url_decode_url(value, false);
    EACH (candidate, route->allowed_values.value)
        if (slice_equal(*candidate, decoded)) {
            struct slice encoded = {};
            struct path_error ignored = {};
            if (!table_encode_route_segment(*candidate, &encoded, &ignored))
                continue;
            struct slice canon = url_canonical(format("/{}", encoded));
            struct slice body = canon;
            slice_strip_prefix(canon, TEXT("/"), &body);
            if (slice_equal(body, value))
                return true;
        }
    return false;
}

struct match_parts_ctx {
    const struct route_route *route;
    struct slice_list parts;
};

static bool pattern_matches_parts(void *context, struct slice_list pattern_parts) {
    const struct match_parts_ctx *m = context;
    if (pattern_parts.count != m->parts.count)
        return false;
    for (uint32_t i = 0; i < pattern_parts.count; i++)
        if (!segment_takes(m->route, pattern_parts.at[i], m->parts.at[i]))
            return false;
    return true;
}

// table.rs:237-292
static struct size_option route_table_match_parts_index(const struct route_table *self,
                                                        struct slice_list parts, void (*visit)(void *context),
                                                        void *context) {
    for (size_t i = 0; i < self->routes.count; i++) {
        const struct route_route *route = &self->routes.at[i];
        visit(context);
        if (route->notfound || first_segment_differs(route, parts))
            continue;
        struct slice pattern = location_canonical_cow(route->pattern);
        struct match_parts_ctx m = {route, parts};
        if (table_with_segments_bool(pattern, pattern_matches_parts, &m))
            return (struct size_option){true, i};
    }
    return (struct size_option){};
}

struct index_row {
    struct patterns *patterns;
    size_t index;
    struct slice_list_option allowed;
    void (*visit)(void *context);
    void *visit_context;
    void (*record)(void *context, size_t, struct slice_list);
    void *record_context;
};

static void insert_row_parts(void *context, struct slice_list parts) {
    const struct index_row *row = context;
    table_insert_route_pattern(row->patterns, parts, row->allowed, row->index, row->visit,
                               row->visit_context);
    row->record(row->record_context, row->index, parts);
}

// table.rs:313-339
struct pattern_index route_table_build_index(const struct route_table *self, void (*visit)(void *context),
                                             void *visit_context,
                                             void (*record)(void *context, size_t, struct slice_list),
                                             void *record_context) {
    struct patterns patterns = patterns_default();
    struct size_option fallback = {};
    for (size_t i = 0; i < self->routes.count; i++) {
        const struct route_route *route = &self->routes.at[i];
        if (route->notfound) {
            if (!fallback.some)
                fallback = (struct size_option){true, i};
            continue;
        }
        struct index_row row = {&patterns,     i,      route->allowed_values, visit,
                                visit_context, record, record_context};
        struct slice path = location_canonical_cow(route->pattern);
        table_with_segments_unit(path, insert_row_parts, &row);
    }
    patterns_compact(&patterns);
    return (struct pattern_index){patterns, fallback};
}

// Format a named route with encodeURIComponent on each supplied segment. Unknown names, notfound,
// wrong arity, and empty/dot-only parameters report `route-unknown`.
// table.rs:344-368
bool route_table_path(const struct route_table *self, struct slice name, struct slice_list params,
                      struct slice *out, struct path_error *error) {
    for (size_t i = 0; i < self->routes.count; i++) {
        const struct route_route *route = &self->routes.at[i];
        if (!route->notfound && slice_equal(route->name, name))
            return route_table_route_path(route, params, out, error);
    }
    struct slice_list choices = {};
    for (size_t i = 0; i < self->routes.count; i++)
        if (!self->routes.at[i].notfound)
            PUSH(&choices, format("`{}`", self->routes.at[i].name));
    struct slice hint = choices.count ? format("available routes: {}", slice_join(choices, TEXT(", ")))
                                      : TEXT("no routes can be used with path");
    *error = (struct path_error){TEXT("route-unknown"), format("unknown path route `{}`; {}", name, hint)};
    return false;
}

// table.rs:370-415
bool route_table_route_path(const struct route_route *route, struct slice_list params, struct slice *out,
                            struct path_error *error) {
    struct slice_list expected = table_names_in(route->pattern);
    if (expected.count != params.count) {
        struct slice noun = expected.count == 1 ? TEXT("parameter") : TEXT("parameters");
        struct slice names = {};
        if (expected.count) {
            struct slice_list quoted = {};
            EACH (n, expected)
                PUSH(&quoted, format("`{}`", *n));
            names = format(" ({})", slice_join(quoted, TEXT(", ")));
        }
        *error = (struct path_error){TEXT("route-unknown"),
                                     format("`{}` expects {} path {}{}, received {}", route->name,
                                            expected.count, noun, names, params.count)};
        return false;
    }
    struct builder path = {};
    struct slice_list segments = slice_split(route->pattern, TEXT("/"));
    uint32_t next = 0;
    for (uint32_t i = 0; i < segments.count; i++) {
        if (i > 0)
            put_byte(&path, '/');
        struct slice segment = segments.at[i];
        if (!slice_starts(segment, TEXT(":"))) {
            put(&path, segment);
            continue;
        }
        struct slice value = {};
        if (next < params.count)
            value = params.at[next++];
        struct slice encoded = {};
        if (!table_encode_route_segment(value, &encoded, error))
            return false;
        put(&path, encoded);
    }
    *out = built(&path);
    return true;
}
