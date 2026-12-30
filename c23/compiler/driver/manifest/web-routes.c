// contract/cli/src/manifest/web_routes.rs
#include "../driver.h"

static const struct slice WEB_OUTPUT_DIRECTORIES_1[] = {
    TEXT(".exact"),    TEXT(".well-known"), TEXT("assets"), TEXT("drawers"), TEXT("exact-app-modules"),
    TEXT("exact-pkg"), TEXT("exact-texts"), TEXT("head"),   TEXT("regions"), TEXT("routes"),
    TEXT("sdui"),      TEXT("snapshots"),   TEXT("worlds"),
};
const struct slice_list WEB_OUTPUT_DIRECTORIES = {(void *)WEB_OUTPUT_DIRECTORIES_1, 13, 0};

static bool web_routes_read_paths(const struct json *manifest, struct slice key, struct slice_list *out,
                                  struct slice *error);

// web_routes.rs:6-13
struct slice_option web_routes_shared_urls_refusal(const struct plan *plan) {
    bool static_pages = false;
    EACH (r, plan->routes)
        static_pages |= !r->notfound && slice_equal(plan_str(plan, r->pages), STATIC_PAGES);
    if (!static_pages)
        return (struct slice_option){};
    struct slice_list patterns = {};
    EACH (r, plan->routes)
        if (!r->notfound)
            PUSH(&patterns, plan_str(plan, r->pattern));
    if (!model_overlapping_captures(patterns))
        return (struct slice_option){};
    return (struct slice_option){
        true, TEXT("Beside static pages, only a route without parameters can own a shared URL")};
}

// The array of text that serde reads as a `Vec<String>`.
static bool web_routes_text_list(const struct json *x, struct slice_list *out) {
    struct json_list *array = json_is_array(x);
    if (!array)
        return false;
    EACH (entry, *array) {
        struct slice text = {};
        if (!json_is_text(entry, &text))
            return false;
        PUSH(out, text);
    }
    return true;
}

// web_routes.rs:17-49
bool web_routes_separate_routes(const struct json *manifest, const struct plan *plan, struct slice_list *out,
                                struct slice *error) {
    struct json options = json_member(manifest, TEXT("web_routes"));
    struct json *entries = json_get(&options, TEXT("separate"));
    if (!entries) {
        *out = (struct slice_list){};
        return true;
    }
    struct slice_list names = {};
    if (!web_routes_text_list(entries, &names)) {
        *error = TEXT("Use an array of route names in web_routes.separate");
        return false;
    }
    if (!names.count) {
        *out = names;
        return true;
    }
    struct json client_shell = json_member(&options, TEXT("client_shell"));
    bool shell = false;
    if (json_is_bool(&client_shell, &shell) && shell) {
        *error = TEXT("Remove web_routes.separate or web_routes.client_shell. A client shell publishes one "
                      "document for every route");
        return false;
    }
    uint32_t routes = 0;
    EACH (r, plan->routes)
        routes += r->notfound ? 0 : 1;
    if (routes < 2) {
        *error = TEXT("web_routes.separate needs an app with two or more routes");
        return false;
    }
    EACH (name, names) {
        const struct routes_row *row = nullptr;
        for (uint32_t i = 0; !row && i < plan->routes.count; i++)
            if (slice_equal(plan_str(plan, plan->routes.at[i].name), *name))
                row = &plan->routes.at[i];
        if (!row) {
            *error = format("web_routes.separate names {:?}, which routes does not declare", *name);
            return false;
        }
        if (row->notfound) {
            *error = format("Remove {:?} from web_routes.separate. It is the notfound route", *name);
            return false;
        }
    }
    *out = names;
    return true;
}

// web_routes.rs:69-80
bool web_routes_external_paths(const struct json *manifest, struct external_paths *out, struct slice *error) {
    struct slice_list prefixes = {};
    struct slice_list exact = {};
    if (!web_routes_read_paths(manifest, TEXT("external_paths"), &prefixes, error)
        || !web_routes_read_paths(manifest, TEXT("external_exact"), &exact, error))
        return false;
    EACH (path, exact) {
        bool covered = false;
        EACH (prefix, prefixes)
            covered |= guards_under_prefix(*path, *prefix);
        if (covered) {
            *error = format("Remove web_routes.external_exact entry {:?} covered by external_paths", *path);
            return false;
        }
    }
    *out = (struct external_paths){prefixes, exact};
    return true;
}

