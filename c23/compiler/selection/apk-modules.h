#ifndef COMPILER_SELECTION_APK_MODULES_H
#define COMPILER_SELECTION_APK_MODULES_H
#include "apk-verify.h"

bool apk_modules(const struct apk_options *options, struct apk_expected *expected, struct slice *error);
bool apk_release_record(struct slice app, const struct plan *plan, struct slice_option *record, struct slice *error);

// Serialization only. Struct members keep their declaration order on the wire.
static inline void apk_field(struct json *object, struct slice key, struct json value) {
    PUSH(&object->object, {key, value});
}

bool apk_valid_scheme(struct slice scheme);
bool apk_protocol_routes(const struct json *manifest, struct slice_slice_map *out, struct slice *error);
bool apk_validate_protocol(const struct plan *plan, struct slice_slice_map routes, bool *document, struct slice *error);
bool apk_module_manifest(struct slice app, struct json *out, struct slice *error);
#endif
