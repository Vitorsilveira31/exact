// web/src/image_paths.rs
#include "image-paths.h"
#include "projection.h"
#include "../types/types.h"

static struct slice non_image(struct web_image_requests *requests, struct slice path) {
    struct slice file = path;
    slice_rsplit_once(path, TEXT("/"), nullptr, &file);
    uint32_t dot = slice_rfind(file, TEXT("."));
    if (dot == NONE)
        return TEXT("");
    if (requests->content_types.kind == JSON_NULL) {
        static const char types[] = {
#embed "../../../web/serve/content-types.json"
        };
        struct slice error;
        if (!json_parse((struct slice){types, sizeof types}, &requests->content_types, &error))
            panic(error);
    }
    struct slice ext = slice_from(file, dot);
    const struct json *kind = json_get(&requests->content_types, ext);
    if (!kind)
        kind = json_get(&requests->content_types, slice_ascii_lower(ext));
    if (!kind || kind->kind != JSON_STRING || slice_starts(kind->string, TEXT("image/")))
        return TEXT("");
    return kind->string;
}

static struct slice path_only(struct slice source) {
    uint32_t end = min_u32(slice_find(source, TEXT("?"), 0), slice_find(source, TEXT("#"), 0));
    return slice_to(source, min_u32(source.length, end));
}

void web_image_request(struct web_image_requests *requests, const struct slice_slice_map *urls,
                       struct slice source, size_t site) {
    struct slice name, suffix, url;
    if (web_local_asset(source, &name, &suffix)) {
        const struct slice *published = slice_slice_map_get(*urls, name);
        if (published && !non_image(requests, *published).length)
            return;
        url = url_canonical(published ? format("/{}{}", *published, suffix) : source);
    } else {
        // A sibling site can serve other local paths. Check only known conflicting types.
        struct slice path = path_only(source), first = path;
        slice_split_once(path, TEXT("/"), &first, nullptr);
        if (slice_starts(source, TEXT("//")) || slice_contains(first, TEXT(":"))
            || !non_image(requests, url_decode_url(path, false)).length)
            return;
        url = slice_starts(source, TEXT("/")) ? url_canonical(source) : source;
    }
    PUSH(&requests->pending, (struct slice_size_pair){url, site});
}

struct image_pattern {
    struct slice_list source;
    struct slice_option_list shape;
    struct slice_option target;
    struct slice mapping;
};
LIST(image_patterns, struct image_pattern);

struct image_routes {
    struct slice_slice_map literal;
    struct slice_set documents, pages, published;
    struct image_patterns patterns;
};

static struct slice_option member(const struct json *row, struct slice key) {
    struct json value = json_member(row, key);
    if (value.kind == JSON_STRING)
        return (struct slice_option){true, value.string};
    return (struct slice_option){};
}

static void read_routes(struct image_routes *routes, const struct slice *rows) {
    struct json list;
    struct slice error;
    if (!rows || !json_parse(*rows, &list, &error) || list.kind != JSON_ARRAY)
        UNREACHABLE("The publisher must supply the route rows.");
    EACH (row, list.array) {
        struct slice_option url = member(row, TEXT("url"));
        if (url.some) {
            slice_set_add(&routes->pages, url_decode_url(url.value, false));
            continue;
        }
        struct slice_option source = member(row, TEXT("pattern"));
        if (!source.some)
            continue;
        struct slice_option target = member(row, TEXT("redirect"));
        struct slice path = url_canonical(source.value);
        if (slice_contains(path, TEXT("/:"))) {
            struct slice_option mapping = member(row, TEXT("param_map"));
            struct image_pattern rule = {.source = slice_split(path, TEXT("/")),
                                         .target = target,
                                         .mapping = mapping.some ? mapping.value : TEXT("")};
            EACH (part, rule.source) {
                struct slice_option literal = {};
                if (!slice_starts(*part, TEXT(":")))
                    literal = (struct slice_option){true, url_decode_url(*part, false)};
                PUSH(&rule.shape, literal);
            }
            PUSH(&routes->patterns, rule);
        } else if (target.some) {
            struct slice to = url_canonical(target.value);
            if (!slice_equal(path, to))
                slice_slice_map_put(&routes->literal, path, to);
        } else {
            slice_set_add(&routes->documents, url_decode_url(path, false));
        }
    }
}

