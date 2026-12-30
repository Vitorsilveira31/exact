// engine/core-engine/src/input.rs
#include "scroll-input.h"
#include "../core-plan/state/list/selection.h"

// The state that the Rust closure `listener` reads.
struct dispatch_native_listener {
    struct core_engine_core_engine *self;
    struct state_session *session;
    struct scene_target target;
    enum native_event kind;
};

// A delivery to the receiver of a local drop: its slot, the event and the payload.
struct dispatch_native_delivery {
    struct slot_id id;
    enum event_kind event;
    struct plan_value payload;
};

#if EXACT_NATIVE
// input.rs:874-883
static struct slot_id_option dispatch_native_listen(const struct dispatch_native_listener *listener,
                                                    enum event_kind event) {
    struct core_engine_core_engine *self = listener->self;
    struct slot_id_option slot;
    if (event == EVENT_KIND_DRAGLEAVE || listener->kind == NATIVE_EVENT_HOVER_LEAVE
        || listener->kind == NATIVE_EVENT_DRAG_END)
        slot = state_session_shown_target(listener->session, &self->view.numbers, listener->target.node,
                                          listener->target.generation);
    else
        slot = core_engine_core_engine_live_native_slot(
            self, listener->target,
            !core_engine_core_engine_ends_composition(self, listener->target, listener->kind));
    if (slot.some && !state_session_handler(listener->session, slot.value, event).some)
        return (struct slot_id_option){};
    return slot;
}

// input.rs:958-964
static bool dispatch_native_local(const struct dispatch_native_listener *listener, struct builder *value,
                                  enum event_kind event, struct dispatch_native_delivery *out) {
    struct slot_id_option id = dispatch_native_listen(listener, event);
    if (!id.some)
        return false;
    struct reader_projection reader = state_session_reader(listener->session);
    struct text_node_option row = reader_projection_get(&reader, id.value);
    if (!row.some)
        return false;
    struct plan_value_option payload = transfer_local_drop(&row.value.properties, built(value), event);
    if (!payload.some)
        return false;
    *out = (struct dispatch_native_delivery){id.value, event, payload.value};
    return true;
}

#if EXACT_READER_LINKS
// The side table of the `WebViewSource` rows.
static const struct side *dispatch_native_web_view_source_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_WEB_VIEW_SOURCE)
            return side;
    }
    UNREACHABLE("WebViewSource side");
}
#endif

// input.rs:1225-1233
static enum verdict dispatch_native_key(struct core_engine_core_engine *self, struct scene_target target,
                                        struct slot_id id, bool up, struct slice_plan_value_pair event,
                                        struct api_write_list *writes) {
#if EXACT_HOST_APPKIT || EXACT_KEY_ROUTES
    const struct publication_sites *sites = &self->view.sites;
    if (sites->key_capture || sites->key_release || sites->bubbling_keys.count)
        return core_engine_core_engine_dispatch_routed_key(self, target, id, up, event, writes);
#else
    (void)target;
    (void)up;
#endif
    return core_engine_core_engine_deliver_key(self, id, EVENT_KIND_KEY, event, writes);
}

