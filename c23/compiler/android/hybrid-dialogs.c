// android/hybrid/src/dialogs.rs and jni.rs
#include "../base/flags.h"
#if EXACT_ANDROID && EXACT_NATIVE && EXACT_DIALOGS
#include "hybrid.h"
#include "../core-engine/dialogs.h"
#include "../scene/modal-panels.h"

static const struct scene_dialog *dialog(const struct hybrid_session *s, uint32_t id) {
    const struct scene_dialog_slice_pair *row =
        u64_scene_dialog_slice_pair_map_get(s->delta.snapshot.sides.dialogs, id);
    return row ? &row->first : nullptr;
}

static bool commanded(const struct hybrid_session *s, uint32_t id) {
    const struct scene_dialog *row = dialog(s, id);
    return row && row->commanded;
}

static bool mounted(const struct hybrid_session *s, struct u32_u32_pair mount) {
    const struct scene_item *item = snapshot_snapshot_item(&s->delta.snapshot, mount.first);
    return item && item->node.generation == mount.second;
}

static bool contains(struct u32_u32_pair_list list, struct u32_u32_pair mount) {
    EACH (entry, list)
        if (entry->first == mount.first && entry->second == mount.second)
            return true;
    return false;
}

static bool surrounds(const struct hybrid_session *s, uint32_t root, uint32_t id) {
    for (struct u32_option at = {true, id}; at.some; at = snapshot_snapshot_parent(&s->delta.snapshot, at.value))
        if (root == at.value)
            return true;
    return false;
}

void hybrid_dialog_init(struct hybrid_session *s) {
    s->dialogs = NEW(struct hybrid_dialogs);
}

void hybrid_dialog_time(struct hybrid_session *s, uint64_t now_ms) {
    if (now_ms > s->dialogs->last_now_ms)
        s->dialogs->last_now_ms = now_ms;
}

void hybrid_dialog_text(struct hybrid_session *s, uint32_t node, bool accepted) {
    struct hybrid_dialogs *d = s->dialogs;
    if (!accepted && d->open.count) {
        uint32_t top = d->open.at[d->open.count - 1].first;
        if (surrounds(s, top, node))
            d->refused_text = (struct u32_u32_pair_option){true, {top, node}};
    } else if (accepted && d->refused_text.some && d->refused_text.value.second == node) {
        d->refused_text.some = false;
    }
}

bool hybrid_dialog_open(const struct hybrid_session *s, uint32_t id) {
    EACH (entry, s->dialogs->open)
        if (entry->first == id)
            return true;
    return false;
}

bool hybrid_dialog_opens(const struct hybrid_session *s, const struct hybrid_invoker *item) {
    return item->command == 1 || item->command == 4
           || (item->command == 6 && !hybrid_dialog_open(s, item->target));
}

static bool awaiting_open(struct hybrid_session *s) {
    EACH (item, s->dialogs->deferred)
        if (hybrid_dialog_opens(s, item))
            return true;
    return core_engine_core_engine_has_pending_dialog_show(s->engine);
}

bool hybrid_no_dialogs(struct hybrid_session *s) {
    return !s->dialogs->open.count && !awaiting_open(s);
}

bool hybrid_dialog_pending(const struct hybrid_session *s) {
    return s->dialogs->pending_tail_sync || s->dialogs->deferred.count;
}

bool hybrid_dialog_moving(const struct hybrid_session *s) {
#if EXACT_ROUTE_SHEETS || !EXACT_CORE_PRODUCT
    if (s->dialogs->routes.count)
        return true;
#endif
    return hybrid_dialog_pending(s) || s->dialogs->projection_dirty || s->dialogs->open.count;
}

bool hybrid_dialog_hold_commands(const struct hybrid_session *s) {
    return s->dialogs->deferred.count || core_engine_core_engine_has_in_flight_dialog_commands(s->engine);
}

uint32_t hybrid_dialog_root(const struct hybrid_session *s, uint32_t id) {
    for (unsigned depth = 0; depth < 256 && id && !u32_set_has(s->dialogs->hidden_roots, id); depth++) {
        struct u32_option parent = snapshot_snapshot_parent(&s->delta.snapshot, id);
        id = parent.some ? parent.value : 0;
    }
    return id;
}

bool hybrid_dialog_blocks(struct hybrid_session *s, uint32_t node) {
    uint32_t root = hybrid_dialog_root(s, node);
    EACH_BACK (entry, s->dialogs->open) {
        if (entry->first == root)
            return false;
        if (!u32_set_has(s->dialogs->popovers, entry->first))
            return true;
    }
    return root != 0;
}

