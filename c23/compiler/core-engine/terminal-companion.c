// engine/core-engine/src/terminal_companion.rs
#include "core-engine.h"

static struct slot_id_option core_engine_core_engine_named_dialog(struct core_engine_core_engine *self,
                                                                  struct slice id);

#if EXACT_DYNAMIC_HOST
// terminal_companion.rs:818-826
void core_engine_core_engine_settle_closed_dialogs(struct core_engine_core_engine *self,
                                                   struct api_write_list *writes) {
    // A `close` action can open and close dialogs too. An endless chain goes on in the
    // next turn, so that the host can still draw.
    for (uint32_t i = 0; i < 64; i++) {
        if (!core_engine_core_engine_run_close_actions(self, writes))
            break;
    }
}

// terminal_companion.rs:830-853
bool core_engine_core_engine_run_close_actions(struct core_engine_core_engine *self,
                                               struct api_write_list *writes) {
    struct closed_dialog_list closed = {};
    if (self->session.some)
        closed = state_session_take_closed_dialogs(&self->session.value);
    EACH (dialog, closed) {
        struct slot_id_option slot = core_engine_core_engine_named_dialog(self, dialog->id);
        if (!slot.some)
            continue;
        struct handlers_row_option close =
            state_session_handler_row(&self->session.value, slot.value, EVENT_KIND_CLOSE);
        if (!close.some)
            continue;
        // With `bind`, the state already holds the item of the new opening (LLP 1259.003).
        if (dialog->reopened && queries_closes_bound_dialog(self->plan, &close.value))
            continue;
        uint32_t refused = self->log.refused.count;
        enum verdict verdict = core_engine_core_engine_deliver_action(self, slot.value, EVENT_KIND_CLOSE,
                                                                      (struct plan_value_option){}, writes);
        if (verdict != VERDICT_ACCEPTED) {
            // As when a person closes it, the turn keeps what it wrote before.
            if (self->log.refused.count > refused)
                self->log.refused.count = refused;
        }
    }
    return closed.count > 0;
}
#endif

// Whether the element is a dialog named `id`.
static bool core_engine_core_engine_named_match(const struct reader_projection *reader, struct slot_id slot,
                                                struct slice id) {
    struct text_node_option row = reader_projection_get(reader, slot);
    if (!row.some)
        return false;
    struct scene_delta_text_option name =
        properties_properties_string(&row.value.properties, STRING_PROPERTY_ID);
    return name.some && scene_delta_text_equal_slice(&name.value, id)
           && controls_is_dialog(&row.value.properties);
}

// Whether the snapshot shows the element of the slot as covered by something.
static bool core_engine_core_engine_named_covered(struct core_engine_core_engine *self,
                                                  const struct reader_projection *reader,
                                                  struct slot_id slot) {
    struct u32_option held = node_numbers_held(&self->view.numbers, slot);
    struct u32_option node = held.some ? held : reader_projection_number(reader, slot);
    return node.some && snapshot_snapshot_inert(producer_snapshot(&self->view.scene), node.value);
}

#if EXACT_DYNAMIC_HOST
// The dialog with this id, though another element can have the id too. Of several dialogs, one
// that nothing covers comes first.
static struct slot_id_option core_engine_core_engine_named_dialog(struct core_engine_core_engine *self,
                                                                  struct slice id) {
    if (!self->session.some)
        return (struct slot_id_option){};
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct slot_id_list dialogs = core_engine_core_engine_mounted_slots(self, &reader);
    struct slot_id_option best = {};
    bool best_covered = false;
    // `min_by_key` keeps the first of several equal keys, and nothing covered sorts first.
    EACH (slot, dialogs) {
        if (!core_engine_core_engine_named_match(&reader, *slot, id))
            continue;
        bool covered = core_engine_core_engine_named_covered(self, &reader, *slot);
        if (!best.some || (best_covered && !covered)) {
            best = (struct slot_id_option){true, *slot};
            best_covered = covered;
        }
    }
    return best;
}
#endif
