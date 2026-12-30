// engine/core-engine/src/submit.rs
#include "core-engine.h"

#if EXACT_NATIVE
// The `refused` list is sorted by value: `refused.binary_search(&revision).is_ok()`.
static bool submit_refused(struct u64_list refused, uint64_t revision) {
    uint32_t low = 0, high = refused.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        if (refused.at[mid] == revision)
            return true;
        if (refused.at[mid] < revision)
            low = mid + 1;
        else
            high = mid;
    }
    return false;
}

static bool submit_accepts_target(void *context, const struct snapshot_snapshot *scene,
                                  struct scene_target t) {
    (void)context;
    return snapshot_snapshot_accepts_target(scene, t);
}

static bool submit_field_accepts(void *context, const struct snapshot_snapshot *scene,
                                 struct scene_target t) {
    (void)context;
    return snapshot_snapshot_accepts_target(scene, t)
           && snapshot_snapshot_field_accepts_submit(scene, t.node);
}
#endif

#if EXACT_NATIVE
struct reachable_kind {
    struct core_engine_core_engine *self;
    enum native_event kind;
};

static bool reachable_kind_accepts(void *context, const struct snapshot_snapshot *scene,
                                   struct scene_target t) {
    const struct reachable_kind *r = context;
    return core_engine_core_engine_reachable(r->self, scene, t, r->kind);
}
#endif

#if EXACT_NATIVE
// submit.rs:817-863
enum verdict core_engine_core_engine_dispatch_scroll_action(struct core_engine_core_engine *self,
                                                            struct scene_target target, enum event_kind event,
                                                            uint64_t request, struct slice value,
                                                            struct api_write_list *writes) {
    struct verdict_option payload = core_engine_core_engine_native_payload(
        self, NATIVE_EVENT_REFRESH, request, value, (struct scene_target_option){true, target});
    if (payload.some)
        return payload.value;
    struct slot_id_option found = core_engine_core_engine_live_native_slot(self, target, true);
    if (!found.some)
        return VERDICT_DROPPED;
    struct slot_id id = found.value;
    bool accepts = false;
    if (self->session.some) {
        struct state_session *session = &self->session.value;
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(&self->view.sites, state_session_core(session), id);
#if EXACT_SCROLL_DRAGS
        bool drag = event == EVENT_KIND_SCROLLDRAGSTART
                    && state_session_handler(session, id, EVENT_KIND_SCROLLDRAGEND).some;
#else
        bool drag = false;
#endif
        accepts = site.some && site.value.first == SCENE_KIND_SCROLL
                  && (state_session_handler(session, id, event).some || drag);
    }
    if (!accepts)
        return VERDICT_DROPPED;
    // The app can have become busy after the revision that was pulled.
    if (event == EVENT_KIND_REFRESH && self->session.some) {
        struct reader_projection reader = state_session_reader(&self->session.value);
        struct text_node_option row = reader_projection_get(&reader, id);
        struct bool_option refreshing =
            row.some ? properties_properties_flag(&row.value.properties, GENERATED_PROP_ID_REFRESHING)
                     : (struct bool_option){};
        if (refreshing.some && refreshing.value)
            return VERDICT_DROPPED;
    }
#if EXACT_SCROLL_DRAGS
    if (event == EVENT_KIND_SCROLLDRAGSTART) {
        self->receiver.scroll_drag = (struct u32_u32_pair_option){true, {target.node, target.generation}};
        if (!state_session_handler(&self->session.value, id, event).some)
            return VERDICT_ACCEPTED;
    }
#endif
    return core_engine_core_engine_deliver_action(self, id, event, (struct plan_value_option){}, writes);
}

