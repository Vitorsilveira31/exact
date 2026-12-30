// route/src/table.rs
#include "route.h"

enum { SEEN_INLINE = 16 };

struct launch_match {
    const struct launch_index *index;
    void (*visit)(void *context);
    void *visit_context;
};

struct launch_build {
    const struct route_params *params;
    struct u32_list binding_offsets;
    struct u32_u32_pair_list bindings;
};

static struct size_option route_table_root_for(const struct route_table *self, size_t index,
                                               struct size_list roots);
static struct u32_u32_pair_list launch_index_route_bindings(const struct launch_index *self, size_t route);
static bool table_is_dot_segment(struct slice segment);
static struct slice_list table_segments(struct slice path);
static struct slice table_before_query(struct slice url);
static bool table_size_has(struct size_list list, size_t item);
static void table_visit_nothing(void *context);
static void table_resize_offsets(struct u32_list *list, size_t n, uint32_t value);
static void launch_index_record(void *context, size_t i, struct slice_list parts);
static struct size_route_params_pair_option launch_index_match_segments(void *context,
                                                                        struct slice_list parts);
static int launch_name_order(const void *a, const void *b);

// table.rs:420-422
struct route_destination_list route_table_chain(const struct route_table *self, struct slice location) {
    return route_table_chain_with(self, location, nullptr, table_visit_nothing, nullptr);
}

// table.rs:424-554
struct route_destination_list route_table_chain_with(const struct route_table *self, struct slice location,
                                                     const struct launch_index *launch,
                                                     void (*visit)(void *context), void *context) {
    struct slice url = url_canonical(location);
    struct size_route_params_pair_option matched =
        launch ? launch_index_match_index(launch, url, true, visit, context)
               : route_table_match_index_with(self, url, visit, context);
    if (!matched.some)
        return (struct route_destination_list){};
    size_t index = matched.value.first;
    struct route_params params = matched.value.second;
    struct size_list owned_roots = {};
    if (!launch)
        owned_roots = route_table_roots(self);
    struct size_list roots = launch ? launch->roots : owned_roots;
    // Honor E5 visible context (`_context=<tab_url>`) when it matches a declared tab root,
    // seating the chain in that context tab instead of the route's default tab (LLP 1172.007 E5).
    if (!self->routes.at[index].notfound && !self->routes.at[index].tab) {
        struct slice ctx_raw = url_search_param_url(url, TEXT("_context"));
        if (ctx_raw.length) {
            struct slice ctx_url = url_canonical(ctx_raw);
            struct size_route_params_pair_option ctx_matched =
                launch ? launch_index_match_index(launch, ctx_url, true, visit, context)
                       : route_table_match_index_with(self, ctx_url, visit, context);
            if (ctx_matched.some) {
                size_t ctx_idx = ctx_matched.value.first;
                struct route_params ctx_params = ctx_matched.value.second;
                if (self->routes.at[ctx_idx].tab && table_size_has(roots, ctx_idx)) {
                    struct slice tab = self->routes.at[ctx_idx].name;
                    struct route_destination_list out = {};
                    PUSH(&out, ((struct route_destination){self->routes.at[ctx_idx].name, ctx_url, tab,
                                                           ctx_params}));
                    PUSH(&out, ((struct route_destination){self->routes.at[index].name, url, tab, params}));
                    return out;
                }
            }
        }
    }
    struct size_option root_found = route_table_root_for(self, index, roots);
    if (!root_found.some)
        return (struct route_destination_list){};
    size_t root = root_found.value;
    struct slice tab = self->routes.at[root].name;
    struct size_list indices = {};
    PUSH(&indices, index);
    if (!self->routes.at[index].notfound) {
        struct size_option parent = self->routes.at[index].parent;
        while (indices.at[indices.count - 1] != root) {
            if (!parent.some)
                break;
            size_t p = parent.value;
            if (table_size_has(indices, p) || p >= self->routes.count)
                return (struct route_destination_list){};
            PUSH(&indices, p);
            parent = self->routes.at[p].parent;
        }
    }
    if (!table_size_has(indices, root))
        PUSH(&indices, root);
    struct route_destination_list out = {};
    for (uint32_t k = indices.count - 1; k > 0; k--) {
        size_t i = indices.at[k];
        const struct route_route *route = &self->routes.at[i];
        struct slice_list names = table_names_in(route->pattern);
        struct slice_list values = {};
        EACH (name, names) {
            struct slice_option found = route_params_get(&params, *name);
            PUSH(&values, found.some ? found.value : (struct slice){});
        }
        struct slice path;
        struct path_error path_error;
        bool formatted = launch ? route_table_route_path(route, values, &path, &path_error)
                                : route_table_path(self, route->name, values, &path, &path_error);
        if (!formatted)
            continue;
        path = url_canonical(path);
        // A more specific route can own a synthesized parent's URL.
        if (slice_find(route->pattern, TEXT(":"), 0) != NONE) {
            struct size_option owner = {};
            if (launch) {
                owner = pattern_index_lookup_path(&launch->patterns, path, visit, context);
            } else {
                struct size_route_params_pair_option found =
                    route_table_match_pattern_index(self, path, visit, context);
                if (found.some)
                    owner = (struct size_option){true, found.value.first};
            }
            if (!owner.some || owner.value != i)
                continue;
        }
        struct route_params own =
            launch ? route_params_clone(&launch->params) : route_table_empty_params(self);
        if (launch) {
            struct u32_u32_pair_list bindings = launch_index_route_bindings(launch, i);
            EACH (binding, bindings) {
                struct slice value = params.value.at[binding->second].second;
                if (value.length)
                    route_params_set_at(&own, binding->second, value);
            }
        } else {
            struct slice_list captures = route_route_captures(route);
            EACH (name, captures) {
                struct slice_option value = route_params_get(&params, *name);
                if (value.some)
                    route_params_set_existing(&own, *name, value.value);
            }
        }
        PUSH(&out, ((struct route_destination){route->name, path, tab, own}));
    }
    PUSH(&out, ((struct route_destination){self->routes.at[index].name, url, tab, params}));
    return out;
}

