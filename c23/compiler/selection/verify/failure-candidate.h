// session/verify/src/failure_replay.rs; retained candidates require independent replay.
#ifndef EXACT_SELECTION_VERIFY_FAILURE_CANDIDATE_H
#define EXACT_SELECTION_VERIFY_FAILURE_CANDIDATE_H

// Production failure evidence retained until a suggested test can consume it.
struct verify_candidate {
    // Failure-view target: 0 resource, 1 tail, 2 mutation.
    int kind;
    struct slice target;
    uint32_t target_index;
    struct verify_input_list path;
    uint64_t base, key;
    bool call;
    int failure_kind;
    struct verify_work work;
    bool replayed;
    struct slice_list replay_inputs;
    struct slice replay_checkpoint;
    struct json replay_screen;
    struct json replay_record;
    struct slice test_contract;
};
LIST(verify_candidate_list, struct verify_candidate);

enum verify_failure_replay_status : uint8_t {
    VERIFY_FAILURE_REPLAYED,
    VERIFY_FAILURE_REPLAY_UNKNOWN,
    VERIFY_FAILURE_REPLAY_VIOLATION,
};

struct verify_failure_replay_result {
    enum verify_failure_replay_status status;
    struct slice why;
    struct slice checkpoint;
    struct slice_list inputs;
    struct json screen;
    struct json record;
    struct slice test_contract;
};

static struct verify_failure_replay_result
verify_failure_candidate_reproduce(struct verify_app *app, struct verify_world *world,
                                   const struct verify_candidate *candidate);

#endif
