// apple/src/watch_state.rs
#include "apple.h"
#include "../base/host.h"

// The Debug text of each verdict, which the refusals name.
static const struct slice WATCH_STATE_VERDICTS[] = {
    [VERDICT_ACCEPTED] = TEXT("Accepted"),
    [VERDICT_QUEUED] = TEXT("Queued"),
    [VERDICT_IDLE] = TEXT("Idle"),
    [VERDICT_DELAYED] = TEXT("Delayed"),
    [VERDICT_DROPPED] = TEXT("Dropped"),
    [VERDICT_WRONG_SESSION] = TEXT("WrongSession"),
    [VERDICT_STALE_GENERATION] = TEXT("StaleGeneration"),
    [VERDICT_SUSPENDED] = TEXT("Suspended"),
    [VERDICT_OWNER_GONE] = TEXT("OwnerGone"),
    [VERDICT_OWNER_PAUSED] = TEXT("OwnerPaused"),
    [VERDICT_OWNER_INACTIVE] = TEXT("OwnerInactive"),
    [VERDICT_UNKNOWN_CAPABILITY] = TEXT("UnknownCapability"),
    [VERDICT_CONSUMED] = TEXT("Consumed"),
    [VERDICT_OUT_OF_ORDER] = TEXT("OutOfOrder"),
    [VERDICT_CANCELLED] = TEXT("Cancelled"),
    [VERDICT_COMMIT_REFUSED] = TEXT("CommitRefused"),
    [VERDICT_APP_REFUSED] = TEXT("AppRefused"),
    [VERDICT_ENDED] = TEXT("Ended"),
    [VERDICT_NOT_ENDED] = TEXT("NotEnded"),
    [VERDICT_INVALID_OWNER] = TEXT("InvalidOwner"),
    [VERDICT_QUEUE_FULL] = TEXT("QueueFull"),
    [VERDICT_REPLY_REFUSED] = TEXT("ReplyRefused"),
};

// The first persisted slot of the plan that has this name and no owner, as `decode` finds it.
static struct u32_option watch_state_persisted_slot(const struct plan *plan, struct slice name) {
    for (uint32_t i = 0; i < plan->slots.count; i++) {
        const struct slots_row *slot = &plan->slots.at[i];
        if (slot->persist && !slot->owner.some && slice_equal(plan_str(plan, slot->name), name))
            return (struct u32_option){true, i};
    }
    return (struct u32_option){};
}

#if EXACT_APPLE && !EXACT_CORE_PRODUCT && !APPLE_SESSION_CAPTURED_ARCHIVE
// watch_state.rs:9-28
struct u32_plan_value_pair_list watch_state_decode(const struct plan *plan, struct slice message) {
    struct slice_list parts = slice_split(message, TEXT("\0"));
    struct u32_plan_value_pair_list states = {};
    uint32_t at = 0;
    while (at + 1 < parts.count) {
        struct slice name = parts.at[at];
        struct slice text = parts.at[at + 1];
        at += 2;
        struct u32_option index = watch_state_persisted_slot(plan, name);
        if (!index.some)
            continue;
        uint32_t id = index.value;
        bool written = false;
        EACH (write, plan->writes)
            written |= write->slot == id;
        if (written)
            continue;
        struct plan_value_option value = observe_restore(plan, plan->slots.at[id].ty, bytes_of_text(text));
        if (value.some)
            PUSH(&states, {id, value.value});
    }
    return states;
}
#endif

// The message that the host sent, read before the settle that decodes it.
struct watch_state_received {
    bool ok;
    struct slice text;
    struct slice error;
};

static bool watch_state_read_received(void *context, const struct plan *plan,
                                      struct u32_plan_value_pair_list *out, struct slice *error) {
    const struct watch_state_received *received = context;
    if (!received->ok) {
        *error = received->error;
        return false;
    }
    *out = watch_state_decode(plan, received->text);
    return true;
}

#if EXACT_APPLE && !EXACT_CORE_PRODUCT && !APPLE_SESSION_CAPTURED_ARCHIVE
// watch_state.rs:36-44
bool exact_session_receive_state(void *raw, const uint8_t *bytes, size_t len) {
    HOST_CALL;
    struct watch_state_received received = {};
    received.ok = captured_session_read(bytes, len, &received.text, &received.error);
    return watch_state_settle(raw, watch_state_read_received, &received);
}

// watch_state.rs:47-64
bool watch_state_settle(struct session_state_core_engine_core_engine *session,
                        bool (*read)(void *context, const struct plan *, struct u32_plan_value_pair_list *out,
                                     struct slice *error),
                        void *context) {
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    bool ok = session_state_core_engine_core_engine_engine(session, &loaded, &error);
    if (ok) {
        struct u32_plan_value_pair_list states = {};
        ok = read(context, core_engine_core_engine_plan(&loaded->engine), &states, &error);
        if (ok) {
            enum verdict verdict = core_engine_core_engine_settle_root_state(&loaded->engine, states);
            if (verdict == VERDICT_ACCEPTED) {
                session_state_core_engine_core_engine_settler(session, loaded);
            } else if (verdict != VERDICT_IDLE) {
                ok = false;
                error = format("the saved state was refused: {}", WATCH_STATE_VERDICTS[verdict]);
            }
        }
    }
    struct unit_slice_result result = {.ok = ok};
    if (!ok)
        result.error = error;
    return session_state_core_engine_core_engine_record(session, result);
}
#endif
