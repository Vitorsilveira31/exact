// android/hybrid/src/dialogs.rs and context.rs
#include "../base/flags.h"
#if EXACT_ANDROID
#include "hybrid.h"
#include "hybrid-dialogs.h"
#include "../core-engine/dialogs.h"

#if EXACT_CANVAS_PANS && EXACT_DIALOGS
static bool mounted(const struct hybrid_dialogs *d, const struct snapshot_snapshot *scene, uint32_t id) {
    const struct scene_item *item = snapshot_snapshot_item(scene, id);
    if (!item)
        return false;
    EACH (shown, d->open)
        if (shown->first == id && shown->second == item->node.generation)
            return false;
    return true;
}

bool hybrid_invoker_changes_stack(struct hybrid_session *s, uint64_t now_ms) {
    struct hybrid_dialogs *d = s->dialogs;
    bool projected = s->delta.sequence && !s->delta.theme_only;
    struct u32_bool_pair_list shows = {};
    uint32_t i = 0;
    while (i < d->deferred.count) {
        const struct hybrid_invoker item = d->deferred.at[i];
        uint32_t id = item.target;
        bool open = hybrid_dialog_open(s, id);
        if (open && (item.command == 2 || item.command == 5 || item.command == 6))
            return true;
        if (open && item.command == 3) {
            if (projected && !core_engine_core_engine_begin_pan_request(s->engine, true))
                return true;
            core_engine_core_engine_set_pan_shows(s->engine, shows);
            bool closed = hybrid_dialog_request(s, id, (struct u32_option){}, false, projected, now_ms);
            core_engine_core_engine_set_pan_shows(s->engine, (struct u32_bool_pair_list){});
            if (!projected && core_engine_core_engine_take_waiting_request(s->engine))
                return true;
            // Replaying an earlier redundant show after a close would reopen the sheet.
            REMOVE(&d->deferred, 0, i + 1);
            if (closed)
                return true;
            i = 0;
            shows.count = 0;
            continue;
        }
        if ((item.command == 1 || item.command == 4 || item.command == 6)
            && !u32_set_has(d->closed_in_pending_turn, id) && mounted(d, &s->delta.snapshot, id)) {
            if (!projected)
                PUSH(&shows, {id, item.command == 1});
            else if (core_engine_core_engine_dialog_can_open(s->engine, id, true, item.command == 1))
                return true;
        }
        i++;
    }
    core_engine_core_engine_set_pan_shows(s->engine, shows);
    return false;
}
#endif

#if EXACT_CONTEXT_EVENTS
static uint32_t context_menu_target(const struct snapshot_snapshot *scene, uint32_t node) {
    const struct context_menu_slice_pair *menu =
        u64_context_menu_slice_pair_map_get(scene->sides.context_menus, node);
    return menu ? menu->first.target : 0;
}

#if EXACT_POPOVER_ANCHOR && EXACT_DIALOGS
bool hybrid_context_names(struct hybrid_session *s, struct hybrid_invoker item) {
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
    uint32_t node = item.opener.first;
    const struct scene_item *row = snapshot_snapshot_item(scene, node);
    return row && row->node.generation == item.opener.second && !snapshot_snapshot_inert(scene, node)
           && context_menu_target(scene, node) == item.target;
}
#endif

static bool point(struct slice value, float *x, float *y) {
    struct slice tail, horizontal, vertical;
    if (!slice_split_once(value, TEXT(","), nullptr, &tail)
        || !slice_split_once(tail, TEXT(","), nullptr, &tail)
        || !slice_split_once(tail, TEXT(","), &horizontal, &tail))
        return false;
    if (!slice_split_once(tail, TEXT(","), &vertical, nullptr))
        vertical = tail;
    return slice_f32(horizontal, x) && slice_f32(vertical, y);
}

bool hybrid_context_press(struct hybrid_session *s, struct scene_target hit, struct slice value, jlong ms) {
    const struct snapshot_snapshot *scene = &s->delta.snapshot;
    const struct scene_item *shown = snapshot_snapshot_item(scene, hit.node);
    float x, y;
    if (!shown || shown->node.generation != hit.generation || snapshot_snapshot_inert(scene, hit.node)
        || !point(value, &x, &y))
        return false;

    // An action and the menu it can prevent may belong to different ancestors.
    const struct scene_node *action = nullptr, *owner = nullptr;
    struct u32_option at = {true, hit.node};
    while (at.some) {
        const struct scene_item *row = snapshot_snapshot_item(scene, at.value);
        if (row && !(row->node.flags & FLAG_DISABLED)) {
            if (!action && (row->node.flags & NATIVECONTEXTMENU))
                action = &row->node;
            if (!owner && context_menu_target(scene, at.value))
                owner = &row->node;
        }
#if EXACT_DIALOGS
        if (hybrid_dialog_window(s, at.value))
            break;
#endif
        at = snapshot_snapshot_parent(scene, at.value);
    }
    if (action) {
        struct scene_target target = scene_target_new(hit.revision, action->node, action->generation);
        struct api_event event = {
            .kind = API_EVENT_NATIVE,
            .native = {target, NATIVE_EVENT_CONTEXTMENU, 0, value},
        };
        core_engine_core_engine_take_prevented(s->engine);
        if (!hybrid_run_displayed(s, target, shown_input_from_api_event(event), ms))
            return false;
        if (core_engine_core_engine_take_prevented(s->engine))
            return true;
    }
#if EXACT_POPOVER_ANCHOR && EXACT_DIALOGS
    if (owner) {
        struct hybrid_invoker item = {
            .target = context_menu_target(scene, owner->node),
            .command = 4,
            .opener = {owner->node, owner->generation},
            .point = {true, {float_bits(x), float_bits(y)}},
        };
        PUSH(&s->dialogs->deferred, item);
    }
#endif
    return action || owner;
}
#endif
#endif