// table.rs:556-561
struct route_params route_table_empty_params(const struct route_table *self) {
    struct route_params params = route_params_new();
    struct slice_list names = route_table_param_names(self);
    EACH (name, names)
        route_params_insert(&params, *name, (struct slice){});
    return params;
}

// table.rs:564-569
struct slice_list route_table_tab_names(const struct route_table *self) {
    struct slice_list names = {};
    struct size_list roots = route_table_roots(self);
    EACH (i, roots)
        PUSH(&names, self->routes.at[*i].name);
    return names;
}

// table.rs:571-584
struct size_list route_table_roots(const struct route_table *self) {
    struct size_list roots = {};
    for (size_t i = 0; i < self->routes.count; i++)
        if (self->routes.at[i].tab)
            PUSH(&roots, i);
    if (!roots.count && self->routes.count)
        PUSH(&roots, 0);
    return roots;
}

// table.rs:586-600
static struct size_option route_table_root_for(const struct route_table *self, size_t index,
                                               struct size_list roots) {
    if (index >= self->routes.count)
        return (struct size_option){};
    if (!self->routes.at[index].notfound) {
        struct size_option current = {true, index};
        for (size_t n = 0; n < self->routes.count; n++) {
            if (!current.some)
                break;
            size_t i = current.value;
            if (i >= self->routes.count)
                return (struct size_option){};
            if (self->routes.at[i].tab || (roots.count && roots.at[0] == i))
                return (struct size_option){true, i};
            current = self->routes.at[i].parent;
        }
    }
    if (roots.count)
        return (struct size_option){true, roots.at[0]};
    return (struct size_option){};
}

// table.rs:603-610
struct route_params table_bind(struct route_params params, struct slice_list pattern,
                               struct slice_list parts) {
    for (uint32_t i = 0; i < pattern.count && i < parts.count; i++) {
        if (slice_starts(pattern.at[i], TEXT(":")))
            route_params_set_existing(&params, slice_from(pattern.at[i], 1),
                                      url_decode_url(parts.at[i], false));
    }
    return params;
}

// table.rs:624-658
struct launch_index launch_index_new(const struct route_table *table, void (*visit)(void *context),
                                     void *context) {
    struct route_params params = route_table_empty_params(table);
    struct launch_build build = {.params = &params};
    struct pattern_index patterns =
        route_table_build_index(table, visit, context, launch_index_record, &build);
    table_resize_offsets(&build.binding_offsets, table->routes.count + 1, build.bindings.count);
    struct size_list roots = route_table_roots(table);
    struct slice_list root_urls = {};
    EACH (r, roots)
        PUSH(&root_urls, url_canonical(table->routes.at[*r].pattern));
    struct slice_u32_pair_list names = {};
    for (uint32_t i = 0; i < table->routes.count; i++) {
        visit(context);
        PUSH(&names, ((struct slice_u32_pair){table->routes.at[i].name, i}));
    }
    SORT(&names, launch_name_order);
    return (struct launch_index){patterns,      names, roots, root_urls, params, build.binding_offsets,
                                 build.bindings};
}

