// android/hybrid/src/layout_motion.rs, exit_motion.rs and exit_player.rs
#include "../base/flags.h"
#if EXACT_ANDROID && (EXACT_LAYOUT_MOTION || EXACT_EXIT_MOTION)
#include "hybrid-delta-wire.h"
#include "hybrid-motion.h"
#include "../base/file.h"

static void release_motion(jlong handle) {
    if (handle) {
        let_go((void *)(uintptr_t)handle);
        collect_soon();
    }
}

#if EXACT_LAYOUT_MOTION
static struct engine *layout(jlong handle) {
    return (struct engine *)(uintptr_t)handle;
}

JNIEXPORT jlong JNICALL Java_exact_android_LayoutNative_create(JNIEnv *, jclass) {
    HOST_CALL;
    struct engine *engine = NEW(struct engine);
    *engine = engine_new();
    return (jlong)(uintptr_t)hold(engine);
}

JNIEXPORT void JNICALL Java_exact_android_LayoutNative_destroy(JNIEnv *, jclass, jlong handle) {
    HOST_CALL;
    release_motion(handle);
}

JNIEXPORT void JNICALL Java_exact_android_LayoutNative_remove(JNIEnv *, jclass, jlong handle, jint id) {
    HOST_CALL;
    if (handle)
        engine_remove(layout(handle), id);
}

JNIEXPORT jboolean JNICALL Java_exact_android_LayoutNative_advance(JNIEnv *, jclass, jlong handle,
                                                                 jdouble now) {
    HOST_CALL;
    struct engine *engine = layout(handle);
    struct engine_error error = {};
    return engine && engine_advance(engine, fmax(now, engine_now(engine)), &error);
}

JNIEXPORT jboolean JNICALL Java_exact_android_LayoutNative_observe(
    JNIEnv *, jclass, jlong handle, jint id, jdouble x, jdouble y, jdouble width, jdouble height,
    jint curve, jdouble duration, jdouble delay, jdouble p1, jdouble p2, jdouble p3, jdouble p4) {
    HOST_CALL;
    struct engine *engine = layout(handle);
    if (!engine)
        return false;
    struct engine_error error = {};
    if (curve < 0)
        engine_remove(engine, id);
    else {
        struct transition timing;
        struct transition_property all = {.kind = TRANSITION_PROPERTY_ALL};
        const double parameters[] = {p1, p2, p3, p4};
        if (!hybrid_transition(all, curve, duration, delay, parameters, &timing))
            return false;
        struct transitions list = {.value = {&timing, 1, 1}};
        if (!engine_set_layout_transition(engine, id, &list, &error))
            return false;
    }
    struct change change = {.node = id, .property = PROPERTY_PROPERTY_LAYOUT,
                            .value = motion_property_value_four(x, y, width, height)};
    return engine_observe(engine, change, &error);
}

JNIEXPORT jboolean JNICALL Java_exact_android_LayoutNative_sample(JNIEnv *env, jclass, jlong handle,
                                                                 jint id, jdoubleArray out) {
    HOST_CALL;
    struct engine *engine = layout(handle);
    if (!engine || !engine_is_active(engine, id, PROPERTY_PROPERTY_LAYOUT)
        || !out || (*env)->GetArrayLength(env, out) != 4)
        return false;
    struct motion_property_value_option sample = engine_sampled_value(engine, id, PROPERTY_PROPERTY_LAYOUT);
    if (!sample.some)
        return false;
    const jdouble box[] = {sample.value.x, sample.value.y, sample.value.z, sample.value.w};
    (*env)->SetDoubleArrayRegion(env, out, 0, 4, box);
    return true;
}
#endif

#if EXACT_EXIT_MOTION
static const struct slice *exit_wire(const struct snapshot_snapshot *scene, uint32_t id) {
    const struct keyframe_anim_slice_pair *row =
        u64_keyframe_anim_slice_pair_map_get(scene->sides.keyframe_anims, id);
    return row && (row->first.flags & HAS_EXIT) ? &row->second : nullptr;
}

// The list's wrapper leaves with its only child unless the wrapper has its own exit.
static uint32_t exit_root(const struct snapshot_snapshot *scene, struct u32_set gone, uint32_t id) {
    struct u32_option parent = snapshot_snapshot_parent(scene, id);
    if (!parent.some || !u32_set_has(gone, parent.value) || exit_wire(scene, parent.value))
        return id;
    const struct scene_authored_slice_pair *row =
        u64_scene_authored_slice_pair_map_get(scene->sides.roles, parent.value);
    const struct scene_item *item = snapshot_snapshot_item(scene, parent.value);
    return row && row->first.role == SCENE_ROLE_LISTITEM && item && item->children.count == 1
           && item->children.at[0] == id ? parent.value : id;
}

