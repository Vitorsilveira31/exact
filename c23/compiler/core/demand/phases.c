// engine/core/src/demand/phases.rs
#include "../core.h"

static struct size_option phases_scoped_port(enum root_kind kind);
static uint32_t core_session_root_count(struct core_session *self, struct demand_cell_id id,
                                        enum root_kind kind);
static bool core_session_merge_source(struct core_session *self, struct demand_cell_id id,
                                      struct demand_value value, struct core_fault *error);

// Reports a refusal of `kind` in `error`, and returns false.
static bool phases_refuse(struct core_fault *error, enum core_fault_kind kind) {
    *error = (struct core_fault){.kind = kind};
    return false;
}

// phases.rs:5-11
static struct size_option phases_scoped_port(enum root_kind kind) {
    switch (kind) {
    case ROOT_KIND_ACTION:
        return (struct size_option){true, 0};
    case ROOT_KIND_INTO_VIEW:
        return (struct size_option){true, 1};
    default:
        return (struct size_option){};
    }
}

// Reserve the scalar cells a stateful plan will define before its first turn.
// phases.rs:15-18
bool core_session_reserve_cells(struct core_session *self, size_t count, struct core_fault *error) {
    (void)error;
    struct demand_cell_list *cells = &self->demand.cells;
    if (cells->count + count > cells->room)
        list_grow((void **)&cells->at, &cells->room, cells->count, (uint32_t)count, sizeof *cells->at);
    return true;
}

// phases.rs:20-29
bool core_session_source(struct core_session *self, struct demand_value value, struct demand_cell_id *out,
                         struct core_fault *error) {
    struct core_demand_sample sample = {value, core_session_clocks(self).first};
    return demand_graph_define(&self->demand, (struct demand_expr_option){},
                               (struct core_demand_sample_option){true, sample}, (struct slot_id_option){},
                               out, error);
}

// phases.rs:30-32
bool core_session_derive(struct core_session *self, struct demand_expr expr, struct demand_cell_id *out,
                         struct core_fault *error) {
    return demand_graph_define(&self->demand, (struct demand_expr_option){true, expr},
                               (struct core_demand_sample_option){}, (struct slot_id_option){}, out, error);
}

// A removed node ends the mounted bindings that write it and leaves the index, in the removing turn and
// journaled with it, so no subscription outlives its node and the index holds live nodes only
// (`1190/binding-lifetime`).
// phases.rs:75-106
bool core_session_end_bindings(struct core_session *self, struct slot_id node, struct core_fault *error) {
    struct demand_cell_id_list_option found =
        directory_directory_demand_cell_id_list_get(&self->text_bindings, slot_id_bits(node));
    if (!found.some)
        return true;
    struct demand_cell_id_list entry = demand_cell_id_list_clone(found.value);
    EACH (id, entry) {
        const struct demand_cell *cell = nullptr;
        TRY(demand_graph_get(&self->demand, *id, &cell, error));
        uint32_t roots = cell->state.roots.at[ROOT_KIND_MOUNTED_BINDING];
        for (uint32_t k = 0; k < roots; k++) {
            TRY(demand_push_demand_cell_id(&self->evaluation.released, *id, error));
            TRY(demand_graph_root(&self->demand, *id, ROOT_KIND_MOUNTED_BINDING, false,
                                  &self->scratch.journal, error));
        }
    }
    TRY(txn_journal_binding_removed(&self->scratch.journal, slot_id_bits(node), entry, error));
    directory_directory_demand_cell_id_list_remove(&self->text_bindings, slot_id_bits(node));
    return true;
}

// Whether `id` is a binding of a live node whose removal no turn has staged.
// phases.rs:108-115
bool core_session_bound(const struct core_session *self, struct demand_cell_id id, struct slot_id node) {
    if (!slot_allocator_contains(&self->arena, node))
        return false;
    struct demand_cell_id_list_option entry =
        directory_directory_demand_cell_id_list_get(&self->text_bindings, slot_id_bits(node));
    if (!entry.some)
        return false;
    EACH (item, entry.value)
        if (demand_cell_id_equal(*item, id))
            return true;
    return false;
}

// phases.rs:146-157
static uint32_t core_session_root_count(struct core_session *self, struct demand_cell_id id,
                                        enum root_kind kind) {
    const struct demand_cell *cell = nullptr;
    struct core_fault ignored = {};
    if (!demand_graph_get(&self->demand, id, &cell, &ignored))
        return 0;
    struct size_option port = phases_scoped_port(kind);
    if (port.some) {
        if (!cell->candidate.some || !dedup_stamp_equal(cell->candidate.value.first, self->evaluation.stamp))
            return 0;
        return self->evaluation.candidates.at[cell->candidate.value.second].scoped.at[port.value];
    }
    return cell->state.roots.at[kind];
}