// table.rs:660-664
static struct u32_u32_pair_list launch_index_route_bindings(const struct launch_index *self, size_t route) {
    uint32_t start = self->binding_offsets.at[route];
    uint32_t end = self->binding_offsets.at[route + 1];
    return SUBLIST(self->bindings, start, end);
}

// table.rs:666-691
struct size_route_params_pair_option launch_index_match_index(const struct launch_index *self,
                                                              struct slice url, bool fallback,
                                                              void (*visit)(void *context), void *context) {
    struct slice path = table_before_query(url);
    if (slice_is(path, "/") || !slice_ends(path, TEXT("/"))) {
        struct launch_match match = {self, visit, context};
        struct size_route_params_pair_option matched =
            table_with_segments_size_route_params_pair_option(path, launch_index_match_segments, &match);
        if (matched.some)
            return matched;
    }
    if (fallback) {
        struct size_option row = pattern_index_fallback(&self->patterns);
        if (row.some)
            return (struct size_route_params_pair_option){true,
                                                          {row.value, route_params_clone(&self->params)}};
    }
    return (struct size_route_params_pair_option){};
}

// table.rs:693-696
struct size_option launch_index_match_pattern_index_only(const struct launch_index *self, struct slice url,
                                                         void (*visit)(void *context), void *context) {
    return pattern_index_lookup_path(&self->patterns, table_before_query(url), visit, context);
}

// table.rs:698-703
struct size_option launch_index_named(const struct launch_index *self, struct slice name) {
    size_t low = 0, high = self->names.count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        int order = slice_compare(self->names.at[mid].first, name);
        if (order == 0)
            return (struct size_option){true, self->names.at[mid].second};
        if (order < 0)
            low = mid + 1;
        else
            high = mid;
    }
    return (struct size_option){};
}

// table.rs:706-727
bool table_with_segments_bool(struct slice path, bool (*f)(void *context, struct slice_list), void *context) {
    return f(context, table_segments(path));
}

// table.rs:706-727
struct route_params table_with_segments_route_params(
    struct slice path, struct route_params (*f)(void *context, struct slice_list), void *context) {
    return f(context, table_segments(path));
}

// table.rs:706-727
struct size_option table_with_segments_size_option(struct slice path,
                                                   struct size_option (*f)(void *context, struct slice_list),
                                                   void *context) {
    return f(context, table_segments(path));
}

// table.rs:706-727
struct size_route_params_pair_option table_with_segments_size_route_params_pair_option(
    struct slice path, struct size_route_params_pair_option (*f)(void *context, struct slice_list),
    void *context) {
    return f(context, table_segments(path));
}

// table.rs:706-727
void table_with_segments_unit(struct slice path, void (*f)(void *context, struct slice_list), void *context) {
    f(context, table_segments(path));
}

// table.rs:729-733
struct slice_list table_pattern_params(struct slice pattern) {
    struct slice_list names = {};
    struct slice_list segments = slice_split(pattern, TEXT("/"));
    EACH (segment, segments)
        if (slice_starts(*segment, TEXT(":")))
            PUSH(&names, slice_from(*segment, 1));
    return names;
}

// table.rs:735-737
bool table_pattern_has_param(struct slice pattern, struct slice wanted) {
    struct slice_list names = table_pattern_params(pattern);
    EACH (name, names)
        if (slice_equal(*name, wanted))
            return true;
    return false;
}

// table.rs:739-741
struct slice_list table_names_in(struct slice pattern) {
    return table_pattern_params(pattern);
}

// table.rs:752-763
bool table_seen_size_insert(struct table_seen_size *self, size_t item) {
    for (size_t i = 0; i < self->len; i++)
        if (self->inline_.at[i] == item)
            return false;
    EACH (x, self->rest)
        if (*x == item)
            return false;
    if (self->len < SEEN_INLINE)
        self->inline_.at[self->len++] = item;
    else
        PUSH(&self->rest, item);
    return true;
}

// table.rs:752-763
bool table_seen_slice_insert(struct table_seen_slice *self, struct slice item) {
    for (size_t i = 0; i < self->len; i++)
        if (slice_equal(self->inline_.at[i], item))
            return false;
    EACH (x, self->rest)
        if (slice_equal(*x, item))
            return false;
    if (self->len < SEEN_INLINE)
        self->inline_.at[self->len++] = item;
    else
        PUSH(&self->rest, item);
    return true;
}

