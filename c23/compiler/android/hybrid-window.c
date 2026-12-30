// android/hybrid/src/jni/window.rs and jni.rs
#include "hybrid.h"
#include "hybrid-window.h"

jobjectArray hybrid_strings(JNIEnv *env, const struct slice *items, size_t count) {
    if (count > INT32_MAX) {
        hybrid_refuse(env, format("jni.array-overflow: {} items", count));
        return nullptr;
    }
    jclass cls = (*env)->FindClass(env, "java/lang/String");
    if (!cls)
        return nullptr;
    jobjectArray strings = (*env)->NewObjectArray(env, (jsize)count, cls, nullptr);
    (*env)->DeleteLocalRef(env, cls);
    if (!strings)
        return nullptr;
    for (jsize i = 0; i < (jsize)count; i++) {
        jstring text = hybrid_string(env, items[i]);
        if (text && !(*env)->ExceptionCheck(env))
            (*env)->SetObjectArrayElement(env, strings, i, text);
        (*env)->DeleteLocalRef(env, text);
        if (!text || (*env)->ExceptionCheck(env)) {
            (*env)->DeleteLocalRef(env, strings);
            return nullptr;
        }
    }
    return strings;
}

JNIEXPORT jlong JNICALL Java_exact_android_Native_appFindWindowByTarget(JNIEnv *env, jclass,
                                                                         jlong handle, jstring target) {
    HOST_CALL;
    struct exact_app *app = hybrid_app_get(handle);
    struct slice key = {};
    if (!app || !target || !hybrid_read_string(env, target, &key))
        return 0;
    struct u64_option id = exact_app_own_find_window_by_target(app, key);
    return id.some ? (jlong)id.value : 0;
}

JNIEXPORT jlong JNICALL Java_exact_android_Native_appAuthEpoch(JNIEnv *, jclass, jlong handle) {
    HOST_CALL;
    struct exact_app *app = hybrid_app_get(handle);
    return app ? (jlong)exact_app_own_auth_epoch(app) : 0;
}

#if EXACT_REDUCED_MOTION
bool hybrid_reduced_motion(JNIEnv *env, bool *reduced) {
    jclass animator = (*env)->FindClass(env, "android/animation/ValueAnimator");
    if (!animator)
        return false;
    jmethodID enabled = (*env)->GetStaticMethodID(env, animator, "areAnimatorsEnabled", "()Z");
    if (enabled)
        *reduced = !(*env)->CallStaticBooleanMethod(env, animator, enabled);
    (*env)->DeleteLocalRef(env, animator);
    return enabled && !(*env)->ExceptionCheck(env);
}

static bool set_reduced_motion(struct hybrid_session *s, bool reduced, uint64_t now_ms) {
    uint32_t preferences = core_engine_core_engine_viewport_sample(s->engine).preferences;
    if ((preferences & 1) == reduced)
        return false;
    hybrid_update_preferences(s, preferences ^ 1, TEXT("reduced motion"), now_ms);
    return true;
}

JNIEXPORT jboolean JNICALL Java_exact_android_MotionNative_set(JNIEnv *, jclass, jlong handle,
                                                               jboolean reduced, jlong now_ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    return s && set_reduced_motion(s, reduced, now_ms > 0 ? (uint64_t)now_ms : 0);
}
#endif

JNIEXPORT jboolean JNICALL Java_exact_android_Native_open(JNIEnv *env, jclass, jlong handle,
                                                          jstring url, jlong now_ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    struct slice target = {}, opened = {};
    if (!s || !hybrid_read_string(env, url, &target))
        return false;
    uint64_t now = now_ms > 0 ? (uint64_t)now_ms : 0;
#if EXACT_REDUCED_MOTION
    // A reused window can receive its URL before the activity resumes.
    bool reduced = false;
    if (!hybrid_reduced_motion(env, &reduced))
        return false;
    set_reduced_motion(s, reduced, now);
    if ((core_engine_core_engine_viewport_sample(s->engine).preferences & 1) != reduced)
        return false;
#endif
    struct model_refusal refusal = {};
    if (!core_engine_core_engine_open(s->engine, target, &opened, &refusal)) {
        s->error = hybrid_open_error(target, &refusal);
        return false;
    }
    hybrid_pump_loader(s, now);
    return true;
}

JNIEXPORT jbyteArray JNICALL Java_exact_android_Native_exportNav(JNIEnv *env, jclass, jlong handle) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return nullptr;
    struct u8_list_option snapshot = core_engine_core_engine_export_nav_snapshot(s->engine);
    return snapshot.some ? hybrid_bytes(env, snapshot.value) : nullptr;
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_restoreNav(JNIEnv *env, jclass, jlong handle,
                                                                jbyteArray bytes) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    struct u8_list snapshot = {};
    if (!s || !bytes || !hybrid_read_bytes(env, bytes, &snapshot))
        return false;
    struct slice error = {};
    if (!core_engine_core_engine_restore_nav_snapshot(s->engine, snapshot, &error)) {
        s->error = error;
        return false;
    }
    return true;
}

