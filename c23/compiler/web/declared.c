// web/src/head.rs and output.rs
#include "declared.h"
#include "regions.h"
#include "route-slide.h"
#include "routes.h"
#include "../location/location.h"

static bool numbered_query(const struct plan *plan, struct slice name) {
    EACH (param, plan->route_params)
        if (slice_equal(plan_str(plan, param->name), name))
            return false;
    EACH (param, plan->query_params)
        if (slice_equal(plan_str(plan, param->name), name))
            return true;
    return false;
}

static bool route_options(struct web_projection *context, struct json options, struct slice *error) {
    const struct plan *plan = context->plan;
    context->client_shell = json_equal(json_member(&options, TEXT("client_shell")), json_bool(true));
    if (context->client_shell && !plan->router.some) {
        *error = TEXT("web_routes.client_shell requires a router at /");
        return false;
    }
    context->preserve_query_order =
        json_equal(json_member(&options, TEXT("preserve_query_order")), json_bool(true));
    context->reserve_literals |= !plan->route_params.count && !plan->redirects.count
        && json_equal(json_member(&options, TEXT("reserved_literals")), json_bool(true));
    struct json names = json_member(&options, TEXT("numbered_queries"));
    if (names.kind == JSON_ARRAY) {
        EACH (name, names.array) {
            if (name->kind != JSON_STRING || !numbered_query(plan, name->string)) {
                *error = format("Unknown or scoped numbered query {}", json_print(*name));
                return false;
            }
            PUSH(&context->numbered_queries, name->string);
        }
    }
    return true;
}

bool web_declarations(struct web_projection *context, struct web_entries *entries, struct slice *error) {
    const struct json *manifest = &context->manifest->json;
    TRY(web_check_declared_paths(context->plan, manifest, error));
    const struct json *routes = json_get(manifest, TEXT("web_routes"));
    if (routes && routes->kind != JSON_OBJECT) {
        *error = TEXT("web_routes needs an object");
        return false;
    }
    bool shared;
    struct model_refusal refusal;
    if (context->plan->router.some && core_route_check_open_patterns(context->plan, &shared, &refusal) && shared) {
        struct slice_option reason = web_routes_shared_urls_refusal(context->plan);
        if (reason.some) {
            *error = reason.value;
            return false;
        }
        context->reserve_literals = true;
    }
    TRY(web_routes_separate_routes(manifest, context->plan, &context->separate, error));
    if (routes) {
        TRY(route_options(context, *routes, error));
        TRY(web_slide_admit(context, error));
        EACH (option, routes->object) {
            if (!slice_in(option->key, "external_paths", "external_exact", "separate", "client_shell",
                          "reserved_literals", "preserve_query_order", "numbered_queries", "transition")) {
                *error = format("Use the full web publisher for web_routes.{}", option->key);
                return false;
            }
        }
    }
    TRY(web_routes_external_paths(manifest, &context->external, error));
    const struct json *limit = json_get(manifest, TEXT("web_closure_limit"));
    entries->limit = 512;
    if (limit && (!json_is_u64(limit, &entries->limit) || !entries->limit || entries->limit > 4096)) {
        *error = TEXT("Set web_closure_limit to an integer between 1 and 4096");
        return false;
    }
    EACH (node, context->plan->nodes)
        if (node->node_type == GENERATED_NODE_TYPE_HEAD)
            context->cold_heads = context->plan->router.some;
    return true;
}

static bool in_budget(const struct web_entries *entries, struct slice *error) {
    if (entries->concrete <= entries->limit)
        return true;
    *error = format("Cold document URL closure exceeds {} URLs", entries->limit);
    return false;
}

