// contract/types/src/routes_guards.rs
#include "types.h"

static bool guards_template_has_internal_path_interpolation(struct template_part_list parts);
static bool guards_under_external_prefix(struct slice_list prefixes, struct slice path);

// The first attribute named `name`, or null.
static const struct ast_attr *guards_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (attr, attrs)
        if (slice_equal(attr->name, name))
            return attr;
    return nullptr;
}

// routes_guards.rs:9-95
void guards_check_route_guards(const struct ast_file *file, const struct types_scope *scope,
                               const struct types *types, struct sink_sink *sink) {
    if (!file->routes.some || !file->components.count)
        return;
    const struct routes_decl *routes = &file->routes.value;
    const struct ast_component *root = &file->components.at[0];
    struct slice_set root_allowed = {};
    slice_set_add(&root_allowed, routes->slot);
    EACH (s, root->states)
        slice_set_add(&root_allowed, s->name);
    EACH (d, root->derives)
        slice_set_add(&root_allowed, d->name);
    EACH (r, root->resources)
        slice_set_add(&root_allowed, r->name);
    EACH (s, file->shapes)
        slice_set_add(&root_allowed, s->name);
    EACH (e, file->enums)
        slice_set_add(&root_allowed, e->name);
    EACH (row, routes->rows) {
        if (!row->guard.some)
            continue;
        const struct route_guard_decl *guard = &row->guard.value;
        struct slice_syntax_span_pair_option split =
            calls_split_read(file, &types->shapes, &guard->condition);
        if (split.some) {
            sink_sink_push(
                sink, type_error_new(TEXT("type-route-guard-scope"),
                                     format("Route guards run before `{}` is available. "
                                            "Read it in the view or in a `derive` that no route guard uses.",
                                            split.value.first),
                                     split.value.second));
            continue;
        }
        struct slice_set bound = {};
        struct slice_set idents = {};
        routes_collect_expr_idents(&guard->condition, &bound, &idents);
        bool scope_err = false;
        EACH (name, idents) {
            if (!slice_set_has(root_allowed, *name)) {
                PUSH(&sink->errors,
                     type_error_new(TEXT("type-route-guard-scope"),
                                    format("guard on route `{}` references `{}`, which is not a root "
                                           "state, derive, or resource",
                                           row->name, *name),
                                    guard->span));
                scope_err = true;
            }
        }
        if (!scope_err) {
            struct types_ty ty = {};
            struct type_error error = {};
            if (!inference_infer(&guard->condition, scope, &types->shapes, &ty, &error))
                PUSH(&sink->errors, error);
            else if (ty.kind != TYPES_TY_BOOL)
                PUSH(&sink->errors,
                     type_error_new(TEXT("type-route-guard-bool"),
                                    format("guard condition on route `{}` must have type `bool`, got `{}`",
                                           row->name, types_ty_text(&ty)),
                                    guard->span));
        }
        struct slice_list guard_res = routes_guard_root_resources(file, &guard->condition);
        EACH (rname, guard_res) {
            EACH (res, root->resources) {
                if (!slice_equal(res->name, *rname))
                    continue;
                if (res->gate.some || res->each.some || res->pages.some || res->args.count)
                    PUSH(
                        &sink->errors,
                        type_error_new(TEXT("route-guard-resource-shape"),
                                       format("guard on route `{}` reads resource `{}`, which must be an "
                                              "ungated, zero-argument root resource without `for` or `pages`",
                                              row->name, *rname),
                                       guard->span));
                break;
            }
        }
    }
}

