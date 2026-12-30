// The app's WebAssembly surface module and its worker (LLP 1009 D17).
#ifndef COMPILER_WEB_WORLD_MODULE_H
#define COMPILER_WEB_WORLD_MODULE_H
#include "../driver/driver.h"

struct slice web_surface_type(const struct sites *sites, uint32_t id, uint32_t index);
// The two hosts check the same Surface declarations and argument signatures.
bool surface_metal_bake(struct slice sdk, struct slice app, struct slice out, struct slice cache,
                        const struct plan *plan, const struct sites *sites, struct slice_slice_map rows,
                        bool simulator, struct json *dependencies, struct json *patches, struct slice *error);
bool web_world_module(struct slice directory, struct slice app_id, const struct plan *plan, const struct sites *sites,
                      struct slice_slice_map rows, struct slice_slice_map *files, struct slice_slice_map *inputs,
                      struct slice *error);

#endif