static bool present_dialog(struct hybrid_session *s, uint32_t id, bool popover) {
    struct hybrid_dialogs *d = s->dialogs;
    if (!snapshot_snapshot_dialog_can_open(&s->delta.snapshot, id, !popover))
        return false;
    const struct scene_item *item = snapshot_snapshot_item(&s->delta.snapshot, id);
    if (!item)
        return false;
    struct u32_u32_pair mount = {id, item->node.generation};
    if (contains(d->open, mount))
        return false;
    RETAIN(entry, &d->open, entry->first != id);
    if (popover && dialog(s, id)->kind == 3)
        u32_set_add(&d->popovers, id);
    else
        u32_set_remove(&d->popovers, id);
#if EXACT_POPOVER_ANCHOR
    u64_u32_u32_pair_map_remove(&d->openers, id, nullptr);
#if EXACT_CONTEXT_EVENTS
    u64_u32_u32_pair_map_remove(&d->points, id, nullptr);
#endif
#endif
    PUSH(&d->open, mount);
    if (d->refused_text.some && d->refused_text.value.first == id)
        d->refused_text.some = false;
    d->projection_dirty = true;
    return true;
}

struct u32_u32_pair_list hybrid_dialog_hidden_by(struct hybrid_session *s, uint32_t target,
                                                 struct u32_option opener) {
    struct u32_u32_pair_list hidden = {};
#if EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT)
    uint32_t reach = opener.some ? core_engine_core_engine_popover_mode(s->engine, target) : 2;
    EACH_BACK (entry, s->dialogs->open) {
        uint32_t id = entry->first;
        if (id == target || !u32_set_has(s->dialogs->popovers, id))
            continue;
        uint32_t mode = core_engine_core_engine_popover_mode(s->engine, id);
        if (!mode)
            continue;
        if (surrounds(s, id, target) || (opener.some && surrounds(s, id, opener.value)))
            break;
        if (mode <= reach)
            PUSH(&hidden, *entry);
    }
#else
    (void)s, (void)target, (void)opener;
#endif
    return hidden;
}

static struct u32_u32_pair_list hide_others(struct hybrid_session *s, uint32_t target, uint32_t opener) {
    struct u32_option source = {u32_set_has(s->dialogs->popovers, target), opener};
    struct u32_u32_pair_list hidden = hybrid_dialog_hidden_by(s, target, source);
    RETAIN(entry, &s->dialogs->open, !contains(hidden, *entry));
    return hidden;
}

uint32_t hybrid_dialog_closedby(struct hybrid_session *s, const struct scene_dialog *row) {
#if EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT)
    if (row->kind == 3 && (!hybrid_dialog_open(s, row->node) || u32_set_has(s->dialogs->popovers, row->node)))
        return core_engine_core_engine_popover_closedby(s->engine, row);
#else
    (void)s;
#endif
    return row->closedby;
}

static void sync_presented(struct hybrid_session *s, struct u32_u32_pair_list closed) {
    struct hybrid_dialogs *d = s->dialogs;
#if EXACT_ANDROID_CANVAS && EXACT_CANVAS_PANS
    core_engine_core_engine_interrupt_dialog_pan(s->engine);
#endif
    EACH (entry, closed) {
        if (!hybrid_dialog_open(s, entry->first))
            u32_set_remove(&d->popovers, entry->first);
        const struct scene_dialog *row = dialog(s, entry->first);
        if ((!row || row->kind == 1) && !contains(d->open, *entry)) {
            struct content_owner_id owner = {entry->first, entry->second};
            core_engine_core_engine_update_owner(s->engine, owner, (struct owner_sample_option){});
        }
    }
#if EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT)
    struct u32_u32_pair_list panels = {};
    EACH (entry, d->open) {
        const struct scene_dialog *row = dialog(s, entry->first);
        if (row && row->kind == 3 && !u32_set_has(d->popovers, entry->first))
            PUSH(&panels, *entry);
    }
    if (snapshot_snapshot_set_modal_panels(&s->delta.snapshot, panels)) {
        core_engine_core_engine_inherit_modal_panels(s->engine, &s->delta.snapshot);
        if (snapshot_snapshot_has_authored_inert(&s->delta.snapshot)) {
            EACH (entry, d->open)
                u32_set_add(&d->changed_panels, entry->first);
            EACH (entry, closed)
                u32_set_add(&d->changed_panels, entry->first);
        }
    }
#endif
    if (s->dialog_commands_enabled) {
        struct u32_list ids = {};
        EACH (entry, d->open)
            PUSH(&ids, entry->first);
        core_engine_core_engine_set_presented_dialogs(s->engine, ids);
    }
}

