// android/hybrid/src/jni/{placement,page,orientation,wake}.rs
#include "../base/flags.h"
#if EXACT_ANDROID
#include "hybrid.h"
#include "../api/scroll-input.h"
#include "../core-engine/scroll-input.h"

#if EXACT_ANDROID_PLACEMENT
JNIEXPORT void JNICALL Java_exact_android_PlacementNative_scale(JNIEnv *, jclass, jlong handle,
                                                                jfloat density) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (s)
        core_engine_core_engine_set_list_placement(s->engine, true, 1. / (double)density);
}

static bool observed(struct hybrid_session *s, struct scene_observation_u8_list_pair sample) {
    struct api_event event = {.kind = API_EVENT_OBSERVED, .observed = {sample.first, sample.second}};
    return core_engine_core_engine_post(s->engine, event) == VERDICT_QUEUED;
}

JNIEXPORT void JNICALL Java_exact_android_PlacementNative_answer(
    JNIEnv *, jclass, jlong handle, jlong revision, jint node, jint generation, jint sequence,
    jint epoch, jint run, jfloat applied, jfloat offset, jboolean cancelled) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return;
    const struct scene_header *h = &s->delta.snapshot.header;
    struct scene_target target = scene_target_new(revision, node, generation);
    struct u32_x3 serial = {{(uint32_t)sequence, (uint32_t)epoch, (uint32_t)run}};
    if (observed(s, api_placement_observation(h->session, h->generation, target, serial,
                                              applied, offset, cancelled != 0)))
        hybrid_drain_engine(s);
}

JNIEXPORT void JNICALL Java_exact_android_PlacementNative_scroll(
    JNIEnv *, jclass, jlong handle, jlong revision, jint node, jint generation, jfloat offset,
    jfloat maximum, jboolean live, jboolean completed, jlong now_ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return;
    const struct scene_header *h = &s->delta.snapshot.header;
    struct scene_target target = scene_target_new(revision, node, generation);
    if (observed(s, api_scroll_observation(h->session, h->generation, target, offset,
                                           maximum, completed != 0))) {
        core_engine_core_engine_set_scroll_interactive(s->engine, live != 0);
        hybrid_drain_engine(s);
        core_engine_core_engine_set_scroll_interactive(s->engine, false);
        hybrid_pump_loader(s, now_ms > 0 ? (uint64_t)now_ms : 0);
    }
}
#endif

#if EXACT_PAGE
JNIEXPORT jboolean JNICALL Java_exact_android_PageNative_set(JNIEnv *, jclass, jlong handle,
                                                            jlong now_ms, jboolean focused, jboolean hidden) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return false;
    bool changed = false;
    struct action_fault_u32_event_error_trap fault = {};
    if (!core_engine_core_engine_set_window_visibility(s->engine, focused != 0, hidden != 0,
                                                       &changed, &fault)) {
        s->error = TEXT("window visibility refused");
        return true;
    }
    if (changed)
        hybrid_pump_loader(s, now_ms > 0 ? (uint64_t)now_ms : 0);
    return changed;
}
#endif

#if EXACT_ORIENTATIONLOCK
JNIEXPORT jint JNICALL Java_exact_android_orientation_OrientationNative_observe(
    JNIEnv *, jclass, jlong handle, jint base, jint natural, jint observed) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return 0;
    struct orientation_option state = core_engine_core_engine_observe_orientation(
        s->engine, (uint8_t)base, ORIENTATION_ALL, (uint8_t)natural, (uint8_t)observed);
    return state.some ? state.value.mask : 0;
}
#endif

#if EXACT_WAKELOCK
JNIEXPORT jbyteArray JNICALL Java_exact_android_power_WakeNative_takeDelta(
    JNIEnv *env, jclass, jlong handle, jlongArray stamp) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return nullptr;
    if (!stamp || (*env)->GetArrayLength(env, stamp) != 3) {
        hybrid_refuse(env, TEXT("wake record requires three words"));
        return nullptr;
    }
    jbyteArray delta = hybrid_take_delta(env, s);
    if (!delta && (*env)->ExceptionCheck(env))
        return nullptr;
    struct wakelock wake = core_engine_core_engine_wakelock(s->engine);
    jlong words[] = {(jlong)wake.incarnation, (jlong)wake.revision, wake.held};
    (*env)->SetLongArrayRegion(env, stamp, 0, 3, words);
    return delta;
}
#endif
#endif
