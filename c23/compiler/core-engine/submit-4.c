// engine/core-engine/src/submit.rs
#include "controls.h"

#if EXACT_NATIVE && (EXACT_HOST_APPKIT || EXACT_ANDROID_CANVAS)
// submit.rs:176-182
bool submit_selects_runs(struct publication_sites *sites, struct sites_site site) {
    return submit_selectable(sites, site) != 0 && style_selection_reads_runs(sites->plan, site.declaration);
}
#endif

// submit.rs:330-335
struct shown_identity core_engine_core_engine_shown_identity(struct core_engine_core_engine *self) {
    self->receiver.captured = true;
#if EXACT_NATIVE
    uint64_t session = producer_session(&self->view.scene);
#else
    uint64_t session = self->view.scene.session;
#endif
    return (struct shown_identity){reply_epoch_construction(&self->receiver.epoch, session)};
}

// submit.rs:336-344
enum verdict core_engine_core_engine_post_shown(struct core_engine_core_engine *self,
                                                struct shown_identity identity, uint64_t revision,
                                                uint32_t generation, struct shown_input input) {
    return core_engine_core_engine_queue_shown(self, identity, revision, generation, input,
                                               (struct arrival_option){});
}

#if EXACT_NATIVE && CORE_ENGINE_APP_MODULES && CORE_ENGINE_NAMES_ISSUERS
// submit.rs:475-483
struct str_id_option core_engine_core_engine_issuing_action(struct core_engine_core_engine *self,
                                                            const struct api_event *input) {
    if (input->kind != API_EVENT_NATIVE)
        return (struct str_id_option){};
    struct slot_id_option id = core_engine_core_engine_live_native_slot(self, input->native.target, true);
    if (!id.some || !self->session.some)
        return (struct str_id_option){};
    struct event_kind_option kind = kinds_native_kind(input->native.kind);
    if (!kind.some)
        return (struct str_id_option){};
    struct u32_option action = state_session_handler(&self->session.value, id.value, kind.value);
    if (!action.some)
        return (struct str_id_option){};
    return (struct str_id_option){true, plan_action(self->plan, action.value)->name};
}
#endif

#if EXACT_MAC_FOCUS
// submit.rs:530-537
struct slot_id_option core_engine_core_engine_recorded_blur(struct core_engine_core_engine *self,
                                                            struct scene_target target,
                                                            enum native_event kind) {
    if (kind != NATIVE_EVENT_BLUR || !self->receiver.focus_out.some)
        return (struct slot_id_option){};
    struct slot_id owner = self->receiver.focus_out.value.first;
    struct state_session_ref_slot_id_pair_option shown =
        core_engine_core_engine_shown_node(self, target.node, target.generation);
    if (!shown.some || !slot_id_equal(shown.value.second, owner))
        return (struct slot_id_option){};
    return (struct slot_id_option){true, shown.value.second};
}
#endif

#if EXACT_MAC_FOCUS
// submit.rs:542-559
bool core_engine_core_engine_observe_focus(struct core_engine_core_engine *self, struct slot_id id,
                                           bool entering, enum verdict *error) {
    if (entering) {
        struct slot_id_event_kind_plan_value_option_triple_list route = {};
        if (!core_engine_core_engine_focus_route(self, id, false, (struct slot_id_option){}, &route, error))
            return false;
        self->receiver.focus_out =
            (struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_option){true, {id, route}};
    } else if (self->receiver.focus_out.some && slot_id_equal(self->receiver.focus_out.value.first, id)) {
        self->receiver.focus_out =
            (struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair_option){};
    }
    return true;
}
#endif

#if EXACT_MAC_FOCUS
// submit.rs:562-578
enum verdict core_engine_core_engine_flush_removed_focus(struct core_engine_core_engine *self,
                                                         enum verdict verdict,
                                                         struct api_write_list *writes) {
    if (verdict == VERDICT_ACCEPTED && self->receiver.focus_out.some
        && !core_engine_core_engine_focus_listener_live(self, self->receiver.focus_out.value.first)) {
        struct slot_id_slot_id_event_kind_plan_value_option_triple_list_pair removed =
            TAKE(&self->receiver.focus_out).value;
        return core_engine_core_engine_deliver_focus_route(self, removed.second, writes, verdict);
    }
    return verdict;
}
#endif

