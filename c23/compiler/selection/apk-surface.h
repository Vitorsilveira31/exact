// modules/schema/src/local/release.rs
#ifndef COMPILER_SELECTION_APK_SURFACE_H
#define COMPILER_SELECTION_APK_SURFACE_H
#include "../modules/modules.h"

bool mobile_closure(enum modules_target target, struct slice app_id, const struct json *manifest,
                    struct module_schema_list schemas, struct slice_set locals, struct json *surface,
                    struct json *grants, bool *process_run, struct slice *error);
bool mobile_record(enum modules_target target, struct slice app_id, const struct json *manifest,
                   struct module_schema_list schemas, struct slice_set locals, struct slice_slice_map digests,
                   struct slice_slice_map pins, struct slice_slice_map routes, struct json *release,
                   struct slice *error);
#endif
