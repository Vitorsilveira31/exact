// android/hybrid/src/gestures.rs and jni/gestures.rs (LLP 1215.002 D2)
#include "../base/flags.h"
#if EXACT_ANDROID && !EXACT_NO_GESTURES
#include "hybrid.h"
#include "hybrid-window.h"
#include "hybrid-motion.h"

#if EXACT_ANDROID_DRAG_TIMELINES
struct drag_follow {
    struct u64_option source;
    bool horizontal;
    struct f64_x2 range;
};
MAP(drag_follow_map, uint64_t, struct drag_follow, u64_order);
#endif

struct hybrid_gestures {
    struct engine engine;
    struct gesture_runtime runtime;
    struct haptic_cue_list haptics;
    struct gesture_commit_list commits;
    struct u64_set height_handles;
#if EXACT_ANDROID_DRAG_TIMELINES
    struct drag_follow_map follows;
#endif
};

static struct hybrid_gestures *gestures(jlong handle) {
    return (struct hybrid_gestures *)(uintptr_t)handle;
}

JNIEXPORT jlong JNICALL Java_exact_android_Native_gestureCreate(JNIEnv *, jclass, jdouble slop) {
    HOST_CALL;
    struct hybrid_gestures *session = NEW(struct hybrid_gestures);
    session->engine = engine_new();
    session->runtime = gesture_runtime_new();
    struct platform_feel feel = platform_feel_android();
    if (isfinite(slop) && slop > 0)
        feel.slop = slop;
    gesture_runtime_set_platform_feel(&session->runtime, feel);
    return (jlong)(uintptr_t)hold(session);
}

JNIEXPORT void JNICALL Java_exact_android_Native_gestureDestroy(JNIEnv *, jclass, jlong handle) {
    HOST_CALL;
    if (handle) {
        let_go(gestures(handle));
        collect_soon();
    }
}

static bool observe(struct engine *engine, uint64_t node, enum property_property prop,
                    struct motion_property_value value) {
    struct engine_error error = {};
    struct change change = {.node = node, .property = prop, .value = value};
    if (!engine_observe(engine, change, &error))
        return false;
    engine_frame(engine);
    return true;
}

static struct transition spring(void) {
    return (struct transition){.property = {.kind = TRANSITION_PROPERTY_ALL},
                               .timing = {TIMING_FUNCTION_SPRING, .spring = platform_feel_android().spring}};
}

static void seed_node(struct engine *engine, uint64_t node) {
    double now = engine_now(engine);
    struct engine_error error = {};
    for (unsigned i = 0; i < 4; i++) {
        enum property_property prop = PROPERTY_PROPERTY_ALL.at[i];
        if (!engine_value(engine, node, prop).some) {
            engine_advance(engine, now, &error);
            bool unit = prop == PROPERTY_PROPERTY_SCALE || prop == PROPERTY_PROPERTY_OPACITY;
            observe(engine, node, prop, motion_property_value_new(unit ? 1.0 : 0.0, 0.0));
        }
    }
    struct transitions list = {};
    PUSH(&list.value, spring());
    engine_set_transitions(engine, node, list, &error);
}