#if EXACT_NATIVE
static bool submit_external_accepts([[maybe_unused]] void *context, const struct snapshot_snapshot *scene,
                                    struct scene_target t) {
    return snapshot_snapshot_accepts_target(scene, t);
}

// submit.rs:736-770
// Sync any pending auth fence, validate `target` against live session state (including
// unpublished dirty mutations on routed and unrouted plans), and return the authoritative
// external `href` destination if present.
struct external_href_outcome core_engine_core_engine_live_external_href(
    struct core_engine_core_engine *self, struct scene_target target) {
    const struct external_href_outcome blocked = {.kind = EXTERNAL_HREF_OUTCOME_BLOCKED};
    if (core_engine_core_engine_sync_auth_fence(self))
        return blocked;
    struct slot_id_option id =
        core_engine_core_engine_displayed(self, target, submit_external_accepts, nullptr);
    if (!id.some || !self->session.some)
        return blocked;
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct extended_option ext = reader_projection_extended(&reader, id.value);
    if (publication_state_slot_disabled(&self->view, &reader, id.value)
        || core_engine_core_engine_slot_inert(self, &reader, id.value)
        || (ext.some && ext.value.interactive.some && !ext.value.interactive.value))
        return blocked;
    struct text_node_option row = reader_projection_get(&reader, id.value);
    if (!row.some)
        return blocked;
    struct core_fault fault = {};
    struct slice_option dest = {};
    if (properties_properties_owned(&row.value.properties, STRING_PROPERTY_HREF, &dest, &fault) && dest.some
        && dest.value.length) {
        if (!slice_starts(dest.value, TEXT("/")) || slice_starts(dest.value, TEXT("//")))
            return (struct external_href_outcome){.kind = EXTERNAL_HREF_OUTCOME_EXTERNAL,
                                                  .external = dest.value};
    }
    return (struct external_href_outcome){.kind = EXTERNAL_HREF_OUTCOME_NOT_EXTERNAL};
}
#endif

// Rust `|_| true`: the construction check of a shown target takes every comparison.
static bool submit_any_comparison([[maybe_unused]] void *context, [[maybe_unused]] enum comparison which) {
    return true;
}

// submit.rs:865-875
bool core_engine_core_engine_check_shown(struct core_engine_core_engine *self, struct shown_identity identity,
                                         enum verdict *error) {
    if (!reply_epoch_check_construction(&self->receiver.epoch, core_engine_core_engine_session_id(self),
                                        identity.construction, submit_any_comparison, nullptr, error))
        return false;
    if (!self->receiver.captured) {
        *error = VERDICT_STALE_GENERATION;
        return false;
    }
    return true;
}

// submit.rs:936-985
enum verdict core_engine_core_engine_queue_shown(struct core_engine_core_engine *self,
                                                 struct shown_identity identity, uint64_t revision,
                                                 uint32_t generation, struct shown_input input,
                                                 struct arrival_option arrival) {
    enum verdict refusal = VERDICT_ACCEPTED;
    if (!core_engine_core_engine_check_shown(self, identity, &refusal))
        return refusal;
    struct api_event_bool_pair parts = shown_input_into_parts(input);
    struct api_event event = parts.first;
    bool secure = parts.second;
    if (event.kind == API_EVENT_MOUSE_PRESS && core_engine_core_engine_refused_at_posting(self, &event).some)
        return VERDICT_APP_REFUSED;
#if EXACT_NATIVE
    if (event.kind == API_EVENT_SUBMIT && !self->view.sites.submit)
        return VERDICT_APP_REFUSED;
    if (event.kind == API_EVENT_NATIVE
        && core_engine_core_engine_native_payload(self, event.native.kind, event.native.request,
                                                  event.native.value, (struct scene_target_option){})
               .some)
        return VERDICT_APP_REFUSED;
#endif
    if (event.kind == API_EVENT_OBSERVED) {
        if (event.observed.record.kind != SCENE_OBSERVED_COMPOSITION)
            return VERDICT_APP_REFUSED;
        if (event.observed.record.revision != revision || event.observed.record.node_generation != generation)
            return VERDICT_DROPPED;
    } else {
        event = (struct api_event){.kind = API_EVENT_SHOWN, .shown = {revision, generation, BOX(event)}};
    }
    return core_engine_core_engine_push_input(self, event, secure, true, arrival,
                                              (struct posted_order){.kind = POSTED_ORDER_ARRIVAL});
}
