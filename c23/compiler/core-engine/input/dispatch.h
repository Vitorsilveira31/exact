// engine/core-engine/src/input/controls.rs
#pragma once
#include "../core-engine.h"

#if EXACT_ENGINE_DEVELOPMENT || (EXACT_DYNAMIC_HOST && !EXACT_NATIVE)
enum event_kind input_field_kind(const struct field_action *action);
#endif

#if EXACT_ENGINE_DEVELOPMENT || (CORE_ENGINE_FORM_CONTROLS && EXACT_DYNAMIC_HOST && !EXACT_NATIVE)
bool input_take_terminal_dialog_change(struct core_engine_core_engine *self);
bool input_close_terminal_modal_silently(struct core_engine_core_engine *self, struct slice modal_id);
bool input_dialog_target(struct core_engine_core_engine *self, const struct properties_properties *props,
                         bool dismissal);
enum verdict input_dispatch_dialog(struct core_engine_core_engine *self, struct slot_id invoker,
                                   const struct dialog_input *input, struct api_write_list *writes,
                                   bool (*stale)(void *, struct core_engine_core_engine *), void *stale_ctx);
#endif

#if EXACT_DYNAMIC_HOST && !EXACT_NATIVE
enum verdict input_dispatch_field(struct core_engine_core_engine *self, uint32_t node,
                                  const struct field_action *action, struct api_write_list *writes);
#if CORE_ENGINE_FORM_CONTROLS
enum verdict input_dispatch_shown_control(struct core_engine_core_engine *self, uint32_t node,
                                          struct slot_id id, const struct field_action *action,
                                          struct api_write_list *writes);
#endif
#endif

#if EXACT_ENGINE_DEVELOPMENT
enum verdict input_authored_pick(struct core_engine_core_engine *self, uint32_t node, struct slice_option wire,
                                 struct api_write_list *writes);
#endif
