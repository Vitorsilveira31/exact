// engine/core-engine/src/input/selection.rs
#include "../core-engine.h"

#if CORE_ENGINE_SELECTION_EVENTS && EXACT_HOST_APPKIT
// The record of a text edit: the fields of the input event, with the offsets, the direction and the kind.
static struct plan_value selection_edit_record(const struct plan_value *value,
                                               const struct selection_payload_unit *edit, struct slice kind,
                                               struct slice_option data) {
    struct size_x2 offsets = {{edit->offsets.at[0], edit->offsets.at[1]}};
    return core_plan_input_record(value, false, offsets, edit->direction, kind, data, false);
}

// The edit's fragments are not read: the decoder gets a callback that does nothing.
static void selection_edit_no_fragment(void *context, struct f64_x4 rect) {
    (void)context;
    (void)rect;
}

// selection.rs:103-184
enum verdict core_engine_core_engine_dispatch_text_edit(struct core_engine_core_engine *self,
                                                        struct scene_target target, struct slice raw,
                                                        struct api_write_list *writes) {
    const struct snapshot_snapshot *scene = producer_snapshot(&self->view.scene);
    if (target.revision < 1 || target.revision > scene->header.revision)
        return VERDICT_DROPPED;
    struct slot_id_option live = core_engine_core_engine_live_native_slot(self, target, true);
    if (!live.some)
        return VERDICT_DROPPED;
    struct slot_id slot = live.value;
    if (!self->session.some)
        UNREACHABLE("mounted field");
    struct state_session *session = &self->session.value;
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), slot);
    if (!site.some || site.value.first != SCENE_KIND_FIELD)
        return VERDICT_DROPPED;
    const struct scene_item *item = snapshot_snapshot_item(scene, target.node);
    bool multiline = item && (item->node.flags & FIELDMULTILINE) != 0;
    if (!multiline || core_engine_core_engine_locked_field(self, slot)
        || core_engine_core_engine_is_secure_slot(self, session, slot, site.value.second))
        return VERDICT_DROPPED;
    struct slice kind, body;
    if (!slice_split_once(raw, TEXT("\n"), &kind, &body) || !kind.length)
        return VERDICT_APP_REFUSED;
    struct selection_payload_unit_option decoded =
        selection_payload_unit_decode(body, true, true, false, selection_edit_no_fragment, nullptr);
    if (!decoded.some)
        return VERDICT_APP_REFUSED;
    const struct selection_payload_unit *edit = &decoded.value;
    bool input = state_session_handler(session, slot, EVENT_KIND_INPUT).some;
    bool selection = state_session_handler(session, slot, EVENT_KIND_SELECTIONCHANGE).some;
    if (!input && !selection)
        return VERDICT_DROPPED;
    struct plan_value value = plan_value_str(edit->text);
    if (input) {
        struct slice_option data = edit->replacement;
        if (data.some && !data.value.length)
            data = (struct slice_option){};
        struct plan_value record = selection_edit_record(&value, edit, kind, data);
        enum verdict verdict = core_engine_core_engine_deliver_action_args(
            self, slot, EVENT_KIND_INPUT, LIST_OF(struct plan_value_list, plan_value_clone(&value), record),
            writes);
        if (verdict != VERDICT_ACCEPTED || !selection)
            return verdict;
        struct slot_id_option again = core_engine_core_engine_live_native_slot(self, target, true);
        if (!again.some || !slot_id_equal(again.value, slot))
            return verdict;
        // A controlled field can reject or rewrite the edit in its input handler.
        if (self->session.some) {
            struct reader_projection reader = state_session_reader(&self->session.value);
            struct text_node_option row = reader_projection_get(&reader, slot);
            struct scene_delta_text_option text = {};
            if (row.some)
                text = properties_properties_string(&row.value.properties, STRING_PROPERTY_VALUE);
            if (text.some && !scene_delta_text_equal_slice(&text.value, edit->text))
                return verdict;
        }
    }
    size_t before = self->log.refused.count;
    struct plan_value selected = selection_edit_record(&value, edit, TEXT(""), (struct slice_option){});
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    if (core_engine_core_engine_takes_text_range(self, slot, EVENT_KIND_SELECTIONCHANGE)) {
        if (!edit->name.some)
            return VERDICT_ACCEPTED;
        selected = range_commits_range(edit->offsets, edit->name.value);
    }
#endif
    enum verdict verdict = core_engine_core_engine_deliver_action_args(
        self, slot, EVENT_KIND_SELECTIONCHANGE, LIST_OF(struct plan_value_list, selected), writes);
    // As with a control's trailing change, a failed listener cannot undo an accepted edit.
    if (input && verdict != VERDICT_ACCEPTED) {
        if (self->log.refused.count > before)
            self->log.refused.count = before;
        return VERDICT_ACCEPTED;
    }
    return verdict;
}
#endif