void hybrid_leaving(struct hybrid_session *s, const struct scene_revision *rev) {
    struct hybrid_delta *delta = &s->delta;
    const struct snapshot_snapshot *scene = &delta->snapshot;
    delta->leaving.count = 0;
    if (!rev || !rev->removals.count)
        return;
    struct u32_set gone = {}, pages = {};
    EACH (r, rev->removals)
        if (r->table == SCENE_TABLE_NODE)
            u32_set_add(&gone, (uint32_t)r->key);
    EACH (node, rev->nodes)
        u32_set_remove(&gone, node->node);
    if (!gone.count)
        return;
    struct scene_entry_slice_pair_ref_list entries = snapshot_snapshot_entries(scene);
    EACH (entry, entries)
        u32_set_add(&pages, (*entry)->first.node);
    EACH (id, gone) {
        const struct slice *wire = exit_wire(scene, *id);
        if (!wire)
            continue;
        uint32_t root = exit_root(scene, gone, *id);
        struct u32_option parent = snapshot_snapshot_parent(scene, root);
        if (!(parent.some && u32_set_has(gone, parent.value)) && !u32_set_has(pages, root))
            PUSH(&delta->leaving, ((struct u32_slice_pair){root, *wire}));
    }
}

void hybrid_encode_leaving(struct hybrid_session *s, bool whole) {
    struct u32_slice_pair_list *rows = &s->delta.leaving;
    if (!whole && rows->count) {
        struct u8_list *buf = &s->delta.bytes;
        buf->at[buf->count - 1] = 3;
        wire_word(buf, rows->count);
        EACH (row, *rows) {
            wire_word(buf, row->first);
            wire_string(buf, row->second);
        }
    }
    *rows = (struct u32_slice_pair_list){};
}

struct hybrid_exit {
    struct engine engine;
    double width, height, end;
};

JNIEXPORT jlong JNICALL Java_exact_android_ExitNative_play(
    JNIEnv *env, jclass, jbyteArray source, jdouble width, jdouble height, jdouble x, jdouble y,
    jdouble scale_x, jdouble scale_y, jdouble rotate, jdouble opacity) {
    HOST_CALL;
    struct u8_list bytes = {};
    struct wire_motion motion = {};
    struct slice error = {};
    if (!hybrid_read_bytes(env, source, &bytes) || !text_is_utf8(text_of_bytes(bytes))
        || !motion_decode_base64_wire(text_of_bytes(bytes), &motion, &error))
        return 0;
    struct animations animations = {};
    EACH (wire, motion.exit)
        PUSH(&animations.value, hybrid_keyframe_animation(wire));
    struct hybrid_exit *player = NEW(struct hybrid_exit);
    player->engine = engine_new();
    player->width = width;
    player->height = height;
    engine_set_translate_box(&player->engine, 1, (struct f64_f64_pair_option){true, {width, height}});
    const struct change initial[] = {
        {.node = 1, .property = PROPERTY_PROPERTY_TRANSLATE, .value = motion_property_value_new(x, y)},
        {.node = 1, .property = PROPERTY_PROPERTY_SCALE, .value = motion_property_value_new(scale_x, scale_y)},
        {.node = 1, .property = PROPERTY_PROPERTY_ROTATE, .value = motion_property_value_new(rotate, 0)},
        {.node = 1, .property = PROPERTY_PROPERTY_OPACITY, .value = motion_property_value_new(opacity, 0)},
    };
    struct engine_error refused = {};
    for (size_t i = 0; i < sizeof initial / sizeof *initial; ++i)
        if (!engine_observe(&player->engine, initial[i], &refused))
            return 0;
    if (!engine_play_exit(&player->engine, 1, &animations, &player->end, &refused))
        return 0;
    return (jlong)(uintptr_t)hold(player);
}

JNIEXPORT jboolean JNICALL Java_exact_android_ExitNative_sample(JNIEnv *env, jclass, jlong handle,
                                                               jdouble seconds, jdoubleArray out) {
    HOST_CALL;
    struct hybrid_exit *player = (struct hybrid_exit *)(uintptr_t)handle;
    struct engine_error error = {};
    if (!player || seconds >= player->end || !out || (*env)->GetArrayLength(env, out) < 6
        || !engine_advance(&player->engine, seconds, &error))
        return false;
    struct engine *engine = &player->engine;
    struct motion_property_value_option at = engine_sampled_value(engine, 1, PROPERTY_PROPERTY_TRANSLATE);
    struct motion_property_value_option scale = engine_sampled_value(engine, 1, PROPERTY_PROPERTY_SCALE);
    struct motion_property_value_option angle = engine_sampled_value(engine, 1, PROPERTY_PROPERTY_ROTATE);
    struct motion_property_value_option alpha = engine_sampled_value(engine, 1, PROPERTY_PROPERTY_OPACITY);
    if (!at.some || !scale.some || !angle.some || !alpha.some)
        return false;
    const jdouble look[] = {
        at.value.x + at.value.z / 100. * player->width, at.value.y + at.value.w / 100. * player->height,
        scale.value.x, scale.value.y, angle.value.x, alpha.value.x,
    };
    (*env)->SetDoubleArrayRegion(env, out, 0, 6, look);
    return true;
}

JNIEXPORT void JNICALL Java_exact_android_ExitNative_end(JNIEnv *, jclass, jlong handle) {
    HOST_CALL;
    release_motion(handle);
}
#endif
#endif