bool web_entries_begin(struct web_projection *context, struct web_entries *entries,
                       struct slice_slice_pair_list pages, struct slice *error) {
    struct slice_set enumerated = {};
    entries->path_heads = context->cold_heads && web_query_independent_heads(context);
    if (context->launch.first.tables) {
        EACH (route, context->launch.first.tables->table.table.routes) {
            if (!route->allowed_values.some)
                continue;
            struct slice_slice_pair_list urls = {};
            TRY(web_static_pages(route, &urls, error));
            EACH (page, urls)
                slice_set_add(&enumerated, page->first);
        }
    }
    entries->enumerated = (struct slice_list){enumerated.at, enumerated.count, enumerated.room};
    EACH (page, pages) {
        slice_set_add(&entries->known, page->first);
        if (!slice_is(page->second, "404.html")) {
            slice_set_add(&context->paths, page->first);
            if (!slice_set_has(context->shells, page->second) && !slice_set_has(enumerated, page->first))
                entries->concrete++;
        }
    }
    return !context->cold_heads || in_budget(entries, error);
}

static bool add_url(struct web_projection *context, struct web_entries *entries,
                    struct slice_slice_pair_list *pages, struct slice url, bool explicit_url,
                    struct slice *error) {
    TRY(web_document_path(url, error));
    uint32_t end = min_u32(slice_find(url, TEXT("?"), 0), slice_find(url, TEXT("#"), 0));
    for (uint32_t i = 0; i + 2 < min_u32(end, url.length); i++) {
        if (url.at[i] == '%' && slice_in(slice_range(url, i, i + 3), "%00", "%2F", "%2f", "%5C", "%5c")) {
            *error = format("A path segment cannot contain a separator or NUL in {}", url);
            return false;
        }
    }
    if (explicit_url) {
        struct slice canonical = url_canonical(url);
        if (context->launch.first.tables)
            TRY(core_route_routes_canonical_url(&context->launch.first, url, &canonical, error));
        if (!slice_equal(url, canonical) || !slice_starts(url, TEXT("/"))) {
            *error = format("Noncanonical web entry {}", url);
            return false;
        }
    }
    if (!slice_set_add(&entries->known, url))
        return true;
    entries->concrete++;
    TRY(in_budget(entries, error));
    struct slice file = format("head/{}.html", pages->count);
    PUSH(pages, {url, file});
    slice_set_add(&context->paths, url);
    bool head_path = !explicit_url && entries->path_heads && !slice_contains(url, TEXT("?"));
    struct json row = OBJECT({TEXT("url"), json_text(url)}, {TEXT("document"), json_text(file)},
                             {TEXT("head_path"), json_bool(head_path)});
    PUSH(&entries->rows, row);
    return true;
}

bool web_entries_expand(struct web_projection *context, struct web_entries *entries,
                        struct slice_slice_pair_list *pages, bool last, struct slice *error) {
    if (entries->explicit_added || context->snapshot)
        return true;
    size_t count = pages->count;
    EACH (target, context->cold_targets)
        TRY(add_url(context, entries, pages, *target, false, error));
    context->cold_targets = (struct slice_set){};
    if (!last || count != pages->count)
        return true;
    entries->explicit_added = true;
    const struct json *urls = json_get(&context->manifest->json, TEXT("web_entries"));
    if (!urls)
        return true;
    if (urls->kind != JSON_ARRAY) {
        *error = TEXT("web_entries needs an array of URLs");
        return false;
    }
    EACH (entry, urls->array) {
        if (entry->kind != JSON_STRING) {
            *error = TEXT("web_entries needs URL strings");
            return false;
        }
        TRY(add_url(context, entries, pages, entry->string, true, error));
    }
    return true;
}

