// Local assets in a static web publication (LLP 1240.006 D1).
#ifndef COMPILER_WEB_ASSETS_H
#define COMPILER_WEB_ASSETS_H
#include "../base/file.h"
#include "../base/outside.h"

struct web_asset_stamp {
    uint64_t device, node;
    int64_t seconds, nanos;
    uint64_t len;
    bool is_dir;
};

struct web_emitted_asset {
    struct slice path;
    struct web_asset_stamp stamp;
    struct size_option brotli;
};

struct web_fingerprint {
    struct web_asset_stamp stamp;
    struct slice digest, published_path;
    struct slice_option woff2_digest;
    struct u32_u32_pair_option dims;
    bool inspected, icon;
    const struct web_emitted_asset *emitted;
};
MAP(web_asset_cache, struct slice, struct web_fingerprint, slice_order);

struct web_assets {
    struct slice_slice_map urls;
    struct slice_u32_u32_pair_map dims;
    struct slice_slice_map files; // Published path to bytes, including embedded zeroes.
    struct web_asset_cache fingerprints;
    struct web_image_requests *requests;
    size_t reads, hashed;
};

struct web_projection;
struct slice web_public_origin(const struct web_projection *context);
bool web_image_url(struct web_projection *context, struct slice source, bool preview, struct slice *url,
                   struct slice *error);
bool web_media_url(struct web_projection *context, struct slice source, struct slice *url,
                   struct slice *error);
bool web_asset_literals(struct web_projection *context, struct slice *error);
bool web_app_head(struct web_projection *context, struct slice *html, struct json_list *findings,
                  struct slice *error);

bool web_local_asset(struct slice source, struct slice *name, struct slice *suffix);
struct slice web_hashed_path(struct slice name, struct slice digest);
struct slice web_asset_url_for(const struct slice_slice_map *urls, struct slice source);
bool web_asset_stamp_read(struct slice path, bool follow, struct web_asset_stamp *out,
                          struct file_error *error);
struct slice web_published_digest(const struct web_fingerprint *file);
bool web_asset_installed(struct web_fingerprint *file, struct slice staged, struct slice published,
                         struct size_option brotli, struct file_error *error);
bool web_asset_reuse(const struct web_fingerprint *file, struct slice to, uint64_t *length,
                     struct size_option *brotli, struct file_error *error);
void web_assets_fingerprint(struct sha256 *digest, const struct web_asset_cache *cache,
                            const struct slice_slice_map *inputs);

// The app directory is canonical. An optional source can instead be served by a redirect.
bool web_asset_collect(struct web_assets *assets, struct slice app, struct slice name, bool required,
                       struct slice *error);
void web_asset_request(struct web_assets *assets, struct slice source, uint32_t site);
// Check after adding concrete pages, redirects and external route declarations.
bool web_assets_check(struct web_projection *context, struct slice *error);
#endif
