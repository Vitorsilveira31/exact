#ifndef COMPILER_SELECTION_APK_DELIVERY_H
#define COMPILER_SELECTION_APK_DELIVERY_H
#include "apk-verify.h"
#include "../delivery/manifest.h"

#define APK_DELIVERY_HOST TEXT("host.android.v1")
#define APK_DELIVERY_FILES TEXTS(TEXT("app.plan"), TEXT("app.ibc"), TEXT("vectors.bin"))
#define APK_DELIVERY_LIB TEXT("lib/arm64-v8a/libexact_delivery.so")
#define APK_DELIVERY_BOOTSTRAP TEXT("assets/delivery.json")
#define APK_DELIVERY_EMBEDDED TEXT("assets/delivery-assets.json")

struct apk_delivery {
    struct delivery_config config;
    struct slice origin;
    bool has_min_schema, has_embedded_id;
};

bool apk_delivery_read(struct slice path, struct apk_delivery *out, struct slice *error);
bool apk_delivery_parse(struct slice raw, struct apk_delivery *out, struct slice *error);
struct slice apk_delivery_encode(const struct apk_delivery *bootstrap, bool include_id);
struct slice apk_delivery_id(const struct apk_delivery *bootstrap, struct delivery_blob_map files);
struct slice_set apk_delivery_plan_files(struct delivery_blob_map assets);
struct delivery_blob apk_delivery_blob(struct slice bytes);
bool apk_check_delivery(const struct apk_options *options, const struct apk_expected *expected,
                        struct slice tree, struct slice *error);
#endif
