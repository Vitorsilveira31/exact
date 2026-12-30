// web/src/assets.rs
#include "assets.h"
#include "asset-flow.h"
#include "img-dims.h"
#include "projection.h"
#include "woff2.h"

MAP(web_font_cache, struct slice, struct slice_slice_pair, slice_order);

bool web_local_asset(struct slice source, struct slice *name, struct slice *suffix) {
    slice_strip_prefix(source, TEXT("/"), &source);
    while (slice_strip_prefix(source, TEXT("./"), &source)) {
    }
    if (!slice_starts(source, TEXT("assets/")))
        return false;
    uint32_t end =
        min_u32(source.length, min_u32(slice_find(source, TEXT("?"), 0), slice_find(source, TEXT("#"), 0)));
    if (name)
        *name = slice_to(source, end);
    if (suffix)
        *suffix = slice_from(source, end);
    return true;
}

struct slice web_hashed_path(struct slice name, struct slice digest) {
    struct slice prefix = slice_to(digest, min_u32(digest.length, 12));
    uint32_t slash = slice_rfind(name, TEXT("/"));
    uint32_t file = slash == NONE ? 0 : slash + 1;
    uint32_t dot = slice_rfind(name, TEXT("."));
    if (dot != NONE && dot > file && dot + 1 < name.length)
        return format("{}.{}{}", slice_to(name, dot), prefix, slice_from(name, dot));
    return format("{}.{}", name, prefix);
}

struct slice web_asset_url_for(const struct slice_slice_map *urls, struct slice source) {
    struct slice name, suffix;
    if (!web_local_asset(source, &name, &suffix))
        return source;
    const struct slice *published = urls ? slice_slice_map_get(*urls, name) : nullptr;
    return format("/{}{}", published ? *published : name, suffix);
}

bool web_asset_stamp_read(struct slice path, bool follow, struct web_asset_stamp *out,
                          struct file_error *error) {
    struct file_information meta;
    TRY((follow ? file_status : file_link_status)(path, &meta, error));
    int64_t seconds = meta.modified / 1000000000, nanos = meta.modified % 1000000000;
    if (nanos < 0) {
        --seconds;
        nanos += 1000000000;
    }
    *out = (struct web_asset_stamp){meta.device, meta.node, seconds,
                                    nanos,       meta.size, meta.kind == FILE_DIRECTORY};
    return true;
}

static bool same_stamp(struct web_asset_stamp a, struct web_asset_stamp b) {
    return a.device == b.device && a.node == b.node && a.seconds == b.seconds && a.nanos == b.nanos
           && a.len == b.len && a.is_dir == b.is_dir;
}

struct slice web_published_digest(const struct web_fingerprint *file) {
    return file->woff2_digest.some ? file->woff2_digest.value : file->digest;
}

bool web_asset_installed(struct web_fingerprint *file, struct slice staged, struct slice published,
                         struct size_option brotli, struct file_error *error) {
    struct web_asset_stamp stamp;
    TRY(web_asset_stamp_read(staged, true, &stamp, error));
    file->emitted = BOX((struct web_emitted_asset){published, stamp, brotli});
    return true;
}

bool web_asset_reuse(const struct web_fingerprint *file, struct slice to, uint64_t *length,
                     struct size_option *brotli, struct file_error *error) {
    const struct web_emitted_asset *prior = file->emitted;
    if (!prior) {
        if (error)
            *error = file_error_other(TEXT("the asset has no installed artifact"));
        return false;
    }
    struct web_asset_stamp now;
    TRY(web_asset_stamp_read(prior->path, false, &now, error));
    if (!same_stamp(prior->stamp, now)) {
        if (error)
            *error = file_error_other(TEXT("the installed asset changed"));
        return false;
    }
    TRY(file_hard_link(prior->path, to, error));
    *length = prior->stamp.len;
    *brotli = prior->brotli;
    return true;
}

static void add_length(struct sha256 *digest, uint64_t value) {
    uint8_t bytes[8];
    for (unsigned i = 0; i < 8; ++i)
        bytes[i] = (uint8_t)(value >> (8 * i));
    sha256_add(digest, (struct slice){(const char *)bytes, sizeof bytes});
}

void web_assets_fingerprint(struct sha256 *digest, const struct web_asset_cache *cache,
                            const struct slice_slice_map *inputs) {
    EACH (asset, *cache) {
        if (slice_slice_map_has(*inputs, asset->key))
            continue;
        sha256_add(digest, TEXT("exact-static-asset\0"));
        add_length(digest, asset->key.length);
        sha256_add(digest, asset->key);
        add_length(digest, asset->value.stamp.len);
        sha256_add(digest, asset->value.digest);
    }
}

