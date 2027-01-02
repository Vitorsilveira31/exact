// session/verify/src/failure_replay.rs: Candidate::reproduce_observed and admission.
// Included by failure-replay.inc after its candidate and session helpers.
#include "failure_view.h"
#include "facts.h"

LIST(verify_failure_request_witness_list, struct verify_fact_request_witness);

// Feed the facts projection only inputs and checkpoints captured by a completed replay.
static struct verify_failure_request_witness_list
verify_failure_candidate_request_witnesses(const struct verify_request_checks *checks) {
    struct verify_failure_request_witness_list witnesses = {};
    for (uint32_t i = 0; i < checks->candidates.count; i++) {
        const struct verify_candidate *candidate = &checks->candidates.at[i];
        if (!candidate->replayed)
            continue;
        PUSH(&witnesses, ((struct verify_fact_request_witness){
                             .candidate_index = i,
                             .inputs = candidate->replay_inputs,
                             .checkpoint = candidate->replay_checkpoint,
                             .test_contract = candidate->test_contract,
                         }));
    }
    return witnesses;
}

static struct verify_failure_target_option
verify_failure_candidate_target(const struct verify_candidate *candidate) {
    enum verify_failure_target_kind kind;
    switch (candidate->kind) {
    case 0:
        kind = VERIFY_FAILURE_TARGET_RESOURCE;
        break;
    case 1:
        kind = VERIFY_FAILURE_TARGET_TAIL;
        break;
    case 2:
        kind = VERIFY_FAILURE_TARGET_MUTATION;
        break;
    default:
        return (struct verify_failure_target_option){};
    }
    return (struct verify_failure_target_option){
        true, {kind, candidate->target_index}};
}

static struct slice verify_failure_candidate_missing_view(struct verify_failure_target target) {
    if (target.kind == VERIFY_FAILURE_TARGET_TAIL)
        return TEXT("declare a named failure view under the target's `failedMore` guard");
    return TEXT("declare a named failure view under the target's `failed` guard");
}

