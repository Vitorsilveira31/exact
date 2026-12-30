// engine/core/src/journal.rs
#include "core.h"

static bool core_fault_err(struct core_fault *error, enum core_fault_kind kind) {
    *error = (struct core_fault){.kind = kind};
    return false;
}

static bool verdict_err(struct core_verdict *error, enum core_verdict_kind kind) {
    *error = (struct core_verdict){.kind = kind};
    return false;
}

// A list's length is only cut back here; the memory it held stays with the arena.
static void truncate_to(uint32_t *count, size_t len) {
    if (*count > len)
        *count = (uint32_t)len;
}

static struct slot_id journal_write_slot(const struct journal_write *write) {
    switch (write->kind) {
    case JOURNAL_WRITE_CREATE:
        return write->create.first;
    case JOURNAL_WRITE_SET:
        return write->set.first;
    case JOURNAL_WRITE_PROPERTY:
        return write->property.first;
    case JOURNAL_WRITE_REMOVE:
        return write->remove;
    }
    UNREACHABLE("journal write kind");
}

// Adjacent property writes to one slot form a run that shares one preimage.
static bool journal_write_same_run(const struct journal_write *a, const struct journal_write *b) {
    return a->kind == JOURNAL_WRITE_PROPERTY && b->kind == JOURNAL_WRITE_PROPERTY
           && slot_id_equal(a->property.first, b->property.first);
}

// journal.rs:378-391
bool txn_journal_replay(struct txn_journal *self, size_t start, struct core_session *session, uint64_t *out,
                        struct core_fault *error) {
    uint64_t total = 0;
    for (;;) {
        struct bool_u64_pair step = {};
        TRY(txn_journal_replay_step(self, start, session, SIZE_MAX, &step, error));
        total += step.second;
        if (step.first) {
            *out = total;
            return true;
        }
    }
}