static bool matches(const struct image_pattern *rule, struct slice_list parts) {
    if (parts.count != rule->shape.count)
        return false;
    for (uint32_t i = 0; i < parts.count; ++i) {
        struct slice_option literal = rule->shape.at[i];
        if (literal.some ? !slice_equal(literal.value, parts.at[i]) : !parts.at[i].length)
            return false;
    }
    return true;
}

static bool escape_capture(void *, uint8_t b) {
    return !is_ascii_alphanumeric(b) && b != '-' && b != '.' && b != '_' && b != '~';
}

static bool capture(const struct image_pattern *rule, struct slice name, struct slice_list parts,
                    struct builder *path) {
    EACH (pair, slice_split(rule->mapping, TEXT(","))) {
        struct slice to, from;
        if (!slice_split_once(*pair, TEXT("="), &to, &from) || !slice_equal(to, name))
            continue;
        for (uint32_t i = 0; i < rule->source.count; ++i) {
            struct slice key;
            if (slice_strip_prefix(rule->source.at[i], TEXT(":"), &key) && slice_equal(from, key)) {
                url_encode_into(path, parts.at[i], escape_capture, nullptr);
                return true;
            }
        }
        return false;
    }
    return false;
}

static bool redirect(const struct image_routes *routes, struct slice decoded, struct slice *out) {
    struct slice_list parts = slice_split(decoded, TEXT("/"));
    EACH (rule, routes->patterns) {
        if (!matches(rule, parts))
            continue;
        if (!rule->target.some || !slice_starts(rule->target.value, TEXT("/")))
            return false;
        struct builder path = {};
        EACH (part, model_parts(rule->target.value)) {
            put_byte(&path, '/');
            struct slice name;
            if (slice_strip_prefix(*part, TEXT(":"), &name))
                TRY(capture(rule, name, parts, &path));
            else
                put(&path, *part);
        }
        *out = url_canonical(built(&path));
        return true;
    }
    return false;
}

static struct bool_option lookup(const struct image_routes *routes, const struct slice_slice_map *files,
                                 struct slice name) {
    struct slice ext;
    // A routed document is served only through its row. A capture can still match this spelling.
    if (slice_slice_map_has(*files, TEXT("routes.json")) && slice_rsplit_once(name, TEXT("."), nullptr, &ext)
        && (slice_is_ignore_case(ext, "htm") || slice_is_ignore_case(ext, "html")))
        return (struct bool_option){};
    if (slice_set_has(routes->published, name))
        return (struct bool_option){true, true};
    if (!slice_slice_map_has(*files, name))
        return (struct bool_option){};
    return (struct bool_option){true, slice_starts(name, TEXT("exact-app-modules/"))
                                          || slice_starts(name, TEXT("worlds/"))};
}

static bool resolve(struct web_image_requests *requests, const struct image_routes *routes,
                    const struct external_paths *external, const struct slice_slice_map *files,
                    struct slice url, struct slice *wrong_type) {
    uint32_t query = min_u32(url.length, slice_find(url, TEXT("?"), 0));
    struct slice path = slice_to(url, query), search = slice_from(url, query);
    // Fetch follows at most 20 redirects. Literal aliases match before decoding.
    for (unsigned hops = 0; hops <= 20; ++hops) {
        if (!slice_starts(path, TEXT("/")) || slice_starts(path, TEXT("//")))
            return false;
        const struct slice *target = slice_slice_map_get(routes->literal, path);
        if (target) {
            path = *target;
            continue;
        }
        if (external && guards_external_link(external, path))
            return true;
        EACH (part, slice_split(path, TEXT("/"))) {
            if (slice_contains(*part, TEXT("%")) && !url_web_path_key(format("/{}", *part), false).some)
                return false;
        }
        struct slice decoded = url_decode_url(path, false);
        if (slice_set_has(routes->documents, decoded)
            || (!search.length && slice_set_has(routes->pages, decoded)))
            return false;
        struct bool_option file = lookup(routes, files, slice_from(decoded, 1));
        if (file.some) {
            *wrong_type = non_image(requests, decoded);
            return !wrong_type->length && file.value && !slice_contains(search, TEXT("\\"))
                   && !slice_contains(search, TEXT("%00"));
        }
        if (!routes->patterns.count || slice_ends(path, TEXT("/")))
            return false;
        TRY(redirect(routes, decoded, &path));
    }
    return false;
}

