// Static release documents from a validated web plan (LLP 1172.011 E1, E14).
#ifndef COMPILER_WEB_OUTPUT_H
#define COMPILER_WEB_OUTPUT_H
#include "../driver/driver.h"

struct web_recording;
struct web_build {
    struct compile_session *check_session;
    bool environment_error, game;
    struct slice_slice_map files;
    struct slice_u32_map statuses;
    struct json head_policies;
    struct web_recording *recording;
    struct json reader_policies;
    struct slice reader_worker;
    struct json_list findings;
    struct json address_refusal;
    struct json control_needs;
    struct json route_loading, static_route_reasons;
    struct json regions;
    struct u32_set readonly_sites;
    bool local_workers;
    struct slice_list layout_warnings;
};

void web_refusal(struct json_list *findings, struct slice id, struct slice class, struct slice error,
                 struct slice fix, struct json range, bool private_map);
void web_warning(struct json_list *findings, struct slice id, struct slice message, struct slice doc,
                 struct json range);
bool web_compile_publication(struct slice contract, struct port_compiled *compiled, struct slice *directory,
                             struct slice *error);
bool web_compile_site(struct slice contract, struct web_build *build, struct slice *error);

// Both calls run in the compiler arena. The map of relative paths to bytes changes only on success.
// Use the path entry point when the app refers to local assets.
bool web_static_documents(const struct plan *plan, const struct manifest *manifest,
                          struct slice_slice_map *files, struct slice *error);
bool web_compile_static(struct slice contract, struct slice_slice_map *files, struct slice *error);
bool web_publish_new(struct slice directory, struct slice_slice_map files, struct slice *error);
#endif
