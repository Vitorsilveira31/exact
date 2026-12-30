// android/hybrid/src/delta/motion.rs and gestures.rs
#include "../base/flags.h"
#if EXACT_ANDROID
#include "hybrid-delta-wire.h"

static void timing(struct u8_list *buf, struct transition_timing t) {
    wire_word(buf, t.curve);
    wire_float(buf, t.duration);
    wire_float(buf, t.delay);
    if (t.curve == 6) {
        wire_float(buf, t.x1);
        wire_float(buf, t.y1);
        wire_float(buf, t.x2);
        wire_float(buf, t.y2);
    } else {
        wire_float(buf, t.stiffness);
        wire_float(buf, t.damping);
        wire_float(buf, t.mass);
    }
}

static uint32_t timing_flag(uint32_t bit, struct transition_timing t) {
    return t.curve == UINT32_MAX ? bit << 2 : bit;
}

#if EXACT_ANDROID_DRAG_TIMELINES && EXACT_ANDROID_KEYFRAMES
MAP(timeline_rows, uint32_t, struct wire_motion, u32_order);

static bool scopes(const struct wire_timeline *t, uint32_t name) {
    if (t->scope.count && !t->scope.at[0])
        return true;
    EACH (value, t->scope)
        if (*value == name)
            return true;
    return false;
}

static uint32_t source(const struct snapshot_snapshot *scene, struct timeline_rows rows,
                       struct u64_u32_map exports, uint32_t node, uint32_t name) {
    for (struct u32_option at = {true, node}; at.some; at = snapshot_snapshot_parent(scene, at.value)) {
        const struct wire_motion *row = timeline_rows_get(rows, at.value);
        if (!row)
            continue;
        const struct wire_timeline *t = &row->timeline.value;
        if (t->source == name)
            return at.value;
        if (scopes(t, name)) {
            const uint32_t *only = u64_u32_map_get(exports, ((uint64_t)at.value << 32) | name);
            return only ? *only : 0;
        }
    }
    return 0;
}

// A name can be followed only if a single source exports it into the nearest scope.
static void followers(const struct snapshot_snapshot *scene, const struct scene_revision *rev,
                      struct hybrid_patch *patch) {
    bool moved = patch->whole || !rev || rev->nodes.count || rev->keyframe_anims.count;
    if (!moved)
        EACH (rem, rev->removals)
            moved |= rem->table == SCENE_TABLE_NODE || rem->table == SCENE_TABLE_KEYFRAME_ANIM;
    if (!moved && !patch->motion.count)
        return;
    struct timeline_rows rows = {};
    struct u64_u32_map exports = {};
    struct slice error;
    EACH (entry, scene->sides.keyframe_anims) {
        struct slice wire = entry->value.second;
        struct wire_motion row;
        if (motion_names_timeline(wire) && motion_decode_base64_wire(wire, &row, &error) && row.timeline.some)
            timeline_rows_put(&rows, entry->key, row);
    }
    EACH (entry, rows) {
        uint32_t name = entry->value.timeline.value.source;
        if (!name)
            continue;
        struct u32_option at = snapshot_snapshot_parent(scene, entry->key);
        for (; at.some; at = snapshot_snapshot_parent(scene, at.value)) {
            const struct wire_motion *scope = timeline_rows_get(rows, at.value);
            if (!scope || !scopes(&scope->timeline.value, name))
                continue;
            bool fresh;
            uint32_t *only = u64_u32_map_entry(&exports, ((uint64_t)at.value << 32) | name, &fresh);
            *only = fresh ? entry->key : 0;
            break;
        }
    }
    EACH (entry, rows) {
        struct wire_timeline t = entry->value.timeline.value;
        if (!t.consumer || !entry->value.enter.count)
            continue;
        t.source = source(scene, rows, exports, entry->key, t.consumer);
        const struct wire_motion *drag = timeline_rows_get(rows, t.source);
        t.horizontal = drag && drag->timeline.value.horizontal;
        t.scope = (struct u32_list){};
        struct slice text;
        if (motion_encode_base64_motion(entry->value.enter, (struct wire_anim_list){}, &t, &text, &error)) {
            u32_slice_map_put(&patch->followers, entry->key, text);
            if (moved)
                u32_set_add(&patch->motion, entry->key);
        }
    }
}
#endif