void hybrid_dialog_reconcile(struct hybrid_session *s) {
    struct hybrid_dialogs *d = s->dialogs;
    struct u32_u32_pair_list retired = {};
    for (uint32_t i = d->open.count; i > 0; i--) {
        struct u32_u32_pair entry = d->open.at[i - 1];
        if (mounted(s, entry) && commanded(s, entry.first)
            && !snapshot_snapshot_inert(&s->delta.snapshot, entry.first))
            continue;
        PUSH(&retired, entry);
        REMOVE(&d->open, i - 1, 1);
    }
    if (retired.count) {
        d->projection_dirty = true;
        sync_presented(s, retired);
    }
    if (!s->dialog_commands_enabled && d->deferred.count)
        hybrid_dialog_flush(s);
}

static bool post_dialog(struct hybrid_session *s, struct scene_target target, enum native_event kind,
                        uint64_t request, struct slice value, bool fence, uint64_t now_ms) {
    struct api_event event = {.kind = API_EVENT_NATIVE, .native = {target, kind, request, value}};
    enum verdict post = core_engine_core_engine_post_shown(s->engine, s->shown_identity, target.revision,
                                                           target.generation, shown_input_from_api_event(event));
    if (post != VERDICT_QUEUED)
        return false;
    if (fence)
        core_engine_core_engine_fence_last_queued_for_dialog(s->engine);
    hybrid_drain_engine(s);
    bool accepted = core_engine_core_engine_last_dispatch_verdict(s->engine) == VERDICT_ACCEPTED;
    hybrid_pump_loader(s, now_ms);
    return accepted;
}

static void after_close(struct hybrid_session *s, struct u32_u32_pair_list closed, uint64_t now_ms) {
    sync_presented(s, closed);
    s->dialogs->pending_tail_sync = true;
    uint64_t revision = s->delta.snapshot.header.revision;
    EACH (entry, closed) {
        if (!mounted(s, *entry) || snapshot_snapshot_inert(&s->delta.snapshot, entry->first))
            continue;
        struct scene_target target = {revision, entry->first, entry->second};
        post_dialog(s, target, NATIVE_EVENT_CLOSE, 0, TEXT(""), false, now_ms);
    }
}

static struct u32_u32_pair_list close_stack(struct hybrid_dialogs *d, uint32_t target) {
    struct u32_u32_pair_list closed = {};
    for (uint32_t i = 0; i < d->open.count; i++) {
        if (d->open.at[i].first != target)
            continue;
        while (d->open.count > i)
            PUSH(&closed, d->open.at[--d->open.count]);
        d->projection_dirty = true;
        break;
    }
    return closed;
}

static bool notify_close(struct hybrid_session *s, uint32_t id, uint64_t now_ms) {
    struct u32_u32_pair_list closed = close_stack(s->dialogs, id);
    if (!closed.count)
        return false;
    after_close(s, closed, now_ms);
    return true;
}

bool hybrid_dialog_request(struct hybrid_session *s, uint32_t id, struct u32_option expected_gen,
                           bool fence, bool projected, uint64_t now_ms) {
    struct hybrid_dialogs *d = s->dialogs;
    const struct scene_dialog *row = dialog(s, id);
    if (!row)
        return false;
    EACH (entry, d->open) {
        if (entry->first != id)
            continue;
        uint32_t generation = entry->second;
        if (expected_gen.some && generation != expected_gen.value)
            return false;
        if (projected && !hybrid_dialog_closedby(s, row)) {
            d->pending_tail_sync = true;
            return false;
        }
        uint64_t request = ++d->next_request;
#if EXACT_ANDROID_CANVAS && EXACT_CANVAS_PANS
        if (!projected)
            core_engine_core_engine_check_live_request(s->engine, request, u32_set_has(d->popovers, id));
#endif
        struct scene_target target = {s->delta.snapshot.header.revision, id, generation};
        post_dialog(s, target, NATIVE_EVENT_REQUEST_CLOSE, request, TEXT(""), fence, now_ms);
        struct native_decision decision = core_engine_core_engine_native_decision(s->engine);
        if (decision.request == request && decision.node == id && decision.generation == generation
            && decision.allowed)
            return notify_close(s, id, now_ms);
        d->pending_tail_sync = true;
        return false;
    }
    return false;
}

