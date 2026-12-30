// android/hybrid/src/delta.rs and delta/whole.rs
#include "../base/flags.h"
#if EXACT_ANDROID
#include "hybrid-delta-wire.h"
#include "../core-engine/scroll-input.h"

static struct hybrid_feedback feedback(struct hybrid_session *s, uint32_t id) {
    float pair[2];
    bool quiet = hybrid_quiet(s, id, pair);
    return (struct hybrid_feedback){quiet ? pair[0] : INFINITY, quiet ? pair[1] : -INFINITY,
                                    core_engine_core_engine_reports_scroll_x(s->engine, id)};
}

void hybrid_sent_quiet(struct hybrid_session *s, uint32_t node, const float pair[2]) {
    struct hybrid_feedback *sent = hybrid_feedback_map_get(s->delta.feedback, node);
    if (sent) {
        sent->lo = pair ? pair[0] : INFINITY;
        sent->hi = pair ? pair[1] : -INFINITY;
    }
}

bool hybrid_effective_dark(const struct hybrid_session *s, uint32_t id) {
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
    if (scene->sides.scopes.count) {
        for (unsigned depth = 0; depth < 256; depth++) {
            const struct scene_colour_scope_slice_pair *scope =
                u64_scene_colour_scope_slice_pair_map_get(scene->sides.scopes, id);
            if (scope && scope->first.scheme)
                return scope->first.scheme == 2;
            struct u32_option parent = snapshot_snapshot_parent(scene, id);
            if (!parent.some)
                break;
            id = parent.value;
        }
    }
    return s->dark;
}

#if EXACT_DYNAMIC_COLOURS || EXACT_CARET_COLOR
// Reparenting changes the inherited colour even when no row on the child changes.
static struct u32_x3 inherited_ink(const struct snapshot_snapshot *scene, uint32_t id, bool caret) {
    if (scene->sides.scopes.count) {
        for (unsigned depth = 0; depth < 256; depth++) {
            const struct scene_colour_scope_slice_pair *scope =
                u64_scene_colour_scope_slice_pair_map_get(scene->sides.scopes, id);
            if (scope) {
                const struct scene_colour_scope *row = &scope->first;
                if (caret && row->caret)
                    return (struct u32_x3){{row->caret, row->caret_light, row->caret_dark}};
                if (!caret && row->accent)
                    return (struct u32_x3){{row->accent, row->light, row->dark}};
            }
            struct u32_option parent = snapshot_snapshot_parent(scene, id);
            if (!parent.some)
                break;
            id = parent.value;
        }
    }
    return (struct u32_x3){};
}
#endif

bool hybrid_covered(const struct hybrid_session *s, uint32_t id) {
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
    const struct scene_authored_slice_pair *authored =
        u64_scene_authored_slice_pair_map_get(scene->sides.roles, id);
    if (authored && (authored->first.state & DISPLAYNONE))
        return true;
#if EXACT_DIALOGS && (EXACT_ROUTE_SHEETS || !EXACT_CORE_PRODUCT)
    if (u32_set_has(s->dialogs->uncovered, id))
        return false;
#endif
    const struct scene_covered_slice_pair *cover =
        u64_scene_covered_slice_pair_map_get(scene->sides.covered, id);
    return (cover && cover->first.whole) || u32_set_has(scene->covered, id);
}

void hybrid_mark(struct hybrid_patch *patch, const struct snapshot_snapshot *scene, uint32_t id,
                 uint8_t mask) {
    if (!mask || !snapshot_snapshot_item(scene, id))
        return;
    bool fresh;
    uint8_t *bits = u32_u8_map_entry(&patch->masks, id, &fresh);
    if (fresh) {
        PUSH(&patch->nodes, id);
        *bits = 0;
    }
    *bits |= mask;
#if EXACT_DATE_INPUT
    if ((mask & (META_STRING | TEXT_STRING)) && hybrid_picker(snapshot_snapshot_item(scene, id)->node.kind))
        *bits |= META_STRING | TEXT_STRING;
#endif
}

