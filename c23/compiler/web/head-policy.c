// web/src/chunk_policy.rs
#include "head-policy.h"
#include "regions.h"
#include "modules.h"
#include "../base/command.h"

static bool exact_origin(struct slice origin) {
    struct slice scheme, authority, error;
    if (!slice_split_once(origin, TEXT("://"), &scheme, &authority)
        || !slice_in(scheme, "http", "https", "ws", "wss") || !authority.length
        || slice_ends(authority, TEXT(":")))
        return false;
    for (uint32_t i = 0; i < authority.length; ++i) {
        uint8_t c = authority.at[i];
        if (!is_ascii_alphanumeric(c) && c != '.' && c != '-' && c != ':' && c != '[' && c != ']')
            return false;
    }
    struct web_url parsed;
    return web_url_parse(origin, &parsed, &error) && parsed.host.length;
}

bool web_policy_origin(struct web_projection *context, struct slice directive, struct slice origin,
                       struct slice *error) {
    if (!exact_origin(origin)) {
        *error = format("Use an exact origin without a path in place of {}", json_print(json_text(origin)));
        return false;
    }
    struct slice_list *origins = slice_slice_list_map_entry(&context->head_sources, directive, nullptr);
    if (!slice_list_has(*origins, origin))
        PUSH(origins, origin);
    return true;
}

bool web_policy_configure(struct web_projection *context, const struct json *web, struct slice *error) {
    const struct json *config = json_get(web, TEXT("csp"));
    if (!config)
        return true;
    const struct slice message = TEXT("the web build takes a list of origins per directive");
    if (config->kind != JSON_OBJECT) {
        *error = format("host.web.csp: {}", message);
        return false;
    }
    EACH (field, config->object) {
        if (!slice_in(field->key, "script-src", "img-src", "connect-src")
            || field->value.kind != JSON_ARRAY) {
            *error = format("host.web.csp.{}: {}", field->key, message);
            return false;
        }
        EACH (item, field->value.array) {
            struct slice origin = item->kind == JSON_STRING ? item->string : (struct slice){};
            if (!web_policy_origin(context, field->key, origin, error)) {
                *error = format("host.web.csp.{}: {}. {}", field->key, message, *error);
                return false;
            }
        }
    }
    return true;
}

static uint32_t tag_end(struct slice text, uint32_t start) {
    char quote = 0;
    for (uint32_t i = start; i < text.length; i++) {
        char c = text.at[i];
        if (quote) {
            if (c == quote)
                quote = 0;
        } else if (c == '"' || c == '\'') {
            quote = c;
        } else if (c == '>') {
            return i;
        }
    }
    return NONE;
}

static bool inline_script(struct slice attrs, bool *inline_, bool *linked, struct slice *error) {
    *inline_ = true;
    while ((attrs = slice_trim_start(attrs)).length) {
        uint32_t end = 0;
        while (end < attrs.length && attrs.at[end] != '=' && !is_ascii_space(attrs.at[end]))
            end++;
        if (!end) {
            *error = TEXT("Missing attribute name");
            return false;
        }
        struct slice key = slice_to(attrs, end);
        if (slice_is(key, "src")) {
            *linked = true;
            *inline_ = false;
        }
        attrs = slice_trim_start(slice_from(attrs, end));
        if (!slice_strip_prefix(attrs, TEXT("="), &attrs))
            continue;
        attrs = slice_trim_start(attrs);
        if (!attrs.length || (attrs.at[0] != '"' && attrs.at[0] != '\'')) {
            *error = TEXT("Unquoted attribute");
            return false;
        }
        struct slice value;
        if (!slice_split_once(slice_from(attrs, 1), slice_to(attrs, 1), &value, &attrs)) {
            *error = TEXT("Missing attribute value");
            return false;
        }
        if (slice_is(key, "type") && slice_in(slice_trim(value), "application/json", "application/ld+json"))
            *inline_ = false;
    }
    return true;
}

// Scan the final bytes so the browser sees the same text that was hashed.
// Comments, quoted attributes and the contents of raw-text elements may all contain markup.
static bool inline_digests(struct slice html, struct builder *out, bool *linked, struct slice *error) {
    struct slice lower = slice_ascii_lower(html);
    uint32_t at = 0;
    while ((at = slice_find(lower, TEXT("<"), at)) != NONE) {
        uint32_t open = ++at;
        if (open == lower.length)
            break;
        if (slice_starts(slice_from(lower, open), TEXT("!--"))) {
            uint32_t end = slice_find(lower, TEXT("-->"), open);
            if (end == NONE) {
                *error = TEXT("A comment is not closed");
                return false;
            }
            at = end + 3;
            continue;
        }
        uint8_t first = lower.at[open];
        if (!is_ascii_letter(first) && first != '/' && first != '!')
            continue;
        uint32_t end = tag_end(lower, open);
        if (end == NONE) {
            *error = TEXT("A tag is not closed");
            return false;
        }
        uint32_t split = open;
        while (split < end && !is_ascii_space(lower.at[split]))
            split++;
        struct slice tag = slice_range(lower, open, split);
        at = end + 1;
        if (!slice_in(tag, "script", "style", "textarea", "title", "noscript", "iframe", "xmp", "noembed"))
            continue;
        uint32_t close = slice_find(lower, format("</{}", tag), at);
        if (close == NONE) {
            *error = TEXT("An element is not closed");
            return false;
        }
        if (slice_is(tag, "script")) {
            bool executable;
            TRY(inline_script(slice_range(lower, split, end), &executable, linked, error));
            if (executable) {
                struct u8_x32 hash = sha256(slice_range(html, at, close));
                struct slice digest =
                    base64_text((struct slice){(const char *)hash.at, sizeof hash.at}, BASE64_STANDARD);
                put_format(out, " 'sha256-{}'", digest);
            }
        }
        at = close;
    }
    return true;
}

