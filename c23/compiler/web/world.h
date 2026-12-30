// web/src/world.rs
#ifndef COMPILER_WEB_WORLD_H
#define COMPILER_WEB_WORLD_H
#include "projection.h"

bool web_worlds_prepare(struct web_projection *page, struct slice *error);
bool web_world_source(struct slice source);
bool web_world_row(struct web_projection *page, const struct resources_row *row, struct builder *out,
                   struct slice *error);
bool web_world_canvas(struct web_projection *page, uint32_t site, bool touch, bool cursor,
                      struct slice *error);
bool web_world_runtime(struct web_projection *page, struct builder *script, struct slice *error);
bool web_world_send(struct web_projection *page, const struct slice args[5], struct slice *out,
                    struct slice *error);
bool web_world_values(struct web_projection *page, uint32_t site, uint32_t node, struct slice guard,
                      struct builder *values, struct builder *updates,
                      bool (*depends)(struct web_projection *, struct plan_code, bool), struct slice *error);
#endif
