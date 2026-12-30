// contract/cli/src/route_pages.rs
#include "driver.h"

enum : size_t { MAX_STATIC_PAGES_TOTAL = 32768 };

struct core_eval_scope pure_assert_scope_as_core_eval_scope(struct pure_assert_scope *self);
static bool route_pages_validate_segment(struct slice raw, struct slice *error);
static struct slice route_pages_substitute_single_param(struct slice pattern, struct slice encoded);
static struct compile_error route_pages_pages_err(struct slice id, struct slice message,
                                                  struct syntax_span span);

// Whether a route pattern has a `:name` segment.
static bool route_pages_has_param(struct slice pattern) {
    struct slice_list segments = slice_split(pattern, TEXT("/"));
    EACH (seg, segments) {
        if (slice_starts(*seg, TEXT(":")))
            return true;
    }
    return false;
}

// The `{:?}` text of a string.
static struct slice route_pages_quoted(struct slice text) {
    struct builder b = {};
    put_text_debug(&b, text);
    return built(&b);
}

static bool route_pages_run(struct core_eval_step_list steps, struct pure_assert_scope *scope,
                            struct plan_value *out, struct trap *error) {
    struct core_eval_scope core = pure_assert_scope_as_core_eval_scope(scope);
    return core_eval_run(steps, scope->plan, &core, out, error);
}