// table.rs:766-774
static bool table_is_dot_segment(struct slice segment) {
    bool length_ok = segment.length == 1 || segment.length == 2 || segment.length == 3 || segment.length == 4
                     || segment.length == 6;
    return length_ok
           && (slice_is(segment, ".") || slice_is(segment, "..")
               || slice_equal_ignore_case(segment, TEXT("%2e"))
               || slice_equal_ignore_case(segment, TEXT(".%2e"))
               || slice_equal_ignore_case(segment, TEXT("%2e."))
               || slice_equal_ignore_case(segment, TEXT("%2e%2e")));
}

// table.rs:776-808
bool table_valid_pattern(struct slice pattern) {
    uint32_t last = slice_last(pattern);
    if (!slice_starts(pattern, TEXT("/")) || slice_starts(pattern, TEXT("//"))
        || (last != NONE && last <= ' '))
        return false;
    if (slice_is(pattern, "/"))
        return true;
    struct table_seen_slice names = {};
    struct slice_list segments = slice_split(slice_from(pattern, 1), TEXT("/"));
    EACH (segment, segments) {
        if (slice_starts(*segment, TEXT(":"))) {
            // The whole segment is a name, not URLPattern's name + suffix.
            struct slice name = slice_from(*segment, 1);
            bool valid_id =
                name.length && (is_ascii_letter(name.at[0]) || name.at[0] == '_' || name.at[0] == '$');
            for (uint32_t i = 1; valid_id && i < name.length; i++)
                valid_id = is_ascii_alphanumeric(name.at[i]) || name.at[i] == '_' || name.at[i] == '$';
            if (!valid_id || !table_seen_slice_insert(&names, name))
                return false;
        } else {
            // Non-ASCII bytes never match these ASCII tests, so bytes give the same answer as characters.
            bool plain = segment->length > 0 && !table_is_dot_segment(*segment);
            for (uint32_t i = 0; plain && i < segment->length; i++) {
                uint8_t c = segment->at[i];
                plain = c >= ' '
                        && !(c == ':' || c == '?' || c == '#' || c == '*' || c == '(' || c == ')' || c == '{'
                             || c == '}' || c == '+' || c == '\\');
            }
            if (!plain)
                return false;
        }
    }
    return true;
}

// The segments of a path as `with_segments` gives them: `split('/')` of the path without its leading slash.
static struct slice_list table_segments(struct slice path) {
    if (slice_is(path, "/"))
        return (struct slice_list){};
    struct slice body = path;
    slice_strip_prefix(path, TEXT("/"), &body);
    return slice_split(body, TEXT("/"));
}

static struct slice table_before_query(struct slice url) {
    struct slice before = url;
    slice_split_once(url, TEXT("?"), &before, nullptr);
    return before;
}

static bool table_size_has(struct size_list list, size_t item) {
    EACH (x, list)
        if (*x == item)
            return true;
    return false;
}

static void table_visit_nothing(void *context) {
    (void)context;
}

static void table_resize_offsets(struct u32_list *list, size_t n, uint32_t value) {
    if (list->count > n)
        list->count = (uint32_t)n;
    while (list->count < n)
        PUSH(list, value);
}

static void launch_index_record(void *context, size_t i, struct slice_list parts) {
    struct launch_build *build = context;
    table_resize_offsets(&build->binding_offsets, i + 1, build->bindings.count);
    for (uint32_t segment = 0; segment < parts.count; segment++) {
        if (!slice_starts(parts.at[segment], TEXT(":")))
            continue;
        struct size_option slot = route_params_index_of(build->params, slice_from(parts.at[segment], 1));
        if (!slot.some)
            UNREACHABLE("checked parameter name");
        PUSH(&build->bindings, ((struct u32_u32_pair){segment, (uint32_t)slot.value}));
    }
}

static struct size_route_params_pair_option launch_index_match_segments(void *context,
                                                                        struct slice_list parts) {
    struct launch_match *match = context;
    struct size_option row =
        patterns_first(&match->index->patterns.patterns, parts, match->visit, match->visit_context);
    if (!row.some)
        return (struct size_route_params_pair_option){};
    struct route_params params = route_params_clone(&match->index->params);
    struct u32_u32_pair_list bindings = launch_index_route_bindings(match->index, row.value);
    EACH (binding, bindings)
        route_params_set_at(&params, binding->second, url_decode_url(parts.at[binding->first], false));
    return (struct size_route_params_pair_option){true, {row.value, params}};
}

static int launch_name_order(const void *a, const void *b) {
    const struct slice_u32_pair *x = a, *y = b;
    return slice_compare(x->first, y->first);
}
