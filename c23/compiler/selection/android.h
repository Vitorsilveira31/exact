#ifndef COMPILER_SELECTION_ANDROID_H
#define COMPILER_SELECTION_ANDROID_H
#include "assets.h"
#include "queries.h"
struct u32_option android_ndk_limit(const struct json *config);
bool android_window_extensions(const struct plan *plan);
void android_stage_flags(const struct plan *plan, struct builder *out);

bool android_profile(const struct plan *plan, struct slice app, struct slice *out, struct slice *error);
bool android_check_entries(struct slice apk, struct slice *error);
bool android_world_table(struct slice app, struct slice destination, struct slice *metadata, struct slice *error);

bool android_single_line_inputs(const struct plan *plan);
bool android_field_length(const struct plan *plan);
bool android_keyboard(const struct plan *plan);
bool android_child_order(const struct plan *plan);
bool android_image_data(const struct plan *plan);
bool android_material_backdrop(const struct plan *plan);
bool android_gestures(const struct plan *plan);
bool android_bound_shapes(const struct plan *plan);
bool android_bound_dashes(const struct plan *plan);
bool android_bound_outlines(const struct plan *plan);
bool android_tap_positions(const struct plan *plan);
bool android_fixed_text(const struct plan *plan);
bool android_viewport_scheme(const struct plan *plan);
bool android_offset_wake(const struct plan *plan);
bool android_shared_streams(const struct plan *plan);
#endif