// route_pages.rs:24-235
bool route_pages_eval_route_pages(const struct types_checked *checked,
                                  struct slice_slice_list_map_option *out, struct compile_error_list *error) {
    struct plan_route_pages_item_list_pair_option compiled = {};
    struct lower_error_list lower_errors = {};
    if (!asserts_compile_route_pages_plan(checked, &compiled, &lower_errors)) {
        struct compile_error_list errors = {};
        EACH (lower, lower_errors)
            PUSH(&errors, compile_error_from_lower_error(*lower));
        *error = errors;
        return false;
    }
    if (!compiled.some) {
        *out = (struct slice_slice_list_map_option){};
        return true;
    }

    const struct ast_file *file = checked->file;
    if (!file->routes.some) {
        *out = (struct slice_slice_list_map_option){};
        return true;
    }
    const struct routes_decl *routes = &file->routes.value;
    const struct plan *plan = &compiled.value.first;
    struct route_pages_item_list items = compiled.value.second;

    // Canonical NFD-folded literal route output paths and literal redirect patterns, for the
    // collision checks (`LLP 1235` D1/D2).
    struct slice_slice_map literal_paths = {};
    EACH (row, routes->rows) {
        if (row->notfound || route_pages_has_param(row->pattern))
            continue;
        struct slice canon = url_canonical(row->pattern);
        slice_slice_map_put(&literal_paths, route_pages_folded(canon), row->name);
    }
    struct slice_set literal_redirects = {};
    EACH (rd, routes->redirects) {
        if (route_pages_has_param(rd->from_pattern))
            continue;
        struct slice canon = url_canonical(rd->from_pattern);
        slice_set_add(&literal_redirects, route_pages_folded(canon));
    }

    struct slice_slice_list_map found = {};
    struct compile_error_list errors = {};
    size_t total_pages = 0;
    struct slice_slice_map page_owners = {};
    EACH (item, items) {
        struct core_eval_step_list steps = {};
        struct slice lower_error = {};
        if (!steps_lower(plan_code_at(plan, item->code), &steps, &lower_error)) {
            PUSH(&errors, route_pages_pages_err(TEXT("route-pages-eval"),
                                                format("failed to decode `pages=` bytecode on route `{}`: {}",
                                                       item->route_name, lower_error),
                                                item->span));
            continue;
        }
        struct pure_assert_scope scope = pure_assert_scope_new(plan);
        struct plan_value value = {};
        struct trap trap = {};
        if (!route_pages_run(steps, &scope, &value, &trap)) {
            struct builder trap_text = {};
            trap_debug(&trap_text, &trap);
            PUSH(&errors, route_pages_pages_err(
                              TEXT("route-pages-eval"),
                              format("`pages=` on route `{}` trapped during compile-time evaluation: {}",
                                     item->route_name, built(&trap_text)),
                              item->span));
            continue;
        }
        if (value.kind != PLAN_VALUE_LIST) {
            PUSH(&errors,
                 route_pages_pages_err(
                     TEXT("type-route-pages"),
                     format("`pages=` on route `{}` must evaluate to a list of strings", item->route_name),
                     item->span));
            continue;
        }
        struct plan_value_list list = value.list;
        size_t previous = total_pages;
        total_pages = total_pages > SIZE_MAX - list.count ? SIZE_MAX : total_pages + list.count;
        if (previous <= MAX_STATIC_PAGES_TOTAL && total_pages > MAX_STATIC_PAGES_TOTAL) {
            PUSH(&errors,
                 route_pages_pages_err(
                     TEXT("route-pages-limit"),
                     format("`pages=` on route `{}` brings the app total to {} pages. Reduce the combined "
                            "`pages=` lists to {} entries or fewer",
                            item->route_name, total_pages, MAX_STATIC_PAGES_TOTAL),
                     item->span));
        }
        if (total_pages > MAX_STATIC_PAGES_TOTAL) {
            // Keep checking the single lists without retaining more than one list of paths.
            page_owners = (struct slice_slice_map){};
            if (list.count > MAX_STATIC_PAGES_TOTAL)
                continue;
        }

        const struct route_decl *row = nullptr;
        EACH (r, routes->rows) {
            if (slice_equal(r->name, item->route_name)) {
                row = r;
                break;
            }
        }
        const struct route_param_kind_ast *param_kind = nullptr;
        if (row && row->path_params.count)
            param_kind = &row->path_params.at[0].kind;
        struct slice_list slugs = {};

        for (uint32_t idx = 0; idx < list.count; idx++) {
            const struct plan_value *elem = &list.at[idx];
            if (elem->kind != PLAN_VALUE_STR) {
                PUSH(&errors, route_pages_pages_err(
                                  TEXT("type-route-pages"),
                                  format("`pages=` on route `{}` produced a non-string value at index {}",
                                         item->route_name, idx),
                                  item->span));
                continue;
            }
            struct slice raw = elem->str;
            struct slice segment_error = {};
            if (!route_pages_validate_segment(raw, &segment_error)) {
                PUSH(&errors,
                     route_pages_pages_err(TEXT("route-pages-invalid-segment"),
                                           format("`pages=` on route `{}` item {} ({}): {}", item->route_name,
                                                  idx, route_pages_quoted(raw), segment_error),
                                           item->span));
                continue;
            }
            if (param_kind) {
                struct slice typed_error = {};
                if (!pages_validate_typed_param(raw, param_kind, file, &typed_error)) {
                    PUSH(&errors, route_pages_pages_err(TEXT("route-pages-param-type"),
                                                        format("`pages=` on route `{}` item {} ({}): {}",
                                                               item->route_name, idx, route_pages_quoted(raw),
                                                               typed_error),
                                                        item->span));
                    continue;
                }
            }
            struct slice encoded = {};
            struct path_error encode_error = {};
            if (!table_encode_route_segment(raw, &encoded, &encode_error)) {
                PUSH(&errors, route_pages_pages_err(
                                  TEXT("route-pages-invalid-segment"),
                                  format("`pages=` on route `{}` item {} ({}) is not a valid URL segment",
                                         item->route_name, idx, route_pages_quoted(raw)),
                                  item->span));
                continue;
            }
            struct slice concrete_url = route_pages_substitute_single_param(item->pattern, encoded);
            struct slice canon_url = url_canonical(concrete_url);
            struct slice folded_url = route_pages_folded(canon_url);
            struct slice *other_route = slice_slice_map_get(literal_paths, folded_url);
            if (other_route) {
                PUSH(
                    &errors,
                    route_pages_pages_err(
                        TEXT("route-pages-collision"),
                        format("`pages=` on route `{}` produces `{}`, which collides with literal route `{}`",
                               item->route_name, canon_url, *other_route),
                        item->span));
                continue;
            }
            if (slice_set_has(literal_redirects, folded_url)) {
                PUSH(&errors,
                     route_pages_pages_err(
                         TEXT("route-pages-collision"),
                         format("`pages=` on route `{}` produces `{}`, which collides with a declared "
                                "`redirect`",
                                item->route_name, canon_url),
                         item->span));
                continue;
            }
            struct slice *owner = slice_slice_map_get(page_owners, folded_url);
            if (owner) {
                if (slice_equal(*owner, item->route_name)) {
                    PUSH(&errors,
                         route_pages_pages_err(
                             TEXT("route-pages-duplicate"),
                             format("`pages=` on route `{}` contains duplicate or case-colliding segment "
                                    "{} (`{}`)",
                                    *owner, route_pages_quoted(raw), canon_url),
                             item->span));
                } else {
                    PUSH(&errors,
                         route_pages_pages_err(
                             TEXT("route-pages-collision"),
                             format("`pages=` on route `{}` produces `{}`, which collides with a page of "
                                    "route `{}`",
                                    item->route_name, canon_url, *owner),
                             item->span));
                }
                continue;
            }
            slice_slice_map_put(&page_owners, folded_url, item->route_name);
            PUSH(&slugs, raw);
        }
        if (errors.count == 0)
            slice_slice_list_map_put(&found, item->route_name, slugs);
    }

    if (errors.count != 0) {
        *error = errors;
        return false;
    }
    struct route_table table = routes_table(routes);
    EACH (route, table.routes) {
        struct slice_list *allowed = slice_slice_list_map_get(found, route->name);
        route->allowed_values = allowed ? (struct slice_list_option){true, slice_list_clone(*allowed)}
                                        : (struct slice_list_option){};
    }
    struct type_error check_error = {};
    if (!routes_check_table(file, &table, &check_error)) {
        struct compile_error_list list = {};
        PUSH(&list, compile_error_from_type_error(check_error));
        *error = list;
        return false;
    }
    *out = (struct slice_slice_list_map_option){true, found};
    return true;
}

