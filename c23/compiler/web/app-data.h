#ifndef COMPILER_WEB_APP_DATA_H
#define COMPILER_WEB_APP_DATA_H
#include "output.h"

static inline bool web_app_data_source(const struct plan *plan, struct slice name) {
    return !sources_host_owned_source(name) && !plan_fetch_named(plan, name) && !plan_module_named(plan, name);
}

bool web_specialize_data(struct plan *plan, const struct source_map *map, const struct manifest *manifest,
                         struct slice directory, struct web_build *build, struct slice *error);
bool web_rust_data(struct plan *plan, const struct source_map *map, const struct manifest *manifest,
                   struct slice directory, struct slice package, struct web_build *build, struct slice *error);
#endif