// phases.rs:170-181
bool core_session_attach(struct core_session *self, struct demand_cell_id id, enum root_kind kind,
                         struct core_fault *error) {
    struct size_option port = phases_scoped_port(kind);
    if (port.some) {
        size_t i = 0;
        TRY(demand_turn_index(&self->evaluation, &self->demand, id, &i, error));
        uint32_t *count = &self->evaluation.candidates.at[i].scoped.at[port.value];
        if (*count == UINT32_MAX)
            return phases_refuse(error, CORE_FAULT_INTEGER_OVERFLOW);
        TRY(demand_push_demand_cell_id_root_kind_pair(
            &self->evaluation.scoped, (struct demand_cell_id_root_kind_pair){id, kind}, error));
        *count += 1;
        return true;
    }
    TRY(demand_push_demand_cell_id(&self->evaluation.new_roots, id, error));
    return demand_graph_root(&self->demand, id, kind, true, &self->scratch.journal, error);
}

// phases.rs:182-184
size_t core_session_scope_mark(const struct core_session *self) {
    return self->evaluation.scoped.count;
}

// phases.rs:185-208
bool core_session_end_scope(struct core_session *self, size_t start, struct core_fault *error) {
    if (start > core_session_scope_mark(self))
        return phases_refuse(error, CORE_FAULT_INVALID_PHASE);
    // `drain(start..)` removes the tail even when an entry fails, so the tail leaves the list first.
    struct demand_cell_id_root_kind_pair_list *scoped = &self->evaluation.scoped;
    uint32_t end = scoped->count;
    scoped->count = (uint32_t)start;
    for (uint32_t k = (uint32_t)start; k < end; k++) {
        struct demand_cell_id_root_kind_pair entry = scoped->at[k];
        const struct demand_cell *cell = nullptr;
        TRY(demand_graph_get(&self->demand, entry.first, &cell, error));
        if (!cell->candidate.some || !dedup_stamp_equal(cell->candidate.value.first, self->evaluation.stamp))
            return phases_refuse(error, CORE_FAULT_INVALID_PLAN);
        size_t i = cell->candidate.value.second;
        if (i >= self->evaluation.candidates.count)
            return phases_refuse(error, CORE_FAULT_INVALID_PLAN);
        struct demand_candidate *candidate = &self->evaluation.candidates.at[i];
        struct size_option port = phases_scoped_port(entry.second);
        if (!port.some)
            return phases_refuse(error, CORE_FAULT_INVALID_PHASE);
        if (port.value >= 2)
            return phases_refuse(error, CORE_FAULT_INVALID_PLAN);
        uint32_t *count = &candidate->scoped.at[port.value];
        if (*count == 0)
            return phases_refuse(error, CORE_FAULT_INVALID_PLAN);
        *count -= 1;
    }
    return true;
}

// phases.rs:209-227
bool core_session_root_read(struct core_session *self, struct demand_cell_id id, enum root_kind kind,
                            struct demand_value *out, struct core_fault *error) {
    TRY(core_session_attach(self, id, kind, error));
    struct core_demand_sample sample = {};
    TRY(demand_turn_pull(&self->evaluation, &self->demand, id, 0, &sample, error));
    *out = sample.value;
    return true;
}

// phases.rs:229-240
bool core_session_check_write(const struct core_session *self, struct demand_cell_id id,
                              struct demand_value value, struct demand_value *out, struct core_fault *error) {
    const struct demand_cell *cell = nullptr;
    TRY(demand_graph_get(&self->demand, id, &cell, error));
    if (!cell->state.source.some)
        return phases_refuse(error, CORE_FAULT_TYPE_MISMATCH);
    struct demand_value old = cell->state.source.value;
    if (old.kind != value.kind)
        return phases_refuse(error, CORE_FAULT_TYPE_MISMATCH);
    *out = old;
    return true;
}

// phases.rs:241-252
static bool core_session_merge_source(struct core_session *self, struct demand_cell_id id,
                                      struct demand_value value, struct core_fault *error) {
    struct demand_value old = {};
    TRY(core_session_check_write(self, id, value, &old, error));
    if (demand_value_equal(old, value))
        return true;
    struct demand_cell *cell = &self->demand.cells.at[id.value];
    if (!dedup_stamp_equal(cell->source_mark, self->evaluation.stamp)) {
        TRY(demand_push_demand_cell_id(&self->evaluation.sources, id, error));
        cell->source_mark = self->evaluation.stamp;
    }
    struct cell_state *state = nullptr;
    TRY(demand_graph_edit(&self->demand, id, &self->scratch.journal, &state, error));
    state->source = (struct demand_value_option){true, value};
    return true;
}