static bool encode_font(struct web_assets *assets, struct web_font_cache *fonts, struct slice name,
                        struct web_fingerprint *file, struct slice *bytes, struct slice *error) {
    const struct slice_slice_pair *cached = web_font_cache_get(*fonts, file->digest);
    struct slice_slice_pair encoded;
    if (cached) {
        encoded = *cached;
    } else {
        struct slice why;
        if (!web_woff2(*bytes, &encoded.second, &why)) {
            *error = format("Cannot encode the font {} as WOFF2 because {}. Use a valid TTF or OTF file",
                            name, why);
            return false;
        }
        struct u8_x32 hash = sha256(encoded.second);
        encoded.first = hex_text(hash.at, sizeof hash.at);
        web_font_cache_put(fonts, file->digest, encoded);
        assets->hashed += encoded.second.length;
    }
    // Input receipts describe the source. The browser URL identifies the encoded bytes.
    struct slice stem = name;
    slice_rsplit_once(name, TEXT("."), &stem, nullptr);
    file->woff2_digest = (struct slice_option){true, encoded.first};
    file->published_path = web_hashed_path(format("{}.woff2", stem), encoded.first);
    *bytes = encoded.second;
    return true;
}

static bool collect(struct web_assets *assets, struct slice app, struct slice name, bool required,
                    struct web_font_cache *fonts, struct slice *error) {
    if (!path_is_absolute(app)) {
        *error = TEXT("Resolve the app directory before publishing local assets");
        return false;
    }
    if (web_asset_cache_has(assets->fingerprints, name))
        return true;
    EACH (part, slice_split(name, TEXT("/"))) {
        if (slice_in(*part, "", ".", "..")) {
            if (!required)
                return true;
            *error = format("Local asset {} needs a path without empty or dot segments", name);
            return false;
        }
    }
    struct slice path;
    struct file_error why;
    if (!path_canonical(path_join(app, name), &path, &why)) {
        if (!required && why.kind == FILE_NOT_FOUND)
            return true;
        *error =
            format("Cannot open local asset {}: {}; add it to the app or correct its source", name, why.text);
        return false;
    }
    if (!path_starts_with(path, app)) {
        *error = format("Local asset {} escapes the app; put its bytes inside the app directory", name);
        return false;
    }
    struct web_fingerprint file = {.inspected = true};
    struct web_asset_stamp after;
    struct u8_list data;
    if (!web_asset_stamp_read(path, true, &file.stamp, &why) || !file_read(path, &data, &why)
        || !web_asset_stamp_read(path, true, &after, &why)) {
        *error = format("Cannot read local asset {}: {}; restore its readable bytes", name, why.text);
        return false;
    }
    if (!same_stamp(file.stamp, after)) {
        *error = format("Local asset {} changed while reading it; save the asset and retry", name);
        return false;
    }
    struct slice bytes = text_of_bytes(data);
    struct u8_x32 hash = sha256(bytes);
    file.digest = hex_text(hash.at, sizeof hash.at);
    assets->reads++;
    assets->hashed += bytes.length;
    if (fonts) {
        TRY(encode_font(assets, fonts, name, &file, &bytes, error));
    } else {
        file.published_path = web_hashed_path(name, file.digest);
        file.dims.some = web_image_decode(bytes, &file.dims.value);
        if (file.dims.some)
            slice_u32_u32_pair_map_put(&assets->dims, name, file.dims.value);
    }
    slice_slice_map_put(&assets->urls, name, file.published_path);
    slice_slice_map_put(&assets->files, file.published_path, bytes);
    web_asset_cache_put(&assets->fingerprints, name, file);
    return true;
}

bool web_asset_collect(struct web_assets *assets, struct slice app, struct slice name, bool required,
                       struct slice *error) {
    return collect(assets, app, name, required, nullptr, error);
}

static bool asset_binding(const struct nodes_row *node, const struct bindings_row *binding) {
    if (binding->kind != BINDING_KIND_PROP)
        return false;
    switch (binding->id) {
    case GENERATED_PROP_ID_IMAGE_SOURCE:
    case GENERATED_PROP_ID_HEAD_IMAGE:
    case GENERATED_PROP_ID_POSTER:
    case GENERATED_PROP_ID_MEDIA_ARTWORK:
        return true;
    case GENERATED_PROP_ID_SRC:
        return node->node_type != GENERATED_NODE_TYPE_WEB_VIEW;
    default:
        return false;
    }
}

