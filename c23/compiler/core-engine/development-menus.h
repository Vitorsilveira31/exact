// engine/core-engine/src/development/{focus,menus}.rs
#ifndef COMPILER_ENGINE_DEVELOPMENT_MENUS_H
#define COMPILER_ENGINE_DEVELOPMENT_MENUS_H
#include "core-engine.h"

#if EXACT_ENGINE_DEVELOPMENT
static inline struct slot_id_u32_pair dev_mount(const struct text_node *row,
                                                const struct core_plan_paint_reader *style) {
    struct u32_option list = core_plan_paint_reader_list_generation(style, row->id);
    return (struct slot_id_u32_pair){row->id, list.some ? list.value : row->mount_generation};
}

static inline struct u32_option dev_visible_mount(struct core_engine_core_engine *self, struct slot_id id) {
    return core_engine_core_engine_visible_mount(self, id);
}

struct u32_option dev_shown_mount(struct core_engine_core_engine *self, const struct reader_projection *reader,
                                  struct screen_shown *shown, struct slot_id id);
bool dev_unseen(struct core_engine_core_engine *self, const struct reader_projection *reader, struct slot_id id);
struct u32_option dev_focusable_mount(struct core_engine_core_engine *self, struct slot_id id);
struct slot_id_u32_pair_option dev_focus_mount(struct core_engine_core_engine *self, struct slot_id id);
struct u32_option dev_authored_focus(struct core_engine_core_engine *self);
enum verdict dev_authored_key(struct core_engine_core_engine *self, uint32_t node, struct slice key,
                              struct api_write_list *writes);
enum verdict dev_transfer_focus(struct core_engine_core_engine *self, struct slot_id_u32_pair_option target,
                                struct api_write_list *writes);
bool dev_settle_focus(struct core_engine_core_engine *self, struct api_write_list *writes,
                      bool *work, enum verdict *error);
bool dev_settle_popovers(struct core_engine_core_engine *self, struct api_write_list *writes,
                         bool *work, enum verdict *error);
struct verdict_option dev_authored_back(struct core_engine_core_engine *self, struct api_write_list *writes);
struct verdict_option dev_authored_activation(struct core_engine_core_engine *self, struct slot_id id,
                                              const struct api_event *event, struct api_write_list *writes);
#endif
#endif
