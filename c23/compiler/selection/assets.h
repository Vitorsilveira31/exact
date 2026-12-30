#ifndef COMPILER_SELECTION_ASSETS_H
#define COMPILER_SELECTION_ASSETS_H
#include "../driver/driver.h"

// Inputs shared by the mobile builders.
bool selected_streams(const struct manifest *manifest, const struct plan *plan, struct slice *out, struct slice *error);
bool selected_streams_for_build(const struct manifest *manifest, const struct plan *plan,
                                bool development, struct slice *out, struct slice *error);
struct u8_list selected_launch(const struct plan *plan, struct u8_list bytes, struct slice streams);
bool apple_vectors(const struct plan *plan, struct u8_list *out, struct slice *error);
bool selected_vectors(const struct plan *plan, bool apple, struct u8_list *out, struct slice *error);
bool android_manifest(struct slice app, struct manifest *out, struct slice *error);
bool android_package(struct slice raw, struct slice *out, struct slice *error);
bool android_identity(const struct manifest *manifest, bool play, struct slice *package,
                      struct slice *code, struct slice *version, struct slice *error);
bool android_settings(struct slice app, bool play, struct slice *out, struct slice *error);
bool android_stage_icon(struct slice app, struct slice destination, struct slice *error);
int assets_run(int argc, char **argv);
#endif