static uint8_t row_mask(uint32_t table) {
    switch (table) {
    case SCENE_TABLE_AUTHORED:
    case SCENE_TABLE_SNAP_PORT:
    case SCENE_TABLE_SNAP_AREA:
    case SCENE_TABLE_SCROLL_POSITION:
    case SCENE_TABLE_COVERED:
#if ANDROID_MATERIAL_TABS
    case SCENE_TABLE_TAB_BAR:
#endif
#if EXACT_ANDROID_GROUPS
    case SCENE_TABLE_TEXT_SELECTION:
#endif
        return GEOMETRY;
#if EXACT_PULL_REFRESH
    case SCENE_TABLE_REFRESH:
        return GEOMETRY | TEXT_STYLE;
#endif
#if EXACT_SCROLL_ZOOM
    case SCENE_TABLE_SCROLL_ZOOM:
        return GEOMETRY | SCROLL;
#endif
#if EXACT_DYNAMIC_COLOURS
    case SCENE_TABLE_COLOUR_ROLES:
        return PAINT | TEXT_STYLE;
#endif
    case SCENE_TABLE_PAINT:
    case SCENE_TABLE_TAB_BAR_ITEM:
    case SCENE_TABLE_MATERIAL:
        return PAINT;
    case SCENE_TABLE_TEXT_COLOUR:
    case SCENE_TABLE_FONT:
    case SCENE_TABLE_HEADING:
    case SCENE_TABLE_TEXT_STYLE:
    case SCENE_TABLE_EFFECT:
    case SCENE_TABLE_TEXT_LANGUAGE:
    case SCENE_TABLE_IMAGE_STYLE:
        return TEXT_STYLE;
    case SCENE_TABLE_BUTTON_FACE:
    case SCENE_TABLE_COLOUR_SCOPE:
        return PAINT | TEXT_STYLE | META_STRING;
    case SCENE_TABLE_IMAGE_SOURCE:
        return META_STRING | TEXT_STYLE;
#if EXACT_SCROLL_CLIP
    case SCENE_TABLE_SCROLL_CLIP:
#endif
    case SCENE_TABLE_CLIP_RECT:
        return CLIP;
    case SCENE_TABLE_SCROLL_EXTENT:
        return (EXACT_KEYBOARD_DISMISSAL || EXACT_SCROLL_DRAGS) ? SCROLL | GEOMETRY : SCROLL;
    case SCENE_TABLE_TEXT:
        return EXACT_ANDROID_SELECTION ? TEXT_STRING | GEOMETRY : TEXT_STRING;
#if EXACT_ANDROID_SLIDER || EXACT_SELECT_CONTROL || EXACT_DATE_INPUT
    case SCENE_TABLE_FORM_CONTROL:
#endif
#if ANDROID_PRESS
    case SCENE_TABLE_PRESS_FEEDBACK:
#endif
#if EXACT_HOVER_LOOK
    case SCENE_TABLE_HOVER_FEEDBACK:
#endif
#if EXACT_CONTEXT_EVENTS
    case SCENE_TABLE_CONTEXT_MENU:
#endif
#if ANDROID_STATUS_BAR
    case SCENE_TABLE_SYSTEM_BARS:
#endif
#if ANDROID_BOX_SHADOWS
    case SCENE_TABLE_BOX_SHADOW:
#endif
#if ANDROID_BORDER_PATTERNS
    case SCENE_TABLE_BORDER_PATTERN:
#endif
#if ANDROID_HIT_SLOP
    case SCENE_TABLE_SLOP:
#endif
#if ANDROID_IMAGE_BLUR
    case SCENE_TABLE_FOREGROUND_BLUR:
#endif
#if EXACT_ACCESS_ACTIONS
    case SCENE_TABLE_ACCESS_ACTIONS:
#endif
#if EXACT_ACCESS_OPTIONS
    case SCENE_TABLE_ADVISORY_TITLE:
#endif
#if EXACT_ACCESS_SETS
    case SCENE_TABLE_ACCESS_SET:
#endif
#if EXACT_ANDROID_SHORTCUTS
    case SCENE_TABLE_SHORTCUT:
#endif
    case SCENE_TABLE_LABEL:
    case SCENE_TABLE_FIELD_HINTS:
    case SCENE_TABLE_FIELD_INSETS:
    case SCENE_TABLE_WEB_VIEW_SOURCE:
        return META_STRING;
    default:
        return 0;
    }
}

