#ifndef COMPILER_SELECTION_APK_RESOURCES_H
#define COMPILER_SELECTION_APK_RESOURCES_H
#include "apk-verify.h"
#include "apk.h"

extern const struct slice_list APK_PLATFORM;
struct slice_slice_map apk_package_extensions(const struct plan *plan);
struct slice_set apk_app_modules(const struct plan *plan);
bool apk_module_slug(struct slice id, struct slice *slug, struct slice *error);
bool apk_packaged(const struct apk_archive *apk, bool assets, struct slice_slice_map *out, struct slice *error);
bool apk_resource_record(struct json *files, const struct apk_entry *item, struct slice *error);
bool apk_component_bytes(struct slice hex, struct u8_x32 *out, struct slice *error);
struct slice apk_release_class(struct slice release, struct slice resources, struct slice_option notices,
                               const struct u8_x32 *components, struct json services, struct slice_option keep);
bool apk_resources(const struct apk_expected *expected, struct slice *error);
#endif
