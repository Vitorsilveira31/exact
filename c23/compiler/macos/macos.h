// The bundle metadata and resource stage shared by AppKit builds (LLP 1252 D1).
#ifndef COMPILER_MACOS_H
#define COMPILER_MACOS_H
#include "../base/common.h"

struct plan;

struct macos_window {
    double width, height, min_width, min_height;
    bool keep_running, compact_toolbar, hidden_title;
    struct u32_x2_option background;
};

struct macos_app_config {
    struct slice name, bundle_id, version, build_number, minimum_os, lang, start_url;
    struct macos_window window;
    bool accessory, explicit_otp_autofill, allows_local_networking, allows_arbitrary_loads;
    bool store, mcp_relay, worker_engine, keyboard_navigation, prewarm_reader;
    struct slice_list url_schemes, launch, store_sources;
    struct slice_option workspace, rust_package;
    struct u16_option hover_delay_ms, focus_delay_ms;
    struct json document;
    struct slice_json_map info_keys;
};

struct macos_plist_options {
    bool fonts, icon;
    struct slice_option framed_digest;
    struct slice_list languages, callbacks, service_types;
    struct slice_slice_map purposes;
};

bool macos_parse_config(const struct json *manifest, struct slice slug, struct macos_app_config *out,
                        struct slice *error);
struct slice macos_executable_name(const struct macos_app_config *config);
bool macos_validate_config(const struct macos_app_config *config, struct slice *error);
// Pass a null plan to render metadata alone. Options are the build's resolved assets and package declarations.
bool macos_render_info_plist(const struct macos_app_config *config, const struct plan *plan,
                             const struct macos_plist_options *options, struct slice *xml,
                             struct slice *error);

struct u8_list macos_bundle_plan(const struct plan *plan, struct slice_option *framed_digest);
bool macos_app_icon(struct slice app, const struct json *manifest, struct u8_list *out, struct slice *error);

// Compile a Contract entry and create a new Contents directory. The parent directory must already exist.
bool macos_compile_stage(struct slice contract, struct slice contents, struct slice *executable_name,
                         struct slice *error);
bool macos_compile_stage_with_plan(struct slice contract, struct slice contents,
                                   struct slice *executable_name, struct plan *plan,
                                   struct slice *error);
bool macos_compile_plan(struct slice contract, struct slice target, struct plan *plan,
                        struct slice *error);

// The caller owns a private, empty Contents directory. Discard the stage on any failure.
// On success link the executable under MacOS/, then sign and publish the resulting bundle.
bool macos_stage_bundle(struct slice app_dir, struct slice contents, const struct plan *plan,
                        struct slice *executable_name, struct slice *error);
bool macos_stage_resources(struct slice app_dir, struct slice contents, const struct json *manifest,
                           struct slice *error);
#endif