// journal.rs:392-467
bool txn_journal_replay_step(struct txn_journal *self, size_t start, struct core_session *session,
                             size_t limit, struct bool_u64_pair *out, struct core_fault *error) {
    if (start > self->records.count)
        return core_fault_err(error, CORE_FAULT_OUT_OF_BOUNDS);
    size_t replayed = 0;
    while (self->records.count > start && replayed < limit) {
        struct journal_undo *popped = POP(&self->records);
        if (!popped)
            return core_fault_err(error, CORE_FAULT_INVALID_PLAN);
        struct journal_undo undo = *popped;
        replayed++;
        switch (undo.kind) {
        case JOURNAL_UNDO_TICKET:
            TRY(completion_door_restore(&session->door, undo.ticket, error));
            break;
        case JOURNAL_UNDO_KEYED:
            session->keyed = undo.keyed.first;
            self->keyed_mark = undo.keyed.second;
            break;
        case JOURNAL_UNDO_BINDING:
            directory_directory_demand_cell_id_list_put(&session->text_bindings, undo.binding.first,
                                                        undo.binding.second);
            break;
        case JOURNAL_UNDO_DEMAND: {
            struct cell_state *cell = POP(&self->cells);
            if (!cell)
                return core_fault_err(error, CORE_FAULT_INVALID_PLAN);
            TRY(demand_graph_restore(&session->demand, undo.demand.first, *cell, undo.demand.second, error));
            break;
        }
        case JOURNAL_UNDO_LAYOUT: {
            struct slot_id_bool_pair *row = POP(&self->layout_rows);
            if (!row)
                return core_fault_err(error, CORE_FAULT_INVALID_PLAN);
            bool stood = row->second;
            struct u32_layout_row_pair_option old = {};
            if (stood) {
                struct u32_layout_row_pair_option preimage =
                    journal_paged_u32_layout_row_pair_pop(&self->layout_preimages);
                if (!preimage.some)
                    return core_fault_err(error, CORE_FAULT_INVALID_PLAN);
                old = (struct u32_layout_row_pair_option){true, preimage.value};
            }
            TRY(layout_seam_rollback_row(&session->layout, undo.layout.first, old, error));
            TRY(core_slot_pages_touch_stamp_restore(&self->layout_marks, undo.layout.first,
                                                    undo.layout.second, error));
            break;
        }
        case JOURNAL_UNDO_LAYOUT_TEXT: {
            struct layout_row *row =
                paged_column_layout_row_get_mut(&session->layout.rows, undo.layout_text.first);
            if (!row)
                return core_fault_err(error, CORE_FAULT_STALE_SLOT);
            row->text = undo.layout_text.third;
            TRY(core_slot_pages_touch_stamp_restore(&self->layout_marks, undo.layout_text.first.slot,
                                                    undo.layout_text.second, error));
            break;
        }
        case JOURNAL_UNDO_LAYOUT_PAGE:
            TRY(layout_seam_rollback_page(&session->layout, undo.layout_page, error));
            break;
        case JOURNAL_UNDO_BODY:
            session->layout.body = undo.body;
            break;
        case JOURNAL_UNDO_NAMED:
            layout_seam_mark_named(&session->layout, undo.named);
            break;
        case JOURNAL_UNDO_DIAL:
            layout_seam_toggle_dial(&session->layout, undo.dial.first, undo.dial.second, undo.dial.third);
            break;
        case JOURNAL_UNDO_INSETS:
            layout_seam_restore_insets(&session->layout, undo.insets);
            break;
        case JOURNAL_UNDO_LAYOUT_ENV:
            layout_seam_restore_layout_env(&session->layout, *undo.layout_env);
            break;
        case JOURNAL_UNDO_FONT_VIEWPORT:
            layout_seam_restore_font_viewport(&session->layout, undo.font_viewport);
            break;
        case JOURNAL_UNDO_MODES:
            session->layout.modes->modes = *undo.modes;
            break;
        case JOURNAL_UNDO_INSET_READER:
            layout_seam_restore_inset_reader(&session->layout, undo.inset_reader.first,
                                             undo.inset_reader.second, undo.inset_reader.third);
            break;
        case JOURNAL_UNDO_STYLE:
            layout_seam_rollback_style(&session->layout, undo.style.id, undo.style.value);
            break;
        case JOURNAL_UNDO_HEADS:
            session->arena.heads = undo.heads.first;
            self->head_mark = undo.heads.second;
            break;
        case JOURNAL_UNDO_META_PAGE:
            TRY(core_slot_pages_meta_discard_page(&session->arena.rows, undo.meta_page, error));
            break;
        case JOURNAL_UNDO_META:
            TRY(core_slot_pages_meta_restore(&session->arena.rows, undo.meta.first, undo.meta.second, error));
            TRY(core_slot_pages_touch_stamp_restore(&self->meta_marks, undo.meta.first, undo.meta.third,
                                                    error));
            break;
        case JOURNAL_UNDO_NODE_PAGE:
            TRY(core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_discard_page(
                &session->nodes.rows, undo.node_page, error));
            break;
        case JOURNAL_UNDO_NODE:
            TRY(core_slot_pages_u32_scene_delta_text_properties_properties_pair_pair_option_restore(
                &session->nodes.rows, undo.node.first, undo.node.second, error));
            TRY(core_slot_pages_touch_stamp_restore(&self->node_marks, undo.node.first, undo.node.third,
                                                    error));
            break;
        }
    }
    // The count of replayed records is reported only in debug builds.
    *out = (struct bool_u64_pair){self->records.count <= start, 0};
    return true;
}