static bool page_policy(const struct web_projection *context, struct slice path, struct json *policies,
                        bool wasm, bool source_worker, bool imports, struct slice *error) {
    const struct slice *html = slice_slice_map_get(context->assets.files, path);
    if (!html)
        return true;
    struct builder out = {};
    put(&out, TEXT("script-src 'self'"));
    size_t before = out.length;
    bool linked = false;
    if (!inline_digests(*html, &out, &linked, error)) {
        *error = format("The policy of {}: {}", path, *error);
        return false;
    }
    if (wasm && before == out.length && !linked && !context->head_sources.count)
        return true;
    if (imports)
        put(&out, TEXT(" blob:"));
    if (wasm)
        put(&out, TEXT(" 'wasm-unsafe-eval'"));
    const struct slice_list *origins = slice_slice_list_map_get(context->head_sources, TEXT("script-src"));
    if (origins)
        EACH (origin, *origins)
            put_format(&out, " {}", *origin);
    bool workers = source_worker || context->local_workers
                   || slice_slice_map_has(context->assets.files, TEXT("exact-pkg/notifications/push-worker.js"))
                   || slice_slice_map_has(context->assets.files, TEXT("exact-offline.js"));
    put(&out, workers ? TEXT("; worker-src 'self'") : TEXT("; worker-src 'none'"));
    put(&out, TEXT("; object-src 'none'; base-uri 'none'; frame-ancestors 'self'"));
    EACH (directive, TEXTS(TEXT("connect-src"), TEXT("img-src"))) {
        const struct slice_list *sources = slice_slice_list_map_get(context->head_sources, *directive);
        if (!sources)
            continue;
        put_format(&out, "; {} 'self'", *directive);
        if (slice_is(*directive, "img-src"))
            put(&out, TEXT(" data:"));
        EACH (origin, *sources)
            put_format(&out, " {}", *origin);
    }
    json_set(policies, path, json_text(built(&out)));
    return true;
}

bool web_region_policy(const struct web_projection *context, struct slice path, struct json *policies,
                       bool imports, struct slice *error) {
    bool wasm = context->reader || slice_set_has(context->wasm_documents, path);
    return page_policy(context, path, policies, wasm, false, imports, error);
}

static bool source_worker(const struct web_projection *context, struct slice name) {
    if (!web_app_sources(context) || slice_is(name, "index.mjs") || !slice_ends(name, TEXT(".mjs"))
        || name.length <= 4)
        return false;
    for (uint32_t i = 0; i < name.length - 4; ++i) {
        uint8_t c = name.at[i];
        if (!is_ascii_alphanumeric(c) && c != '-' && c != '_')
            return false;
    }
    EACH (file, context->assets.files) {
        struct slice path, directory, entry;
        if (slice_strip_prefix(file->key, TEXT("exact-app-modules/"), &path)
            && slice_split_once(path, TEXT("/"), &directory, &entry) && slice_equal(entry, name))
            return true;
    }
    return false;
}

bool web_head_policies(const struct web_projection *context, struct slice_slice_pair_list pages,
                       struct web_build *build, struct slice *error) {
    if (!context->head_sources.count && !context->wasm_documents.count && !context->reader)
        return true;
    if (context->head_sources.count || !context->reader)
        build->head_policies = json_object();
    if (context->reader) {
        build->reader_policies = json_object();
        const struct json *worker =
            context->manifest ? json_get(&context->manifest->json, TEXT("web_source_worker")) : nullptr;
        if (worker) {
            if (worker->kind != JSON_STRING || !source_worker(context, worker->string)) {
                *error = TEXT("web_source_worker must name an app-sources worker in modules/web");
                return false;
            }
            build->reader_worker = worker->string;
        }
    }
    bool not_found = false;
    EACH (page, pages) {
        not_found |= slice_is(page->second, "404.html");
        if (web_regions_document(context, page->second))
            continue;
        bool wasm = context->reader || slice_set_has(context->wasm_documents, page->second);
        if (context->head_sources.count || wasm) {
            struct json *policies = context->reader ? &build->reader_policies : &build->head_policies;
            TRY(page_policy(context, page->second, policies, wasm, build->reader_worker.length != 0, false, error));
        }
    }
    if (context->head_sources.count && !not_found)
        TRY(page_policy(context, TEXT("404.html"), &build->head_policies, false, false, false, error));
    return true;
}
