// engine/core-plan/src/state/hooks.rs
#ifndef EXACT_CORE_PLAN_STATE_FAILURE_READ_H
#define EXACT_CORE_PLAN_STATE_FAILURE_READ_H
#include "../core-plan.h"

bool state_session_pending_more(struct state_session *self, struct slice name);
struct failure_target_slice_pair_option state_session_target_failure(struct state_session *self,
                                                                    struct slice name);
bool state_session_failure_read_target(struct state_session *self, const struct slot_id *slots,
                                       uint32_t count, struct size_option resource,
                                       struct size_option mutation, bool *out, struct slice *error);
struct u32_list state_session_component_use_chain(struct state_session *self, struct slot_id slot);
#endif