static struct diag_diagnostic refusal(struct slice path, struct slice kind) {
    struct diag_diagnostic d = {
        .id = TEXT("web.input-invalid"),
        .class = DIAG_CLASS_FINDING,
        .severity = SEVERITY_ERROR,
        .lost = {true, TEXT("No site is published.")},
        .doc = TEXT("web/REFERENCE.md#refusals"),
        .host_fact = {
            true,
            {TEXT("web"), TEXT("This emitter supports static elements, declared URL/resource snapshots, "
                               "document links, scalar action parameters, text input and declared "
                               "asynchronous list resources.")}}};
    struct diag_fix fix = {
        .applicability = APPLICABILITY_NONE,
        .action = {.kind = DIAG_ACTION_COMMAND,
                   .command.argv = TEXTS(TEXT("exact"), TEXT("--static-web"), TEXT("build"), TEXT("APP"),
                                         TEXT("--out"), TEXT("DIRECTORY"))}};
    if (kind.length) {
        d.message = format("This image requests {}, which has type {}", path, kind);
        fix.title = TEXT("Choose an image file such as a PNG or SVG.");
    } else {
        d.message = format("This image requests {}, which does not resolve to a published asset", path);
        fix.title = TEXT("Use a complete literal path for each local image. Choose among those paths "
                         "with a conditional or a list.");
    }
    PUSH(&d.fixes, fix);
    return d;
}

static int by_url_site(const void *a, const void *b) {
    const struct slice_size_pair *x = a, *y = b;
    int order = slice_compare(x->first, y->first);
    return order ? order : size_order(&x->second, &y->second);
}

struct web_image_refusal_list web_image_check(struct web_image_requests *requests,
                                              const struct slice_slice_map *urls,
                                              const struct external_paths *external, bool routed,
                                              const struct slice_slice_map *files) {
    struct web_image_refusal_list findings = {};
    if (!requests->pending.count)
        return findings;
    struct image_routes routes = {};
    if (routed)
        read_routes(&routes, slice_slice_map_get(*files, TEXT("routes.json")));
    EACH (entry, *urls)
        slice_set_add(&routes.published, entry->value);
    struct slice_size_pair_list pending = TAKE(&requests->pending);
    SORT(&pending, by_url_site);
    DEDUP(&pending, by_url_site);
    EACH (entry, pending) {
        struct slice url = entry->first;
        struct slice rooted = slice_starts(url, TEXT("/")) ? url : url_canonical(url);
        struct slice kind = {};
        if (!resolve(requests, &routes, external, files, rooted, &kind)) {
            struct slice path = path_only(url);
            if (!kind.length)
                kind = non_image(requests, url_decode_url(path, false));
            PUSH(&findings,
                 (struct web_image_refusal){format("node:{}", entry->second), refusal(path, kind)});
        }
    }
    return findings;
}

void web_asset_request(struct web_assets *assets, struct slice source, uint32_t site) {
    if (!assets->requests)
        assets->requests = NEW(struct web_image_requests);
    web_image_request(assets->requests, &assets->urls, source, site);
}

bool web_assets_check(struct web_projection *context, struct slice *error) {
    struct web_assets *assets = &context->assets;
    if (!assets->requests)
        return true;
    bool routed = slice_slice_map_has(assets->files, TEXT("routes.json"));
    struct web_image_refusal_list failures =
        web_image_check(assets->requests, &assets->urls, &context->external, routed, &assets->files);
    if (!failures.count)
        return true;
    struct builder messages = {};
    EACH (failure, failures) {
        if (messages.length)
            put_byte(&messages, '\n');
        const struct diag_diagnostic *d = &failure->diagnostic;
        put_format(&messages, "{}: {} {} {}", d->id, failure->site, d->message, d->fixes.at[0].title);
    }
    *error = built(&messages);
    return false;
}
