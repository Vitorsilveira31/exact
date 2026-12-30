// engine/core-engine/src/publish.rs
#include "publisher.h"

#if EXACT_NATIVE
// publish.rs:8-16
struct bool_option_slot_id_option_pair publish_scroll_binding(const struct reader_projection *reader,
                                                              const struct chrome *bar) {
    struct slot_id_option scroll = {};
    if (bar && bar->scroll != 0)
        scroll = reader_projection_resolve(reader, bar->scroll);
    struct bool_option content = bar ? native_content_scroll_bar(bar) : (struct bool_option){};
    return (struct bool_option_slot_id_option_pair){content, scroll};
}
#endif

#if !EXACT_ANDROID
// publish.rs:23-27
void core_engine_core_engine_set_row_pairs(struct core_engine_core_engine *self,
                                           struct row_pair_config_option config) {
    // The `WINDOWS` branch of this program always runs.
    self->view.row_pairs = config;
}

// publish.rs:30-42
struct u32_list core_engine_core_engine_virtualized_list_node_ids_with(struct core_engine_core_engine *self,
                                                                       const struct node_numbers *numbers) {
    struct u32_list out = {};
    if (!self->session.some)
        return out;
    struct slot_id_list slots = state_session_virtualized_list_slots(&self->session.value);
    EACH (slot, slots) {
        struct u32_option number = node_numbers_held(numbers, *slot);
        if (number.some)
            PUSH(&out, number.value);
    }
    return out;
}

// publish.rs:45-74
void core_engine_core_engine_attach_row_pairs(struct core_engine_core_engine *self,
                                              struct scene_revision *next,
                                              const struct node_numbers *numbers) {
    if (!self->view.row_pairs.some || !next)
        return;
    if (next->header.whole != 0 || !next->removals.count)
        return;
    // Only the projection's own tables share its row positions.
    const struct scene_tables *tables = nullptr;
    const struct published_rows *rows = nullptr;
    if (self->view.last.some) {
        tables = &self->view.last.value.tables;
        rows = &self->view.last.value.rows;
    }
#if EXACT_NATIVE
    const struct scene_tables *acknowledged = producer_acknowledged_tables(&self->view.scene);
    if (acknowledged) {
        tables = acknowledged;
        rows = nullptr;
    }
#endif
    if (!tables)
        return;
    struct u32_list lists = core_engine_core_engine_virtualized_list_node_ids_with(self, numbers);
    if (lists.count)
        next->replaces = self->view.row_pairs.value.collect(tables, rows, &self->view.numbers, lists, next);
}
#endif

// The acknowledgement counter of the settle walk: one visit for each held row.
static void publish_add_visits(void *context, struct table_counters *counts) {
    counts->acknowledgement_visits += *(const uint64_t *)context;
}

// publish.rs:76-118
enum verdict core_engine_core_engine_settle(struct core_engine_core_engine *self,
                                            struct acknowledgement shown, bool present) {
#if EXACT_NATIVE
    if (shown.session != producer_session(&self->view.scene))
        return VERDICT_WRONG_SESSION;
#else
    if (shown.session != self->view.scene.session)
        return VERDICT_WRONG_SESSION;
#endif
    if (shown.generation != self->view.generation)
        return VERDICT_STALE_GENERATION;
#if EXACT_MOTION_RESULTS
    if (!present)
        core_engine_core_engine_drop_motions(self, shown);
#endif
    if (!self->session.some)
        return VERDICT_OUT_OF_ORDER;
    struct state_session *session = &self->session.value;
    struct core_fault settle_error = {};
    if (!state_session_settle_receipt(session, &self->view.status, shown.revision, present, &settle_error))
        return VERDICT_OUT_OF_ORDER;
    if (!present) {
#if EXACT_NATIVE
        producer_refused(&self->view.scene);
#else
        publisher_refused(&self->view.scene);
#endif
#if EXACT_NATIVE
        if (self->view.sites.submit || (self->receiver.captured && self->view.sites.native_views))
            PUSH(&self->receiver.refused, shown.revision);
        state_take_commands_dialog_command(&self->view.dialogs.in_flight, shown);
#endif
        state_take_commands_host_command(&self->window.in_flight_host_commands, shown);
    } else {
        struct slice acknowledge_error = {};
#if EXACT_NATIVE
        if (!producer_acknowledge(&self->view.scene, shown, &acknowledge_error))
            return VERDICT_OUT_OF_ORDER;
#else
        if (!publisher_acknowledge(&self->view.scene, shown, &acknowledge_error))
            return VERDICT_OUT_OF_ORDER;
#endif
    }
#if EXACT_NATIVE
    uint64_t released = REPLACE(&self->view.held.first, self->view.held.second);
#else
    uint64_t released = 1;
#endif
    table_work_table_work_count(core_session_table_work(&session->core), publish_add_visits, &released);
    return VERDICT_ACCEPTED;
}

#if EXACT_NATIVE
// publish.rs:143-151
bool core_engine_core_engine_finish_native_delta(struct core_engine_core_engine *self,
                                                 struct scene_revision_option next,
                                                 struct scene_revision_option *out, struct slice *error) {
    // Direct deltas leave their tables with the projection.
    if (next.some)
        self->view.held.second = 0;
    struct scene_revision_option revision = core_engine_core_engine_with_dialog_commands(self, next);
    if (!core_engine_core_engine_freeze_revision(self, revision.some ? &revision.value : nullptr, error))
        return false;
    *out = revision;
    return true;
}

// publish.rs:154-167
struct scene_revision_option core_engine_core_engine_with_dialog_commands(
    struct core_engine_core_engine *self, struct scene_revision_option next) {
    // A close must see the dialog kind and node numbers from the same walk.
    core_engine_core_engine_resolve_dialog_commands(self);
    if (!next.some && core_engine_core_engine_has_pending_dialog_commands(self)) {
        struct scene_revision effect = {};
        struct slice effect_error = {};
        if (producer_own_effect_revision(&self->view.scene, &effect, &effect_error))
            next = (struct scene_revision_option){true, effect};
    }
    core_engine_core_engine_bind_dialog_revision(self, next.some ? &next.value : nullptr);
    return next;
}

// publish.rs:173-175
bool core_engine_core_engine_walk_native(struct core_engine_core_engine *self, bool allowed,
                                         struct scene_revision_option *out, struct slice *error) {
    return core_engine_core_engine_walk_navigation(self, allowed, false, out, error);
}
#endif