// submit.rs:990-1012
bool core_engine_core_engine_finishes_live_control(struct core_engine_core_engine *self,
                                                   const struct api_event *event) {
    if (event->kind != API_EVENT_SHOWN)
        return false;
    const struct api_event *input = event->shown.input;
    if (input->kind != API_EVENT_NATIVE)
        return false;
    struct scene_target target = input->native.target;
    enum native_event kind = input->native.kind;
    if (event->shown.revision != target.revision || event->shown.generation != target.generation)
        return false;
    bool closes = kind == NATIVE_EVENT_BLUR || kind == NATIVE_EVENT_CLOSE;
    if (!closes && kind == NATIVE_EVENT_REQUEST_CLOSE) {
        const struct scene_item *item =
            snapshot_snapshot_item(producer_snapshot(&self->view.scene), target.node);
        closes = item && item->node.kind == SCENE_KIND_FIELD;
    }
    if (!closes)
        return false;
    struct reachable_kind check = {self, kind};
    return core_engine_core_engine_displayed(self, target, reachable_kind_accepts, &check).some;
}

// submit.rs:1016-1019
bool core_engine_core_engine_finishes_use(struct core_engine_core_engine *self,
                                          const struct api_event *input) {
    return input->kind == API_EVENT_NATIVE
           && core_engine_core_engine_admitted(self, input->native.target, input->native.kind, true).some;
}
#endif

