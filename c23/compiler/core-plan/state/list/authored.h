// engine/core-plan/src/state/list/feedback.rs
#pragma once
#include "../../core-plan.h"

#if EXACT_ENGINE_DEVELOPMENT
struct slot_id_option state_session_authored_row(struct state_session *self, struct slice list_id,
                                                 const struct plan_value *key, const struct plan_value *outer);
bool state_session_place_authored_lists(struct state_session *self, bool *moved,
                                        struct action_fault_u32_event_error_trap *error);
#endif
