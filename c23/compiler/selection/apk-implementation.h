// modules/schema/src/local/release.rs
#ifndef COMPILER_SELECTION_APK_IMPLEMENTATION_H
#define COMPILER_SELECTION_APK_IMPLEMENTATION_H
#include "../modules/modules.h"

bool mobile_implementation(struct slice app, struct slice package, const struct plan *plan,
                           enum modules_target target, struct local_interface *unit, struct slice *digest,
                           bool *uses_swift_sdk, struct slice *error);
struct slice mobile_projection(struct slice digest, const struct local_interface *unit);
bool apk_implementation(struct slice app, struct slice package, const struct plan *plan,
                        struct module_schema *schema, struct slice *digest, struct slice *error);
#endif
