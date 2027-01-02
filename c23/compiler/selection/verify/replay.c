// Source-to-source port of session/verify/src/replay.rs.
// Include after walk.inc in the verifier translation unit: replay observes walk-private
// engine state and deliberately shares that unit's arena and session-owned world.
#include "child.h"

// An independent session can be driven with cli-session-internal.h, as restart-replay.c and
// urls-replay.inc do; child_session.h itself only wraps StartVerify/wait_handle/close. The
// session protocol has url, turns(0), outstanding, take_revision, resize and image_nodes.
// C's session-state.c returns URL, turn writes, outstanding HTTP work and checkpoint metadata.
// It has no Record op (Turns(0) is the nearest record; its clock-fired cause loses the pending
// clock input, as urls-replay.inc explicitly refuses to claim). Its take_revision response has
// only the header, not the scene rows/revision payload, and image_nodes returns an empty array.
// Thus the full scene snapshot required by replay.rs::observe cannot be reconstructed from this
// branch's independent client replies. In Rust, Client::take_revision yields the full Revision
// and Client::call(ImageNodes) yields the mounted image-node IDs; those are the missing C wire
// fields/data, not missing Rust client operations.
struct verify_replay_result {
    struct verify_drive_result drive;
    struct slice_list inputs;
};

static bool verify_replay_run(struct verify_app *app, struct verify_world *world,
                              struct slice_list *unanswered,
                              const struct verify_input_list *path, bool panics,
                              struct verify_replay_result *out, struct slice *error) {
    *out = (struct verify_replay_result){};
    struct verify_child_journal journal = {};
    if (!verify_child_journal_from_env(&journal, error))
        return false;
    struct slice named = verify_path_text(path);
    const struct verify_child_reached *cached = nullptr;
    if (verify_child_replay_cached(&journal, named, panics, &cached)) {
        out->drive.ok = true;
        out->drive.observed.key = cached->key;
        out->drive.checkpoint = cached->checkpoint;
        out->inputs = cached->inputs;
        verify_child_journal_close(&journal);
        return true;
    }
    if (panics && !path->count) {
        *error = TEXT("a panic replay needs a final input to end the session");
        verify_child_journal_close(&journal);
        return false;
    }

    uint32_t prefix_count = path->count - (panics ? 1u : 0u);
    struct verify_input_list prefix = {
        .at = path->at, .count = prefix_count, .room = prefix_count};
    struct core_engine_core_engine *engine = nullptr;
    struct verify_collection_engine *collection = nullptr;
    if (!verify_make_engine(app, &engine, &collection, error)) {
        verify_child_journal_close(&journal);
        return false;
    }
    struct verify_release released = {};
    if (!verify_drive_engine(app, world, engine, collection, unanswered, &prefix, &released, true,
                             &out->drive, error)) {
        verify_child_journal_close(&journal);
        return false;
    }
    if (!out->drive.ok) {
        *error = out->drive.error;
        verify_child_journal_close(&journal);
        return false;
    }
    for (uint32_t i = 0; i < prefix.count; i++)
        PUSH(&out->inputs, verify_input_text(&prefix.at[i]));

    if (!panics) {
        verify_child_journal_close(&journal);
        return true;
    }

    // Persist the state immediately before the input that is expected to kill this process.
    // The parent child-runner records the ensuing process exit as the completed replay.
    PUSH(&out->inputs, verify_input_text(&path->at[prefix_count]));
    struct verify_child_reached reached = {
        .key = out->drive.observed.key,
        .checkpoint = out->drive.checkpoint,
        .inputs = out->inputs,
    };
    verify_child_replay_reached(&journal, named, &reached);

    // A native panic terminates this verifier child. If the event returns, it did not end the
    // session as required by replay.rs; never turn that into a successful replay.
    const struct verify_input *ending = &path->at[prefix_count];
    if (ending->kind == VINPUT_OPEN) {
        struct slice opened = {};
        struct model_refusal refusal = {};
        if (collection)
            (void)verify_collection_engine_open(collection, ending->url, error);
        else
            (void)core_engine_core_engine_open(engine, ending->url, &opened, &refusal);
    } else {
        (void)verify_post(engine, *ending);
    }
    *error = format("`{}` did not end the session", verify_input_text(ending));
    verify_child_journal_close(&journal);
    return false;
}

// General interface-event replay with an ordinary final state observation.
static bool verify_replay_observe(struct verify_app *app, struct verify_world *world,
                                  struct slice_list *unanswered,
                                  const struct verify_input_list *path,
                                  struct verify_replay_result *out, struct slice *error) {
    return verify_replay_run(app, world, unanswered, path, false, out, error);
}

// Panic replay first restores a journaled reached state when available; otherwise it records
// the state before the final event and lets that event terminate the isolated verifier child.
static bool verify_replay_panicking(struct verify_app *app, struct verify_world *world,
                                    struct slice_list *unanswered,
                                    const struct verify_input_list *path,
                                    struct verify_replay_result *out, struct slice *error) {
    return verify_replay_run(app, world, unanswered, path, true, out, error);
}