// Validate `link window=` and internal `link href=` expressions (`LLP 1212.002` D3).
// routes_guards.rs:98-189
void guards_check_link_attrs(const struct ast_file *file, const struct types_scope *scope,
                             const struct types *types, struct sink_sink *sink) {
    const struct v_next_syntax *vnext = ast_file_vnext(file);
    struct external_paths empty = {};
    const struct external_paths *paths = vnext ? &vnext->external_paths : &empty;
    struct route_table redirects_table = {};
    for (uint32_t i = 0; file->routes.some && i < file->routes.value.redirects.count; i++) {
        struct route_route route = {.name = format("_redirect_{}", i),
                                    .pattern = file->routes.value.redirects.at[i].from_pattern};
        PUSH(&redirects_table.routes, route);
    }
    EACH (comp, file->components)
        EACH (walked, ast_node_walk(comp->view)) {
            const struct ast_node *node = *walked;
            if (node->kind != AST_NODE_ELEMENT || !slice_is(node->element.tag, "link"))
                continue;
            struct ast_attr_list attrs = node->element.attrs;
            bool has_target = guards_attr(attrs, TEXT("target")) != nullptr;
            const struct ast_attr *win = guards_attr(attrs, TEXT("window"));
            if (win) {
                if (!file->routes.some)
                    PUSH(&sink->errors,
                         type_error_new(TEXT("type-link-window"),
                                        TEXT("declare `routes` to use `window=` on `link`"), win->span));
                else if (has_target)
                    PUSH(&sink->errors,
                         type_error_new(TEXT("type-link-window"),
                                        TEXT("`link` cannot combine `target=` and `window=`"), win->span));
                else if (!(win->value.kind == EXPR_STR
                           && slice_in(win->value.str.text, "auto", "reuse", "new")))
                    PUSH(&sink->errors,
                         type_error_new(TEXT("type-link-window"),
                                        TEXT("`window=` on `link` must be \"auto\", \"reuse\", or \"new\""),
                                        win->span));
            }
            if (!types->shapes.routes.some)
                continue;
            const struct ast_attr *href = guards_attr(attrs, TEXT("href"));
            if (!href)
                continue;
            const struct route_table *table = &types->shapes.routes.value;
            if (href->value.kind == EXPR_STR) {
                struct slice url = href->value.str.text;
                if (slice_starts(url, TEXT("/")) && !slice_starts(url, TEXT("//"))
                    && !slice_starts(url, TEXT("/\\"))) {
                    bool matches_route = route_table_matches_pattern(table, url).some;
                    bool matches_redirect = route_table_matches_pattern(&redirects_table, url).some;
                    if (!matches_route && !matches_redirect && !guards_external_link(paths, url))
                        PUSH(&sink->errors, type_error_new(TEXT("type-link-href"),
                                                           format("no route or redirect matches `{}`", url),
                                                           href->value.str.span));
                }
            } else if (href->value.kind == EXPR_TEMPLATE) {
                struct template_part_list parts = href->value.template.parts;
                // An interpolation can extend the prefix itself, as in /docs${suffix}.
                bool external_first = parts.count && parts.at[0].kind == TEMPLATE_PART_TEXT
                                      && guards_under_external_prefix(paths->prefixes, parts.at[0].text)
                                      && !slice_list_has(paths->prefixes, parts.at[0].text);
                if (guards_template_has_internal_path_interpolation(parts) && !external_first) {
                    struct type_error error = {};
                    if (!routes_check_route_location(&href->value, scope, &types->shapes, &error))
                        PUSH(&sink->errors, error);
                }
            }
        }
}

// True when a template starts with an internal path (`/`, excluding `//` and `/\`) and
// interpolates at least one expression before any `?` or `#` (`LLP 1212.002` D3).
// routes_guards.rs:193-211
static bool guards_template_has_internal_path_interpolation(struct template_part_list parts) {
    if (!parts.count || parts.at[0].kind != TEMPLATE_PART_TEXT)
        return false;
    struct slice first = parts.at[0].text;
    if (!slice_starts(first, TEXT("/")) || slice_starts(first, TEXT("//"))
        || slice_starts(first, TEXT("/\\")))
        return false;
    EACH (part, parts) {
        if (part->kind == TEMPLATE_PART_EXPR)
            return true;
        if (slice_contains(part->text, TEXT("?")) || slice_contains(part->text, TEXT("#")))
            return false;
    }
    return false;
}

// routes_guards.rs:214-217
bool guards_under_prefix(struct slice path, struct slice prefix) {
    struct slice tail = {};
    return slice_strip_prefix(path, prefix, &tail) && (tail.length == 0 || tail.at[0] == '/');
}

// The segments of a path as the static web host splits them: none for `/`.
// routes_guards.rs:220-223
struct slice_list guards_segments(struct slice path) {
    struct slice rest = path;
    if (slice_starts(rest, TEXT("/")))
        rest = slice_from(rest, 1);
    if (!rest.length)
        return (struct slice_list){};
    return slice_split(rest, TEXT("/"));
}

