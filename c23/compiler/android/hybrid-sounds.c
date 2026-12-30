// android/hybrid/src/sounds.rs and jni.rs
#include "../base/flags.h"
#if EXACT_ANDROID && EXACT_SOUNDS
#include <android/log.h>
#include "hybrid.h"
#include "hybrid-window.h"
#include "sound/record.h"

JNIEXPORT jobjectArray JNICALL Java_exact_android_SoundNative_files(JNIEnv *env, jclass, jlong handle) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return nullptr;
    const struct plan *plan = core_engine_core_engine_plan(s->engine);
    struct slice_list files = {};
    EACH (row, plan->sounds)
        PUSH(&files, plan_str(plan, row->src));
    return hybrid_strings(env, files.at, files.count);
}

static uint64_t sound_index(const struct plan *plan, struct slice src) {
    for (uint32_t i = 0; i < plan->sounds.count; i++)
        if (slice_equal(plan_str(plan, plan->sounds.at[i].src), src))
            return i;
    UNREACHABLE("the engine plays declared sounds");
}

static struct sound_record record(const struct plan *plan, const struct core_engine_sounds_op *op,
                                  double now, double shift) {
    switch (op->kind) {
    case CORE_ENGINE_SOUNDS_OP_PLAY: {
        uint64_t clip = sound_index(plan, op->play.src);
        uint64_t kind = op->play.looped ? SOUND_LOOP : SOUND_PLAY;
        // A hit for now must survive even a long delay opening the stream.
        double at = op->play.at > now ? op->play.at + shift : -INFINITY;
        return (struct sound_record){kind | (clip << 8), op->play.id, at, op->play.gain,
                                     op->play.rate, op->play.pan, 0};
    }
    case CORE_ENGINE_SOUNDS_OP_SET:
        return (struct sound_record){SOUND_SET, op->set.id, 0,
                                     op->set.gain.some ? op->set.gain.value : NAN,
                                     op->set.rate.some ? op->set.rate.value : NAN,
                                     op->set.pan.some ? op->set.pan.value : NAN, op->set.ramp};
    case CORE_ENGINE_SOUNDS_OP_END:
        return (struct sound_record){.kind = SOUND_END, .id = op->end.id, .at = op->end.at + shift};
    case CORE_ENGINE_SOUNDS_OP_DROPPED:
        UNREACHABLE("a dropped sound has no record");
    }
    UNREACHABLE("sound operation");
}

JNIEXPORT jbyteArray JNICALL Java_exact_android_SoundNative_take(JNIEnv *env, jclass, jlong handle,
                                                                 jlong monotonic_ns, jboolean ended) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return nullptr;
    double shift = monotonic_ns ? (double)monotonic_ns / 1e6 - hybrid_sound_clock_ms(s) : 0.;
    double now = core_engine_core_engine_now_ms(s->engine);
    if (ended)
        voices_end(&s->voices, now);
    struct core_engine_sounds_op_list ops = core_engine_core_engine_take_sounds(s->engine, &s->voices);
    if (!monotonic_ns) {
        voices_end(&s->voices, now);
        return nullptr;
    }
    const struct plan *plan = core_engine_core_engine_plan(s->engine);
    struct u8_list bytes = {};
    EACH (op, ops) {
        if (op->kind == CORE_ENGINE_SOUNDS_OP_DROPPED) {
            __android_log_print(ANDROID_LOG_WARN, "Exact", "Sound dropped: %.*s", (int)op->dropped.length,
                                op->dropped.at);
            continue;
        }
        struct sound_record row = record(plan, op, now, shift);
        struct u8_list raw = {(uint8_t *)&row, sizeof row, sizeof row};
        EXTEND(&bytes, raw);
    }
    return bytes.count ? hybrid_bytes(env, bytes) : nullptr;
}
#endif
