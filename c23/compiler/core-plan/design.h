// engine/core-plan/src/state/hooks.rs
#ifndef COMPILER_CORE_PLAN_DESIGN_H
#define COMPILER_CORE_PLAN_DESIGN_H
#include "core-plan.h"

#if EXACT_ENGINE_DEVELOPMENT
bool state_session_replace_design_plan(bool data, uint32_t select, struct state_session *self,
                                       struct plan *plan, struct core_plan_links links,
                                       struct slot_id_list roots, struct slice *error);
#endif
#endif
