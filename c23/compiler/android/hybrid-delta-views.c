// android/hybrid/src/native_views.rs and frames.rs.
#include "../base/flags.h"
#if EXACT_ANDROID && (EXACT_NATIVE_VIEWS || EXACT_ANDROID_FRAMES)
#include "hybrid-delta-wire.h"

#if EXACT_NATIVE_VIEWS
// The APK verifier looks for this export in the stripped library.
JNIEXPORT jint JNICALL Java_exact_android_ExactNativeViewHost_nativeCapability(void) {
    return 1;
}

struct slice hybrid_native_payload(const struct snapshot_snapshot *scene, uint32_t id) {
    const struct scene_item *item = snapshot_snapshot_item(scene, id);
    if (!item || item->node.kind != SCENE_KIND_NATIVE_VIEW)
        return (struct slice){};
    const struct native_view_data_slice_pair *row =
        u64_native_view_data_slice_pair_map_get(scene->sides.native_views, id);
    return row ? row->second : (struct slice){};
}

static void native_path(struct hybrid_session *s, struct hybrid_patch *patch, struct u32_set *seen,
                        uint32_t id) {
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
    if (u32_set_has(s->delta.native_views, id) != (hybrid_native_payload(scene, id).length != 0))
        hybrid_mark(patch, scene, id, GEOMETRY);
    for (unsigned depth = 0; id && depth <= 256 && u32_set_add(seen, id); depth++) {
        const struct hybrid_sent *sent = hybrid_sent_map_get(s->delta.sent, id);
        bool covered = hybrid_covered(s, id);
        if (!sent || sent->covered != covered
            || (!covered && sent->inert != snapshot_snapshot_authored_inert(scene, id)))
            hybrid_mark(patch, scene, id, GEOMETRY);
        struct u32_option parent = snapshot_snapshot_parent(scene, id);
        if (!parent.some)
            break;
        id = parent.value;
    }
}

void hybrid_native_paths(struct hybrid_session *s, const struct scene_revision *rev, struct hybrid_patch *patch) {
    // The canvas uses each ancestor's geometry to mount and hide its native descendants.
    struct u32_set seen = {};
    if (rev->nodes.count || rev->entries.count || rev->covered.count || rev->removals.count || rev->roles.count) {
        EACH (id, s->delta.native_views)
            if (snapshot_snapshot_item(&s->delta.snapshot, *id))
                native_path(s, patch, &seen, *id);
    }
    EACH (row, rev->native_views)
        native_path(s, patch, &seen, row->node);
    EACH (node, rev->nodes)
        if (node->kind == SCENE_KIND_NATIVE_VIEW)
            native_path(s, patch, &seen, node->node);
}

void hybrid_encode_native_views(struct hybrid_session *s, const struct scene_revision *rev,
                                const struct hybrid_patch *patch) {
    struct hybrid_delta *delta = &s->delta;
    struct u32_bool_map dirty = {};
    if (patch->whole)
        delta->native_views.count = 0;
    EACH (id, patch->nodes)
        u32_bool_map_put(&dirty, *id, false);
    if (!patch->whole && rev) {
        EACH (rem, rev->removals)
            if (rem->table == SCENE_TABLE_NATIVE_VIEW_DATA || rem->table == SCENE_TABLE_NODE)
                u32_bool_map_put(&dirty, rem->key, false);
        EACH (row, rev->native_views)
            u32_bool_map_put(&dirty, row->node, true);
    }
    struct u32_list removed = {};
    struct u32_slice_map rows = {};
    EACH (entry, dirty) {
        uint32_t id = entry->key;
        struct slice payload = hybrid_native_payload(&delta->snapshot, id);
        if (payload.length) {
            if (u32_set_add(&delta->native_views, id) || entry->value)
                u32_slice_map_put(&rows, id, payload);
        } else if (u32_set_remove(&delta->native_views, id)) {
            PUSH(&removed, id);
        }
    }
    if (!rows.count && !removed.count)
        return;
    struct u8_list *buf = &delta->bytes;
    wire_word(buf, 0x45584e56);
    PUSH(buf, patch->whole);
    wire_ids(buf, removed);
    wire_word(buf, rows.count);
    EACH (row, rows) {
        struct slice tag = row->value, props = {};
        slice_split_once(row->value, TEXT("\0"), &tag, &props);
        wire_word(buf, row->key);
        wire_string(buf, tag);
        wire_string(buf, props.length ? props : TEXT("{}"));
    }
}
#endif