// route_pages.rs:239-260
static bool route_pages_validate_segment(struct slice raw, struct slice *error) {
    if (raw.length == 0) {
        *error = TEXT("path segment cannot be empty");
        return false;
    }
    if (slice_in(raw, ".", "..")) {
        *error = TEXT("path segment cannot be `.` or `..`");
        return false;
    }
    for (uint32_t i = 0; i < raw.length; i++) {
        uint8_t byte = (uint8_t)raw.at[i];
        if (byte == '/' || byte == '\\' || byte == '?' || byte == '#' || byte == '\0') {
            *error = TEXT("path segment cannot contain `/`, `\\`, `?`, `#`, or NUL");
            return false;
        }
    }
    for (uint32_t i = 0; i < raw.length; i++) {
        uint8_t byte = (uint8_t)raw.at[i];
        if (byte < 0x20 || byte == 0x7f) {
            *error = TEXT("path segment cannot contain ASCII control characters");
            return false;
        }
    }
    // Also reject percent-encoded dot-segments that WHATWG URL normalization collapses.
    if (slice_in(slice_ascii_lower(raw), "%2e", ".%2e", "%2e.", "%2e%2e")) {
        *error = TEXT("path segment cannot be a dot segment");
        return false;
    }
    return true;
}

// route_pages.rs:262-268
static struct slice route_pages_substitute_single_param(struct slice pattern, struct slice encoded) {
    struct slice_list segments = slice_split(pattern, TEXT("/"));
    EACH (seg, segments) {
        if (slice_starts(*seg, TEXT(":")))
            *seg = encoded;
    }
    return slice_join(segments, TEXT("/"));
}

// route_pages.rs:271-276
struct slice route_pages_folded(struct slice name) {
    return text_caseless(name);
}

// route_pages.rs:278-287
static struct compile_error route_pages_pages_err(struct slice id, struct slice message,
                                                  struct syntax_span span) {
    return (struct compile_error){.pass = TEXT("routes"), .id = id, .message = message, .span = span};
}