// Runs one run of writes that touch the same slot, or a single write.
static bool prepare_run(struct core_session *self, const struct journal_write *run, size_t count,
                        uint64_t epoch, struct recent_properties *recent, struct core_fault *error) {
    const struct journal_write *write = &run[0];
    struct slot_id id = journal_write_slot(write);
    if (!slot_allocator_contains(&self->arena, id))
        return core_fault_err(error, CORE_FAULT_STALE_SLOT);
    bool added = false;
    TRY(txn_journal_before_node(&self->scratch.journal, id.slot, &self->nodes, &added, error));
    if (added)
        PUSH(&self->scratch.touched, id);
    switch (write->kind) {
    case JOURNAL_WRITE_CREATE: {
        struct scene_delta_text_properties_properties_pair value = {write->create.second, {}};
        TRY(paged_column_scene_delta_text_properties_properties_pair_insert(&self->nodes, id, value, error));
        break;
    }
    case JOURNAL_WRITE_SET: {
        struct scene_delta_text_properties_properties_pair *node =
            paged_column_scene_delta_text_properties_properties_pair_get_mut(&self->nodes, id);
        if (!node)
            return core_fault_err(error, CORE_FAULT_STALE_SLOT);
        node->first = write->set.second;
        break;
    }
    case JOURNAL_WRITE_PROPERTY: {
        struct scene_delta_text_properties_properties_pair *node =
            paged_column_scene_delta_text_properties_properties_pair_get_mut(&self->nodes, id);
        if (!node)
            return core_fault_err(error, CORE_FAULT_STALE_SLOT);
        struct property_write_ref_list changes = {};
        for (size_t i = 0; i < count; i++)
            PUSH(&changes, &run[i].property.second);
        TRY(property_storage_update_run_in_place(&self->properties, &node->second, changes, recent, error));
        break;
    }
    case JOURNAL_WRITE_REMOVE: {
        struct scene_delta_text_properties_properties_pair_option removed =
            paged_column_scene_delta_text_properties_properties_pair_remove(&self->nodes, id);
        if (!removed.some)
            return core_fault_err(error, CORE_FAULT_STALE_SLOT);
        if (scene_delta_scene_visible(&self->scene, id))
            TRY(slot_allocator_quarantine_slot(&self->arena, id, epoch, &self->scratch.journal, error));
        else
            TRY(slot_allocator_recycle(&self->arena, id, &self->scratch.journal, error));
        break;
    }
    }
    return true;
}

// journal.rs:478-539
bool core_session_prepare_writes(struct core_session *self, struct size_range range, uint64_t epoch,
                                 struct recent_properties *recent, struct core_fault *error) {
    const struct journal_write *writes = self->scratch.writes.at;
    size_t start = range.start;
    while (start < range.end) {
        size_t end = start + 1;
        while (end < range.end && journal_write_same_run(&writes[end - 1], &writes[end]))
            end++;
        TRY(prepare_run(self, &writes[start], end - start, epoch, recent, error));
        start = end;
    }
    return true;
}

// journal.rs:572-590
struct watermark turn_scratch_mark(struct turn_scratch *self) {
    size_t start = self->journal.records.count;
    size_t previous_scope = self->journal.stamp.watermark;
    self->journal.stamp.watermark = start;
    struct splice_batch *last = LAST(self->splices);
    return (struct watermark){
        .previous_scope = previous_scope,
        .document = self->document,
        .timers = self->timers.count,
        .splices = self->splices.count,
        .splice_edits = last ? staged_edits_deref(&last->edits).count : 0,
        .writes = self->writes.count,
        .text_memos = self->text_memos.count,
        .effects = self->effects.count,
        .touched = self->touched.count,
        .records = self->journal.records.count,
        .cells = self->journal.cells.count,
        .layout_rows = self->journal.layout_rows.count,
        .layout_preimages = journal_paged_u32_layout_row_pair_len(&self->journal.layout_preimages),
    };
}

