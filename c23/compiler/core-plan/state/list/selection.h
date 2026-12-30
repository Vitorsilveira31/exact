#ifndef EXACT_CORE_PLAN_STATE_LIST_SELECTION_H
#define EXACT_CORE_PLAN_STATE_LIST_SELECTION_H
#include "../../core-plan.h"

#if EXACT_IOS && CORE_PLAN_LIST_SELECTION
bool list_list_read_editing(struct list_list *self, const struct plan *p, struct core_eval_scope *scope,
                            struct trap *error);
#endif

#if CORE_PLAN_LIST_SELECTION
bool state_session_set_row_selected(struct state_session *self, struct slot_id target, bool selected,
                                    struct f64_option now,
                                    struct u32_list_action_fault_u32_event_error_trap_result *out);
#endif
#endif