// submit.rs:1021-1140
bool core_engine_core_engine_admit_shown_input(struct core_engine_core_engine *self, struct api_event event,
                                               bool captured, struct api_event *out, enum verdict *error) {
    if (event.kind == API_EVENT_FIELD) {
        *error = VERDICT_APP_REFUSED;
        return false;
    }
#if EXACT_NATIVE
    bool is_shown = event.kind == API_EVENT_SHOWN || event.kind == API_EVENT_NATIVE;
#else
    bool is_shown = event.kind == API_EVENT_SHOWN;
#endif
    if (!captured && self->receiver.captured && is_shown) {
        *error = VERDICT_WRONG_SESSION;
        return false;
    }
#if EXACT_NATIVE
    if (!captured) {
        if (event.kind == API_EVENT_SUBMIT) {
            *error = VERDICT_APP_REFUSED;
            return false;
        }
        if (event.kind == API_EVENT_NATIVE
            && (event.native.kind == NATIVE_EVENT_REFRESH
                || event.native.kind == NATIVE_EVENT_SCROLL_DRAG_START)
            && !core_engine_core_engine_navigable(self, event.native.target, event.native.kind).some) {
            *error = VERDICT_DROPPED;
            return false;
        }
    }
#endif
    if (event.kind != API_EVENT_SHOWN) {
        *out = event;
        return true;
    }
#if EXACT_NATIVE
    uint64_t revision = event.shown.revision;
    uint32_t generation = event.shown.generation;
#endif
    struct api_event *input = event.shown.input;
#if EXACT_NATIVE
    if (input->kind == API_EVENT_SUBMIT && captured) {
        struct scene_target target = input->submit.target;
        if (!self->view.sites.submit) {
            *error = VERDICT_APP_REFUSED;
            return false;
        }
        if (revision != target.revision || generation != target.generation
            || submit_refused(self->receiver.refused, revision)) {
            *error = VERDICT_DROPPED;
            return false;
        }
        if (!core_engine_core_engine_displayed(self, target, submit_field_accepts, nullptr).some) {
            *error = VERDICT_DROPPED;
            return false;
        }
        *out = *input;
        return true;
    }
#endif
#if EXACT_NATIVE && EXACT_GEOMETRY_OBSERVERS
    // Origin posts directly. Both paths still validate the live site in observe.
    if (input->kind == API_EVENT_NATIVE
        && (input->native.kind == NATIVE_EVENT_RESIZE || input->native.kind == NATIVE_EVENT_INTERSECT)) {
        if (revision != input->native.target.revision || generation != input->native.target.generation) {
            *error = VERDICT_DROPPED;
            return false;
        }
        *out = *input;
        return true;
    }
#endif
#if EXACT_NATIVE
    if (input->kind == API_EVENT_NATIVE && captured) {
        struct scene_target target = input->native.target;
        enum native_event kind = input->native.kind;
        if (!core_engine_core_engine_native_receiver(self, kind)) {
            *error = VERDICT_APP_REFUSED;
            return false;
        }
        if (revision != target.revision || generation != target.generation) {
            *error = VERDICT_DROPPED;
            return false;
        }
        // Only handler events require an interactive target. Intrinsic size
        // validates the displayed native view at delivery. A ticket names the
        // reveal that ended or the text range that was committed. VoiceOver also reads a
        // disabled control.
#if EXACT_ACCESS_FOCUS
        if (kind == NATIVE_EVENT_INTRINSIC_SIZE || kind == NATIVE_EVENT_REVEAL_END
            || kind == NATIVE_EVENT_RANGE_COMMIT || kind == NATIVE_EVENT_ACCESSIBILITY_FOCUS) {
#else
        if (kind == NATIVE_EVENT_INTRINSIC_SIZE || kind == NATIVE_EVENT_REVEAL_END
            || kind == NATIVE_EVENT_RANGE_COMMIT) {
#endif
            *out = *input;
            return true;
        }
#if EXACT_HOST_APPKIT || EXACT_KEY_ROUTES
        if (kind == NATIVE_EVENT_KEY
            && core_engine_core_engine_admits_release(self, target, input->native.value)) {
            *out = *input;
            return true;
        }
#endif
        if (core_engine_core_engine_navigable(self, target, kind).some) {
            *out = *input;
            return true;
        }
#if EXACT_CANVAS_PANS
        if (input->native.request == 0 && core_engine_core_engine_finishing_pan(self, target, kind).some) {
            *out = *input;
            return true;
        }
#endif
        // A worker may have disabled a previewed target since release.
        // Admit only its cleanup, even if it becomes enabled again.
        if (kind == NATIVE_EVENT_LOCAL_DROP_PREVIEWED
            && core_engine_core_engine_navigable(self, target, NATIVE_EVENT_LOCAL_LEAVE).some) {
            input->native.kind = NATIVE_EVENT_LOCAL_LEAVE;
            *out = *input;
            return true;
        }
        *error = VERDICT_DROPPED;
        return false;
    }
#endif
    if (input->kind == API_EVENT_FIELD && !captured) {
        *error = VERDICT_DROPPED;
        return false;
    }
    *out = event;
    return true;
}

#if EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_COMPOSITION)
// submit.rs:1142-1163
enum verdict core_engine_core_engine_composition(struct core_engine_core_engine *self, struct slot_id id,
                                                 enum event_kind kind, uint64_t request, struct slice value,
                                                 struct api_write_list *writes) {
    // The low bit marks secure text. The rest counts the UTF-8 bytes before the whole value.
    uint64_t n = request >> 1;
    if (n > value.length || !slice_is_boundary(value, (uint32_t)n))
        return VERDICT_APP_REFUSED;
    struct slice data = {value.at, (uint32_t)n};
    struct slice whole = {value.at + n, value.length - (uint32_t)n};
    struct plan_value_list args =
        LIST_OF(struct plan_value_list, plan_value_str(whole),
                plan_value_record(LIST_OF(struct plan_value_list, plan_value_str(data))));
    return core_engine_core_engine_deliver_action_args(self, id, kind, args, writes);
}
#endif

#if EXACT_NATIVE
// submit.rs:1166-1248
enum verdict core_engine_core_engine_field_observation(struct core_engine_core_engine *self,
                                                       struct scene_observation record,
                                                       enum scene_phase phase, struct slice text,
                                                       struct u8_list value, struct api_write_list *writes) {
    struct scene_target target = {record.revision, record.node, record.node_generation};
    bool composition = record.kind == SCENE_OBSERVED_COMPOSITION;
    bool terminal = phase == SCENE_PHASE_COMPLETED || phase == SCENE_PHASE_CANCELLED;
    struct bool_option same = {};
    struct u32_u32_slice_option_triple *held =
        u32_u32_u32_slice_option_triple_map_get(self->receiver.composing, record.node);
    if (held)
        same = (struct bool_option){true,
                                    held->first == target.generation && held->second == record.interaction};
    struct slot_id_option found =
        core_engine_core_engine_displayed(self, target, submit_accepts_target, nullptr);
    if (!found.some) {
        if (composition && terminal && same.some && same.value
            && snapshot_snapshot_inert(producer_snapshot(&self->view.scene), record.node)) {
            u32_u32_u32_slice_option_triple_map_remove(&self->receiver.composing, record.node, nullptr);
            host_publication_changed(&self->view.status, true);
        }
        return VERDICT_DROPPED;
    }
    struct slot_id id = found.value;
    if (same.some && !same.value)
        return VERDICT_DROPPED;
    if (composition && !terminal) {
        bool fresh;
        struct u32_u32_slice_option_triple *entry =
            u32_u32_u32_slice_option_triple_map_entry(&self->receiver.composing, record.node, &fresh);
        if (fresh) {
            const struct scene_text_slice_pair *row = u64_scene_text_slice_pair_map_get(
                producer_snapshot(&self->view.scene)->sides.texts, record.node);
            *entry = (struct u32_u32_slice_option_triple){target.generation, record.interaction,
                                                          row ? (struct slice_option){true, row->second}
                                                              : (struct slice_option){}};
        }
        return VERDICT_ACCEPTED;
    }
    if (composition
        && u32_u32_u32_slice_option_triple_map_remove(&self->receiver.composing, record.node, nullptr))
        host_publication_changed(&self->view.status, true);
    if (phase == SCENE_PHASE_CANCELLED)
        return VERDICT_ACCEPTED;
    // LLP 1172.015, completed values. The editor sends the original
    // bytes followed by the settled text. A completion is not another edit.
    if (!composition && phase == SCENE_PHASE_COMPLETED) {
        const struct scene_item *item =
            snapshot_snapshot_item(producer_snapshot(&self->view.scene), record.node);
        if (item && item->node.kind == SCENE_KIND_FIELD && (item->node.flags & FIELDCHANGE) != 0) {
            // observation_text has already checked the offset and settled UTF-8.
            if (record.value_offset > value.count)
                panic(TEXT("mid > len"));
            struct slice start = {(const char *)value.at, record.value_offset};
            struct slice settled = {(const char *)value.at + record.value_offset,
                                    value.count - record.value_offset};
            if (settled.length != text.length || !text_is_utf8(start))
                return VERDICT_DROPPED;
            if (slice_equal(start, settled))
                return VERDICT_ACCEPTED;
            if (core_engine_core_engine_locked_field(self, id))
                return VERDICT_DROPPED;
            return core_engine_core_engine_deliver_action(
                self, id, EVENT_KIND_CHANGE, (struct plan_value_option){true, plan_value_str(text)}, writes);
        }
    }
    struct api_event event = {.kind = API_EVENT_TEXT, .text = {record.node, text}};
    return core_engine_core_engine_dispatch(self, &event, writes);
}

// submit.rs:1250-1263
enum verdict core_engine_core_engine_submit_field(struct core_engine_core_engine *self,
                                                  struct scene_target target, struct api_write_list *writes) {
    struct slot_id_option found = core_engine_core_engine_live_native_slot(self, target, true);
    if (!found.some)
        return VERDICT_DROPPED;
    struct slot_id id = found.value;
    if (!self->session.some || !state_session_handler(&self->session.value, id, EVENT_KIND_SUBMIT).some)
        return VERDICT_DROPPED;
    return core_engine_core_engine_deliver_action(self, id, EVENT_KIND_SUBMIT, (struct plan_value_option){},
                                                  writes);
}
#endif
