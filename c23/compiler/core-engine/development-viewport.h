// engine/core-engine/src/development/{viewport,offline_images}.rs
#pragma once
#include "core-engine.h"

#if EXACT_ENGINE_DEVELOPMENT
enum event_kind dev_pointer_kind(enum touch_phase phase);
struct slice_option dev_unpresented_command(struct core_engine_core_engine *self);
struct slice_option dev_copied_text(struct core_engine_core_engine *self);
void dev_test_offline_images(struct core_engine_core_engine *self);
enum verdict dev_settle_offline_images(struct core_engine_core_engine *self,
                                       struct api_write_list *writes, size_t *rounds);
enum verdict dev_present_authored(struct core_engine_core_engine *self, enum verdict verdict,
                                  struct api_write_list *writes);
bool dev_reveal_element(struct core_engine_core_engine *self, struct plan_value_list args,
                        struct api_write_list *writes, struct slot_id_list_option *out, enum verdict *error);
bool dev_pointer_mount(struct core_engine_core_engine *self, uint32_t node, struct u32_option *out,
                       enum verdict *error);
struct bool_option dev_test_scroll_horizontal(struct core_engine_core_engine *self, uint32_t node);
bool dev_test_takes_finger(struct core_engine_core_engine *self, uint32_t node);
bool dev_test_answers_drag(struct core_engine_core_engine *self, uint32_t node, bool horizontal, int depth);
enum verdict dev_authored_touch(struct core_engine_core_engine *self, struct touch touch,
                                struct api_write_list *writes);
enum verdict dev_authored_reveal(struct core_engine_core_engine *self, uint32_t node,
                                 struct api_write_list *writes);
#endif
