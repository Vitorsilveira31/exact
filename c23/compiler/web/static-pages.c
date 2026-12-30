// web/src/static_pages.rs and output.rs (LLP 1235 D2, D3)
#include "declared.h"
#include "../location/location.h"

// The checked route table has already decoded pages_args. An empty list is a closed
// domain and contributes no documents, unlike a pattern served on demand.
bool web_static_pages(const struct route_route *route, struct slice_slice_pair_list *out,
                      struct slice *error) {
    if (!route->allowed_values.some) {
        *error = format("Invalid static page list on route {}", route->pattern);
        return false;
    }
    EACH (value, route->allowed_values.value) {
        struct slice raw;
        struct path_error refusal;
        if (!route_table_route_path(route, TEXTS(*value), &raw, &refusal)) {
            *error = format("Invalid static page segment {:?} on route {}: {}", *value, route->pattern,
                            refusal.message);
            return false;
        }
        struct slice url = url_canonical(raw);
        struct slice file = format("{}/index.html", slice_trim_of(url, TEXT("/")));
        PUSH(out, {url, file});
    }
    return true;
}

static bool digest(struct slice text) {
    if (text.length != 12)
        return false;
    for (uint32_t i = 0; i < text.length; i++)
        if (!is_ascii_hex(text.at[i]))
            return false;
    return true;
}

// The host decodes the first segment before looking up a reserved output.
static bool check_path(struct slice kind, struct slice url, struct slice *error) {
    struct slice path;
    if (!slice_strip_prefix(url, TEXT("/"), &path))
        return true;
    uint32_t end = 0;
    while (end < path.length && path.at[end] != '/' && path.at[end] != '?' && path.at[end] != '#')
        end++;
    struct slice root = slice_to(path, end);
    if (slice_contains(root, TEXT("%")))
        root = url_decode_url(root, false);
    struct slice plain = root;
    struct slice_list parts = slice_split(root, TEXT("."));
    if (parts.count == 3 && digest(parts.at[1]))
        plain = format("{}.{}", parts.at[0], parts.at[2]);
    bool directory = slice_list_has(WEB_OUTPUT_DIRECTORIES, root);
    if (!directory
        && !slice_in(plain, "404.html", "delivery.js", "delivery.json", "exact-offline.js",
                     "exact-modules.mjs", "exact-motion.mjs", "exact-preview.mjs", "index.html", "index.js",
                     "motion.wasm", "provenance.json", "routes.json", "sdui-csp.json"))
        return true;
    *error = format("{} {} uses reserved prefix /{}{}", kind, url, root, directory ? TEXT("/") : TEXT(""));
    return false;
}

bool web_document_path(struct slice url, struct slice *error) {
    return check_path(TEXT("Document"), url, error);
}

bool web_check_declared_paths(const struct plan *plan, const struct json *manifest, struct slice *error) {
    EACH (route, plan->routes)
        TRY(check_path(TEXT("Route"), plan_str(plan, route->pattern), error));
    EACH (redirect, plan->redirects)
        TRY(check_path(TEXT("Redirect"), plan_str(plan, redirect->from_pattern), error));
    struct json entries = json_member(manifest, TEXT("web_entries"));
    if (entries.kind == JSON_ARRAY)
        EACH (entry, entries.array)
            if (entry->kind == JSON_STRING)
                TRY(check_path(TEXT("web_entries URL"), entry->string, error));
    return true;
}

static bool no_file_parent(struct slice path, const struct slice_set *files, struct slice *error) {
    for (uint32_t end = 0; end < path.length; end++) {
        if (path.at[end] != '/')
            continue;
        struct slice prefix = slice_to(path, end);
        if (slice_set_has(*files, prefix)) {
            *error = format("Publication paths overlap: {} and {}", prefix, path);
            return false;
        }
    }
    return true;
}

bool web_document_assets(const struct web_assets *assets, struct slice_slice_pair_list pages,
                         struct slice *error) {
    struct slice_set keys = {};
    EACH (asset, assets->fingerprints) {
        slice_set_add(&keys, route_pages_folded(asset->key));
        slice_set_add(&keys, route_pages_folded(asset->value.published_path));
    }
    EACH (page, pages) {
        struct slice file = route_pages_folded(page->second);
        if (slice_set_has(keys, file)) {
            *error = format("Generated document overlaps referenced asset {}", page->second);
            return false;
        }
        TRY(no_file_parent(file, &keys, error));
    }
    return true;
}
