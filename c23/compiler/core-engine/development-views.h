#ifndef COMPILER_CORE_ENGINE_DEVELOPMENT_VIEWS_H
#define COMPILER_CORE_ENGINE_DEVELOPMENT_VIEWS_H
#include "core-engine.h"

#if EXACT_ENGINE_DEVELOPMENT
bool dev_load_views(const struct source_map *map, const struct plan *plan, struct slice_views_view_map *out,
                    struct slice *error);
struct slice_option dev_view_name(struct core_engine_core_engine *self, struct slot_id id,
                                  const struct snapshot_snapshot *scene, uint32_t node);
const struct binding *dev_view_binding(struct core_engine_core_engine *self, struct slot_id id,
                                       enum event_kind kind);
struct u32_option dev_view_handler(struct core_engine_core_engine *self, struct slot_id id, struct slice event);
struct verdict_option dev_deliver_view_message(struct core_engine_core_engine *self, struct slot_id id,
                                              enum event_kind kind, struct f64_x2_option offset,
                                              struct api_write_list *writes);
bool dev_view_mount(struct core_engine_core_engine *self, uint32_t node, struct slice event,
                    uint32_t *out, struct slice *error);
bool dev_control_name(struct core_engine_core_engine *self, uint32_t node,
                      struct slice_option *out, struct slice *error);
bool dev_named_controls(struct core_engine_core_engine *self, struct slice name,
                        struct u32_list *out, struct slice *error);
enum verdict dev_authored_view_event(struct core_engine_core_engine *self, const struct view_event *sent,
                                     struct api_write_list *writes);
#endif
#endif