// Recheck a retained candidate in a fresh engine, then inject through a distinct
// client session. Admit only an executed failure with the expected absent witness,
// post-failure key, checkpoint, and record.
static struct verify_failure_replay_result
verify_failure_candidate_reproduce(struct verify_app *app, struct verify_world *world,
                                   const struct verify_candidate *candidate) {
    struct verify_failure_target_option target_option =
        verify_failure_candidate_target(candidate);
    if (!target_option.some)
        return (struct verify_failure_replay_result){
            VERIFY_FAILURE_REPLAY_UNKNOWN, TEXT("the candidate has an unknown failure target kind")};
    struct verify_failure_target target = target_option.value;
    struct slice_option witness = verify_failure_witness(app->plan, target);
    if (!witness.some)
        return (struct verify_failure_replay_result){
            VERIFY_FAILURE_REPLAY_UNKNOWN, verify_failure_candidate_missing_view(target)};

    struct core_engine_core_engine *engine = nullptr;
    struct verify_collection_engine *collection = nullptr;
    struct slice error = {};
    if (!verify_make_engine(app, &engine, &collection, &error))
        return (struct verify_failure_replay_result){VERIFY_FAILURE_REPLAY_UNKNOWN, error};

    struct slice_list unanswered = {};
    struct verify_release released = {};
    struct verify_drive_result replay = {};
    if (!verify_drive_engine(app, world, engine, collection, &unanswered, &candidate->path,
                             &released, true, &replay, &error))
        return (struct verify_failure_replay_result){VERIFY_FAILURE_REPLAY_UNKNOWN, error};
    if (!replay.ok)
        return (struct verify_failure_replay_result){VERIFY_FAILURE_REPLAY_UNKNOWN, replay.error};
    if (replay.observed.key != candidate->base)
        return (struct verify_failure_replay_result){
            VERIFY_FAILURE_REPLAY_VIOLATION,
            TEXT("the session reached a different state before delivery")};

    const struct verify_work *work = nullptr;
    struct verify_call *call = nullptr;
    struct verify_settle_opts opts = {};
    if (candidate->call) {
        opts.has_stop_at = true;
        opts.stop_at = candidate->work.ticket;
        released = (struct verify_release){};
        if (!verify_make_engine(app, &engine, &collection, &error)
            || !verify_drive_engine_opts(app, world, engine, collection, &unanswered, &candidate->path,
                                         &released, false, opts, app->exact_state, &replay, &error))
            return (struct verify_failure_replay_result){VERIFY_FAILURE_REPLAY_UNKNOWN, error};
        if (!replay.ok)
            return (struct verify_failure_replay_result){VERIFY_FAILURE_REPLAY_UNKNOWN, replay.error};
        call = verify_call_find(&released.calls, candidate->work.ticket);
        if (!call || !slice_equal(call->target, candidate->work.target)
            || !slice_equal(call->source, candidate->work.url)
            || call->args.count != candidate->work.body_bytes.count
            || (call->args.count
                && memcmp(call->args.at, candidate->work.body_bytes.at, call->args.count) != 0)) {
            return (struct verify_failure_replay_result){
                VERIFY_FAILURE_REPLAY_VIOLATION, TEXT("the candidate call did not replay")};
        }
    } else {
        for (uint32_t i = 0; i < released.pending.count; i++)
            if (released.pending.at[i].ticket == candidate->work.ticket)
                work = &released.pending.at[i];
        if (!work || !verify_same_request(work, &candidate->work)) {
            return (struct verify_failure_replay_result){
                VERIFY_FAILURE_REPLAY_VIOLATION, TEXT("the candidate request did not replay")};
        }
    }

    uint64_t before = core_engine_core_engine_next_turn_index(engine);
    struct api_reply reply =
        candidate->call ? verify_call_failure_reply(candidate->failure_kind, candidate->work.url)
                        : verify_failure_reply(candidate->failure_kind, candidate->work.url);
    struct data_capability capability = candidate->call ? call->capability : work->capability;
    if (!candidate->call)
        verify_release_remove_pending(&released, candidate->work.ticket);
    enum verdict delivered = core_engine_core_engine_deliver(engine, &capability, reply);
    if (!verify_settle_with(world, engine, collection, &released, &unanswered, &opts, &error)) {
        return (struct verify_failure_replay_result){VERIFY_FAILURE_REPLAY_UNKNOWN, error};
    }

    bool refused = false;
    EACH (turn, core_engine_core_engine_turns(engine, before))
        if (verify_refused_after_delivery(turn, candidate->work.ticket))
            refused = true;
    if (!verdict_delivered(delivered) || refused) {
        return (struct verify_failure_replay_result){
            VERIFY_FAILURE_REPLAY_UNKNOWN,
            format("fresh-engine failure delivery was {}", slice_of(session_verdict_name(delivered)))};
    }

    struct verify_observed after = {};
    if (!verify_key_observe(engine, app->plan, core_engine_core_engine_url(engine), world,
                            &released, &after)) {
        return (struct verify_failure_replay_result){
            VERIFY_FAILURE_REPLAY_UNKNOWN, TEXT("could not read the fresh engine after failure")};
    }
    bool read = false;
    if (!verify_failure_read(engine, target, &read, &error))
        return (struct verify_failure_replay_result){VERIFY_FAILURE_REPLAY_UNKNOWN, error};
    if (read || after.key != candidate->key)
        return (struct verify_failure_replay_result){
            VERIFY_FAILURE_REPLAY_VIOLATION,
            TEXT("the fresh engine did not reproduce the saved post-failure state")};

    struct verify_failure_replay_result fixture =
        verify_failure_fixture(app, candidate, engine, witness.value);
    if (fixture.status != VERIFY_FAILURE_REPLAYED)
        return fixture;

    struct verify_failure_session_evidence evidence = {};
    struct verify_failure_replay_result result =
        verify_failure_session_replay(app, world, candidate, witness.value, reply, &evidence);
    if (result.status != VERIFY_FAILURE_REPLAYED)
        return result;
    fixture.screen = evidence.screen;
    fixture.inputs = evidence.inputs;
    fixture.record = evidence.record;
    fixture.checkpoint = evidence.checkpoint;
    return fixture;
}

static void verify_failure_candidate_admit(struct verify_app *app,
                                           struct verify_walk *walk, int target_kind,
                                           uint32_t target_index, struct slice target,
                                           const struct verify_input_list *path, uint64_t base,
                                           uint64_t key, bool call, int failure_kind,
                                           const struct verify_work *work) {
    struct verify_request_checks *checks = &walk->requests;
    verify_failure_candidate_add(checks, target_kind, target_index, target, path, base, key, call,
                                 failure_kind, work);
    const struct verify_candidate *candidate = &checks->candidates.at[checks->candidates.count - 1];
    struct verify_failure_replay_result result = verify_failure_candidate_reproduce(app, walk->world, candidate);
    if (result.status == VERIFY_FAILURE_REPLAYED) {
        struct verify_candidate *saved = &checks->candidates.at[checks->candidates.count - 1];
        saved->replayed = true;
        saved->replay_inputs = result.inputs;
        saved->replay_checkpoint = result.checkpoint;
        saved->replay_screen = result.screen;
        saved->replay_record = result.record;
        saved->test_contract = result.test_contract;
    } else {
        PUSH(&checks->gaps, ((struct verify_replay_gap){result.why, candidate->work.target}));
    }
}
