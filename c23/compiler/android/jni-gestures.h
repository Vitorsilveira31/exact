// android/session/src/gestures.rs and the optional entries in jni.rs (LLP 1215.002 D2).
#include "../motion/motion.h"

struct android_gestures {
    struct engine engine;
    struct gesture_runtime runtime;
    struct haptic_cue_list haptics;
    struct gesture_commit_list commits;
};

JNIEXPORT jlong JNICALL Java_dev_exact_core_ExactJni_gestureSessionCreate(JNIEnv *, jclass, jdouble slop) {
    HOST_CALL;
    struct android_gestures *session = NEW(struct android_gestures);
    session->engine = engine_new();
    session->runtime = gesture_runtime_new();
    struct platform_feel feel = platform_feel_android();
    if (isfinite(slop) && slop > 0)
        feel.slop = slop;
    gesture_runtime_set_platform_feel(&session->runtime, feel);
    return (jlong)(uintptr_t)issue(GESTURE_HANDLE, hold(session));
}

JNIEXPORT void JNICALL Java_dev_exact_core_ExactJni_gestureSessionDestroy(JNIEnv *env, jclass, jlong raw) {
    HOST_CALL;
    BORROW(GESTURE_HANDLE);
    if (shell) {
        let_go(shell->state);
        shell->state = nullptr;
    }
}

JNIEXPORT jint JNICALL Java_dev_exact_core_ExactJni_gestureRegisterDsl(JNIEnv *env, jclass, jlong raw,
                                                                       jlong node, jstring source) {
    HOST_CALL;
    BORROW(GESTURE_HANDLE);
    struct slice dsl = {};
    if (!shell || !java_text(env, source, &dsl))
        return 0;
    if (slice_find(dsl, TEXT("%"), 0) != NONE) {
        report(env, TEXT("this host takes a `knee` as a number"));
        return 0;
    }
    struct android_gestures *session = shell->state;
    struct program_id_list_gesture_dsl_pair registered = {};
    struct gesture_error error = {};
    if (!gesture_runtime_register_host(&session->runtime, &session->engine, node, dsl, &registered, &error)) {
        report(env, gesture_error_text(&error));
        return 0;
    }
    if (!registered.first.count)
        return 0;
    struct gesture_id_option primary =
        gesture_runtime_primary_gesture_id(&session->runtime, registered.first.at[0]);
    return primary.some ? (jint)primary.value.value : 0;
}

JNIEXPORT jint JNICALL Java_dev_exact_core_ExactJni_gestureScrollArbitration(JNIEnv *env, jclass, jlong raw,
                                                                             jint gesture, jint scroll) {
    HOST_CALL;
    BORROW(GESTURE_HANDLE);
    if (!shell)
        return 0;
    struct android_gestures *session = shell->state;
    const struct gesture_arena *arena = gesture_runtime_arena(&session->runtime);
    enum scroll_axes axes = scroll == 1   ? SCROLL_AXES_HORIZONTAL
                            : scroll == 2 ? SCROLL_AXES_VERTICAL
                            : scroll == 3 ? SCROLL_AXES_BOTH
                                          : SCROLL_AXES_NONE;
    struct scroll_decision_option decision =
        gesture_arena_scroll_arbitration(arena, (struct gesture_id){(uint32_t)gesture}, axes);
    if (!decision.some)
        return 0;
    return decision.value.allow_simultaneous | (decision.value.require_scroll_failure << 1)
           | (decision.value.block_scroll_intercept << 2);
}