#if EXACT_ANDROID_FRAMES
// The event order in core-plan/src/queries.rs is also the bit order read by Kotlin.
static const enum event_kind frame_events[] = {
    EVENT_KIND_LOAD, EVENT_KIND_NAVIGATE, EVENT_KIND_CURRENTENTRYCHANGE,
    EVENT_KIND_NAVIGATESUCCESS, EVENT_KIND_NAVIGATEERROR
};
const struct event_kind_list FRAME_EVENTS = {(void *)frame_events, 5, 0};

static struct slice_option frame_text(const struct plan *plan, const struct nodes_row *node,
                                      enum generated_prop_id prop) {
    EACH (binding, sites_node_bindings(plan, node))
        if (bindings_row_is_prop(*binding, prop))
            return bindings_row_direct_text(*binding, plan);
    return (struct slice_option){};
}

static void frame_source(struct hybrid_session *s, uint32_t id, struct slice source) {
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
    const struct scene_item *item = snapshot_snapshot_item(scene, id);
    struct scene_target target = {scene->header.revision, id, item->node.generation};
    struct u32_option site = core_engine_core_engine_webview_policy(s->engine, scene->header.session, target);
    if (!site.some || !site.value)
        return;
    const struct plan *plan = core_engine_core_engine_plan(s->engine);
    struct nodes_row node = plan_node(plan, site.value - 1);
    struct slice_option partition = frame_text(plan, &node, GENERATED_PROP_ID_PARTITION);
    struct slice_option origins = frame_text(plan, &node, GENERATED_PROP_ID_MESSAGE_ORIGINS);
    struct slice_option sandbox = frame_text(plan, &node, GENERATED_PROP_ID_SANDBOX);
    struct slice name = {};
    bool persistent = partition.some && slice_strip_prefix(partition.value, TEXT("persist:"), &name);
    bool tab = persistent || origins.some;
    bool scripts = persistent || (sandbox.some && slice_is(sandbox.value, "allow-scripts"));
    struct dataset_key_option sizing = presentation_dataset_key(
        plan, &node, TEXT("exact-frame-sizing"), (struct slice_option){true, TEXT("content-height")});
    bool fits = sizing.some && sizing.value == DATASET_KEY_PRESENT;
    uint8_t flags = scripts | (tab << 6) | (fits << 7);
    for (uint32_t i = 0; i < node.handlers.len; i++) {
        enum event_kind event = plan_handler(plan, node.handlers.start + i)->event;
        for (uint32_t j = 0; j < FRAME_EVENTS.count; j++)
            if (FRAME_EVENTS.at[j] == event)
                flags |= 2u << j;
    }
    struct u8_list *buf = &s->delta.bytes;
    wire_bytes(buf, "EXWF", 4);
    wire_word(buf, id);
    PUSH(buf, flags);
    wire_string(buf, source);
    if (tab) {
        wire_string(buf, name);
        wire_string(buf, origins.some ? origins.value : (struct slice){});
    }
}

void hybrid_encode_frames(struct hybrid_session *s, const struct hybrid_patch *patch) {
    struct hybrid_delta *delta = &s->delta;
    EACH (id, patch->nodes) {
        if (!patch->whole && !(*u32_u8_map_get(patch->masks, *id) & META_STRING))
            continue;
        const struct web_view_source_slice_pair *source =
            u64_web_view_source_slice_pair_map_get(delta->snapshot.sides.webview_sources, *id);
        if (source)
            frame_source(s, *id, source->second);
    }
    struct u8_list *buf = &delta->bytes;
    EACH (command, delta->frame_commands) {
        struct frame_command frame = command->frame.second;
        int32_t argument = 0;
        struct slice text = {};
        uint8_t kind;
        switch (frame.kind) {
        case FRAME_COMMAND_RELOAD:
            kind = 0;
            break;
        case FRAME_COMMAND_NAVIGATE:
            kind = 1;
            text = frame.navigate;
            break;
        case FRAME_COMMAND_TRAVERSE:
            kind = 2;
            argument = frame.traverse;
            break;
        case FRAME_COMMAND_STOP:
            kind = 3;
            break;
        case FRAME_COMMAND_REPLY:
            kind = 4;
            argument = frame.reply.first;
            text = frame.reply.second;
            break;
        default:
            continue;
        }
        wire_bytes(buf, "EXWR", 4);
        wire_word(buf, command->frame.first);
        PUSH(buf, kind);
        wire_word(buf, argument);
        wire_string(buf, text);
    }
    delta->frame_commands.count = 0;
}
#endif
#endif