// Only visit descendants if an inherited value can have changed.
static void inherited(struct hybrid_session *s, struct hybrid_patch *patch, uint32_t root,
                      struct u32_set *visited) {
    struct hybrid_delta *delta = &s->delta;
    const struct snapshot_snapshot *scene = &delta->snapshot;
    struct u32_list stack = {};
    PUSH(&stack, root);
    while (stack.count) {
        uint32_t id = *POP(&stack);
        if (!u32_set_add(visited, id))
            continue;
        const struct scene_item *item = snapshot_snapshot_item(scene, id);
        if (!item)
            continue;
        struct hybrid_sent *last = hybrid_sent_map_get(delta->sent, id);
        bool inert = snapshot_snapshot_authored_inert(scene, id);
        bool dark = hybrid_effective_dark(s, id);
        bool geom = !last || inert != last->inert;
        bool theme = !last || dark != last->dark;
        if (geom || (last && last->covered != hybrid_covered(s, id)))
            hybrid_mark(patch, scene, id, GEOMETRY);
        if (theme)
            hybrid_mark(patch, scene, id, PAINT | TEXT_STYLE | META_STRING);
        bool visit = geom || theme;
#if EXACT_DYNAMIC_COLOURS
        struct u32_x3 accent = inherited_ink(scene, id, false);
        if (last && !u32_x3_equal(&last->accent, &accent)) {
            last->accent = accent;
            visit = true;
            if (hybrid_follows_accent(s, id))
                hybrid_mark(patch, scene, id, PAINT | TEXT_STYLE | META_STRING);
#if EXACT_CARET_COLOR
            if (u64_field_hints_slice_pair_map_has(scene->sides.fields, id))
                hybrid_mark(patch, scene, id, META_STRING);
#endif
        }
#endif
#if EXACT_CARET_COLOR
        struct u32_x3 caret = inherited_ink(scene, id, true);
        if (last && !u32_x3_equal(&last->caret, &caret)) {
            last->caret = caret;
            visit = true;
            if (u64_field_hints_slice_pair_map_has(scene->sides.fields, id))
                hybrid_mark(patch, scene, id, META_STRING);
        }
#endif
        if (visit)
            EXTEND(&stack, item->children);
    }
}

#if EXACT_ANDROID_CHILD_ORDER
// Changing a rank can leave both node records and structural lists unchanged.
static void restack(struct hybrid_delta *delta, struct hybrid_patch *patch, uint32_t child) {
    struct u32_option parent = snapshot_snapshot_parent(&delta->snapshot, child);
    if (!parent.some)
        return;
    struct hybrid_sent *sent = hybrid_sent_map_get(delta->sent, parent.value);
    if (sent) {
        sent->children = (struct u32_list){};
        hybrid_mark(patch, &delta->snapshot, parent.value, CHILDREN);
    }
}
#endif

