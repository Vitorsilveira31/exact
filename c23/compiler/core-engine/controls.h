#ifndef EXACT_CORE_ENGINE_CONTROLS_H
#define EXACT_CORE_ENGINE_CONTROLS_H
#include "core-engine.h"

#if EXACT_NATIVE
struct external_href_outcome core_engine_core_engine_live_external_href(
    struct core_engine_core_engine *self, struct scene_target target);
enum verdict core_engine_core_engine_set_native_intrinsic(struct core_engine_core_engine *self,
                                                          struct scene_target target,
                                                          struct f32_f32_pair size,
                                                          struct f32_option baseline);
#endif
#if CORE_ENGINE_FORM_CONTROLS
bool core_engine_core_engine_edit_control(struct core_engine_core_engine *self, uint32_t node,
                                          struct control_edit edit, bool *out, struct slice *error);
#endif
#endif
