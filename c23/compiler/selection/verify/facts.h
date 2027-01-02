// session/verify/src/facts.rs; inputs supplied by the CLI to claim assembly.
#ifndef EXACT_SELECTION_VERIFY_FACTS_H
#define EXACT_SELECTION_VERIFY_FACTS_H

#include "urls.h"

enum verify_fact_replay_status : uint8_t {
    VERIFY_FACT_REPLAY_NOT_PROVIDED,
    VERIFY_FACT_REPLAY_UNCONFIRMED,
    VERIFY_FACT_REPLAY_CONFIRMED,
};

// `CONFIRMED` means the fresh session matched the walk key and produced the recorded
// checkpoint and input sequence. `reason` explains an absent or failed confirmation.
struct verify_fact_replay {
    enum verify_fact_replay_status status;
    uint64_t walk_key;
    uint64_t replay_key;
    bool panicked_at_last_input;
    struct slice reason;
    struct slice_list inputs;
    struct slice checkpoint;
    struct slice test_contract;
};

enum verify_fact_panic_status : uint8_t {
    VERIFY_FACT_PANIC_NOT_OBSERVED,
    VERIFY_FACT_NO_PANIC,
    VERIFY_FACT_PANIC_OBSERVED,
};

struct verify_fact_panic {
    enum verify_fact_panic_status status;
    size_t count;
    struct slice first_path;
    struct slice first_message;
    // Key immediately before the final input that panicked.
    uint64_t before_key;
    struct verify_fact_replay replay;
};

// Caller projection of one candidate's already-confirmed replay. `candidate_index` is the
// index in walk->requests.candidates; inputs are the actual recorded session inputs, not a
// reconstruction from candidate->path. The checkpoint must equal candidate->replay_checkpoint.
struct verify_fact_request_witness {
    uint32_t candidate_index;
    struct slice_list inputs;
    struct slice checkpoint;
    struct slice test_contract;
};

struct verify_fact_inputs {
    // Result of verify_url_adapter_claim(...), including its fresh-session and Contract replay.
    const struct verify_url_claim *urls;
    // Replay results for the first unnamed control and the first unreached route. The caller
    // finds each candidate in walk order and fills keys, outcome, recorded inputs and checkpoint.
    const struct verify_fact_replay *controls;
    const struct verify_fact_replay *reachability;
    // The runner must explicitly distinguish an unobserved panic check from a clean one.
    const struct verify_fact_panic *panic;
    // Scene-input gaps and candidate replay projections from the failure-probe integration.
    struct slice_list scene_limits;
    const struct verify_fact_request_witness *request_witnesses;
    size_t request_witness_count;
    // Same plan-level predicate as lib.rs `has_app_sources(plan)`, used by both claims.
    bool app_calls_checked;
};

#endif