static void incremental(struct hybrid_session *s, struct hybrid_patch *patch,
                        const struct scene_revision *rev, struct u32_list renamed) {
    struct hybrid_delta *delta = &s->delta;
    const struct snapshot_snapshot *scene = &delta->snapshot;
    struct u32_set visited = {}, touched = {};
#if ANDROID_MATERIAL_TABS
    if (rev->nodes.count || rev->tab_bars.count || rev->entries.count
        || rev->scroll_extents.count || rev->removals.count)
        EACH (bar, scene->sides.tab_bars)
            hybrid_mark(patch, scene, bar->value.first.node, GEOMETRY);
#endif
    bool entries = rev->entries.count != 0;
    EACH (rem, rev->removals)
        entries |= rem->table == SCENE_TABLE_ENTRY;
    if (entries) {
        EACH (sent, delta->sent)
            if (sent->value.covered || sent->value.inert || hybrid_covered(s, sent->key))
                inherited(s, patch, sent->key, &visited);
        EACH (entry, scene->sides.entries)
            inherited(s, patch, entry->value.first.node, &visited);
    }
    EACH (id, patch->renewed)
        hybrid_mark(patch, scene, *id, ALL_FIELDS);
    EACH (id, renamed)
        hybrid_mark(patch, scene, *id, META_STRING);
#if EXACT_DIALOGS
    EACH (dialog, rev->dialogs)
        inherited(s, patch, dialog->node, &visited);
    EACH (rem, rev->removals)
        if (rem->table == SCENE_TABLE_DIALOG)
            inherited(s, patch, rem->key, &visited);
#endif
    EACH (node, rev->nodes) {
        if (node->flags & SCROLLS)
            hybrid_feedback_map_entry(&delta->feedback, node->node, nullptr);
        else
            hybrid_feedback_map_remove(&delta->feedback, node->node, nullptr);
        if (!patch->removed.count && delta->feedback.count) {
            struct u32_option at = {true, node->node};
            while (at.some && u32_set_add(&touched, at.value))
                at = snapshot_snapshot_parent(scene, at.value);
        }
    }
    EACH (entry, delta->feedback) {
        struct hybrid_feedback now = feedback(s, entry->key);
        bool across = now.across != entry->value.across;
        if (across)
            hybrid_mark(patch, scene, entry->key, GEOMETRY);
        if (across || now.lo != entry->value.lo || now.hi != entry->value.hi
            || patch->removed.count || u32_set_has(touched, entry->key))
            hybrid_mark(patch, scene, entry->key, SCROLL);
        entry->value = now;
    }
    EACH (node, rev->nodes) {
        hybrid_mark(patch, scene, node->node, GEOMETRY | CHILDREN);
        inherited(s, patch, node->node, &visited);
    }
    EACH_SIDE(side) {
        uint8_t mask = row_mask(side->table);
        if (!mask || !side->by_node)
            continue;
        struct side_rows rows = *side_rows(side, rev);
        EACH_ROW(row, side, rows) {
            uint32_t id = side_key(side, row);
            hybrid_mark(patch, scene, id, mask);
            if (side->table == SCENE_TABLE_COLOUR_SCOPE)
                inherited(s, patch, id, &visited);
        }
    }
    EACH (rem, rev->removals) {
        uint32_t id = rem->key;
        hybrid_mark(patch, scene, id, row_mask(rem->table));
        if (rem->table == SCENE_TABLE_COLOUR_SCOPE)
            inherited(s, patch, id, &visited);
        if (rem->table == SCENE_TABLE_GESTURE && !u64_gesture_slice_pair_map_has(scene->sides.gestures, id))
            PUSH(&patch->removed_gestures, id);
        if ((rem->table == SCENE_TABLE_GESTURE || rem->table == SCENE_TABLE_TRANSFORM)
            && snapshot_snapshot_item(scene, id))
            u32_set_add(&patch->motion, id);
    }
#if EXACT_ANDROID_CHILD_ORDER
    EACH (row, rev->stacking)
        restack(delta, patch, row->node);
    EACH (rem, rev->removals)
        if (rem->table == SCENE_TABLE_PAINT_ORDER || rem->table == SCENE_TABLE_NODE)
            restack(delta, patch, rem->key);
#endif
#if EXACT_DYNAMIC_COLOURS || EXACT_MATERIAL_BACKDROP
    hybrid_colour_changes(s, rev, patch);
#endif
#if EXACT_ANDROID_KEYFRAMES
    EACH (row, rev->keyframe_anims)
        u32_set_add(&patch->motion, row->node);
    EACH (rem, rev->removals)
        if (rem->table == SCENE_TABLE_KEYFRAME_ANIM && snapshot_snapshot_item(scene, rem->key))
            u32_set_add(&patch->motion, rem->key);
#endif
    EACH (row, rev->transforms)
        u32_set_add(&patch->motion, row->node);
    EACH (row, rev->gestures) {
        u32_set_add(&patch->motion, row->node);
        if (u64_gesture_slice_pair_map_has(scene->sides.gestures, row->node)
            && u32_set_add(&patch->gesture_updates, row->node))
            PUSH(&patch->gestures, row->node);
    }
#if EXACT_SELECT_CONTROL
    hybrid_changed_selects(s, patch);
#endif
#if EXACT_NATIVE_VIEWS
    hybrid_native_paths(s, rev, patch);
#endif
}