// Literal sources must exist even when the initial launch does not enter their arm.
bool web_asset_literals(struct web_projection *context, struct slice *error) {
    const struct plan *plan = context->plan;
    struct web_font_cache fonts = {};
    EACH (face, plan->faces) {
        struct slice name;
        if (web_local_asset(plan_str(plan, face->source), &name, nullptr))
            TRY(collect(&context->assets, context->directory, name, true, &fonts, error));
    }
    struct json templates = json_member(&context->manifest->json, TEXT("web_image_templates"));
    if (templates.kind == JSON_OBJECT) {
        EACH (entry, templates.object) {
            if (entry->value.kind != JSON_STRING || !slice_starts(entry->value.string, TEXT("assets/"))) {
                *error = format("Use a local assets/ path for image template {}", entry->key);
                return false;
            }
            struct slice name = entry->value.string;
            TRY(web_asset_collect(&context->assets, context->directory, name, true, error));
            if (!slice_u32_u32_pair_map_has(context->assets.dims, name)) {
                *error = format("Image template {} needs a width and height in pixels", name);
                return false;
            }
        }
    }
    EACH (row, plan->icons) {
        struct symbols_icon_option icon = symbols_icon_of_row(
            icons_text(plan, row->sf), icons_text(plan, row->view_box),
            icons_text(plan, icon_path_id_raw_for_icon(row->path)), icons_text(plan, row->svg));
        if (icon.some && !icon.value.path.length && icon.value.svg.length)
            TRY(web_asset_collect(&context->assets, context->directory, format("assets/{}", icon.value.svg),
                                  true, error));
    }
    struct web_asset_flow *flow = nullptr;
    EACH (node, plan->nodes) {
        EACH (binding, sites_node_bindings(plan, node)) {
            if (!asset_binding(node, binding))
                continue;
            struct slice_option literal = native_tables_literal_string(plan, binding->expr);
            struct slice_set sources = {};
            if (literal.some)
                slice_set_add(&sources, literal.value);
            else
                web_asset_sources(&flow, plan, binding->expr, node->arm, &sources);
            EACH (source, sources) {
                struct slice name;
                if (!web_local_asset(*source, &name, nullptr))
                    continue;
                bool named = binding->id == GENERATED_PROP_ID_IMAGE_SOURCE && json_get(&templates, *source);
                if (named && literal.some)
                    continue;
                if (binding->id == GENERATED_PROP_ID_HEAD_IMAGE && !web_public_origin(context).length) {
                    *error = TEXT("A local head image needs app.origin, the public site address");
                    return false;
                }
                TRY(web_asset_collect(&context->assets, context->directory, name, !named, error));
            }
        }
    }
    return true;
}

struct slice web_public_origin(const struct web_projection *context) {
    struct json app = json_member(&context->manifest->json, TEXT("app"));
    struct json origin = json_member(&app, TEXT("origin"));
    struct web_url parsed;
    struct slice error;
    if (origin.kind == JSON_STRING && web_url_parse(origin.string, &parsed, &error)
        && slice_in(parsed.scheme, "http", "https") && !parsed.username.length && !parsed.password.some)
        return web_url_origin(&parsed);
    return (struct slice){};
}

static bool browser_source(struct web_projection *context, struct slice source, enum url_sink sink,
                           struct slice *url, struct slice *error) {
    struct url_refusal refusal;
    if (slice_starts(source, TEXT("symbol:"))
        || !url_admit_url_scheme(source, sink, (struct slice_list){}, &refusal)) {
        *error = TEXT("Use a supported browser URL or a local asset");
        return false;
    }
    struct slice name;
    if (!web_local_asset(source, &name, nullptr)) {
        *url = source;
        return true;
    }
    if (!context->directory.length) {
        *error = TEXT("Compile the web app from its Contract path to publish local assets");
        return false;
    }
    // Literal assets have already been required. A computed path can resolve through a redirect.
    TRY(web_asset_collect(&context->assets, context->directory, name, false, error));
    *url = web_asset_url_for(&context->assets.urls, source);
    return true;
}

bool web_media_url(struct web_projection *context, struct slice source, struct slice *url,
                   struct slice *error) {
    return browser_source(context, source, URL_SINK_MEDIA_SRC, url, error);
}

bool web_image_url(struct web_projection *context, struct slice source, bool preview, struct slice *url,
                   struct slice *error) {
    TRY(browser_source(context, source, URL_SINK_IMAGE_SRC, url, error));
    if (preview && slice_starts(*url, TEXT("/assets/"))) {
        struct slice origin = web_public_origin(context);
        if (!origin.length) {
            *error = TEXT("A local head image needs app.origin, the public site address");
            return false;
        }
        *url = format("{}{}", origin, *url);
    }
    return true;
}
