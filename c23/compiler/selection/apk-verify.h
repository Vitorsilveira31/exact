#ifndef COMPILER_APK_VERIFY_H
#define COMPILER_APK_VERIFY_H
#include "android.h"

struct apk_archive;

struct apk_options {
    struct slice apk, app_dir, unstripped_android, unstripped_surface;
    struct slice_option package_override, world_override;
    bool host_dev, all_features, allow_cleartext, expect_dynamic_colours, expect_delivery;
    struct bool_option expect_native_views;
};

struct apk_expected {
    const struct manifest *manifest;
    const struct plan *plan;
    const struct apk_archive *apk;
    struct slice package, world, world_package;
    struct slice world_workspace, world_directory, world_baker;
    struct slice_list world_dependencies;
    struct slice_option version, build_number, network_xml, components;
    uint32_t min_sdk;
    bool allow_cleartext, local_calls, local_views, document, routes, pushes;
    struct bool_option unstripped_has_views;
    struct slice_slice_map protocol_routes, needed, exports;
    struct slice_set dex;
};

bool apk_verify(int argc, char **argv, struct slice *error);
#endif