static uint8_t node_mask(struct hybrid_session *s, struct hybrid_patch *patch,
                         const struct scene_item *item) {
    struct hybrid_delta *delta = &s->delta;
    const struct scene_sides *sides = &delta->snapshot.sides;
    uint32_t id = item->node.node;
    bool fresh;
    struct hybrid_sent *sent = hybrid_sent_map_entry(&delta->sent, id, &fresh);
    uint8_t mask = ALL_FIELDS;
    bool disabled = (item->node.flags & FLAG_DISABLED) != 0;
    if (!fresh && sent->generation == item->node.generation) {
        mask = *u32_u8_map_get(patch->masks, id);
        if ((mask & CHILDREN) && u32_list_equal(item->children, sent->children))
            mask &= ~CHILDREN;
        if (item->node.flags & SCROLLS)
            mask |= SCROLL;
        if (disabled != sent->disabled)
            mask |= TEXT_STYLE;
        const struct button_face_slice_pair *row = u64_button_face_slice_pair_map_get(sides->button_faces, id);
        if ((mask & GEOMETRY)
            && (item->node.kind == SCENE_KIND_BUTTON
                || (row && row->first.corner_style == 5 && !(row->first.flags & 32))))
            mask |= PAINT;
    }
#if EXACT_DYNAMIC_COLOURS
    if (item->node.kind == SCENE_KIND_BUTTON && u64_button_face_slice_pair_map_has(sides->button_faces, id)
        && (mask & GEOMETRY))
        mask |= PAINT | TEXT_STYLE;
    sent->accent = inherited_ink(&delta->snapshot, id, false);
#endif
#if EXACT_DYNAMIC_COLOURS || EXACT_MATERIAL_BACKDROP
    hybrid_surface_track(s, id);
#endif
#if EXACT_CARET_COLOR
    sent->caret = inherited_ink(&delta->snapshot, id, true);
#endif
    if ((mask & GEOMETRY)
        && ((EXACT_ANDROID_TOGGLES && (item->node.kind == SCENE_KIND_CHECKBOX
                                       || item->node.kind == SCENE_KIND_SWITCH))
            || (EXACT_ANDROID_SLIDER && item->node.kind == SCENE_KIND_RANGE)))
        mask |= TEXT_STYLE;
    sent->generation = item->node.generation;
    sent->disabled = disabled;
    sent->dark = hybrid_effective_dark(s, id);
    sent->inert = snapshot_snapshot_authored_inert(&delta->snapshot, id);
    sent->covered = hybrid_covered(s, id);
    if (mask & CHILDREN)
        sent->children = COPY(item->children);
    if (patch->whole && item->node.flags & SCROLLS)
        hybrid_feedback_map_put(&delta->feedback, id, feedback(s, id));
    if (mask == ALL_FIELDS) {
        const struct gesture_slice_pair *row = u64_gesture_slice_pair_map_get(sides->gestures, id);
        if (row && row->second.length && (patch->whole || !u32_set_has(patch->gesture_updates, id)))
            PUSH(&patch->gestures, id);
        if ((row && row->first.target_depth) || u64_transform_slice_pair_map_has(sides->transforms, id)
            || (EXACT_ANDROID_KEYFRAMES && u64_keyframe_anim_slice_pair_map_has(sides->keyframe_anims, id)))
            u32_set_add(&patch->motion, id);
    }
    return mask;
}

