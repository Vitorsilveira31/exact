// Standalone web publication (web/src/build_record.rs).
#ifndef COMPILER_WEB_PUBLISH_H
#define COMPILER_WEB_PUBLISH_H
#include "output.h"

struct web_asset_cache;
struct web_projection;
struct web_recording {
    struct slice app; // The app directory.
    struct slice toolchain;
    struct slice key; // Precomputed inputs_sha256, if any.
    struct slice encoded_plan;
    struct slice_slice_map inputs; // App-relative paths to source bytes.
    const struct web_asset_cache *assets;
    struct slice app_data_wasm_sha256;
    struct slice_list enumerated_urls;
    struct slice delivery_canonical, fragment;
    bool development, session_selection, agent_manifest;
    struct slice_option previous, element;
    struct slice history;
    bool embed, has_fragment, app_source_maps, test_hooks, report_closure;
    struct json source_maps, closure;
    const struct plan *plan;
    struct json_list *findings;
    const struct plan *witness_plan;
};

struct json web_build_receipt(struct slice contract, struct slice out, const struct web_recording *recording,
                              int64_t started);
struct slice web_publication_key(const struct web_recording *recording);
bool web_release_plan(const struct web_projection *page, struct slice *bytes, struct slice *error);
bool web_record_inputs(const struct web_projection *page, const struct source_map *map, struct slice *error);

// Publish a fresh directory or replace a verified publication from the same app.
bool web_publish_recorded(struct slice directory, struct slice_slice_map files,
                          const struct web_recording *recording, struct slice *error);
#endif
