#ifndef COMPILER_WEB_MODULE_PACKAGES_H
#define COMPILER_WEB_MODULE_PACKAGES_H
#include "projection.h"

struct slice web_modules_digest(struct slice_slice_map files);
bool web_standard_provider(struct web_projection *context, struct slice package, struct slice extension,
                           struct slice_slice_map *interfaces, struct slice *path, struct slice *error);
bool web_module_config(const struct web_projection *context, struct slice package, struct slice extension,
                       struct json *configs, struct slice *error);
bool web_interface_provider(const struct web_projection *context, struct slice package,
                            struct slice extension, struct slice_slice_map *files, struct slice *error);
#endif