// The first candidate after a reset sends regular geometry. Later moves use the
// compact frame only when all the same nodes still have the same metadata.
static bool positions(struct hybrid_delta *delta, const struct hybrid_patch *patch,
                      struct u32_list moved) {
#if EXACT_MEDIA_SEEK || EXACT_VIDEO_PICTURE
    if (delta->media_commands.count)
        return false;
#endif
#if EXACT_ANDROID_FRAMES
    if (delta->frame_commands.count)
        return false;
#endif
#if EXACT_MOTION_TRANSACTION
    if (delta->still)
        return false;
#endif
#if EXACT_LIST_REVEALS || EXACT_FIELD_COMMANDS
    if (delta->commands.count)
        return false;
#endif
#if EXACT_ANDROID_PLACEMENT
    if (delta->snapshot.sides.scroll_extents.count)
        return false;
#endif
    if (!moved.count || patch->whole || patch->renewed.count || patch->nodes.count != patch->masks.count)
        return false;
    const struct snapshot_snapshot *scene = &delta->snapshot;
    EACH (entry, patch->masks) {
        if (entry->value != (GEOMETRY | CHILDREN))
            return false;
        const struct hybrid_sent *sent = hybrid_sent_map_get(delta->sent, entry->key);
        const struct scene_item *item = snapshot_snapshot_item(scene, entry->key);
        if (!sent || !item || !u32_list_equal(item->children, sent->children)
            || item->node.kind == SCENE_KIND_BUTTON)
            return false;
        const struct scene_authored_slice_pair *row =
            u64_scene_authored_slice_pair_map_get(scene->sides.roles, entry->key);
        if (row && (row->first.state & STATE_VALUED))
            return false;
    }
    if (!delta->positions_ready) {
        delta->positions_ready = true;
        return false;
    }
    struct u8_list *buf = &delta->bytes;
    PUSH(buf, 2);
    wire_bytes(buf, "POSN", 4);
    wire_word(buf, moved.count);
    EACH (id, moved) {
        const struct scene_node *node = &snapshot_snapshot_item(scene, *id)->node;
        wire_word(buf, *id);
        wire_float(buf, node->x);
        wire_float(buf, node->y);
    }
    return true;
}

#if EXACT_ANDROID_PLACEMENT
static void placements(struct hybrid_session *s) {
    struct hybrid_delta *delta = &s->delta;
    struct u8_list *buf = &delta->bytes;
    wire_bytes(buf, "EXLP", 4);
    uint32_t at = buf->count, count = 0;
    wire_word(buf, 0);
    EACH (entry, delta->feedback) {
        uint32_t id = entry->key;
        if (!core_engine_core_engine_list_rows(s->engine, id).some)
            continue;
        const struct scene_item *item = snapshot_snapshot_item(&delta->snapshot, id);
        if (!item)
            continue;
        count++;
        wire_word(buf, id);
        wire_word(buf, item->node.generation);
        const struct scroll_placement_slice_pair *row =
            u64_scroll_placement_slice_pair_map_get(delta->snapshot.sides.scroll_placements, id);
        wire_word(buf, row ? row->first.sequence : 0);
        if (row) {
            wire_word(buf, row->first.input_epoch);
            wire_word(buf, row->first.kind);
            wire_word(buf, row->first.run);
            wire_float(buf, row->first.total);
        }
    }
    memcpy(buf->at + at, &count, sizeof count);
}
#endif

#if EXACT_BACKDROP_BLUR
static void backdrop_blurs(struct hybrid_delta *delta, bool whole) {
    struct u32_f32_pair_list rows = {};
    EACH (entry, delta->snapshot.sides.materials) {
        const struct scene_material *row = &entry->value.first;
        // In the MATERIALS table, 37 is progressive-blur.
        if (row->material == 37 && row->blur_radius > 0)
            PUSH(&rows, {row->node, row->blur_radius});
    }
    if ((!whole || !rows.count) && u32_f32_pair_list_equal(rows, delta->backdrops))
        return;
    struct u8_list *buf = &delta->bytes;
    wire_word(buf, 0x45584242);
    wire_word(buf, rows.count);
    EACH (row, rows) {
        wire_word(buf, row->first);
        wire_float(buf, row->second);
    }
    delta->backdrops = rows;
}
#endif