// Match the concrete path before the pattern that hydrates an unlisted query.
static bool query_documents(struct web_projection *context, const struct web_entries *entries,
                            struct slice_slice_pair_list *pages, struct json_list *rows, struct slice *error) {
    const struct plan *plan = context->plan;
    if (!entries->query_shells.count || !plan->query_params.count)
        return true;
    struct slice_slice_map *files = &context->assets.files;
    struct json_list exact = {};
    EACH (row, *rows) {
        struct json *pattern = json_get(row, TEXT("pattern"));
        if (!pattern || json_get(row, TEXT("redirect")) || !slice_set_has(entries->query_shells, pattern->string))
            continue;
        struct slice url = pattern->string;
        struct size_option route = checked_table_matches_pattern_index(&context->launch.first.tables->table, url);
        if (!route.some || plan->routes.at[route.value].render != RENDER_POLICY_REQUEST)
            continue;
        struct slice shell = format("routes/{}.html", route.value);
        struct slice file = json_member(row, TEXT("document")).string;
        struct slice *body = slice_slice_map_get(*files, file);
        if (!body || slice_slice_map_has(*files, shell)) {
            *error = format("Cannot publish the query shell for {}", url);
            return false;
        }
        struct slice sample = format("{}?{}=__exact_unpublished", url, plan_str(plan, plan->query_params.at[0].name));
        slice_slice_map_put(files, shell, *body);
        web_region_query_shell(context, file, shell);
        PUSH(pages, {sample, shell});
        slice_set_add(&context->shells, shell);
        if (slice_set_has(context->wasm_documents, file))
            slice_set_add(&context->wasm_documents, shell);
        const uint32_t *status = slice_u32_map_get(context->head_statuses, file);
        if (status)
            slice_u32_map_put(&context->head_statuses, shell, *status);
        json_set(row, TEXT("document"), json_text(shell));
        json_set(row, TEXT("sample_url"), json_text(sample));
        PUSH(&exact, OBJECT({TEXT("url"), json_text(url)}, {TEXT("document"), json_text(file)},
                            {TEXT("head_path"), json_bool(false)}));
    }
    if (exact.count) {
        struct json_list sorted = {};
        EACH_BACK (row, exact)
            PUSH(&sorted, *row);
        EACH (row, *rows)
            PUSH(&sorted, *row);
        *rows = sorted;
    }
    return true;
}

bool web_entry_rows(struct web_projection *context, const struct web_entries *entries,
                    struct slice_slice_pair_list *pages, struct slice *error) {
    struct slice_slice_map *files = &context->assets.files;
    if (entries->rows.count || entries->query_shells.count) {
        struct json_list rows = {};
        EACH_BACK (row, entries->rows)
            PUSH(&rows, *row);
        const struct slice *table = slice_slice_map_get(*files, TEXT("routes.json"));
        if (table) {
            struct json existing = {};
            TRY(json_parse(*table, &existing, error));
            if (existing.kind != JSON_ARRAY) {
                *error = TEXT("Expected a route table");
                return false;
            }
            EACH (row, existing.array)
                PUSH(&rows, *row);
        }
        TRY(query_documents(context, entries, pages, &rows, error));
        slice_slice_map_put(files, TEXT("routes.json"), json_print(json_array(rows)));
    }
    return true;
}

bool web_check_external_files(const struct web_projection *context, struct slice *error) {
    const struct slice_slice_map *files = &context->assets.files;
    EACH (prefix, context->external.prefixes) {
        EACH (file, *files) {
            if (guards_under_prefix(file->key, slice_from(*prefix, 1))) {
                *error = format("web_routes.external_paths covers /{}", file->key);
                return false;
            }
        }
    }
    if (!context->external.exact.count)
        return true;
    struct slice_slice_map published = {};
    EACH (file, *files)
        slice_slice_map_put(&published, route_pages_folded(file->key), file->key);
    EACH (path, context->external.exact) {
        struct slice file = route_pages_folded(slice_from(*path, 1));
        struct slice index = file.length ? format("{}/index.html", file) : TEXT("index.html");
        const struct slice *name = slice_slice_map_get(published, file);
        if (!name)
            name = slice_slice_map_get(published, index);
        if (name) {
            *error = format("web_routes.external_exact entry {} overlaps /{}", *path, *name);
            return false;
        }
    }
    return true;
}