// Whether `path` is covered by `entry`: the same text for an exact entry, else a prefix on a segment boundary.
static bool web_routes_covers(bool exact, struct slice path, struct slice entry) {
    return exact ? slice_equal(path, entry) : guards_under_prefix(path, entry);
}

// web_routes.rs:82-132
static bool web_routes_read_paths(const struct json *manifest, struct slice key, struct slice_list *out,
                                  struct slice *error) {
    struct json web = json_member(manifest, TEXT("web_routes"));
    struct json *entries = json_get(&web, key);
    if (!entries) {
        *out = (struct slice_list){};
        return true;
    }
    bool exact = slice_is(key, "external_exact");
    struct slice invalid = format("Use root-relative paths with unreserved segments in web_routes.{}", key);
    struct slice_list paths = {};
    if (!web_routes_text_list(entries, &paths)) {
        *error = invalid;
        return false;
    }
    for (uint32_t index = 0; index < paths.count; index++) {
        struct slice path = paths.at[index];
        struct slice tail = {};
        if (!slice_strip_prefix(path, TEXT("/"), &tail)) {
            *error = invalid;
            return false;
        }
        struct slice_list segments = slice_split(tail, TEXT("/"));
        struct slice root = segments.at[0];
        bool unplain = false;
        if (!(exact && slice_is(path, "/")))
            EACH (segment, segments)
                unplain |= !model_plain_literal(*segment);
        bool reserved = slice_starts(root, TEXT("__exact")) || slice_list_has(WEB_OUTPUT_DIRECTORIES, root)
                        || slice_in(root, "_exact", "index.html", "404.html", "routes.json");
        if (unplain || reserved) {
            *error = format("Remove reserved or invalid web_routes.{} entry {:?}", key, path);
            return false;
        }
        for (uint32_t previous = 0; previous < index; previous++) {
            struct slice other = paths.at[previous];
            if (web_routes_covers(exact, other, path) || web_routes_covers(exact, path, other)) {
                *error = format("Remove overlapping web_routes.{} entry {:?}", key, path);
                return false;
            }
        }
    }
    struct json web_top = json_member(manifest, TEXT("web"));
    struct json lists[2] = {json_member(manifest, TEXT("web_entries")),
                            json_member(&web_top, TEXT("url_states"))};
    for (uint32_t i = 0; i < 2; i++) {
        struct json_list *array = json_is_array(&lists[i]);
        if (!array)
            continue;
        EACH (item, *array) {
            struct slice url = {};
            if (!json_is_text(item, &url))
                continue;
            uint32_t end = 0;
            while (end < url.length && url.at[end] != '?' && url.at[end] != '#')
                end++;
            struct slice path = slice_to(url, end);
            EACH (entry, paths)
                if (web_routes_covers(exact, path, *entry)) {
                    *error = format("Remove {} from static publication or web_routes.{}", url, key);
                    return false;
                }
        }
    }
    *out = paths;
    return true;
}

// web_routes.rs:136-166
bool web_routes_admit_external_paths(struct ast_file *file, const struct json *manifest,
                                     struct slice *error) {
    struct external_paths paths = {};
    if (!web_routes_external_paths(manifest, &paths, error))
        return false;
    if (external_paths_is_empty(&paths))
        return true;
    if (file->routes.some) {
        struct json web = json_member(manifest, TEXT("web_routes"));
        struct json client_shell = json_member(&web, TEXT("client_shell"));
        bool shell = false;
        bool client = json_is_bool(&client_shell, &shell) && shell;
        const struct routes_decl *routes = &file->routes.value;
        // A route with `pages=` waits for its evaluated page list (`check_table`).
        EACH (row, routes->rows) {
            bool pages = false;
            EACH (field, row->fields)
                pages |= slice_is(field->name, "pages");
            if (row->notfound || pages)
                continue;
            bool document = !client && !slice_contains(row->pattern, TEXT("/:"));
            struct slice_option conflict =
                guards_external_conflict(&paths, row->pattern, false, (struct slice_list_option){}, document);
            if (conflict.some) {
                *error = conflict.value;
                return false;
            }
        }
        EACH (redirect, routes->redirects) {
            struct slice_option conflict = guards_external_conflict(&paths, redirect->from_pattern, true,
                                                                    (struct slice_list_option){}, false);
            if (conflict.some) {
                *error = conflict.value;
                return false;
            }
        }
    } else {
        EACH (path, paths.exact)
            if (slice_is(*path, "/")) {
                *error = TEXT("Remove / from web_routes.external_exact because this app serves /");
                return false;
            }
    }
    name_spans_vnext_mut(&file->names)->external_paths = paths;
    return true;
}
