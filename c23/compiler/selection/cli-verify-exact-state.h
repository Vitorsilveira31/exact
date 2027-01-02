// session/verify/src/canonical.rs and walk.rs (LLP 1196 D1a); bytes use the session arena.
#ifndef EXACT_SELECTION_CLI_VERIFY_EXACT_STATE_H
#define EXACT_SELECTION_CLI_VERIFY_EXACT_STATE_H
#include "../base/common.h"

struct verify_exact_state {
    struct slice bytes;
    struct u8_x32 digest;
};

struct verify_exact_entry {
    struct verify_exact_state state;
    uint32_t index;
};
LIST(verify_exact_entry_list, struct verify_exact_entry);

struct verify_exact_index {
    struct verify_exact_entry_list entries;
};

struct verify_exact_state verify_exact_state_make(struct slice_list components);
bool verify_exact_index_visit(struct verify_exact_index *self,
                              struct verify_exact_state state, uint32_t index,
                              uint32_t *existing);
bool verify_exact_replay_equal(struct slice left_observation, struct slice left_state,
                               struct slice right_observation, struct slice right_state);
#endif