enum verdict hybrid_dialog_ack(struct hybrid_session *s, struct acknowledgement ack) {
    if (!s->dialog_commands_enabled)
        return core_engine_core_engine_acknowledge(s->engine, ack);
    enum verdict error = VERDICT_IDLE;
    if (!core_engine_core_engine_acknowledge_dialogs(s->engine, ack, &s->dialogs->commands, &error))
        return error;
    return VERDICT_ACCEPTED;
}

void hybrid_dialog_after_ack(struct hybrid_session *s) {
    struct hybrid_dialogs *d = s->dialogs;
    struct dialog_command_list commands = TAKE(&d->commands);
    struct u32_u32_pair_list closed = {};
    bool changed = false;
    EACH (command, commands) {
        uint32_t target = command->target;
        bool toggle = command->action == DIALOG_ACTION_TOGGLE;
        if (command->action == DIALOG_ACTION_CLOSE || command->action == DIALOG_ACTION_HIDE
            || (toggle && hybrid_dialog_open(s, target))) {
            u32_set_add(&d->closed_in_pending_turn, target);
            struct u32_u32_pair_list removed = close_stack(d, target);
            changed |= removed.count != 0;
            EXTEND(&closed, removed);
            continue;
        }
        if (!toggle)
            u32_set_remove(&d->closed_in_pending_turn, target);
        if (!present_dialog(s, target, command->action != DIALOG_ACTION_SHOW_MODAL))
            continue;
        changed = true;
        if (toggle)
            u32_set_remove(&d->closed_in_pending_turn, target);
        struct u32_u32_pair_option source = command->popover.some ? command->popover.value.source
                                                                 : (struct u32_u32_pair_option){};
        struct u32_u32_pair_list hidden = hide_others(s, target, source.some ? source.value.first : 0);
        EXTEND(&closed, hidden);
    }
    if (changed) {
        EACH (entry, closed)
            if (contains(d->open, *entry))
                u32_set_add(&d->reopened, entry->first);
        after_close(s, closed, d->last_now_ms);
    }
    hybrid_dialog_flush(s);
}

void hybrid_dialog_flush(struct hybrid_session *s) {
    struct hybrid_dialogs *d = s->dialogs;
    struct hybrid_invoker_list items = TAKE(&d->deferred);
    struct u32_set closed = TAKE(&d->closed_in_pending_turn);
    uint64_t now_ms = d->last_now_ms;
    EACH (item, items) {
        uint32_t id = item->target;
#if EXACT_CONTEXT_EVENTS && EXACT_POPOVER_ANCHOR
        if (item->point.some && !hybrid_context_names(s, *item))
            continue;
#endif
        if (hybrid_dialog_opens(s, item)) {
            bool opened = !u32_set_has(closed, id) && present_dialog(s, id, item->command != 1);
#if EXACT_CONTEXT_EVENTS && EXACT_POPOVER_ANCHOR
            if (item->point.some && hybrid_dialog_open(s, id)) {
                u64_u32_u32_pair_map_put(&d->points, id, item->point.value);
                d->projection_dirty = d->pending_tail_sync = true;
            }
#endif
            if (opened) {
#if EXACT_POPOVER_ANCHOR
                u64_u32_u32_pair_map_put(&d->openers, id, item->opener);
#endif
                after_close(s, hide_others(s, id, item->opener.first), now_ms);
            }
        } else if (item->command == 3) {
            hybrid_dialog_request(s, id, (struct u32_option){}, false, true, now_ms);
        } else if (item->command == 2 || item->command == 5 || item->command == 6) {
            notify_close(s, id, now_ms);
        }
    }
}

static bool activate(struct hybrid_session *s, struct scene_target target, uint32_t owner,
                     struct slice mouse, uint64_t now_ms) {
    bool accepted = post_dialog(s, target, NATIVE_EVENT_ACTIVATE, 0, mouse, false, now_ms);
    if (accepted)
        notify_close(s, owner, now_ms);
    else
        s->dialogs->pending_tail_sync = true;
    return accepted;
}