static void motion(struct u8_list *buf, const struct scene_sides *sides,
                   const struct hybrid_patch *patch, uint32_t id) {
    (void)patch;
    const struct gesture_slice_pair *g = u64_gesture_slice_pair_map_get(sides->gestures, id);
    uint32_t depth = g ? g->first.target_depth : 0;
    uint32_t event = 0;
    if (depth)
        event = g->second.length ? NATIVE_EVENT_TRANSFORM_GEOMETRY : NATIVE_EVENT_HEIGHT_RELEASE;
    const struct transform_slice_pair *row = u64_transform_slice_pair_map_get(sides->transforms, id);
    struct transform t = row ? row->first : (struct transform){.scale = 1, .scale_y = 1};
#if EXACT_ANDROID_KEYFRAMES
    const struct keyframe_anim_slice_pair *frames =
        u64_keyframe_anim_slice_pair_map_get(sides->keyframe_anims, id);
    bool enter = frames && (frames->first.flags & HAS_ENTER);
    if (enter) {
        // Keyframes play over the resting values, including properties without a transition.
        if (!(t.transitions & 2))
            t.opacity_timing.curve = UINT32_MAX;
        if (!(t.transitions & 4))
            t.translate_timing.curve = UINT32_MAX;
        if (!(t.transitions & 128))
            t.rotate_timing.curve = UINT32_MAX;
        t.transitions |= 2 | 4 | 128;
    }
#endif
    wire_word(buf, id);
    wire_word(buf, event);
    wire_word(buf, depth);
    wire_word(buf, t.touch_action);
    wire_float(buf, t.tx);
    wire_float(buf, t.ty);
    wire_float(buf, t.scale);
    wire_float(buf, t.scale_y);

    uint32_t styles = t.transitions & (1 | 2 | 4 | 128);
#if EXACT_NO_GESTURES
    styles = 0;
#endif
    bool untimed = t.scale_timing.curve == UINT32_MAX;
    uint32_t flags = untimed && styles ? 512 : styles & 1;
    if (styles & 2)
        flags |= timing_flag(4, t.opacity_timing);
    if (styles & 4)
        flags |= timing_flag(8, t.translate_timing);
    if (styles & 128)
        flags |= timing_flag(64, t.rotate_timing);
#if EXACT_LAYOUT_MOTION
    if (t.transitions & 16)
        flags |= 2;
#endif
#if EXACT_ANDROID_KEYFRAMES
    if (enter)
        flags |= 128;
#endif
    wire_word(buf, flags);
    timing(buf, flags & 1 ? t.scale_timing : (struct transition_timing){});
    if (flags & 2)
        timing(buf, t.layout_timing);
    if (flags & 4)
        timing(buf, t.opacity_timing);
    if (flags & 8)
        timing(buf, t.translate_timing);
    if (styles & 4) {
        wire_float(buf, t.tx_pct);
        wire_float(buf, t.ty_pct);
    }
    if (flags & 64)
        timing(buf, t.rotate_timing);
    if (styles & 128)
        wire_float(buf, t.axis_z < 0 ? -t.angle : t.angle);
#if EXACT_ANDROID_KEYFRAMES
    if (enter) {
        struct slice wire = frames->second;
#if EXACT_ANDROID_DRAG_TIMELINES
        const struct slice *bound = u32_slice_map_get(patch->followers, id);
        if (bound)
            wire = *bound;
#endif
        wire_string(buf, wire);
    }
#endif
}

static void styles(struct hybrid_delta *delta, bool whole) {
    const struct scene_sides *sides = &delta->snapshot.sides;
    struct u8_list *buf = &delta->bytes;
    uint32_t at = buf->count, count = 0;
    wire_word(buf, 0);
    EACH (entry, delta->gestures) {
        const struct gesture_slice_pair *row = u64_gesture_slice_pair_map_get(sides->gestures, entry->key);
        if (!row)
            continue;
        const struct gesture *g = &row->first;
        uint8_t mask = (g->style_mask & 31) | (entry->value.mask & 15);
        if (!mask)
            continue;
        struct hybrid_gesture_style current = {mask, {g->tx, g->ty, g->scale, g->rotate, g->opacity, g->height}, {}};
        const struct transform_slice_pair *t = u64_transform_slice_pair_map_get(sides->transforms, entry->key);
        if (t) {
            current.percent[0] = t->first.tx_pct;
            current.percent[1] = t->first.ty_pct;
        }
        if (!whole && entry->value.mask == mask
            && !memcmp(entry->value.values, current.values, sizeof current.values)
            && !memcmp(entry->value.percent, current.percent, sizeof current.percent))
            continue;
        entry->value = current;
        count++;
        wire_word(buf, entry->key);
        PUSH(buf, mask);
        wire_bytes(buf, current.values, sizeof current.values);
    }
    memcpy(buf->at + at, &count, sizeof count);
}

void hybrid_encode_gestures(struct hybrid_delta *delta, const struct scene_revision *rev,
                            struct hybrid_patch *patch) {
    (void)rev;
#if EXACT_ANDROID_DRAG_TIMELINES && EXACT_ANDROID_KEYFRAMES
    followers(&delta->snapshot, rev, patch);
#endif
    const struct scene_sides *sides = &delta->snapshot.sides;
    struct u8_list *buf = &delta->bytes;
    if (patch->motion.count) {
        wire_bytes(buf, "MOTN", 4);
        wire_word(buf, patch->motion.count);
        EACH (id, patch->motion)
            motion(buf, sides, patch, *id);
    }
    wire_word(buf, patch->gestures.count);
    EACH (id, patch->gestures) {
        const struct gesture_slice_pair *row = u64_gesture_slice_pair_map_get(sides->gestures, *id);
        wire_word(buf, *id);
        wire_string(buf, row->second);
        if (row->second.length)
            hybrid_gesture_map_entry(&delta->gestures, *id, nullptr);
        else
            hybrid_gesture_map_remove(&delta->gestures, *id, nullptr);
    }
    wire_ids(buf, patch->removed_gestures);
    EACH (id, patch->removed_gestures)
        hybrid_gesture_map_remove(&delta->gestures, *id, nullptr);
    styles(delta, patch->whole);

    wire_word(buf, sides->reorders.count);
    EACH (entry, sides->reorders) {
        const struct reorder *row = &entry->value.first;
        wire_word(buf, row->node);
        PUSH(buf, (uint8_t)row->role);
        PUSH(buf, (uint8_t)row->flags);
        wire_word(buf, row->parent_list);
        wire_word(buf, row->row_node);
        wire_word(buf, row->index);
        wire_word(buf, row->id_len);
        wire_string(buf, entry->value.second);
    }
}
#endif
