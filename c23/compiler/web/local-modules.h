#ifndef COMPILER_WEB_LOCAL_MODULES_H
#define COMPILER_WEB_LOCAL_MODULES_H
#include "projection.h"

struct slice web_local_pinned(void);
struct slice web_local_pinned_split(void);
bool web_bundle_app_web_dir(struct slice directory, struct slice_slice_map *files, struct slice *error);
bool web_bundler_path(struct slice *out, struct slice *error);
bool web_local_bundle_files(struct web_projection *context, struct slice package, struct json *views,
                            struct slice_set *grants, struct json *batches, struct slice *path,
                            struct slice *error);
bool web_local_handler(const struct plan *plan, const struct handlers_row *row, struct slice press,
                       struct slice *out, struct slice *error);
bool web_module_event_shape(const struct plan *plan, uint32_t id, uint32_t depth, struct json *out,
                            struct slice *error);
#endif