// phases.rs:254-268
bool core_session_merge_overlay(struct core_session *self, struct core_fault *error) {
    struct journal_revision next = {};
    TRY(pre_admission_reserve_next_revision(&self->protocol, self->evaluation.revision, &next, error));
    TRY(core_session_end_scope(self, 0, error));
    uint32_t count = self->evaluation.overlay.value.count;
    for (uint32_t index = 0; index < count; index++) {
        struct demand_cell_id_demand_value_pair pair = self->evaluation.overlay.value.at[index];
        if (!core_session_merge_source(self, pair.first, pair.second, error)) {
            REMOVE(&self->evaluation.overlay.value, 0, index);
            return false;
        }
    }
    self->evaluation.overlay.value.count = 0;
    self->evaluation.phase = TURN_PHASE_INTO_VIEW;
    self->evaluation.revision = next;
    return true;
}

// phases.rs:270-339
bool core_session_settle_demand(struct core_session *self, struct core_fault *error) {
    if (self->evaluation.phase == TURN_PHASE_ACTION_SNAPSHOT)
        TRY(core_session_merge_overlay(self, error));
    struct journal_revision next = {};
    TRY(pre_admission_reserve_next_revision(&self->protocol, self->evaluation.revision, &next, error));
    self->evaluation.revision = next;
    self->evaluation.phase = TURN_PHASE_FINAL_SETTLE;

    uint32_t source_count = self->evaluation.sources.count;
    for (uint32_t i = 0; i < source_count; i++) {
        struct demand_cell_id id = self->evaluation.sources.at[i];
        const struct cell_state *state = &self->demand.cells.at[id.value].state;
        if (!state->committed.some)
            return phases_refuse(error, CORE_FAULT_INVALID_PLAN);
        struct core_demand_sample old = state->committed.value.sample;
        if (!state->source.some)
            return phases_refuse(error, CORE_FAULT_INVALID_PLAN);
        if (!demand_value_equal(state->source.value, old.value))
            TRY(demand_turn_readers(&self->evaluation, &self->demand, id, error));
    }

    uint32_t new_root_count = self->evaluation.new_roots.count;
    for (uint32_t i = 0; i < new_root_count; i++) {
        struct demand_cell_id id = self->evaluation.new_roots.at[i];
        if (cell_state_rooted(&self->demand.cells.at[id.value].state))
            TRY(demand_turn_mark(&self->evaluation, &self->demand, id, error));
    }

    struct demand_cell_id *popped = nullptr;
    while ((popped = POP(&self->evaluation.frontier))) {
        struct demand_cell_id id = *popped;
        bool live = false;
        TRY(demand_turn_live(&self->evaluation, &self->demand, id, &live, error));
        if (!live)
            continue;
        struct memo_option old = self->demand.cells.at[id.value].state.committed;
        struct core_demand_sample sample = {};
        TRY(demand_turn_pull(&self->evaluation, &self->demand, id, 0, &sample, error));
        if (old.some && demand_value_equal(old.value.sample.value, sample.value))
            continue;
        TRY(demand_turn_readers(&self->evaluation, &self->demand, id, error));
    }

    uint32_t settled_count = self->evaluation.sources.count;
    for (uint32_t i = 0; i < settled_count; i++) {
        struct demand_cell_id id = self->evaluation.sources.at[i];
        struct core_demand_sample sample = {};
        TRY(demand_turn_pull(&self->evaluation, &self->demand, id, 0, &sample, error));
        TRY(core_session_notify(self, id, sample, error));
        struct cell_state *state = nullptr;
        TRY(demand_graph_edit(&self->demand, id, &self->scratch.journal, &state, error));
        state->committed = (struct memo_option){true, {.sample = sample}};
    }

    for (uint32_t i = 0; i < self->evaluation.candidates.count; i++) {
        struct demand_candidate *c = &self->evaluation.candidates.at[i];
        if (!journal_revision_equal(c->verified, self->evaluation.revision))
            continue;
        if (!c->memo.some)
            return phases_refuse(error, CORE_FAULT_INVALID_PLAN);
        TRY(core_session_notify(self, c->id, c->memo.value.sample, error));
    }
    return demand_turn_reconcile(&self->evaluation, &self->demand, &self->scratch.journal, error);
}

// The text a demand value shows in a mounted binding.
static struct slice phases_value_text(struct demand_value value) {
    if (value.kind == DEMAND_VALUE_INT)
        return format("{}", value.int_);
    return value.bool_ ? TEXT("true") : TEXT("false");
}

