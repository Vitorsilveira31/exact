// engine/core-plan/src/state/delivered.rs
#include "../core-plan.h"

// delivered.rs:422-424
struct plan_value_option state_session_decode_http(struct state_session *self,
                                                   struct core_data_capability cap, struct u8_list body) {
    struct plan_value_core_data_failure_result answer = state_session_http_answer(self, cap, body);
    if (!answer.ok)
        return (struct plan_value_option){};
    return (struct plan_value_option){true, answer.value};
}
