// apple/src/watch_clock.rs
#include "apple.h"
#include "../base/host.h"

// The Debug text of each verdict, which the refusals name.
static const struct slice WATCH_CLOCK_VERDICTS[] = {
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

// The clock that `follow` keeps: the host's clock moved to the session's own zero.
struct follow_clock {
    double (*clock)(void *context);
    void *context;
    double zero;
};

static double watch_clock_follow_now(void *context) {
    const struct follow_clock *follow = context;
    return follow->clock(follow->context) - follow->zero;
}

// The host's clock, which takes no context, as `follow` takes it.
struct watch_clock_source {
    double (*clock)(void);
};

static double watch_clock_source_call(void *context) {
    const struct watch_clock_source *source = context;
    return source->clock();
}

#if EXACT_APPLE && !EXACT_CORE_PRODUCT && !APPLE_SESSION_CAPTURED_ARCHIVE
// watch_clock.rs:9-12
double watch_clock_now(struct core_engine_core_engine *engine) {
    struct f64_option read = core_engine_core_engine_read_live_now(engine);
    return read.some ? read.value : core_engine_core_engine_now_ms(engine);
}

// watch_clock.rs:14-22
double watch_clock_wait(struct session_state_core_engine_core_engine *session) {
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    if (!session_state_core_engine_core_engine_engine(session, &loaded, &error))
        return INFINITY;
    struct deadline_option deadline = core_engine_core_engine_deadline(&loaded->engine);
    if (!deadline.some)
        return INFINITY;
    double due = deadline.value.at_ms;
    double now = watch_clock_now(&loaded->engine);
    return fmax(due - now, 0.);
}

// watch_clock.rs:25-34
bool watch_clock_follow(struct session_state_core_engine_core_engine *session, double (*clock)(void *context),
                        void *context) {
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    bool ok = session_state_core_engine_core_engine_engine(session, &loaded, &error);
    if (ok) {
        double sample = 0.;
        ok = apple_validate_live_clock_sample(clock(context), &sample, &error);
        if (ok) {
            double zero = sample - core_engine_core_engine_now_ms(&loaded->engine);
            struct follow_clock *follow = BOX((struct follow_clock){clock, context, zero});
            enum verdict verdict =
                core_engine_core_engine_live_clock(&loaded->engine, watch_clock_follow_now, follow);
            if (verdict != VERDICT_ACCEPTED) {
                ok = false;
                error = format("the clock was refused: {}", WATCH_CLOCK_VERDICTS[verdict]);
            }
        }
    }
    struct unit_slice_result result = {.ok = ok};
    if (!ok)
        result.error = error;
    return session_state_core_engine_core_engine_record(session, result);
}

// watch_clock.rs:39-41
bool exact_watch_clock(void *raw, double (*clock)(void)) {
    HOST_CALL;
    struct watch_clock_source *source = BOX((struct watch_clock_source){clock});
    return watch_clock_follow(raw, watch_clock_source_call, source);
}

// watch_clock.rs:48-62
bool exact_watch_time(void *raw, double unix_ms, double offset) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    struct loaded_loaded_core_engine_core_engine_callback *loaded = nullptr;
    struct slice error = {};
    bool ok = session_state_core_engine_core_engine_engine(session, &loaded, &error);
    if (ok) {
        double now = watch_clock_now(&loaded->engine);
        double zero = unix_ms - now;
        enum verdict verdict = core_engine_core_engine_set_time(&loaded->engine, zero, offset);
        if (verdict == VERDICT_ACCEPTED || verdict == VERDICT_IDLE) {
            session_state_core_engine_core_engine_settler(session, loaded);
        } else {
            ok = false;
            error = format("the time was refused: {}", WATCH_CLOCK_VERDICTS[verdict]);
        }
    }
    struct unit_slice_result result = {.ok = ok};
    if (!ok)
        result.error = error;
    return session_state_core_engine_core_engine_record(session, result);
}

// watch_clock.rs:69-72
bool exact_watch_wake(void *raw) {
    HOST_CALL;
    struct session_state_core_engine_core_engine *session = raw;
    if (watch_clock_wait(session) > 0.)
        return true;
    struct api_event event = {.kind = API_EVENT_CLOCK, .clock = {{true, 0.}}};
    return session_state_core_engine_core_engine_post(session, event)
           && session_state_core_engine_core_engine_run(session);
}

// watch_clock.rs:79-81
double exact_watch_wait(void *raw) {
    HOST_CALL;
    return watch_clock_wait(raw);
}
#endif