struct bool_option hybrid_dialog_press(struct hybrid_session *s, struct scene_target target,
                                       struct slice mouse, uint64_t now_ms) {
    const struct scene_sides *sides = &s->delta.snapshot.sides;
    const struct dialog_part_slice_pair *part =
        u64_dialog_part_slice_pair_map_get(sides->dialogparts, target.node);
    if (part && part->first.part == 4) {
        const struct scene_dialog *owner = dialog(s, part->first.owner);
        if (owner && owner->commanded && (owner->kind == 0 || owner->kind == 2))
            return (struct bool_option){true, activate(s, target, part->first.owner, mouse, now_ms)};
    }
    const struct scene_invocation_slice_pair *row =
        u64_scene_invocation_slice_pair_map_get(sides->invocations, target.node);
    if (!row || !commanded(s, row->first.target))
        return (struct bool_option){};
    bool accepted = post_dialog(s, target, NATIVE_EVENT_ACTIVATE, 0, mouse, false, now_ms);
    if (accepted) {
        // The press can unmount or imperatively close its target before the next snapshot.
        struct hybrid_invoker item = {.target = row->first.target,
                                      .command = row->first.command,
                                      .opener = {target.node, target.generation}};
        PUSH(&s->dialogs->deferred, item);
    }
    return (struct bool_option){true, accepted};
}

JNIEXPORT jboolean JNICALL Java_exact_android_DialogNative_resizeSheet(
    JNIEnv *, jclass, jlong handle, jint node, jint generation, jfloat width, jfloat height) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return false;
#if EXACT_ROUTE_SHEETS || !EXACT_CORE_PRODUCT
    struct bool_option resized = hybrid_routes_resize(s, node, generation, width, height);
    if (resized.some)
        return resized.value;
#endif
    struct u32_u32_pair mount = {node, generation};
    struct content_owner_id owner = {node, generation};
    struct owner_sample_option sample = {true, {.width = width, .height = height}};
    return contains(s->dialogs->open, mount)
           && core_engine_core_engine_update_owner(s->engine, owner, sample) == VERDICT_ACCEPTED;
}

JNIEXPORT jboolean JNICALL Java_exact_android_DialogNative_activateDialogAction(
    JNIEnv *, jclass, jlong handle, jlong revision, jint node, jint generation, jlong ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return false;
    uint64_t now_ms = ms > 0 ? (uint64_t)ms : 0;
    hybrid_dialog_time(s, now_ms);
    struct hybrid_dialogs *d = s->dialogs;
    const struct dialog_part_slice_pair *part =
        u64_dialog_part_slice_pair_map_get(s->delta.snapshot.sides.dialogparts, node);
    if (!part || part->first.part != 4 || !d->open.count
        || d->open.at[d->open.count - 1].first != part->first.owner)
        return false;
    struct u32_u32_pair_option refused = TAKE(&d->refused_text);
    struct scene_target target = {revision, node, generation};
    if ((part->first.style != 1 && refused.some && refused.value.first == part->first.owner)
        || !snapshot_snapshot_accepts_target(&s->delta.snapshot, target)) {
        d->pending_tail_sync = true;
        return false;
    }
    return activate(s, target, part->first.owner, TEXT(""), now_ms);
}

static bool dismiss(struct hybrid_session *s, uint32_t id, uint32_t generation, bool light, uint64_t now_ms) {
    hybrid_dialog_time(s, now_ms);
#if EXACT_ROUTE_SHEETS || !EXACT_CORE_PRODUCT
    struct bool_option left = hybrid_routes_leave(s, id, generation, light, now_ms);
    if (left.some)
        return left.value;
#endif
    struct hybrid_dialogs *d = s->dialogs;
    if (!light)
        return contains(d->open, (struct u32_u32_pair){id, generation}) && notify_close(s, id, now_ms);
    if (!d->open.count || d->open.at[d->open.count - 1].first != id || awaiting_open(s))
        return false;
    return hybrid_dialog_request(s, id, (struct u32_option){true, generation}, true, true, now_ms);
}

JNIEXPORT jboolean JNICALL Java_exact_android_DialogNative_dismissDialog(
    JNIEnv *, jclass, jlong handle, jint node, jint generation, jboolean light, jlong ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    return s && dismiss(s, node, generation, light, ms > 0 ? (uint64_t)ms : 0);
}

#if EXACT_POPOVERS
JNIEXPORT jboolean JNICALL Java_exact_android_PopoverNative_dismissPopover(
    JNIEnv *, jclass, jlong handle, jint node, jint generation, jint outside, jlong ms) {
    HOST_CALL;
    struct hybrid_session *s = hybrid_get(handle);
    if (!s)
        return false;
    const struct scene_invocation_slice_pair *inv =
        u64_scene_invocation_slice_pair_map_get(s->delta.snapshot.sides.invocations, (uint32_t)outside);
    return (!inv || inv->first.target != (uint32_t)node)
           && dismiss(s, node, generation, true, ms > 0 ? (uint64_t)ms : 0);
}
#endif
#endif