void hybrid_encode(struct hybrid_session *s, const struct scene_revision *revision,
                   struct u32_list renamed, bool whole, struct u32_list moved) {
    struct hybrid_delta *delta = &s->delta;
    const struct snapshot_snapshot *scene = &delta->snapshot;
    struct hybrid_patch patch = {.whole = whole};
    if (revision) {
        patch.renewed = core_engine_core_engine_take_renewed_views(s->engine);
        EACH (rem, revision->removals) {
            if (rem->table != SCENE_TABLE_NODE)
                continue;
            uint32_t id = rem->key;
            PUSH(&patch.removed, id);
            hybrid_sent_map_remove(&delta->sent, id, nullptr);
            hybrid_feedback_map_remove(&delta->feedback, id, nullptr);
            hybrid_gesture_map_remove(&delta->gestures, id, nullptr);
            u32_slice_map_remove(&delta->names, id, nullptr);
#if EXACT_DYNAMIC_COLOURS || EXACT_MATERIAL_BACKDROP
            hybrid_surface_remove(s, id);
#endif
        }
    }
    if (whole)
        patch.nodes = snapshot_snapshot_all_reading_order(scene);
    else if (revision)
        incremental(s, &patch, revision, renamed);
#if EXACT_DIALOGS
    hybrid_dialog_follow(s, revision, &patch);
#endif

    struct u8_list *buf = &delta->bytes;
    buf->count = 0;
    wire_bytes(buf, &scene->header.revision, sizeof scene->header.revision);
    wire_word(buf, scene->header.generation);
    if (positions(delta, &patch, moved))
        return;
    PUSH(buf, whole);
#if EXACT_EXIT_MOTION
    hybrid_encode_leaving(s, whole);
#endif
    wire_ids(buf, scene->roots);
    wire_ids(buf, patch.removed);
    wire_ids(buf, patch.renewed);
    wire_word(buf, patch.nodes.count);
    struct hybrid_extras extras = {};
    EACH (id, patch.nodes) {
        const struct scene_item *item = snapshot_snapshot_item(scene, *id);
        uint8_t mask = node_mask(s, &patch, item);
#if (ANDROID_TIER2_TEXT && EXACT_TIER2_TEXT) || EXACT_VECTORS || EXACT_TRANSFORMS || EXACT_GRADIENTS \
    || EXACT_INLINE_ATOMS || EXACT_FIELD_DECORATIONS || EXACT_VIDEO || EXACT_ANDROID_FRAMES
        if (!whole)
            u32_u8_map_put(&patch.masks, *id, mask);
#endif
        hybrid_encode_node(s, item, mask, hybrid_sent_map_get(delta->sent, *id), &extras);
    }
    hybrid_encode_gestures(delta, revision, &patch);
#if EXACT_BACK_FENCE
    hybrid_encode_entries(s);
#endif
    if (extras.values.count) {
        wire_bytes(buf, "AXVL", 4);
        wire_word(buf, extras.values.count / 2);
        wire_bytes(buf, extras.values.at, extras.values.count * sizeof *extras.values.at);
    }
#if EXACT_MATERIAL_BACKDROP
    if (extras.backdrops.count) {
        wire_bytes(buf, "BLUR", 4);
        wire_word(buf, extras.backdrops.count / 3);
        wire_bytes(buf, extras.backdrops.at, extras.backdrops.count * sizeof *extras.backdrops.at);
    }
#endif
#if ANDROID_TIER2_TEXT && EXACT_TIER2_TEXT
    hybrid_encode_glyphs(s, revision, &patch);
#endif
#if EXACT_VIDEO || EXACT_AUDIO || EXACT_MEDIA_SEEK || EXACT_VIDEO_PICTURE
    hybrid_encode_media(s, revision, &patch);
#endif
#if EXACT_ANDROID_FRAMES
    hybrid_encode_frames(s, &patch);
#endif
#if EXACT_VECTORS || EXACT_TRANSFORMS || EXACT_GRADIENTS || EXACT_INLINE_ATOMS || EXACT_FIELD_DECORATIONS
    hybrid_encode_art(s, revision, &patch);
#endif
#if EXACT_BACKDROP_BLUR
    backdrop_blurs(delta, whole);
#endif
#if EXACT_DIALOGS
    hybrid_dialog_encode(s, whole);
#endif
#if EXACT_MOTION_TRANSACTION
    if (delta->still) {
        wire_word(buf, 0x45584d54);
        delta->still = false;
    }
#endif
#if EXACT_LIST_REVEALS || EXACT_FIELD_COMMANDS
    if (delta->commands.count) {
        wire_word(buf, 0x45585256);
        wire_word(buf, delta->commands.count / 6);
        wire_bytes(buf, delta->commands.at, delta->commands.count * sizeof *delta->commands.at);
        delta->commands.count = 0;
    }
#endif
#if EXACT_ANDROID_PLACEMENT
    placements(s);
#endif
#if EXACT_NATIVE_VIEWS
    hybrid_encode_native_views(s, revision, &patch);
#endif
}
#endif