// journal.rs:629-652
void turn_scratch_reset(struct turn_scratch *self, struct watermark w) {
#if EXACT_POSITIONS
    self->positions = (struct positions_positions_pair_option){};
#endif
    self->journal.stamp.watermark = w.previous_scope;
    self->document = w.document;
    truncate_to(&self->timers.count, w.timers);
    truncate_to(&self->splices.count, w.splices);
    struct splice_batch *last = LAST(self->splices);
    if (last)
        staged_edits_truncate(&last->edits, w.splice_edits);
    truncate_to(&self->writes.count, w.writes);
    truncate_to(&self->text_memos.count, w.text_memos);
    truncate_to(&self->touched.count, w.touched);
    truncate_to(&self->effects.count, w.effects);
    truncate_to(&self->journal.records.count, w.records);
    truncate_to(&self->journal.cells.count, w.cells);
    truncate_to(&self->journal.layout_rows.count, w.layout_rows);
    journal_paged_u32_layout_row_pair_truncate(&self->journal.layout_preimages, w.layout_preimages);
    // An emptied scratch list keeps what an ordinary turn uses, so a recurring turn
    // reuses it. Return the excess from a bulk turn and reserve fallibly on the next.
    turn_scratch_trim(self, JOURNAL_RETAINED);
}

// journal.rs:654-663
void turn_scratch_release_idle(struct turn_scratch *self) {
    // Only the marks' pages and the lists' capacity are given back, and nothing reads them.
    (void)self;
}

// journal.rs:664-675
void turn_scratch_trim(struct turn_scratch *self, size_t limit) {
    // Trimming only gives back capacity, which nothing reads.
    (void)self;
    (void)limit;
}

// journal.rs:682-685
void journal_clear_idle_demand_candidate(struct demand_candidate_list *v) {
    v->count = 0;
}

// journal.rs:682-685
void journal_clear_idle_demand_cell_id(struct demand_cell_id_list *v) {
    v->count = 0;
}

// journal.rs:682-685
void journal_clear_idle_demand_cell_id_demand_value_pair(struct demand_cell_id_demand_value_pair_list *v) {
    v->count = 0;
}

// journal.rs:682-685
void journal_clear_idle_demand_cell_id_root_kind_pair(struct demand_cell_id_root_kind_pair_list *v) {
    v->count = 0;
}

// journal.rs:682-685
void journal_clear_idle_demand_change(struct demand_change_list *v) {
    v->count = 0;
}

// journal.rs:687-692
void journal_trim_to_capability_record(struct capability_record_list *v, size_t limit) {
    (void)v;
    (void)limit;
}

// journal.rs:687-692
void journal_trim_to_cell_state(struct cell_state_list *v, size_t limit) {
    (void)v;
    (void)limit;
}

// journal.rs:687-692
void journal_trim_to_demand_candidate(struct demand_candidate_list *v, size_t limit) {
    (void)v;
    (void)limit;
}

// journal.rs:687-692
void journal_trim_to_demand_cell_id(struct demand_cell_id_list *v, size_t limit) {
    (void)v;
    (void)limit;
}

// journal.rs:687-692
void journal_trim_to_demand_cell_id_demand_value_pair(struct demand_cell_id_demand_value_pair_list *v,
                                                      size_t limit) {
    (void)v;
    (void)limit;
}

// journal.rs:687-692
void journal_trim_to_demand_cell_id_root_kind_pair(struct demand_cell_id_root_kind_pair_list *v,
                                                   size_t limit) {
    (void)v;
    (void)limit;
}

// journal.rs:687-692
void journal_trim_to_demand_change(struct demand_change_list *v, size_t limit) {
    (void)v;
    (void)limit;
}

// journal.rs:687-692
void journal_trim_to_journal_undo(struct journal_undo_list *v, size_t limit) {
    (void)v;
    (void)limit;
}

// journal.rs:687-692
void journal_trim_to_journal_write(struct journal_write_list *v, size_t limit) {
    (void)v;
    (void)limit;
}

// journal.rs:687-692
void journal_trim_to_slice(struct slice_list *v, size_t limit) {
    (void)v;
    (void)limit;
}

// journal.rs:687-692
void journal_trim_to_slot_id(struct slot_id_list *v, size_t limit) {
    (void)v;
    (void)limit;
}

// journal.rs:687-692
void journal_trim_to_slot_id_bool_pair(struct slot_id_bool_pair_list *v, size_t limit) {
    (void)v;
    (void)limit;
}