static jint record_events(struct android_gestures *session, struct gesture_program_event_list events) {
    jint state = 0;
    EACH (event, events) {
        switch (event->kind) {
        case GESTURE_PROGRAM_EVENT_COMMIT:
            PUSH(&session->commits, event->commit);
            break;
        case GESTURE_PROGRAM_EVENT_HAPTIC:
            PUSH(&session->haptics, event->haptic);
            break;
        case GESTURE_PROGRAM_EVENT_LIFECYCLE:
            switch (event->lifecycle.kind) {
            case GESTURE_EVENT_KIND_BEGAN:
                state = 1;
                break;
            case GESTURE_EVENT_KIND_CHANGED:
                if (!state)
                    state = 2;
                break;
            case GESTURE_EVENT_KIND_ENDED:
                state = 3;
                break;
            case GESTURE_EVENT_KIND_CANCELLED:
                state = 4;
                break;
            }
            break;
        case GESTURE_PROGRAM_EVENT_PRESENT:
            if (!state)
                state = 2;
            break;
        }
    }
    return state;
}

JNIEXPORT jint JNICALL Java_dev_exact_core_ExactJni_gestureStepPointer(JNIEnv *env, jclass, jlong raw,
                                                                       jint pointer_id, jint phase, jdouble x,
                                                                       jdouble y, jdouble time_s,
                                                                       jdouble leading, jdouble trailing,
                                                                       jlongArray hits) {
    HOST_CALL;
    BORROW(GESTURE_HANDLE);
    if (!shell)
        return 0;
    struct android_gestures *session = shell->state;
    const enum pointer_phase phases[] = {POINTER_PHASE_DOWN, POINTER_PHASE_MOVE, POINTER_PHASE_UP,
                                         POINTER_PHASE_CANCEL, POINTER_PHASE_LOST_CAPTURE};
    enum pointer_phase kind = phase >= 0 && phase <= 4 ? phases[phase] : POINTER_PHASE_CANCEL;
    struct pointer_sample sample = pointer_sample_new(pointer_id, kind, x, y, time_s);
    sample.edge = (struct edge_distances){leading, trailing};
    struct u64_list chain = {};
    jsize count = hits ? (*env)->GetArrayLength(env, hits) : 0;
    if (count) {
        if ((size_t)count > SIZE_MAX / sizeof(uint64_t)) {
            report(env, TEXT("supply a hit chain that fits in memory"));
            return 0;
        }
        chain = (struct u64_list){allocate(count * sizeof(uint64_t)), count, count};
        (*env)->GetLongArrayRegion(env, hits, 0, count, (jlong *)chain.at);
        if ((*env)->ExceptionCheck(env))
            return 0;
    }
    struct gesture_program_event_list events = {};
    struct gesture_error error = {};
    bool ok =
        kind == POINTER_PHASE_UP && !count
            ? gesture_runtime_step(&session->runtime, sample, &session->engine, &events, &error)
            : gesture_runtime_step_host(&session->runtime, sample, chain, &session->engine, &events, &error);
    if (!ok) {
        report(env, gesture_error_text(&error));
        return 0;
    }
    return record_events(session, events);
}

JNIEXPORT jint JNICALL Java_dev_exact_core_ExactJni_gestureAdvance(JNIEnv *env, jclass, jlong raw,
                                                                   jdouble now_s) {
    HOST_CALL;
    BORROW(GESTURE_HANDLE);
    if (!shell)
        return 0;
    struct android_gestures *session = shell->state;
    struct gesture_program_event_list events = {};
    struct gesture_error error = {};
    if (!gesture_runtime_advance(&session->runtime, now_s, &session->engine, &events, &error)) {
        report(env, gesture_error_text(&error));
        return 0;
    }
    return record_events(session, events);
}

JNIEXPORT jdouble JNICALL Java_dev_exact_core_ExactJni_gestureNextDeadline(JNIEnv *env, jclass, jlong raw) {
    HOST_CALL;
    BORROW(GESTURE_HANDLE);
    if (!shell)
        return 0;
    struct android_gestures *session = shell->state;
    struct f64_option deadline = gesture_runtime_next_deadline(&session->runtime);
    return deadline.some ? deadline.value : NAN;
}