// Whether the segment `part` at index `i` fits the claim at the same index: a capture takes a
// claimed value from the closed domain `values`, a literal takes its own decoded text.
static bool guards_segment_fits(struct slice part, struct slice_list claimed, uint32_t i,
                                struct slice_list_option values) {
    bool has_claim = i < claimed.count;
    if (slice_starts(part, TEXT(":"))) {
        if (has_claim)
            return !values.some || slice_list_has(values.value, claimed.at[i]);
        return !values.some || values.value.count > 0;
    }
    struct slice_option literal = url_fragment_id(part);
    if (!literal.some)
        return false;
    if (has_claim)
        return slice_equal(literal.value, claimed.at[i]);
    // No request segment decodes to a dot segment, a separator or NUL.
    if (slice_in(literal.value, ".", ".."))
        return false;
    for (uint32_t b = 0; b < literal.value.length; b++)
        if (literal.value.at[b] == '/' || literal.value.at[b] == '\\' || literal.value.at[b] == '\0')
            return false;
    return true;
}

// Whether the static web host answers a path that an external entry claims,
// for one row of the route table (`web/serve/static-publication.mjs`). A
// redirect without a capture answers its canonical location as spelled. Any
// other row answers each path whose decoded segments fit the segments of its
// canonical location, except a path that ends in an empty segment. `values`
// is the closed domain of a `pages=` capture. A prefix claims every path at
// or under the entry.
// routes_guards.rs:232-260
bool guards_host_serves(struct slice pattern, bool redirect, struct slice_list_option values,
                        struct slice entry, bool prefix) {
    struct slice path = url_canonical(pattern);
    if (redirect && !slice_contains(path, TEXT("/:"))) {
        // The host looks up the path of a request, which holds no query.
        return slice_equal(path, entry)
               || (prefix && !slice_contains(path, TEXT("?")) && guards_under_prefix(path, entry));
    }
    struct slice_list shape = guards_segments(path);
    struct slice_list claimed = guards_segments(entry);
    if (shape.count != claimed.count && !(prefix && shape.count > claimed.count))
        return false;
    struct slice *last = LAST(shape);
    if (last && last->length == 0)
        return false;
    for (uint32_t i = 0; i < shape.count; i++)
        if (!guards_segment_fits(shape.at[i], claimed, i, values))
            return false;
    return true;
}

// The refusal for the first entry that claims a path the static web host
// answers for a row. `document` marks a row published as an `index.html`
// file, which no prefix may cover.
// routes_guards.rs:265-285
struct slice_option guards_external_conflict(const struct external_paths *paths, struct slice pattern,
                                             bool redirect, struct slice_list_option values, bool document) {
    EACH (path, paths->exact)
        if (guards_host_serves(pattern, redirect, values, *path, false))
            return (struct slice_option){
                true,
                format("Remove {} from web_routes.external_exact because it matches {}", *path, pattern)};
    EACH (prefix, paths->prefixes) {
        struct slice file = {};
        bool index_file = slice_strip_suffix(*prefix, TEXT("/index.html"), &file);
        bool covers =
            guards_host_serves(pattern, redirect, values, *prefix, true)
            || (document && index_file && guards_host_serves(pattern, redirect, values, file, false));
        if (covers)
            return (struct slice_option){
                true,
                format("Remove {} from web_routes.external_paths because it covers {}", *prefix, pattern)};
    }
    return (struct slice_option){};
}

// Test the authored spelling before any local URL formatting (LLP 1172.011 E6).
// routes_guards.rs:288-294
bool guards_external_link(const struct external_paths *paths, struct slice href) {
    if (external_paths_is_empty(paths))
        return false;
    uint32_t end = 0;
    while (end < href.length && href.at[end] != '?' && href.at[end] != '#')
        end++;
    struct slice path = slice_to(href, end);
    EACH (entry, paths->exact)
        if (slice_equal(*entry, path))
            return true;
    return guards_under_external_prefix(paths->prefixes, path);
}

// routes_guards.rs:296-302
static bool guards_under_external_prefix(struct slice_list prefixes, struct slice path) {
    bool under = false;
    EACH (prefix, prefixes)
        under |= guards_under_prefix(path, *prefix);
    if (!under)
        return false;
    for (uint32_t i = 0; i < path.length; i++) {
        unsigned char b = path.at[i];
        if (b <= ' ' || b == '\\' || b == '%' || b == 127)
            return false;
    }
    EACH (segment, slice_split(path, TEXT("/")))
        if (slice_in(*segment, ".", ".."))
            return false;
    return true;
}