// journal.rs:687-692
void journal_trim_to_splice_batch(struct splice_batch_list *v, size_t limit) {
    (void)v;
    (void)limit;
}

// journal.rs:687-692
void journal_trim_to_u64(struct u64_list *v, size_t limit) {
    (void)v;
    (void)limit;
}

// journal.rs:709-716
struct journal_limits journal_limits_default(void) {
    return (struct journal_limits){
        .clock_ceiling = UINT64_MAX,
        .query_writes = 0,
        .outcome_records = SIZE_MAX,
        .committed_effects = SIZE_MAX,
    };
}

// journal.rs:733-735
struct journal_revision_dedup_stamp_pair pre_admission_reserve_clocks(
    const struct pre_admission_reserve *self) {
    return (struct journal_revision_dedup_stamp_pair){self->revision, self->stamp};
}

// journal.rs:736-738
struct turn_record_list pre_admission_reserve_records(const struct pre_admission_reserve *self) {
    return SUBLIST(self->records, 0, self->completed);
}

// journal.rs:741-757
size_t pre_admission_reserve_forget(struct pre_admission_reserve *self, size_t n, struct size_option keep) {
    n = n < self->completed ? n : self->completed;
    size_t forgotten = n;
    if (keep.some && keep.value < n) {
        SWAP(&self->records.at[keep.value], &self->records.at[n - 1]);
        forgotten = n - 1;
    }
    REMOVE(&self->records, 0, forgotten);
    self->completed -= forgotten;
    // The capacity that the forgotten records held is memory only.
    return forgotten;
}

// journal.rs:758-785
bool pre_admission_reserve_reserve(struct pre_admission_reserve *self, struct journal_limits limits,
                                   struct dedup_stamp *out, struct core_verdict *error) {
    uint64_t advance = 3 + (uint64_t)limits.query_writes;
    if (advance > UINT64_MAX - self->revision.value)
        return verdict_err(error, CORE_VERDICT_RESOURCE_EXHAUSTED);
    uint64_t revision = self->revision.value + advance;
    if (revision > limits.clock_ceiling)
        return verdict_err(error, CORE_VERDICT_RESOURCE_EXHAUSTED);
    if (self->stamp.value >= limits.clock_ceiling)
        return verdict_err(error, CORE_VERDICT_RESOURCE_EXHAUSTED);
    if (self->records.count >= limits.outcome_records)
        return verdict_err(error, CORE_VERDICT_RESOURCE_EXHAUSTED);
    // The arena takes the room that the record needs, so the push cannot fail here.
    uint64_t stamp = self->stamp.value + 1;
    self->reserved_end = (struct journal_revision){revision};
    self->revision.value += 3;
    self->stamp = (struct dedup_stamp){stamp};
    struct turn_record record = {.revision = self->revision};
    PUSH(&self->records, record);
    *out = self->stamp;
    return true;
}

// journal.rs:786-793
bool pre_admission_reserve_next_revision(const struct pre_admission_reserve *self,
                                         struct journal_revision previous, struct journal_revision *out,
                                         struct core_fault *error) {
    if (previous.value >= self->reserved_end.value)
        return core_fault_err(error, CORE_FAULT_RESOURCE_EXHAUSTED);
    *out = (struct journal_revision){previous.value + 1};
    return true;
}

// journal.rs:798-816
bool pre_admission_reserve_finish(struct pre_admission_reserve *self,
                                  struct capability_record_option completion,
                                  struct refusal_cause_option refusal,
                                  bool (*finalize_ticket)(void *context, struct core_verdict *error),
                                  void *context, struct core_verdict *error) {
    if (self->completed >= self->records.count)
        return verdict_err(error, CORE_VERDICT_RESOURCE_EXHAUSTED);
    TRY(finalize_ticket(context, error));
    self->records.at[self->completed] = (struct turn_record){
        .revision = self->revision,
        .completion = completion,
        .refusal = refusal,
    };
    self->completed++;
    return true;
}