bool hybrid_wake_window(struct hybrid_session *s, uint64_t now) {
    bool fenced = core_engine_core_engine_sync_auth_fence(s->engine);
    if (fenced)
        hybrid_pump_loader(s, now);
    bool adopted = core_engine_core_engine_take_adopted_settings(s->engine);
    if (adopted)
        hybrid_pump_loader(s, now);
    return fenced || adopted;
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_syncAuthFence(JNIEnv *, jclass, jlong handle,
                                                                   jlong now_ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    return s && hybrid_wake_window(s, now_ms > 0 ? (uint64_t)now_ms : 0);
}

JNIEXPORT jobjectArray JNICALL Java_exact_android_Native_takeWindowIntents(JNIEnv *env, jclass,
                                                                           jlong handle) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return nullptr;
    struct window_intent_list intents = core_engine_core_engine_take_window_intents(s->engine);
    if (!intents.count)
        return nullptr;
    size_t count = (size_t)intents.count * 4;
    if (count > INT32_MAX) {
        hybrid_refuse(env, format("jni.array-overflow: {} items", count));
        return nullptr;
    }
    struct slice *flat = allocate(count * sizeof(*flat));
    struct slice *row = flat;
    EACH (intent, intents) {
        if (intent->kind == WINDOW_INTENT_OPEN) {
            row[0] = TEXT("open");
            row[1] = intent->open.url;
            row[2] = intent->open.target_id.some ? intent->open.target_id.value : TEXT("");
            row[3] = intent->open.reuse ? TEXT("1") : TEXT("0");
        } else {
            row[0] = TEXT("close");
            row[1] = TEXT("");
            row[2] = TEXT("");
            row[3] = intent->close.force ? TEXT("1") : TEXT("0");
        }
        row += 4;
    }
    return hybrid_strings(env, flat, count);
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_setSurfaceRecord(JNIEnv *env, jclass, jlong handle,
                                                                      jstring name, jstring json) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    struct slice target = {}, payload = {};
    if (!s || !name || !json || !hybrid_read_string(env, name, &target)
        || !hybrid_read_string(env, json, &payload))
        return false;
    struct slice_option record = {true, payload};
    return core_engine_core_engine_set_surface_record(s->engine, target, record) == VERDICT_ACCEPTED;
}

JNIEXPORT jobjectArray JNICALL Java_exact_android_Native_takeSurfaceMessage(JNIEnv *env, jclass,
                                                                            jlong handle) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return nullptr;
    struct surface_message_option message = core_engine_core_engine_pop_surface_message(s->engine);
    if (!message.some)
        return nullptr;
    struct slice pair[] = {message.value.target, message.value.text};
    return hybrid_strings(env, pair, 2);
}

// A zero-width separating crease still splits the display into two segments.
static struct env_viewport_fold folded(float w, float h, bool horizontal, float lead, float span) {
    float axis = horizontal ? h : w;
    bool separating = lead > 0 && lead + span < axis;
    float first = separating ? lead : fmaxf(axis * 0.5f, 0);
    float start = separating ? lead + span : first;
    float second = fmaxf(axis - start, 0);
    struct env_viewport_fold fold = {
        .posture = 1,
        .cols = horizontal ? 1 : 2,
        .rows = horizontal ? 2 : 1,
        .separating = separating,
        .segment_count = 2,
    };
    if (horizontal) {
        fold.hinge_y = separating ? lead : 0;
        fold.hinge_h = separating ? span : 0;
        fold.segments.at[0] = segment_rect_new(0, 0, w, first);
        fold.segments.at[1] = segment_rect_new(0, start, w, second);
    } else {
        fold.hinge_x = separating ? lead : 0;
        fold.hinge_w = separating ? span : 0;
        fold.segments.at[0] = segment_rect_new(0, 0, first, h);
        fold.segments.at[1] = segment_rect_new(start, 0, second, h);
    }
    return fold;
}

JNIEXPORT void JNICALL Java_exact_android_Native_setFoldGeometry(JNIEnv *, jclass, jlong handle,
                                                                 jboolean dual_screen, jboolean horizontal,
                                                                 jint hinge_x, jint hinge_w, jint hinge_y,
                                                                 jint hinge_h) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return;
    struct viewport_sample sample = core_engine_core_engine_viewport_sample(s->engine);
    float lead = fmaxf(horizontal ? hinge_y : hinge_x, 0);
    float span = fmaxf(horizontal ? hinge_h : hinge_w, 0);
    sample.fold = dual_screen ? folded(sample.width, sample.height, horizontal, lead, span)
                              : env_viewport_fold_continuous();
    core_engine_core_engine_resize_with_sample(s->engine, sample);
}