JNIEXPORT void JNICALL Java_dev_exact_core_ExactJni_gestureDetachNode(JNIEnv *env, jclass, jlong raw,
                                                                      jlong node) {
    HOST_CALL;
    BORROW(GESTURE_HANDLE);
    if (!shell)
        return;
    struct android_gestures *session = shell->state;
    struct gesture_program_event_list events =
        gesture_runtime_detach_node(&session->runtime, node, &session->engine);
    engine_remove(&session->engine, node);
    RETAIN(commit, &session->commits, commit->node != (uint64_t)node);
    RETAIN(cue, &session->haptics, cue->node != (uint64_t)node);
    record_events(session, events);
}

static const enum property_property gesture_properties[] = {
    PROPERTY_PROPERTY_TRANSLATE, PROPERTY_PROPERTY_SCALE,  PROPERTY_PROPERTY_ROTATE,
    PROPERTY_PROPERTY_OPACITY,   PROPERTY_PROPERTY_HEIGHT,
};

static bool has_height(const struct android_gestures *session, uint64_t node) {
    struct u64_list nodes = gesture_runtime_height_program_nodes(&session->runtime);
    EACH (id, nodes)
        if (*id == node)
            return true;
    return false;
}

JNIEXPORT jboolean JNICALL Java_dev_exact_core_ExactJni_gestureSampleTransform(JNIEnv *env, jclass, jlong raw,
                                                                               jlong node, jdouble now_s,
                                                                               jdoubleArray output) {
    HOST_CALL;
    BORROW(GESTURE_HANDLE);
    if (!shell)
        return JNI_FALSE;
    struct android_gestures *session = shell->state;
    struct engine *engine = &session->engine;
    struct engine_error ignored = {};
    engine_advance(engine, fmax(now_s, engine_now(engine)), &ignored);
    engine_frame(engine);
    if (output) {
        jdouble values[6] = {0, 0, 1, 0, 1, NAN};
        for (size_t i = 0; i < 5; i++) {
            enum property_property property = gesture_properties[i];
            if (property == PROPERTY_PROPERTY_HEIGHT && !has_height(session, node))
                continue;
            struct motion_property_value_option value = engine_value(engine, node, property);
            if (value.some) {
                if (i == 0) {
                    values[0] = value.value.x;
                    values[1] = value.value.y;
                } else
                    values[i + 1] = value.value.x;
            }
        }
        jsize count = (*env)->GetArrayLength(env, output);
        if (count)
            (*env)->SetDoubleArrayRegion(env, output, 0, count < 6 ? count : 6, values);
        if ((*env)->ExceptionCheck(env))
            return JNI_FALSE;
    }
    if (engine_settle_time(engine).some)
        return JNI_TRUE;
    EACH (property, PROPERTY_PROPERTY_ALL)
        if (engine_is_held(engine, node, *property))
            return JNI_TRUE;
    return JNI_FALSE;
}

JNIEXPORT jboolean JNICALL Java_dev_exact_core_ExactJni_gestureHandoffBounds(JNIEnv *env, jclass, jlong raw,
                                                                             jlong node,
                                                                             jdoubleArray output) {
    HOST_CALL;
    BORROW(GESTURE_HANDLE);
    if (!shell)
        return JNI_FALSE;
    struct android_gestures *session = shell->state;
    struct f64_f64_pair_option bounds = gesture_runtime_handoff_detent_bounds(&session->runtime, node);
    if (!bounds.some)
        return JNI_FALSE;
    if (output && (*env)->GetArrayLength(env, output) >= 2) {
        const jdouble values[2] = {bounds.value.first, bounds.value.second};
        (*env)->SetDoubleArrayRegion(env, output, 0, 2, values);
    }
    return !(*env)->ExceptionCheck(env);
}