// input.rs:842-1271
enum verdict core_engine_core_engine_dispatch_native(struct core_engine_core_engine *self,
                                                     struct scene_target target, enum native_event kind,
                                                     uint64_t request, struct builder *value,
                                                     struct api_write_list *writes) {
#if EXACT_ANDROID_FRAMES
    struct verdict_option frame =
        core_engine_core_engine_frame_event(self, target, kind, built(value), writes);
    if (frame.some)
        return frame.value;
#endif
    if (!self->session.some)
        UNREACHABLE("mounted target");
    struct state_session *session = &self->session.value;
    if (!core_engine_core_engine_native_receiver(self, kind))
        return VERDICT_APP_REFUSED;
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    if (kind == NATIVE_EVENT_REVEAL_END) {
#if EXACT_MOTION_RESULTS
        struct verdict_option motion =
            core_engine_core_engine_finish_motion(self, target.revision, request, built(value), writes);
        if (motion.some)
            return motion.value;
#endif
        return core_engine_core_engine_finish_reveal(self, request, built(value), writes);
    }
#endif
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    if (kind == NATIVE_EVENT_RANGE_COMMIT)
        return core_engine_core_engine_finish_range_commit(self, request, built(value), writes);
#endif
    struct event_kind_option mapped = kinds_native_kind(kind);
    if (!mapped.some)
        return core_engine_core_engine_dispatch_native_size(self, target, request, built(value));
    enum event_kind event_kind = mapped.value;
    struct dispatch_native_listener listener = {self, session, target, kind};
    switch (kind) {
    case NATIVE_EVENT_NAVIGATE: {
        struct slot_id_option found = core_engine_core_engine_live_native_slot(self, target, true);
        if (!found.some)
            return VERDICT_DROPPED;
        struct slot_id id = found.value;
#if EXACT_READER_LINKS
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(&self->view.sites, state_session_core(session), id);
        if (site.some && site.value.first == SCENE_KIND_WEB_VIEW) {
            const struct snapshot_snapshot *scene = producer_snapshot(&self->view.scene);
            const struct web_view_source_slice_pair *row =
                snapshot_snapshot_row(dispatch_native_web_view_source_side(), scene, target.node);
            if (!row || !state_session_handler(session, id, event_kind).some
                || !core_engine_core_engine_webview_source_matches(self, scene->header.session, target,
                                                                   row->second))
                return VERDICT_DROPPED;
            // The sandbox already cancelled this request. Spend only this action's veto.
            struct slice_plan_value_list_pair_list prior = state_session_drain_commands(session);
            struct plan_value record = kinds_reader_link(request, built(value));
            enum verdict result = core_engine_core_engine_deliver_action(
                self, id, event_kind, (struct plan_value_option){true, record}, writes);
            (void)state_session_drain_named_commands(session, TEXT("preventDefault"));
            state_session_restore_commands(session, prior);
            return result;
        }
#endif
        struct reader_projection reader = state_session_reader(session);
        struct text_node_option row = reader_projection_get(&reader, id);
        struct slice_option link_target = {};
        if (row.some)
            link_target = carried_target_prop(&row.value.properties);
        struct verdict_option pressed = core_engine_core_engine_press_before_link(self, id, writes);
        enum verdict verdict =
            pressed.some ? pressed.value
                         : core_engine_core_engine_navigate_link(self, id, built(value), link_target, writes);
        if (verdict == VERDICT_ACCEPTED)
            self->view.native_decision = native_decision_new(request, target.node, target.generation, 0);
        return verdict;
    }
    case NATIVE_EVENT_ACTIVATE:
    case NATIVE_EVENT_CLOSE:
    case NATIVE_EVENT_TOGGLE:
    case NATIVE_EVENT_REQUEST_CLOSE:
        return core_engine_core_engine_dispatch_native_dialog(self, target, event_kind, request, built(value),
                                                              writes);
    case NATIVE_EVENT_FOCUS:
    case NATIVE_EVENT_BLUR: {
        bool check = kind == NATIVE_EVENT_FOCUS;
        struct slot_id_option id = core_engine_core_engine_live_native_slot(self, target, check);
#if EXACT_MAC_FOCUS
        if (!id.some)
            id = core_engine_core_engine_recorded_blur(self, target, kind);
#endif
        if (!id.some)
            return VERDICT_DROPPED;
#if EXACT_MAC_FOCUS
        if (self->view.sites.focus_bubbles) {
            enum verdict observe_error = VERDICT_ACCEPTED;
            if (!core_engine_core_engine_observe_focus(self, id.value, check, &observe_error))
                return observe_error;
        }
#endif
        struct slot_id_option related =
            core_engine_core_engine_focus_other(self, submit_focus_wire(built(value)), check);
        return core_engine_core_engine_dispatch_focus(self, id.value, check, related, writes,
                                                      VERDICT_ACCEPTED);
    }
    case NATIVE_EVENT_LOCAL_DROP:
    case NATIVE_EVENT_LOCAL_DROP_PREVIEWED:
    case NATIVE_EVENT_LOCAL_ENTER:
    case NATIVE_EVENT_LOCAL_OVER:
    case NATIVE_EVENT_LOCAL_LEAVE: {
        if (request != 0)
            return VERDICT_APP_REFUSED;
        // A queued edit can disable the target or add the same member.
        // Only a receiver with an open preview still needs its leave.
        struct dispatch_native_delivery delivered = {};
        if (!dispatch_native_local(&listener, value, event_kind, &delivered)
            && !(kind == NATIVE_EVENT_LOCAL_DROP_PREVIEWED
                 && dispatch_native_local(&listener, value, EVENT_KIND_DRAGLEAVE, &delivered)))
            return VERDICT_DROPPED;
        return core_engine_core_engine_deliver_action(
            self, delivered.id, delivered.event, (struct plan_value_option){true, delivered.payload}, writes);
    }
    case NATIVE_EVENT_DRAG_START:
    case NATIVE_EVENT_DRAG_END: {
        if (request != 0 || built(value).length != 0)
            return VERDICT_APP_REFUSED;
        struct slot_id_option id = dispatch_native_listen(&listener, event_kind);
        if (!id.some)
            return VERDICT_DROPPED;
        return core_engine_core_engine_deliver_action(self, id.value, event_kind,
                                                      (struct plan_value_option){}, writes);
    }
    case NATIVE_EVENT_LOAD:
    case NATIVE_EVENT_IMAGE_ERROR:
    case NATIVE_EVENT_MESSAGE:
    case NATIVE_EVENT_SUBMIT: {
        struct slot_id_option id = core_engine_core_engine_live_native_slot(self, target, true);
        if (!id.some)
            return VERDICT_DROPPED;
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(&self->view.sites, state_session_core(session), id.value);
        bool has_node = site.some;
        enum scene_kind node = site.value.first;
        bool image = site.some && site.value.second.node_type == IDS_NODE_TYPE_IMAGE;
#if EXACT_ANDROID_FRAMES
        if (has_node && node == SCENE_KIND_WEB_VIEW
            && core_engine_core_engine_stale_document(self, kind, target, built(value)))
            return VERDICT_DROPPED;
#endif
        // An earlier timer can change the source or close a dialog in this turn.
#if EXACT_ANDROID_IMAGE_EVENTS
        if (image && (kind == NATIVE_EVENT_LOAD || kind == NATIVE_EVENT_IMAGE_ERROR)
            && core_engine_core_engine_image_scene_pending(self))
            return VERDICT_DROPPED;
#endif
        // Field Return goes through submit_field. A native view supplies its own Submit. Only an image and an
        // app's surface can fail.
#if !EXACT_CORE_PRODUCT || EXACT_APPLE_WORLD
        bool surface = has_node && node == SCENE_KIND_CANVAS;
#else
        bool surface = false;
#endif
        bool field = has_node && node == SCENE_KIND_FIELD;
        bool native_view = has_node && node == SCENE_KIND_NATIVE_VIEW;
        if ((kind == NATIVE_EVENT_IMAGE_ERROR && !image && !surface) || field
            || (kind == NATIVE_EVENT_SUBMIT && !native_view))
            return VERDICT_DROPPED;
        if (!state_session_handler(session, id.value, event_kind).some)
            return VERDICT_ACCEPTED;
        struct plan_value_option payload = {};
        if (event_kind == EVENT_KIND_MESSAGE || (event_kind == EVENT_KIND_ERROR && surface))
            payload = (struct plan_value_option){true, plan_value_str(built(value))};
        else if (event_kind == EVENT_KIND_ERROR)
            payload = (struct plan_value_option){true, plan_value_str(TEXT("error"))};
        return core_engine_core_engine_deliver_action(self, id.value, event_kind, payload, writes);
    }
#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS || EXACT_VIDEO_PICTURE
#if !EXACT_CORE_PRODUCT || EXACT_AUDIO_REPORTS
    case NATIVE_EVENT_PLAY:
    case NATIVE_EVENT_PAUSE:
    case NATIVE_EVENT_ENDED:
    case NATIVE_EVENT_MEDIA_ERROR:
    case NATIVE_EVENT_TIME_UPDATE:
    case NATIVE_EVENT_DURATION_CHANGE:
#endif
#if !EXACT_CORE_PRODUCT || EXACT_VIDEO_PICTURE
    case NATIVE_EVENT_PICTURE_ENTER:
    case NATIVE_EVENT_PICTURE_LEAVE:
    case NATIVE_EVENT_PICTURE_ERROR:
#endif
        return core_engine_core_engine_dispatch_media(self, target, event_kind, request, built(value),
                                                      writes);
#endif
#if CORE_ENGINE_SELECTION_EVENTS
    case NATIVE_EVENT_SELECTION_CHANGE:
    case NATIVE_EVENT_RANGE_REPLACEMENT:
#if EXACT_HOST_APPKIT
        if (kind == NATIVE_EVENT_RANGE_REPLACEMENT && request == 0)
            return core_engine_core_engine_dispatch_text_edit(self, target, built(value), writes);
#endif
        return core_engine_core_engine_dispatch_selection(self, target, event_kind, request, built(value),
                                                          writes);
#endif
#if EXACT_GEOMETRY_OBSERVERS
    case NATIVE_EVENT_RESIZE:
    case NATIVE_EVENT_INTERSECT:
        return core_engine_core_engine_observe(self, target, event_kind, request, built(value), writes);
#endif
#if EXACT_ATOM_PRESS
    case NATIVE_EVENT_ATOM_PRESS: {
        struct slot_id_option id = dispatch_native_listen(&listener, event_kind);
        if (!id.some)
            return VERDICT_DROPPED;
        struct reader_projection reader = state_session_reader(session);
        struct text_node_option row = reader_projection_get(&reader, id.value);
        struct plan_value_option event = {};
        if (row.some)
            event = atoms_press(&row.value.properties, built(value));
        if (!event.some)
            return VERDICT_DROPPED;
        return core_engine_core_engine_deliver_action(self, id.value, event_kind, event, writes);
    }
#endif
    case NATIVE_EVENT_REFRESH:
    case NATIVE_EVENT_SCROLL_DRAG_START:
        return core_engine_core_engine_dispatch_scroll_action(self, target, event_kind, request, built(value),
                                                              writes);
#if EXACT_READER_PLACE
    case NATIVE_EVENT_DOCUMENT_SCROLL: {
        struct slot_id_option id = dispatch_native_listen(&listener, event_kind);
        if (id.some) {
            struct scene_kind_sites_site_pair_option site =
                publication_sites_site(&self->view.sites, state_session_core(session), id.value);
            if (!site.some || site.value.first != SCENE_KIND_WEB_VIEW)
                id = (struct slot_id_option){};
        }
        struct slice left = {};
        struct slice top = {};
        double place[2] = {};
        bool placed = slice_split_once(built(value), TEXT(" "), &left, &top) && slice_f64(left, &place[0])
                      && slice_f64(top, &place[1]) && isfinite(place[0]) && isfinite(place[1]);
        if (!id.some || !placed)
            return VERDICT_DROPPED;
        struct plan_value args[2] = {{.kind = PLAN_VALUE_NUMBER, .number = place[0]},
                                     {.kind = PLAN_VALUE_NUMBER, .number = place[1]}};
        return core_engine_core_engine_deliver_action_args(
            self, id.value, event_kind, LIST_OF(struct plan_value_list, args[0], args[1]), writes);
    }
#endif
#if EXACT_SCROLL_DRAGS
    case NATIVE_EVENT_SCROLL_DRAG_END:
        return core_engine_core_engine_dispatch_scroll_drag_end(self, target, request, built(value), writes);
#endif
#if EXACT_ACCESS_FOCUS
    case NATIVE_EVENT_ACCESSIBILITY_FOCUS:
        return core_engine_core_engine_move_access_focus(self, target, built(value), writes);
#endif
#if EXACT_SNAP_CHANGES
    case NATIVE_EVENT_SCROLL_SNAP_CHANGE:
        return core_engine_core_engine_dispatch_snap_change(self, target, request, built(value), writes);
#endif
#if !EXACT_CORE_PRODUCT || EXACT_COMPOSITION
    case NATIVE_EVENT_MARKED_INPUT:
    case NATIVE_EVENT_COMPOSITION_START:
    case NATIVE_EVENT_COMPOSITION_END: {
        struct slot_id_option id = dispatch_native_listen(&listener, event_kind);
        if (!id.some)
            return VERDICT_DROPPED;
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(&self->view.sites, state_session_core(session), id.value);
        if (!site.some || site.value.first != SCENE_KIND_FIELD)
            return VERDICT_DROPPED;
        if (kind != NATIVE_EVENT_MARKED_INPUT)
            return core_engine_core_engine_composition(self, id.value, event_kind, request, built(value),
                                                       writes);
        if (core_engine_core_engine_locked_field(self, id.value))
            return VERDICT_DROPPED;
        struct f64_option sample = core_engine_core_engine_prepare_input(self);
        struct u32_list_action_fault_u32_event_error_trap_result result = {};
        result.ok =
            state_session_dispatch_marked(&self->session.value, id.value, plan_value_str(built(value)),
                                          sample, &result.value, &result.error);
        return core_engine_core_engine_finish_input(self, id.value, event_kind, (struct u32_option){}, result,
                                                    writes);
    }
#endif
#if !EXACT_CORE_PRODUCT || EXACT_FILE_CANCEL
    case NATIVE_EVENT_FILE_CANCEL: {
        if (request != 0 || built(value).length != 0)
            return VERDICT_APP_REFUSED;
        struct slot_id_option id = core_engine_core_engine_live_native_slot(self, target, true);
        if (!id.some)
            return VERDICT_DROPPED;
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(&self->view.sites, state_session_core(session), id.value);
        if (!site.some || site.value.first != SCENE_KIND_FILE)
            return VERDICT_DROPPED;
        return core_engine_core_engine_cancel_file_pick(self, id.value, writes);
    }
#endif
    case NATIVE_EVENT_CONTEXTMENU:
    case NATIVE_EVENT_CONTROL_INPUT:
    case NATIVE_EVENT_CONTROL_CHANGE: {
        struct slot_id_option id = core_engine_core_engine_live_native_slot(self, target, true);
        if (!id.some)
            return VERDICT_DROPPED;
        if (kind != NATIVE_EVENT_CONTEXTMENU && core_engine_core_engine_locked_control(self, id.value))
            return VERDICT_DROPPED;
#if EXACT_LIST_SELECTION && EXACT_HOST_APPKIT
        // A key that parses as `u8` moves the list selection. `move_list_selection` is not declared in the headers.
        uint8_t key = 0;
        if (kind == NATIVE_EVENT_CONTROL_CHANGE && slice_u8(built(value), &key))
            UNTRANSLATED; // move_list_selection: no declaration
#endif
        if (!state_session_handler(session, id.value, event_kind).some) {
#if EXACT_LIST_SELECTION
            struct slice text = built(value);
            bool selected = slice_is(text, "true");
            if (kind == NATIVE_EVENT_CONTROL_CHANGE && (selected || slice_is(text, "false"))) {
                struct f64_option sample = core_engine_core_engine_prepare_input(self);
                struct u32_list_action_fault_u32_event_error_trap_result result = {};
                if (state_session_set_row_selected(&self->session.value, id.value, selected, sample, &result))
                    return core_engine_core_engine_finish_input(self, id.value, event_kind,
                                                                (struct u32_option){}, result, writes);
            }
#endif
            return VERDICT_ACCEPTED;
        }
        if (kind == NATIVE_EVENT_CONTEXTMENU) {
#if EXACT_HOST_APPKIT || EXACT_CONTEXT_EVENTS
            struct plan_value_list_option args = gesture_commit_parse_core_gesture_commit(
                kind, built(value), (struct f64_x2){{0.0, 0.0}}, core_engine_core_engine_pointer_names(self));
            if (!args.some)
                return VERDICT_APP_REFUSED;
            return core_engine_core_engine_deliver_action_args(self, id.value, event_kind, args.value,
                                                               writes);
#else
            return core_engine_core_engine_deliver_action(self, id.value, event_kind,
                                                          (struct plan_value_option){}, writes);
#endif
        }
        struct plan_value_plan_value_pair_option control =
            core_engine_core_engine_control_value(self, id.value, built(value));
        if (!control.some)
            return VERDICT_COMMIT_REFUSED;
        return core_engine_core_engine_deliver_action_args(
            self, id.value, event_kind,
            LIST_OF(struct plan_value_list, control.value.first, control.value.second), writes);
    }
#if EXACT_HOST_APPKIT
    case NATIVE_EVENT_HISTORY_SWIPE:
        return core_engine_core_engine_history_swipe(self, target, request, built(value), writes);
#endif
#if EXACT_PASTE
    case NATIVE_EVENT_PASTE: {
#if EXACT_PASTE_HTML
        struct plan_value_option record =
            controls_clipboard_html_event(built(value), request, queries_paste_html_required(self->plan));
#else
        struct plan_value_option record = controls_clipboard_event(built(value));
        if (request != 0)
            record = (struct plan_value_option){};
#endif
        if (!record.some)
            return VERDICT_APP_REFUSED;
        struct slot_id_option id = dispatch_native_listen(&listener, event_kind);
        if (!id.some)
            return VERDICT_DROPPED;
        return core_engine_core_engine_deliver_action(self, id.value, event_kind, record, writes);
    }
#endif
    case NATIVE_EVENT_KEY: {
#if EXACT_HOST_APPKIT || EXACT_KEY_ROUTES
        struct slice_option released = payloads_released_key(built(value));
#else
        struct slice_option released = {};
#endif
        bool up = released.some;
        struct slot_id_option id = core_engine_core_engine_key_slot(self, target, up);
        if (!id.some)
            return VERDICT_DROPPED;
        struct slice record = released.some ? released.value : built(value);
        struct slice_plan_value_pair_option parsed = payloads_parse_keyboard_event(record);
        if (!parsed.some)
            return VERDICT_APP_REFUSED;
        struct slice_plan_value_pair event = parsed.value;
        *value = (struct builder){};
        // A veto belongs to the entire key route, including capture handlers.
#if EXACT_HOST_APPKIT || (EXACT_ANDROID_CANVAS && EXACT_KEY_ROUTES)
        struct slice_plan_value_list_pair_list prior = state_session_drain_commands(&self->session.value);
#endif
        enum verdict verdict = dispatch_native_key(self, target, id.value, up, event, writes);
#if EXACT_HOST_APPKIT || (EXACT_ANDROID_CANVAS && EXACT_KEY_ROUTES)
        struct state_session *after = &self->session.value;
        bool allowed = state_session_drain_named_commands(after, TEXT("preventDefault")).count == 0;
        if (request == 0) {
            // The host reads the decision before it does what the platform does with the key.
            self->view.native_decision =
                native_decision_new(request, target.node, target.generation, allowed);
        }
#if EXACT_HOST_APPKIT
        if (request != 0 && !allowed)
            self->window.prevented_key = (struct u64_option){true, request};
#endif
        state_session_restore_commands(after, prior);
#endif
        return verdict;
    }
    case NATIVE_EVENT_HOVER_ENTER:
    case NATIVE_EVENT_HOVER_LEAVE: {
        struct slot_id_option id = dispatch_native_listen(&listener, event_kind);
        if (!id.some)
            return VERDICT_DROPPED;
        bool entered = kind == NATIVE_EVENT_HOVER_ENTER;
        struct plan_value_x2_option args = gesture_commit_hover_args(entered, built(value));
        if (!args.some)
            return VERDICT_APP_REFUSED;
        return core_engine_core_engine_deliver_action_args(
            self, id.value, event_kind, LIST_OF(struct plan_value_list, args.value.at[0], args.value.at[1]),
            writes);
    }
    case NATIVE_EVENT_REORDER_DROP:
        return core_engine_core_engine_dispatch_native_reorder_drop(self, target, built(value), writes);
    // Only the gesture parser admits the remaining native records.
    default:
        return core_engine_core_engine_dispatch_gesture(self, target, kind, event_kind, built(value), writes);
    }
}
#endif
