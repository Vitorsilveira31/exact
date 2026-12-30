// android/hybrid/src/deadlines.rs and jni.rs
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "../base/flags.h"
#if EXACT_ANDROID
#include "hybrid.h"
#include "../model/verdict.h"
#include "../base/file.h"
#include <sched.h>

struct hybrid_clock {
    int64_t origin;
    struct i64_option paused_at;
    int64_t paused_ns;
    bool installed;
    struct armed_deadline_option arm;
};

static double live_ms(void *context) {
    const struct hybrid_clock *clock = context;
    int64_t end = clock->paused_at.some ? clock->paused_at.value : clock_monotonic();
    return fmax(0., (double)(end - clock->origin - clock->paused_ns) / 1000000.);
}

static void install_live_clock(struct hybrid_session *s) {
    struct hybrid_clock *clock = s->clock;
    if (!clock->installed)
        clock->installed = core_engine_core_engine_live_clock(s->engine, live_ms, clock) == VERDICT_ACCEPTED;
}

void hybrid_clock_start(struct hybrid_session *s) {
    s->clock = BOX((struct hybrid_clock){.origin = clock_monotonic()});
#if !EXACT_CORE_PRODUCT || EXACT_CLOCK || EXACT_WALL_CLOCK
    install_live_clock(s);
#endif
}

#if EXACT_WALL_CLOCK
double hybrid_elapsed_ms(struct hybrid_session *s) {
    return s->clock->installed ? live_ms(s->clock) : 0.;
}
#endif

#if EXACT_SOUNDS
double hybrid_sound_clock_ms(struct hybrid_session *s) {
    return live_ms(s->clock);
}
#endif

JNIEXPORT void JNICALL Java_exact_android_Native_runOnCores(JNIEnv *, jclass, jlong mask) {
    cpu_set_t set = {};
    for (unsigned i = 0; i < 64; ++i)
        if (((uint64_t)mask >> i) & 1)
            CPU_SET(i, &set);
    sched_setaffinity(0, sizeof(mask), &set);
}

JNIEXPORT void JNICALL Java_exact_android_Native_setClockPaused(JNIEnv *, jclass, jlong handle,
                                                               jboolean paused) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return;
    struct hybrid_clock *clock = s->clock;
    if (paused) {
        if (!clock->paused_at.some)
            clock->paused_at = (struct i64_option){true, clock_monotonic()};
        clock->arm.some = false;
    } else if (clock->paused_at.some) {
        int64_t elapsed = clock_monotonic() - clock->paused_at.value;
        if (elapsed > 0)
            clock->paused_ns += elapsed;
        clock->paused_at.some = false;
    }
}

JNIEXPORT void JNICALL Java_exact_android_Native_presentFrames(JNIEnv *, jclass, jlong handle,
                                                              jdouble interval_ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (s)
        core_engine_core_engine_present_frames(s->engine, interval_ms);
}

JNIEXPORT jlong JNICALL Java_exact_android_Native_nextDeadline(JNIEnv *env, jclass, jlong handle,
                                                              jdoubleArray out) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s || (out && (*env)->GetArrayLength(env, out) < 3))
        return 0;
    struct hybrid_clock *clock = s->clock;
    install_live_clock(s);
    clock->arm = core_engine_core_engine_armed_deadline(s->engine);
    if (!clock->arm.some)
        return 0;
    if (out) {
        const struct deadline time = clock->arm.value.time;
        double now = clock->installed ? fmax(live_ms(clock), time.now_ms) : time.now_ms;
        // A late frame callback should run at once instead of waiting one more frame.
        double frame = now < time.at_ms + time.tolerance_ms / 2. ? time.tolerance_ms : 0.;
        const jdouble answer[] = {fmax(time.at_ms - now, 0.), time.at_ms, frame};
        (*env)->SetDoubleArrayRegion(env, out, 0, 3, answer);
    }
    return (jlong)clock->arm.value.owner;
}

static bool stale(enum verdict result) {
    return result == VERDICT_WRONG_SESSION || result == VERDICT_STALE_GENERATION
           || result == VERDICT_OWNER_GONE;
}

static bool drain_clock(struct hybrid_session *s, struct slice stage) {
    for (;;) {
        enum verdict turn = core_engine_core_engine_run(s->engine);
        if (turn == VERDICT_IDLE)
            return true;
        if (turn != VERDICT_ACCEPTED && turn != VERDICT_DROPPED && !stale(turn)) {
            s->error = format("{} refused: {}", stage, session_verdict_debug(turn));
            return false;
        }
    }
}

JNIEXPORT jint JNICALL Java_exact_android_Native_wakeDeadline(JNIEnv *, jclass, jlong handle, jlong token,
                                                             jlong loader_now_ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s || !token)
        return 0;
    struct hybrid_clock *clock = s->clock;
    if (!clock->arm.some || clock->arm.value.owner != (uint64_t)token)
        return 0;
    const struct armed_deadline arm = clock->arm.value;
    clock->arm.some = false;
    uint64_t before = core_engine_core_engine_next_turn_index(s->engine);
    bool ok = drain_clock(s, TEXT("pre-wake turn"));
    struct deadline_option current = core_engine_core_engine_deadline(s->engine);
    double now = current.some ? current.value.now_ms : arm.time.now_ms;
    double sample = clock->installed ? live_ms(clock) : arm.time.at_ms;
    double target = fmin(MAX_CLOCK, fmax(now, isfinite(sample) ? sample : arm.time.at_ms));
    if (target < arm.time.at_ms) {
        // The looper can wake early. Keep the same arm for the remaining delay.
        clock->arm = (struct armed_deadline_option){true, arm};
        return 0;
    }
    if (ok) {
        enum verdict post = core_engine_core_engine_post_deadline(s->engine, arm, target);
        if (post == VERDICT_QUEUED)
            ok = drain_clock(s, TEXT("deadline wake"));
        else if (!stale(post)) {
            s->error = format("deadline post refused: {}", session_verdict_debug(post));
            ok = false;
        }
    }
    bool ran = core_engine_core_engine_next_turn_index(s->engine) != before;
    hybrid_pump_loader(s, loader_now_ms > 0 ? (uint64_t)loader_now_ms : 0);
    // Even after a refusal, Kotlin must drain a turn that already committed.
    return ran ? 1 : ok ? 0 : 2;
}
#endif