// phases.rs:341-393
bool core_session_notify(struct core_session *self, struct demand_cell_id id,
                         struct core_demand_sample sample, struct core_fault *error) {
    const struct demand_cell *cell = nullptr;
    TRY(demand_graph_get(&self->demand, id, &cell, error));
    bool changed = !cell->state.committed.some
                   || !demand_value_equal(cell->state.committed.value.sample.value, sample.value);
    if (changed) {
        static const enum root_kind KINDS[] = {ROOT_KIND_SETTLEMENT, ROOT_KIND_LAYOUT_CONSTRAINT,
                                               ROOT_KIND_MOUNTED_BINDING};
        for (size_t k = 0; k < sizeof KINDS / sizeof KINDS[0]; k++) {
            uint32_t count = cell->state.roots.at[KINDS[k]];
            if (count != 0)
                TRY(demand_push_demand_change(&self->evaluation.changes,
                                              (struct demand_change){id, KINDS[k], count, sample}, error));
        }
    }
    bool bind = cell->state.roots.at[ROOT_KIND_MOUNTED_BINDING] != 0
                && (changed || dedup_stamp_equal(cell->mount_mark, self->evaluation.stamp));
    if (cell->output.some && bind) {
        struct slot_id node = cell->output.value;
        struct scene_delta_text text = {};
        TRY(core_session_text(self, phases_value_text(sample.value), &text, error));
        TRY(core_session_stage(self, (struct journal_write){.kind = JOURNAL_WRITE_SET, .set = {node, text}},
                               error));
    }
    return true;
}

// phases.rs:395-406
void core_session_commit_demand(struct core_session *self) {
    for (uint32_t i = 0; i < self->evaluation.candidates.count; i++) {
        struct demand_candidate *c = &self->evaluation.candidates.at[i];
        if (!journal_revision_equal(c->verified, self->evaluation.revision))
            continue;
        struct demand_cell *cell = &self->demand.cells.at[c->id.value];
        if (!cell_state_unused(&cell->state))
            cell->state.committed = c->memo;
    }
    SWAP(&self->demand.changes, &self->evaluation.changes);
}

struct read_cell_request {
    struct demand_cell_id id;
};

static bool read_cell_action(void *context, struct core_session *s, struct demand_value *out,
                             struct core_fault *error) {
    const struct read_cell_request *request = context;
    return core_session_root_read(s, request->id, ROOT_KIND_ACTION, out, error);
}

// phases.rs:416-418
bool core_turn_read_cell(struct core_turn *self, struct demand_cell_id id, struct demand_value *out,
                         struct core_fault *error) {
    struct read_cell_request request = {id};
    return core_turn_stage_demand_value(self, read_cell_action, &request, out, error);
}

struct write_cell_request {
    struct demand_cell_id id;
    struct demand_value value;
};

static bool write_cell_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct write_cell_request *request = context;
    struct demand_value old = {};
    TRY(core_session_check_write(s, request->id, request->value, &old, error));
    return demand_push_demand_cell_id_demand_value_pair(
        &s->evaluation.overlay.value, (struct demand_cell_id_demand_value_pair){request->id, request->value},
        error);
}

// phases.rs:419-424
bool core_turn_write_cell(struct core_turn *self, struct demand_cell_id id, struct demand_value value,
                          struct core_fault *error) {
    struct write_cell_request request = {id, value};
    return core_turn_stage_unit(self, write_cell_stage, &request, error);
}

struct retain_request {
    struct demand_cell_id id;
    enum root_kind kind;
};

static bool retain_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct retain_request *request = context;
    if (request->kind != ROOT_KIND_SETTLEMENT && request->kind != ROOT_KIND_MOUNTED_BINDING
        && request->kind != ROOT_KIND_LAYOUT_CONSTRAINT)
        return phases_refuse(error, CORE_FAULT_INVALID_PLAN);
    const struct demand_cell *cell = nullptr;
    TRY(demand_graph_get(&s->demand, request->id, &cell, error));
    struct slot_id_option output = cell->output;
    // A binding whose node is gone, or whose removal this turn staged, has nothing to write.
    if (request->kind == ROOT_KIND_MOUNTED_BINDING && output.some
        && !core_session_bound(s, request->id, output.value))
        return phases_refuse(error, CORE_FAULT_STALE_SLOT);
    if (request->kind == ROOT_KIND_MOUNTED_BINDING
        && core_session_root_count(s, request->id, request->kind) == 0) {
        TRY(demand_graph_get(&s->demand, request->id, &cell, error));
        s->demand.cells.at[request->id.value].mount_mark = s->evaluation.stamp;
    }
    return core_session_attach(s, request->id, request->kind, error);
}

// phases.rs:425-452
bool core_turn_retain(struct core_turn *self, struct demand_cell_id id, enum root_kind kind,
                      struct core_fault *error) {
    struct retain_request request = {id, kind};
    return core_turn_stage_unit(self, retain_stage, &request, error);
}
