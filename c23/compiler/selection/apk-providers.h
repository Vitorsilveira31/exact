#ifndef COMPILER_SELECTION_APK_PROVIDERS_H
#define COMPILER_SELECTION_APK_PROVIDERS_H
#include "../modules/modules.h"

bool apk_linked_providers(struct slice app, const struct plan *plan, struct module_schema_list *schemas,
                          struct slice_slice_map *digests, struct slice *error);
struct slice_set apk_recorded(const struct plan *plan);
bool apk_push_used(const struct plan *plan);
struct slice apk_push_source(void);
struct slice_list apk_scanner_sources(bool views);
struct slice_list apk_maps_sources(enum level level);
bool apk_map_style(struct slice app, struct slice *out, struct slice *error);
bool apk_map_packed(const struct json *manifest, struct slice file, struct slice *error);
struct apk_stage_context;
bool apk_stage_link_providers(struct apk_stage_context *s, struct slice *error);
#endif
