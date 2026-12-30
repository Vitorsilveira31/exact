// engine/core-engine/src/input/selection.rs
#include "../core-engine.h"

#if CORE_ENGINE_SELECTION_EVENTS
static struct plan_value selection_geometry_fragment(void *context, struct f64_x4 rect) {
    (void)context;
    return geometry_record((struct f64_x4_option){true, rect});
}

// selection.rs:9-98
enum verdict core_engine_core_engine_dispatch_selection(struct core_engine_core_engine *self,
                                                        struct scene_target target, enum event_kind kind,
                                                        uint64_t revision, struct slice raw,
                                                        struct api_write_list *writes) {
    uint64_t scene = producer_snapshot(&self->view.scene)->header.revision;
    bool current = target.revision == scene;
    if (target.revision < 1 || target.revision > scene)
        return VERDICT_DROPPED;
    struct slot_id_option live = core_engine_core_engine_live_native_slot(self, target, true);
    if (!live.some)
        return VERDICT_DROPPED;
    struct slot_id slot = live.value;
    if (kind == EVENT_KIND_INPUT && core_engine_core_engine_locked_field(self, slot))
        return VERDICT_DROPPED;
    if (!self->session.some)
        UNREACHABLE("mounted selection");
    struct state_session *session = &self->session.value;
    // AppKit also posts replacement inputs.
    if (!EXACT_HOST_APPKIT
        && (kind != EVENT_KIND_SELECTIONCHANGE || !state_session_handler(session, slot, kind).some))
        return VERDICT_DROPPED;
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), slot);
    bool field = false, secure = false;
    if (site.some && site.value.first == SCENE_KIND_FIELD) {
        field = true;
        secure = core_engine_core_engine_is_secure_slot(self, session, slot, site.value.second);
    } else if (!(site.some && site.value.first == SCENE_KIND_TEXT && EXACT_HOST_APPKIT)) {
        return VERDICT_DROPPED;
    }
    if (!current && (kind != EVENT_KIND_SELECTIONCHANGE || !field || secure))
        return VERDICT_DROPPED;
    struct selection_payload_plan_value_option decoded = selection_payload_plan_value_decode(
        raw, kind == EVENT_KIND_INPUT, field, secure, selection_geometry_fragment, nullptr);
    if (!decoded.some)
        return VERDICT_APP_REFUSED;
    struct selection_payload_plan_value sample = decoded.value;
    // The host reports a change once. Its offsets survive a new scene
    // only while the field still contains the reported text.
    if (!current) {
        struct reader_projection reader = state_session_reader(session);
        struct text_node_option row = reader_projection_get(&reader, slot);
        bool same = false;
        if (row.some) {
            struct scene_delta_text_option value =
                properties_properties_string(&row.value.properties, STRING_PROPERTY_VALUE);
            same = value.some && scene_delta_text_equal_slice(&value.value, sample.text);
        }
        if (!same)
            return VERDICT_DROPPED;
    }
    if (!state_session_observe_selection(session, revision))
        return VERDICT_DROPPED;
    if (!state_session_handler(session, slot, kind).some)
        return VERDICT_ACCEPTED;
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    if (kind == EVENT_KIND_SELECTIONCHANGE && core_engine_core_engine_takes_text_range(self, slot, kind)) {
        if (!sample.name.some || !field || secure)
            return VERDICT_DROPPED;
        struct plan_value range = range_commits_range(sample.offsets, sample.name.value);
        return core_engine_core_engine_deliver_action_args(self, slot, kind,
                                                           LIST_OF(struct plan_value_list, range), writes);
    }
#endif
    struct plan_value value = plan_value_str(sample.text);
    struct plan_value record;
    if (field) {
        struct slice input = sample.replacement.some ? TEXT("insertReplacementText") : TEXT("");
        struct size_x2 offsets = {{sample.offsets.at[0], sample.offsets.at[1]}};
        record = core_plan_input_record(&value, false, offsets, sample.direction, input, sample.replacement,
                                        false);
    } else {
        struct plan_value start = {PLAN_VALUE_NUMBER, .number = sample.offsets.at[0]};
        struct plan_value end = {PLAN_VALUE_NUMBER, .number = sample.offsets.at[1]};
        struct plan_value fragments = plan_value_list(sample.fragments);
        record = plan_value_record(
            LIST_OF(struct plan_value_list, plan_value_clone(&value), start, end, fragments));
    }
    if (kind == EVENT_KIND_INPUT)
        return core_engine_core_engine_deliver_action_args(
            self, slot, kind, LIST_OF(struct plan_value_list, value, record), writes);
    return core_engine_core_engine_deliver_action_args(self, slot, kind,
                                                       LIST_OF(struct plan_value_list, record), writes);
}
#endif