JNIEXPORT jint JNICALL Java_exact_android_Native_gestureRegisterDsl(JNIEnv *env, jclass, jlong handle,
                                                                    jlong node, jstring source,
                                                                    jboolean height_handle) {
    HOST_CALL;
    struct hybrid_gestures *s = gestures(handle);
    if (!s)
        return 0;
    struct gesture_error error = {};
    struct program_id id;
    if (height_handle) {
        struct gesture_program program = gesture_program_height_drag(node, 0, FLT_MAX, (struct f64_list){});
        if (program.kind != GESTURE_PROGRAM_SINGLE)
            return 0;
        program.single.release = (struct release_rule){.kind = RELEASE_RULE_RETURN_TO_REST};
        program.single.bounds = (struct transfer_bounds){TRANSFER_BOUNDS_CLAMP, .clamp = {0, FLT_MAX}};
        program.single.scroll = SCROLL_POLICY_BLOCK_SCROLL;
        seed_node(&s->engine, node);
        if (!gesture_runtime_register(&s->runtime, program, &id, &error))
            return 0;
    } else {
        struct slice dsl = {};
        if (!hybrid_read_string(env, source, &dsl))
            return 0;
        seed_node(&s->engine, node);
        struct program_id_list ids = {};
        if (!gesture_runtime_register_dsl(&s->runtime, node, dsl, &ids, &error) || !ids.count)
            return 0;
        id = ids.at[0];
    }
    struct gesture_id_option gesture = gesture_runtime_primary_gesture_id(&s->runtime, id);
    if (!gesture.some || !gesture.value.value)
        return 0;
    if (height_handle)
        u64_set_add(&s->height_handles, node);
    return (jint)gesture.value.value;
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_gestureRetune(JNIEnv *env, jclass, jlong handle,
                                                                   jlong node, jstring before, jstring after) {
    HOST_CALL;
    struct hybrid_gestures *s = gestures(handle);
    struct slice a, b;
    return s && hybrid_read_string(env, before, &a) && hybrid_read_string(env, after, &b)
           && gesture_runtime_retune(&s->runtime, node, a, b);
}

JNIEXPORT void JNICALL Java_exact_android_Native_gestureMeasure(JNIEnv *, jclass, jlong handle, jlong node,
                                                                jdouble width) {
    HOST_CALL;
    if (handle)
        gesture_runtime_measure(&gestures(handle)->runtime, node, width);
}

JNIEXPORT jint JNICALL Java_exact_android_Native_gestureScrollArbitration(JNIEnv *, jclass, jlong handle,
                                                                          jint id, jint axes) {
    HOST_CALL;
    if (!handle)
        return 0;
    const struct gesture_arena *arena = gesture_runtime_arena(&gestures(handle)->runtime);
    enum scroll_axes scroll = axes == 1   ? SCROLL_AXES_HORIZONTAL
                              : axes == 2 ? SCROLL_AXES_VERTICAL
                              : axes == 3 ? SCROLL_AXES_BOTH
                                          : SCROLL_AXES_NONE;
    struct scroll_decision_option d =
        gesture_arena_scroll_arbitration(arena, (struct gesture_id){(uint32_t)id}, scroll);
    if (!d.some)
        return 0;
    return d.value.allow_simultaneous | (d.value.require_scroll_failure << 1)
           | (d.value.block_scroll_intercept << 2);
}

static jint record_events(struct hybrid_gestures *s, struct gesture_program_event_list events) {
    jint state = 0;
    EACH (event, events) {
        switch (event->kind) {
        case GESTURE_PROGRAM_EVENT_LIFECYCLE:
            state = event->lifecycle.kind + 1;
            break;
        case GESTURE_PROGRAM_EVENT_HAPTIC:
            PUSH(&s->haptics, event->haptic);
            break;
        case GESTURE_PROGRAM_EVENT_COMMIT: {
            const struct gesture_commit *commit = &event->commit;
            if (commit->kind.kind == GESTURE_COMMIT_KIND_HEIGHT_RELEASE
                && u64_set_has(s->height_handles, commit->node)) {
                // Keep the released height until the sheet owner chooses its next stop.
                engine_remove_property(&s->engine, commit->node, PROPERTY_PROPERTY_HEIGHT);
                struct change change = {
                    .node = commit->node,
                    .property = PROPERTY_PROPERTY_HEIGHT,
                    .value = motion_property_value_new(commit->kind.height_release.height, 0)};
                struct engine_error ignored = {};
                engine_observe(&s->engine, change, &ignored);
            }
            PUSH(&s->commits, *commit);
            break;
        }
        case GESTURE_PROGRAM_EVENT_PRESENT:
            break;
        }
    }
    return state;
}

static enum pointer_phase pointer_phase(jint phase) {
    const enum pointer_phase phases[] = {POINTER_PHASE_DOWN, POINTER_PHASE_MOVE, POINTER_PHASE_UP,
                                         POINTER_PHASE_CANCEL, POINTER_PHASE_LOST_CAPTURE};
    return phase >= 0 && phase <= 4 ? phases[phase] : POINTER_PHASE_CANCEL;
}

static bool hit_chain(JNIEnv *env, jlongArray nodes, struct u64_list *out) {
    jsize len = nodes ? (*env)->GetArrayLength(env, nodes) : 0;
    if (!len)
        return true;
    if ((size_t)len > SIZE_MAX / sizeof(uint64_t))
        return false;
    *out = (struct u64_list){allocate(len * sizeof(uint64_t)), len, len};
    (*env)->GetLongArrayRegion(env, nodes, 0, len, (jlong *)out->at);
    return !(*env)->ExceptionCheck(env);
}

JNIEXPORT jint JNICALL Java_exact_android_Native_gestureStepPointer(
    JNIEnv *env, jclass, jlong handle, jint id, jint phase, jdouble x, jdouble y, jdouble time,
    jdouble leading, jdouble trailing, jlongArray nodes, jboolean still) {
    HOST_CALL;
    struct hybrid_gestures *s = gestures(handle);
    struct u64_list hits = {};
    if (!s || !hit_chain(env, nodes, &hits))
        return 0;
    engine_set_still(&s->engine, still);
    struct pointer_sample sample = pointer_sample_new(id, pointer_phase(phase), x, y, time);
    sample.edge = (struct edge_distances){leading, trailing};
    struct gesture_program_event_list events = {};
    struct gesture_error error = {};
    if (!gesture_runtime_step_host(&s->runtime, sample, hits, &s->engine, &events, &error))
        return 0;
    return record_events(s, events);
}

JNIEXPORT jint JNICALL Java_exact_android_Native_gestureAdvance(JNIEnv *, jclass, jlong handle,
                                                                 jdouble now, jboolean still) {
    HOST_CALL;
    struct hybrid_gestures *s = gestures(handle);
    if (!s)
        return 0;
    engine_set_still(&s->engine, still);
    struct gesture_program_event_list events = {};
    struct gesture_error error = {};
    if (!gesture_runtime_advance(&s->runtime, now, &s->engine, &events, &error))
        return 0;
    return record_events(s, events);
}

JNIEXPORT jdouble JNICALL Java_exact_android_Native_gestureNextDeadline(JNIEnv *, jclass, jlong handle) {
    HOST_CALL;
    if (!handle)
        return -1;
    struct f64_option next = gesture_runtime_next_deadline(&gestures(handle)->runtime);
    return next.some ? next.value : -1;
}

JNIEXPORT void JNICALL Java_exact_android_Native_gestureDetachNode(JNIEnv *, jclass, jlong handle,
                                                                   jlong node) {
    HOST_CALL;
    struct hybrid_gestures *s = gestures(handle);
    if (!s)
        return;
    struct gesture_program_event_list events = gesture_runtime_detach_node(&s->runtime, node, &s->engine);
    u64_set_remove(&s->height_handles, node);
#if EXACT_ANDROID_DRAG_TIMELINES
    drag_follow_map_remove(&s->follows, node, nullptr);
#endif
    engine_remove(&s->engine, node);
    RETAIN(c, &s->commits, c->node != (uint64_t)node);
    RETAIN(c, &s->haptics, c->node != (uint64_t)node);
    record_events(s, events);
}

static bool transition_for(enum property_property property, int curve, double duration, double delay,
                           const double p[4], struct transition *out) {
    struct transition_property only = {TRANSITION_PROPERTY_PROPERTY, .property = property};
    return hybrid_transition(only, curve, duration, delay, p, out);
}

static bool land(struct engine *engine, uint64_t node, enum property_property property) {
    if (!engine_is_active(engine, node, property))
        return true;
    struct motion_property_value_option target = engine_target(engine, node, property);
    struct engine_error error = {};
    return !target.some || engine_snap(engine, node, property, target.value, &error);
}

static bool has_height(const struct hybrid_gestures *s, uint64_t node) {
    struct u64_list nodes = gesture_runtime_height_program_nodes(&s->runtime);
    EACH (id, nodes)
        if (*id == node)
            return true;
    return false;
}

static void frame_at(struct engine *engine, double now) {
    if (now > engine_now(engine)) {
        struct engine_error ignored = {};
        engine_advance(engine, now, &ignored);
        engine_frame(engine);
    }
}

JNIEXPORT void JNICALL Java_exact_android_Native_gestureSetStill(JNIEnv *, jclass, jlong handle,
                                                                 jboolean still) {
    HOST_CALL;
    if (handle)
        engine_set_still(&gestures(handle)->engine, still);
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_gestureSetClocks(
    JNIEnv *env, jclass, jlong handle, jlong node, jdoubleArray rows, jdouble now) {
    HOST_CALL;
    if (!handle)
        return false;
    struct engine *engine = &gestures(handle)->engine;
    struct transitions list = {};
    enum { clock_count = 3, columns = 7 };
    bool ended[clock_count] = {};
    if (rows) {
        jdouble values[clock_count * columns];
        if ((*env)->GetArrayLength(env, rows) != clock_count * columns)
            return false;
        (*env)->GetDoubleArrayRegion(env, rows, 0, clock_count * columns, values);
        if ((*env)->ExceptionCheck(env))
            return false;
        PUSH(&list.value, spring());
        for (unsigned i = 0; i < clock_count; i++) {
            const jdouble *row = values + i * columns;
            enum property_property property = PROPERTY_PROPERTY_ALL.at[i];
            if (row[0] <= -3 || row[0] >= 7)
                return false;
            int curve = isnan(row[0]) ? 0 : (int)row[0];
            if (curve == -2)
                continue;
            struct transition transition = TRANSITION_INITIAL;
            if (curve == -1) {
                ended[i] = true;
                transition.property = (struct transition_property){TRANSITION_PROPERTY_PROPERTY,
                                                                   .property = property};
            } else if (!transition_for(property, curve, row[1], row[2], row + 3, &transition))
                return false;
            PUSH(&list.value, transition);
        }
    }
    struct engine_error error = {};
    if ((now > engine_now(engine) && !engine_advance(engine, now, &error))
        || !engine_set_transitions(engine, node, list, &error))
        return false;
    for (unsigned i = 0; i < clock_count; i++)
        if (ended[i] && !land(engine, node, PROPERTY_PROPERTY_ALL.at[i]))
            return false;
    return true;
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_gestureSetBoxStyle(
    JNIEnv *, jclass, jlong handle, jlong node, jint code, jdouble x, jdouble y, jdouble z, jdouble w,
    jdouble width, jdouble height, jint curve, jdouble duration, jdouble delay, jdouble p1, jdouble p2,
    jdouble p3, jdouble p4, jdouble now) {
    HOST_CALL;
    if (!handle || code < 0 || code >= 5)
        return false;
    struct engine *engine = &gestures(handle)->engine;
    enum property_property property = PROPERTY_PROPERTY_ALL.at[code];
    struct motion_property_value value = motion_property_value_four(x, y, z, w);
    struct engine_error error = {};
#if EXACT_MOTION_TRANSACTION
    if (curve == -2)
        return engine_snap(engine, node, property, value, &error);
#endif
    struct transitions list = {};
    if (curve != -1) {
        double parameters[] = {p1, p2, p3, p4};
        struct transition transition;
        if (!transition_for(property, curve, duration, delay, parameters, &transition))
            return false;
        if (property == PROPERTY_PROPERTY_TRANSLATE && transition.timing.kind == TIMING_FUNCTION_SPRING)
            engine_set_translate_box(engine, node, (struct f64_f64_pair_option){true, {width, height}});
        PUSH(&list.value, transition);
    }
    return (now <= engine_now(engine) || engine_advance(engine, now, &error))
           && engine_set_transitions(engine, node, list, &error) && observe(engine, node, property, value);
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_gestureObserveStyle(
    JNIEnv *, jclass, jlong handle, jlong node, jint code, jdouble x, jdouble y, jdouble z, jdouble w,
    jdouble width, jdouble height, jdouble now) {
    HOST_CALL;
    struct hybrid_gestures *s = gestures(handle);
    if (!s || code < 0 || code >= 5 || !isfinite(x) || !isfinite(y) || !isfinite(z) || !isfinite(w))
        return false;
    enum property_property property = PROPERTY_PROPERTY_ALL.at[code];
    if (property == PROPERTY_PROPERTY_HEIGHT && !has_height(s, node))
        return false;
    struct engine *engine = &s->engine;
    struct motion_property_value value = motion_property_value_four(x, y, z, w);
    struct motion_property_value_option target = engine_target(engine, node, property);
    if (target.some && motion_property_value_equal(&target.value, &value))
        return false;
    if (property == PROPERTY_PROPERTY_TRANSLATE)
        engine_set_translate_box(engine, node, (struct f64_f64_pair_option){true, {width, height}});
    struct engine_error error = {};
    return (now <= engine_now(engine) || engine_advance(engine, now, &error))
           && observe(engine, node, property, value) && !engine_is_held(engine, node, property);
}

#if EXACT_ANDROID_DRAG_TIMELINES
static void seek(struct hybrid_gestures *s, uint64_t node) {
    const struct drag_follow *follow = drag_follow_map_get(s->follows, node);
    if (!follow)
        return;
    struct named_timeline timeline = {.kind = NAMED_TIMELINE_INACTIVE};
    if (follow->source.some) {
        uint64_t source = follow->source.value;
        if (!engine_value(&s->engine, source, PROPERTY_PROPERTY_TRANSLATE).some)
            seed_node(&s->engine, source);
        engine_set_drag_timeline(&s->engine, source, (struct bool_option){true, follow->horizontal});
        timeline = (struct named_timeline){NAMED_TIMELINE_SOURCE, .source = source};
    }
    struct named_timeline_f64_x2_pair_option binding = {true, {timeline, follow->range}};
    engine_set_animation_timeline(&s->engine, node, binding);
}

#endif

#if EXACT_ANDROID_KEYFRAMES
JNIEXPORT jint JNICALL Java_exact_android_KeyframesNative_play(
    JNIEnv *env, jclass, jlong handle, jlong node, jstring source, jdouble now, jboolean still) {
    HOST_CALL;
    struct hybrid_gestures *s = gestures(handle);
    struct slice wire, error = {};
    struct wire_motion motion = {};
    if (!s || !hybrid_read_string(env, source, &wire)
        || (wire.length && !motion_decode_base64_wire(wire, &motion, &error)))
        return 0;
    bool follows = false;
#if EXACT_ANDROID_DRAG_TIMELINES
    if (motion.timeline.some && motion.timeline.value.consumer) {
        const struct wire_timeline *t = &motion.timeline.value;
        struct drag_follow follow = {
            .source = {t->source && !t->percent_mask, t->source},
            .horizontal = t->horizontal,
            .range = {{t->range.at[0], t->range.at[1]}},
        };
        drag_follow_map_put(&s->follows, node, follow);
        follows = true;
        seek(s, node);
    } else if (drag_follow_map_remove(&s->follows, node, nullptr))
        engine_set_animation_timeline(&s->engine, node, (struct named_timeline_f64_x2_pair_option){});
#endif
    struct animations list = {};
    EACH (entry, motion.enter) {
        struct animation animation = hybrid_keyframe_animation(entry);
        if (still && !follows) {
            if (!isfinite(animation_end_time(&animation)))
                continue;
            animation.duration = 0;
            animation.delay = 0;
        }
        PUSH(&list.value, animation);
    }
    struct engine_error refused = {};
    if (!(now <= engine_now(&s->engine) || engine_advance(&s->engine, now, &refused))
        || !engine_set_animations(&s->engine, node, &list, &refused))
        return 0;
    return 1 + follows;
}
#endif

JNIEXPORT jboolean JNICALL Java_exact_android_Native_gestureSampleTransform(
    JNIEnv *env, jclass, jlong handle, jlong node, jdouble now, jdoubleArray out) {
    HOST_CALL;
    struct hybrid_gestures *s = gestures(handle);
    if (!s || !out || (*env)->GetArrayLength(env, out) < 9)
        return false;
    struct engine *engine = &s->engine;
    frame_at(engine, now);
    if (engine_is_still(engine))
        for (unsigned i = 0; i < 5; i++)
            land(engine, node, PROPERTY_PROPERTY_ALL.at[i]);
#if EXACT_ANDROID_DRAG_TIMELINES
    seek(s, node);
#endif
    jdouble values[9] = {0, 0, 1, 0, 1, NAN, 0, 0, 1};
    bool active = false;
    for (unsigned i = 0; i < 5; i++) {
        enum property_property property = PROPERTY_PROPERTY_ALL.at[i];
        active |= engine_is_active(engine, node, property);
#if EXACT_ANDROID_KEYFRAMES
        struct motion_property_value_option v = engine_sampled_value(engine, node, property);
#else
        struct motion_property_value_option v = engine_value(engine, node, property);
#endif
        if (!v.some || (property == PROPERTY_PROPERTY_HEIGHT && !has_height(s, node)))
            continue;
        if (property == PROPERTY_PROPERTY_TRANSLATE) {
            values[0] = v.value.x;
            values[1] = v.value.y;
            values[6] = v.value.z;
            values[7] = v.value.w;
        } else {
            values[i + 1] = v.value.x;
            if (property == PROPERTY_PROPERTY_SCALE)
                values[8] = v.value.y;
        }
    }
#if EXACT_ANDROID_KEYFRAMES
    EACH (play, engine_animation_plays(engine, node)) {
        if (!play->hold.some && animation_play_local(play, engine_now(engine))
                                < animation_end_time(&play->animation)) {
            active = true;
            break;
        }
    }
#endif
    (*env)->SetDoubleArrayRegion(env, out, 0, 9, values);
    return !(*env)->ExceptionCheck(env) && active;
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_gestureHandoffBounds(
    JNIEnv *env, jclass, jlong handle, jlong node, jdoubleArray out) {
    HOST_CALL;
    if (!handle || !out || (*env)->GetArrayLength(env, out) < 2)
        return false;
    struct f64_f64_pair_option bounds = gesture_runtime_handoff_detent_bounds(&gestures(handle)->runtime, node);
    if (!bounds.some)
        return false;
    const jdouble pair[] = {bounds.value.first, bounds.value.second};
    (*env)->SetDoubleArrayRegion(env, out, 0, 2, pair);
    return !(*env)->ExceptionCheck(env);
}

JNIEXPORT jintArray JNICALL Java_exact_android_Native_gestureTakeHaptics(JNIEnv *env, jclass, jlong handle) {
    HOST_CALL;
    struct hybrid_gestures *s = gestures(handle);
    if (!s || !s->haptics.count)
        return nullptr;
    uint32_t count = s->haptics.count;
    if (count > INT32_MAX || (size_t)count > SIZE_MAX / sizeof(jint)) {
        hybrid_refuse(env, TEXT("The haptic list exceeds the Android array limit."));
        return nullptr;
    }
    jintArray result = (*env)->NewIntArray(env, count);
    if (!result)
        return nullptr;
    jint *codes = allocate(count * sizeof(jint));
    for (uint32_t i = 0; i < count; i++)
        codes[i] = s->haptics.at[i].kind;
    (*env)->SetIntArrayRegion(env, result, 0, count, codes);
    if ((*env)->ExceptionCheck(env))
        return nullptr;
    s->haptics.count = 0;
    return result;
}

JNIEXPORT jobjectArray JNICALL Java_exact_android_Native_gestureTakeCommits(JNIEnv *env, jclass,
                                                                           jlong handle) {
    HOST_CALL;
    struct hybrid_gestures *s = gestures(handle);
    if (!s || !s->commits.count)
        return nullptr;
    if (s->commits.count > INT32_MAX / 3) {
        hybrid_refuse(env, TEXT("The gesture list exceeds the Android array limit."));
        return nullptr;
    }
    struct slice_list flat = {};
    EACH (commit, s->commits) {
        PUSH(&flat, format("{}", commit->node));
        PUSH(&flat, format("{}", gesture_commit_wire_id(commit)));
        PUSH(&flat, gesture_commit_format_payload(commit));
    }
    jobjectArray result = hybrid_strings(env, flat.at, flat.count);
    if (result)
        s->commits = (struct gesture_commit_list){};
    return result;
}

struct reorder_reader {
    const uint8_t *at;
    uint32_t left;
};

static_assert(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ && sizeof(float) == 4);

static bool read_word(struct reorder_reader *reader, uint32_t *out) {
    if (reader->left < 4)
        return false;
    memcpy(out, reader->at, 4);
    reader->at += 4;
    reader->left -= 4;
    return true;
}

static bool read_number(struct reorder_reader *reader, double *out) {
    float value;
    if (reader->left < 4)
        return false;
    memcpy(&value, reader->at, 4);
    reader->at += 4;
    reader->left -= 4;
    *out = value;
    return true;
}

static bool read_key(struct reorder_reader *reader, struct slice *out) {
    uint32_t len;
    if (!read_word(reader, &len) || reader->left < len || !valid_utf8((const char *)reader->at, len))
        return false;
    *out = (struct slice){(const char *)reader->at, len};
    reader->at += len;
    reader->left -= len;
    return true;
}

static int slot_order(const void *a, const void *b) {
    size_t x = ((const struct reorder_slot *)a)->logical_index;
    size_t y = ((const struct reorder_slot *)b)->logical_index;
    return (x > y) - (x < y);
}

static bool read_reorder_list(struct reorder_reader *reader, struct reorder_list_desc *list) {
    uint32_t node, total, count;
    struct slice group;
    if (!read_word(reader, &node) || !read_word(reader, &total)
        || !read_number(reader, &list->viewport_origin.at[0])
        || !read_number(reader, &list->viewport_origin.at[1])
        || !read_number(reader, &list->viewport_size.at[0])
        || !read_number(reader, &list->viewport_size.at[1])
        || !read_number(reader, &list->scroll_y) || !read_number(reader, &list->max_scroll_y)
        || !read_number(reader, &list->content_extent) || !read_key(reader, &list->list_id)
        || !read_key(reader, &group) || !read_word(reader, &count))
        return false;
    list->list_node = node;
    list->total_count = total;
    list->document_x = list->viewport_origin.at[0];
    if (group.length)
        list->group = (struct slice_option){true, group};
    bool grid = count >> 31;
    count &= 0x7fffffff;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t row, index;
        struct reorder_slot slot = {};
        if (!read_word(reader, &row) || !read_word(reader, &index)
            || !read_number(reader, &slot.y) || !read_number(reader, &slot.height))
            return false;
        slot.row_node = row;
        slot.logical_index = index;
        if (grid) {
#if MOTION_TILES && (!EXACT_CORE_PRODUCT || EXACT_TILE_REORDER)
            struct f64_x2 tile;
            if (!read_number(reader, &tile.at[0]) || !read_number(reader, &tile.at[1]))
                return false;
            PUSH(&list->tiles, tile);
#else
            return false;
#endif
        }
        if (!read_key(reader, &slot.key))
            return false;
        PUSH(&list->slots, slot);
    }
    // Grid slots arrive in order and keep their matching tile.
    SORT(&list->slots, slot_order);
    return true;
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_gestureSyncReorder(
    JNIEnv *env, jclass, jlong handle, jbyteArray data, jdouble now) {
    HOST_CALL;
    struct hybrid_gestures *s = gestures(handle);
    struct u8_list bytes;
    if (!s || !data || !hybrid_read_bytes(env, data, &bytes))
        return false;
    struct reorder_reader reader = {bytes.at, bytes.count};
    struct reorder_list_desc_list lists = {};
    struct reorder_handle_desc_list handles = {};
    uint32_t count;
    if (!read_word(&reader, &count))
        return false;
    for (uint32_t i = 0; i < count; i++) {
        struct reorder_list_desc list = {};
        if (!read_reorder_list(&reader, &list))
            return false;
        PUSH(&lists, list);
    }
    if (!read_word(&reader, &count))
        return false;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t grip, row, list;
        if (!read_word(&reader, &grip) || !read_word(&reader, &row) || !read_word(&reader, &list)
            || !reader.left)
            return false;
        struct reorder_handle_desc desc = {grip, row, list, *reader.at++ != 0};
        reader.left--;
        PUSH(&handles, desc);
    }
    struct reorder_session *reorder = gesture_runtime_reorder_mut(&s->runtime);
    record_events(s, reorder_session_sync_lists(reorder, lists, handles, &s->engine, now));
    return reorder_session_is_active(reorder);
}

JNIEXPORT jint JNICALL Java_exact_android_Native_gestureReorderStepPointer(
    JNIEnv *env, jclass, jlong handle, jint id, jint phase, jdouble x, jdouble y, jdouble now,
    jlongArray nodes) {
    HOST_CALL;
    struct hybrid_gestures *s = gestures(handle);
    struct u64_list hits = {};
    if (!s || phase < 0 || !hit_chain(env, nodes, &hits))
        return 0;
    struct platform_feel_option feel = gesture_runtime_platform_feel(&s->runtime);
    double slop = feel.some ? feel.value.slop : platform_feel_android().slop;
    struct reorder_session *reorder = gesture_runtime_reorder_mut(&s->runtime);
    struct bool_gesture_program_event_list_pair step = reorder_session_step_pointer_root(
        reorder, id, pointer_phase(phase), x, y, now, hits, slop, &s->engine);
    record_events(s, step.second);
    return step.first | (reorder_session_is_active(reorder) << 1)
           | ((reorder_session_phase(reorder) == REORDER_PHASE_DRAGGING) << 2);
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_gestureReorderStepScroll(
    JNIEnv *, jclass, jlong handle, jlong list, jdouble y, jdouble now) {
    HOST_CALL;
    struct hybrid_gestures *s = gestures(handle);
    if (!s)
        return false;
    struct reorder_session *reorder = gesture_runtime_reorder_mut(&s->runtime);
    record_events(s, reorder_session_step_scroll(reorder, list, y, now, &s->engine));
    return reorder_session_is_active(reorder);
}

JNIEXPORT void JNICALL Java_exact_android_Native_gestureReorderRejectHold(JNIEnv *, jclass, jlong handle,
                                                                         jdouble now) {
    HOST_CALL;
    struct hybrid_gestures *s = gestures(handle);
    if (s)
        record_events(s, reorder_session_reject_hold(gesture_runtime_reorder_mut(&s->runtime), now,
                                                     &s->engine));
}

JNIEXPORT void JNICALL Java_exact_android_Native_gestureReorderCancel(JNIEnv *, jclass, jlong handle,
                                                                     jdouble now) {
    HOST_CALL;
    struct hybrid_gestures *s = gestures(handle);
    if (s)
        record_events(s, reorder_session_cancel(gesture_runtime_reorder_mut(&s->runtime), now, &s->engine));
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_gestureReorderAutoscroll(
    JNIEnv *env, jclass, jlong handle, jdoubleArray out) {
    HOST_CALL;
    if (!handle || !out || (*env)->GetArrayLength(env, out) < 3)
        return false;
    const struct reorder_session *reorder = gesture_runtime_reorder(&gestures(handle)->runtime);
    struct auto_scroll_hint_option hint = reorder_session_autoscroll_hint(reorder);
    if (!hint.some)
        return false;
    const jdouble values[] = {(double)hint.value.list_node, hint.value.axis, hint.value.velocity_dp_s};
    (*env)->SetDoubleArrayRegion(env, out, 0, 3, values);
    return !(*env)->ExceptionCheck(env);
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_gestureReorderLifted(
    JNIEnv *env, jclass, jlong handle, jdouble now, jlongArray nodes, jdoubleArray values) {
    HOST_CALL;
    struct hybrid_gestures *s = gestures(handle);
    if (!s || !nodes || !values || (*env)->GetArrayLength(env, nodes) < 4
        || (*env)->GetArrayLength(env, values) < 9)
        return false;
    struct reorder_session *reorder = gesture_runtime_reorder_mut(&s->runtime);
    double time = fmax(now, engine_now(&s->engine));
    record_events(s, reorder_session_advance(reorder, time, &s->engine));
    struct lifted_visual_option lifted = reorder_session_lifted_visual(reorder, &s->engine);
    if (!lifted.some)
        return false;
    const struct lifted_visual *v = &lifted.value;
    const jlong ids[] = {(jlong)v->origin_row_node, (jlong)v->origin_list_node,
                         v->hidden_row_node.some ? (jlong)v->hidden_row_node.value : 0,
                         (jlong)v->target_list_node};
    const jdouble fields[] = {v->origin_rect.at[0], v->origin_rect.at[1], v->origin_rect.at[2],
                              v->origin_rect.at[3], v->dx, v->dy, v->scale, v->elevation, v->opacity};
    (*env)->SetLongArrayRegion(env, nodes, 0, 4, ids);
    if ((*env)->ExceptionCheck(env))
        return false;
    (*env)->SetDoubleArrayRegion(env, values, 0, 9, fields);
    return !(*env)->ExceptionCheck(env);
}

JNIEXPORT jdoubleArray JNICALL Java_exact_android_Native_gestureReorderSiblingOffsets(
    JNIEnv *env, jclass, jlong handle, jdouble now) {
    HOST_CALL;
    struct hybrid_gestures *s = gestures(handle);
    if (!s)
        return nullptr;
    frame_at(&s->engine, now);
    const struct reorder_session *reorder = gesture_runtime_reorder(&s->runtime);
    struct u64_list rows = reorder_session_active_sibling_nodes(reorder);
    bool grid = MOTION_TILES && (!EXACT_CORE_PRODUCT || EXACT_TILE_REORDER)
                && reorder_session_has_grid(reorder);
    bool active = reorder_session_is_active(reorder);
    size_t stride = grid ? 3 : 2;
    if (rows.count > (INT32_MAX - 1) / stride || rows.count > (SIZE_MAX / sizeof(jdouble) - 1) / stride)
        return nullptr;
    jsize size = (jsize)(rows.count * stride + 1);
    jdoubleArray result = (*env)->NewDoubleArray(env, size);
    if (!result)
        return nullptr;
    jdouble *values = allocate(size * sizeof(jdouble));
    size_t i = 0;
    EACH (row, rows) {
        active |= engine_is_active(&s->engine, REORDER_OFFSET_NODE_BIT | *row, PROPERTY_PROPERTY_TRANSLATE);
        struct f64_x2 offset = reorder_session_sibling_shift(reorder, *row, &s->engine);
        values[i++] = (double)*row;
        if (grid)
            values[i++] = offset.at[0];
        values[i++] = offset.at[1];
    }
    values[i] = active + 2 * grid;
    (*env)->SetDoubleArrayRegion(env, result, 0, size, values);
    return (*env)->ExceptionCheck(env) ? nullptr : result;
}

JNIEXPORT jobjectArray JNICALL Java_exact_android_Native_gestureReorderActions(
    JNIEnv *env, jclass, jlong handle, jlong grip) {
    HOST_CALL;
    if (!handle)
        return nullptr;
    const struct reorder_session *reorder = gesture_runtime_reorder(&gestures(handle)->runtime);
    struct reorder_available_actions actions = reorder_session_available_actions(reorder, grip);
    struct slice_list flat = {};
    PUSH(&flat, format("{}", actions.can_move_up | (actions.can_move_down << 1)));
    EACH (target, actions.target_lists) {
        PUSH(&flat, format("{}", target->first));
        PUSH(&flat, target->second);
    }
    return hybrid_strings(env, flat.at, flat.count);
}

JNIEXPORT jboolean JNICALL Java_exact_android_Native_gestureReorderStepAction(
    JNIEnv *, jclass, jlong handle, jlong grip, jint kind, jlong target_list, jdouble now) {
    HOST_CALL;
    struct hybrid_gestures *s = gestures(handle);
    if (!s || kind < 0 || kind > 2)
        return false;
    const enum reorder_step_action_kind kinds[] = {REORDER_STEP_ACTION_MOVE_UP, REORDER_STEP_ACTION_MOVE_DOWN,
                                                   REORDER_STEP_ACTION_MOVE_TO_LIST};
    struct reorder_step_action action = {kinds[kind], .move_to_list = (uint64_t)target_list};
    struct reorder_session *reorder = gesture_runtime_reorder_mut(&s->runtime);
    struct gesture_program_event_option event = reorder_session_step_action(reorder, grip, action, now,
                                                                           &s->engine);
    if (!event.some)
        return false;
    record_events(s, (struct gesture_program_event_list){&event.value, 1, 1});
    return true;
}
#endif
