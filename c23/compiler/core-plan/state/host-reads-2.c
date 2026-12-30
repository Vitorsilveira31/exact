// engine/core-plan/src/state/host_reads.rs
#include "../core-plan.h"

// host_reads.rs:243-249
bool state_session_set_intrinsic_size(struct state_session *self, struct slot_id id,
                                      struct f32_f32_pair_option size, struct core_verdict *error) {
    struct slot_id_f32_f32_pair_option_pair_list sizes = {};
    PUSH(&sizes, ((struct slot_id_f32_f32_pair_option_pair){id, size}));
    return state_session_set_intrinsic_sizes(self, sizes, error);
}