JNIEXPORT jintArray JNICALL Java_dev_exact_core_ExactJni_gestureTakeHaptics(JNIEnv *env, jclass, jlong raw) {
    HOST_CALL;
    BORROW(GESTURE_HANDLE);
    if (!shell)
        return nullptr;
    struct android_gestures *session = shell->state;
    struct haptic_cue_list cues = TAKE(&session->haptics);
    if (cues.count > INT32_MAX || (size_t)cues.count > SIZE_MAX / sizeof(jint)) {
        report(env, TEXT("gesture haptic array exceeds Java array bounds"));
        return nullptr;
    }
    jintArray result = (*env)->NewIntArray(env, cues.count);
    if (result && cues.count) {
        static const jint codes[] = {[HAPTIC_KIND_SELECTION] = 0,
                                     [HAPTIC_KIND_IMPACT_LIGHT] = 1,
                                     [HAPTIC_KIND_IMPACT_MEDIUM] = 2,
                                     [HAPTIC_KIND_COMMIT] = 3};
        jint *items = allocate(sizeof *items * cues.count);
        for (uint32_t i = 0; i < cues.count; i++)
            items[i] = codes[cues.at[i].kind];
        (*env)->SetIntArrayRegion(env, result, 0, cues.count, items);
    }
    return (*env)->ExceptionCheck(env) ? nullptr : result;
}

static bool commit_field(JNIEnv *env, jobjectArray output, jsize index, struct slice value) {
    jstring text = (*env)->NewStringUTF(env, modified_utf8(value));
    if (!text)
        return false;
    (*env)->SetObjectArrayElement(env, output, index, text);
    (*env)->DeleteLocalRef(env, text);
    return !(*env)->ExceptionCheck(env);
}

JNIEXPORT jobjectArray JNICALL Java_dev_exact_core_ExactJni_gestureTakeCommits(JNIEnv *env, jclass,
                                                                               jlong raw) {
    HOST_CALL;
    BORROW(GESTURE_HANDLE);
    if (!shell)
        return nullptr;
    struct android_gestures *session = shell->state;
    struct gesture_commit_list commits = TAKE(&session->commits);
    if (commits.count > INT32_MAX / 3) {
        report(env, TEXT("gesture commit array exceeds Java array bounds"));
        return nullptr;
    }
    jclass string = (*env)->FindClass(env, "java/lang/String");
    if (!string)
        return nullptr;
    jobjectArray result = (*env)->NewObjectArray(env, commits.count * 3, string, nullptr);
    if (!result)
        return nullptr;
    for (uint32_t i = 0; i < commits.count; i++) {
        const struct gesture_commit *commit = &commits.at[i];
        struct builder node = {}, wire = {};
        put_unsigned(&node, commit->node);
        put_unsigned(&wire, gesture_commit_wire_id(commit));
        jsize base = i * 3;
        if (!commit_field(env, result, base, built(&node))
            || !commit_field(env, result, base + 1, built(&wire))
            || !commit_field(env, result, base + 2, gesture_commit_format_payload(commit)))
            return nullptr;
    }
    return result;
}

JNIEXPORT jboolean JNICALL Java_dev_exact_core_ExactJni_gestureObserveStyle(JNIEnv *env, jclass, jlong raw,
                                                                            jlong node, jint code, jdouble x,
                                                                            jdouble y, jdouble now_s) {
    HOST_CALL;
    BORROW(GESTURE_HANDLE);
    if (!shell || code < 0 || code >= 5)
        return JNI_FALSE;
    struct android_gestures *session = shell->state;
    enum property_property property = gesture_properties[code];
    if (property == PROPERTY_PROPERTY_HEIGHT && !has_height(session, node))
        return JNI_FALSE;
    struct motion_property_value value = motion_property_value_new(x, y);
    struct motion_property_value_option target = engine_target(&session->engine, node, property);
    if (target.some && target.value.x == value.x && target.value.y == value.y && target.value.z == value.z
        && target.value.w == value.w && target.value.oklab == value.oklab)
        return JNI_FALSE;
    return host_observe_style(&session->engine, node, property, value, now_s)
           && !engine_is_held(&session->engine, node, property);
}
