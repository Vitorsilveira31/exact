// engine/core/src/lib.rs
#include "../core-plan/core-plan.h"

enum : size_t { REMOVED_TEXT = 18446744073709551615ull };

static struct scene_delta_text_ref_option core_session_inspect_text_write(const struct core_session *self,
                                                                          const struct journal_write *write,
                                                                          struct slot_id id);

// lib.rs:199-228
struct core_session core_session_unlinked(uint64_t session_id) {
    return (struct core_session){
        .keyed = keyed_collections_new(session_id),
        .layout = layout_seam_default(),
        .door = completion_door_new(session_id),
        .arena = slot_allocator_default(),
        .nodes = paged_column_scene_delta_text_properties_properties_pair_default(),
        .scene = scene_delta_scene_default(),
        .scratch = turn_scratch_default(),
        .staged_text = paged_column_size_default(),
        .limits = journal_limits_default(),
        .text_bindings = directory_directory_demand_cell_id_list_default(),
    };
}

// lib.rs:325-337
bool core_session_acknowledge(struct core_session *self, uint64_t epoch, struct core_fault *error) {
    TRY(scene_delta_scene_ack(&self->scene, epoch, error));
    slot_allocator_advance_ack(&self->arena, epoch);
    struct layout_driver *driver = self->layout_links.driver;
    if (driver)
        driver->settle(driver->self);
    return true;
}

// lib.rs:380-463, the start of run_open: the turn that the action sees.
static struct watermark run_open_begin(struct core_session *self, struct core_turn *turn,
                                       struct dedup_stamp stamp) {
    layout_links_poll_retired(&self->layout_links);
    txn_journal_begin(&self->scratch.journal, stamp);
    struct watermark mark = turn_scratch_mark(&self->scratch);
    layout_seam_begin(&self->layout, self->layout_links.driver);
    *turn = (struct core_turn){.session = self};
    return mark;
}

// lib.rs:402-409, the steps that the action's success needs before it commits.
static bool run_open_prepare(struct core_session *self, struct capability_record_option cap,
                             struct watermark mark, uint64_t epoch, struct reader_projection *reader,
                             struct scene_delta_pending *pending, bool *changed, struct core_fault *error) {
    TRY(core_session_settle_demand(self, error));
    TRY(core_session_flush_layout(self, error));
    TRY(core_session_prepare(self, mark, epoch, reader, pending, changed, error));
    struct core_verdict verdict = {};
    if (!core_session_finish(self, cap, (struct refusal_cause_option){}, &verdict)) {
        if (verdict.kind == CORE_VERDICT_DOOR)
            *error = (struct core_fault){.kind = CORE_FAULT_STALE_SCOPE};
        else
            *error = (struct core_fault){.kind = CORE_FAULT_RESOURCE_EXHAUSTED};
        return false;
    }
    return true;
}

// lib.rs:439-440, the handle of the box that a refused layout leaves for the host.
static void run_open_refuse_box(struct core_session *self) {
    struct slot_id_core_fault_slice_triple_option refused = {};
    struct layout_driver *driver = core_session_layout_driver(self);
    if (driver)
        refused = driver->refused(driver->self);
    if (!refused.some) {
        self->refused_box = nullptr;
        return;
    }
    struct keyed_row_option row = {};
    const struct keyed_row *found = core_session_repeated_row(self, refused.value.first);
    if (found)
        row = (struct keyed_row_option){true, keyed_row_clone(found)};
    self->refused_box =
        BOX((struct slot_id_core_fault_slice_triple_keyed_row_option_pair_x1){.at = {{refused.value, row}}});
}

// lib.rs:387-463, the end of run_open once the action has returned `ok`, with its `fault`.
// A turn that leaves every node and child order as it was keeps its head and its delta, so
// a base a host holds stays valid (`1190/quiet-head`).
static bool run_open_end(struct core_session *self, struct capability_record_option cap,
                         const struct core_turn *turn, struct watermark mark, uint64_t epoch, bool ok,
                         struct core_fault fault, struct core_verdict *error) {
    if (turn->fault.some) {
        ok = false;
        fault = turn->fault.value;
    }
    struct reader_projection reader = reader_projection_clone(&self->scene.reader);
    struct scene_delta_pending pending = scene_delta_pending_clone(&self->scene.pending);
    bool changed = false;
    if (ok)
        ok = run_open_prepare(self, cap, mark, epoch, &reader, &pending, &changed, &fault);
    if (ok) {
        layout_seam_commit(&self->layout, self->layout_links.driver);
        core_session_commit_demand(self);
        if (changed) {
            reader.epoch = epoch;
            self->scene.reader = reader;
            self->scene.pending = pending;
        }
        EXTEND(&self->effects, SUBLIST(self->scratch.effects, mark.effects, self->scratch.effects.count));
        struct capability_record_list timers = TAKE(&self->scratch.timers);
        EXTEND(&self->timers, timers);
        demand_turn_clear(&self->evaluation);
        core_session_reset_writes(self, mark);
        self->settled_records = core_session_outcomes(self).count;
        return true;
    }
    run_open_refuse_box(self);
    struct txn_journal journal = REPLACE(&self->scratch.journal, txn_journal_default());
    uint64_t replayed = 0;
    struct core_fault replay_error = {};
    if (!txn_journal_replay(&journal, mark.records, self, &replayed, &replay_error))
        fault = replay_error;
    self->scratch.journal = journal;
    layout_seam_rollback(&self->layout, self->layout_links.driver);
    demand_turn_clear(&self->evaluation);
    core_session_reset_writes(self, mark);
    struct refusal_cause cause = {.kind = REFUSAL_CAUSE_FAULT, .fault = fault};
    if (!core_session_finish(self, cap, (struct refusal_cause_option){true, cause}, error))
        return false;
    *error = (struct core_verdict){.kind = CORE_VERDICT_REFUSED, .refused = cause};
    return false;
}

// lib.rs:380-463
bool core_session_run_open_any_box_live_times_box_pair(
    struct core_session *self, struct capability_record_option cap,
    bool (*action)(void *context, struct core_turn *, struct any_box_live_times_box_pair *out,
                   struct core_fault *error),
    void *context, struct dedup_stamp stamp, uint64_t epoch, struct any_box_live_times_box_pair *out,
    struct core_verdict *error) {
    struct core_turn turn = {};
    struct watermark mark = run_open_begin(self, &turn, stamp);
    struct core_fault fault = {};
    bool ok = action(context, &turn, out, &fault);
    return run_open_end(self, cap, &turn, mark, epoch, ok, fault, error);
}

// lib.rs:380-463
bool core_session_run_open_capability_record_option(struct core_session *self,
                                                    struct capability_record_option cap,
                                                    bool (*action)(void *context, struct core_turn *,
                                                                   struct capability_record_option *out,
                                                                   struct core_fault *error),
                                                    void *context, struct dedup_stamp stamp, uint64_t epoch,
                                                    struct capability_record_option *out,
                                                    struct core_verdict *error) {
    struct core_turn turn = {};
    struct watermark mark = run_open_begin(self, &turn, stamp);
    struct core_fault fault = {};
    bool ok = action(context, &turn, out, &fault);
    return run_open_end(self, cap, &turn, mark, epoch, ok, fault, error);
}

// lib.rs:380-463
bool core_session_run_open_feedback_change_window_feedback_slice_list_triple(
    struct core_session *self, struct capability_record_option cap,
    bool (*action)(void *context, struct core_turn *,
                   struct feedback_change_window_feedback_slice_list_triple *out, struct core_fault *error),
    void *context, struct dedup_stamp stamp, uint64_t epoch,
    struct feedback_change_window_feedback_slice_list_triple *out, struct core_verdict *error) {
    struct core_turn turn = {};
    struct watermark mark = run_open_begin(self, &turn, stamp);
    struct core_fault fault = {};
    bool ok = action(context, &turn, out, &fault);
    return run_open_end(self, cap, &turn, mark, epoch, ok, fault, error);
}

// lib.rs:380-463
bool core_session_run_open_live_times_bool_pair(struct core_session *self,
                                                struct capability_record_option cap,
                                                bool (*action)(void *context, struct core_turn *,
                                                               struct live_times_bool_pair *out,
                                                               struct core_fault *error),
                                                void *context, struct dedup_stamp stamp, uint64_t epoch,
                                                struct live_times_bool_pair *out,
                                                struct core_verdict *error) {
    struct core_turn turn = {};
    struct watermark mark = run_open_begin(self, &turn, stamp);
    struct core_fault fault = {};
    bool ok = action(context, &turn, out, &fault);
    return run_open_end(self, cap, &turn, mark, epoch, ok, fault, error);
}

// lib.rs:380-463
bool core_session_run_open_state_prepared_u32_list_pair(
    struct core_session *self, struct capability_record_option cap,
    bool (*action)(void *context, struct core_turn *, struct state_prepared_u32_list_pair *out,
                   struct core_fault *error),
    void *context, struct dedup_stamp stamp, uint64_t epoch, struct state_prepared_u32_list_pair *out,
    struct core_verdict *error) {
    struct core_turn turn = {};
    struct watermark mark = run_open_begin(self, &turn, stamp);
    struct core_fault fault = {};
    bool ok = action(context, &turn, out, &fault);
    return run_open_end(self, cap, &turn, mark, epoch, ok, fault, error);
}

// lib.rs:380-463
bool core_session_run_open_unit(struct core_session *self, struct capability_record_option cap,
                                bool (*action)(void *context, struct core_turn *, struct core_fault *error),
                                void *context, struct dedup_stamp stamp, uint64_t epoch,
                                struct core_verdict *error) {
    struct core_turn turn = {};
    struct watermark mark = run_open_begin(self, &turn, stamp);
    struct core_fault fault = {};
    bool ok = action(context, &turn, &fault);
    return run_open_end(self, cap, &turn, mark, epoch, ok, fault, error);
}

// The closure of a write of one property (lib.rs:655-693).
struct property_write_call {
    struct slot_id id;
    struct property_write write;
};
static bool property_write_in_session(void *context, struct core_session *s, struct core_fault *error) {
    const struct property_write_call *call = context;
    return core_session_stage(
        s, (struct journal_write){.kind = JOURNAL_WRITE_PROPERTY, .property = {call->id, call->write}},
        error);
}

// lib.rs:694-696
bool core_turn_clear_style_choice_pair(struct core_turn *self, struct slot_id id, uint16_t field,
                                       struct core_fault *error) {
    struct property_write_call call = {
        id, {.kind = PROPERTY_WRITE_CLEAR_CHOICE_PAIR, .clear_choice_pair = field}};
    return core_turn_stage_unit(self, property_write_in_session, &call, error);
}

// lib.rs:701-707
// The journal line of each carried column that this turn's writes cleared because its value was of
// another kind, in the order written.
void core_turn_unset_lines(const struct core_turn *self, struct slice_list *lines) {
    const struct journal_write_list *writes = &self->session->scratch.writes;
    for (uint32_t i = 0; i < writes->count; i++) {
        const struct journal_write *write = &writes->at[i];
        if (write->kind != JOURNAL_WRITE_PROPERTY || write->property.second.kind != PROPERTY_WRITE_SECTION)
            continue;
        struct properties_change *staged = write->property.second.section;
        struct slice_option refused = staged->refused(staged->self);
        if (refused.some)
            PUSH(lines, refused.value);
    }
}

// lib.rs:709-727
// The last bar write wins, including a reset to the default appearance.
struct bool_option core_turn_staged_transparent_bar(const struct core_turn *self, struct slot_id slot) {
    const struct journal_write_list *writes = &self->session->scratch.writes;
    for (uint32_t i = writes->count; i-- > 0;) {
        const struct journal_write *write = &writes->at[i];
        if (write->kind != JOURNAL_WRITE_PROPERTY || write->property.second.kind != PROPERTY_WRITE_STRING
            || write->property.second.string.first != STRING_PROPERTY_NAVIGATION_BAR
            || !slot_id_equal(write->property.first, slot))
            continue;
        const struct scene_delta_text_option *value = &write->property.second.string.second;
        uint32_t mode = 0;
        struct core_fault error = {};
        bool is_two = value->some && properties_properties_navigation_mode(value->value.value, &mode, &error)
                      && mode == 2;
        return (struct bool_option){true, is_two};
    }
    return (struct bool_option){};
}

// lib.rs:728-738
bool core_turn_pane_requests_changed(const struct core_turn *self, uint16_t presentation) {
    const struct journal_write_list *writes = &self->session->scratch.writes;
    for (uint32_t i = 0; i < writes->count; i++) {
        const struct journal_write *write = &writes->at[i];
        if (write->kind == JOURNAL_WRITE_REMOVE)
            return true;
        if (write->kind != JOURNAL_WRITE_PROPERTY)
            continue;
        const struct property_write *property = &write->property.second;
        if (property->kind == PROPERTY_WRITE_STRING
            && property->string.first == STRING_PROPERTY_NAVIGATION_KEY)
            return true;
        if (property->kind == PROPERTY_WRITE_SECTION) {
            struct u16_columns_value_ref_pair_option column =
                property->section->column(property->section->self);
            if (column.some && column.value.first == presentation)
                return true;
        }
    }
    return false;
}

// lib.rs:740-750
// Whether this open turn gives a node a navigation key, as a page that mounts does.
bool core_turn_pane_mounted(const struct core_turn *self) {
    const struct journal_write_list *writes = &self->session->scratch.writes;
    for (uint32_t i = 0; i < writes->count; i++) {
        const struct journal_write *write = &writes->at[i];
        if (write->kind == JOURNAL_WRITE_PROPERTY && write->property.second.kind == PROPERTY_WRITE_STRING
            && write->property.second.string.first == STRING_PROPERTY_NAVIGATION_KEY
            && write->property.second.string.second.some)
            return true;
    }
    return false;
}

// lib.rs:752-754
// Whether `id` is live and has not been removed in this open turn.
bool core_turn_is_live(const struct core_turn *self, struct slot_id id) {
    const struct core_session *session = self->session;
    if (!slot_allocator_contains(&session->arena, id))
        return false;
    struct size_option staged = paged_column_size_get(&session->staged_text, id);
    return !(staged.some && staged.value == REMOVED_TEXT);
}

// lib.rs:756-807
// Inspect staged time and interval bindings before publishing the turn.
void core_turn_for_each_time_write(const struct core_turn *self, uint16_t datetime_col, uint16_t format_col,
                                   struct u16_x2 arg3,
                                   void (*f)(void *context, struct slot_id, struct time_write),
                                   void *context) {
    struct core_session *session = self->session;
    uint16_t start = arg3.at[0];
    uint16_t end = arg3.at[1];
    for (uint32_t i = 0; i < session->scratch.writes.count; i++) {
        const struct journal_write *write = &session->scratch.writes.at[i];
        if (write->kind == JOURNAL_WRITE_REMOVE) {
            f(context, write->remove, (struct time_write){.kind = TIME_WRITE_REMOVED});
            continue;
        }
        if (write->kind != JOURNAL_WRITE_PROPERTY)
            continue;
        struct slot_id id = write->property.first;
        const struct property_write *property = &write->property.second;
        if (property->kind == PROPERTY_WRITE_STRING
            && property->string.first == STRING_PROPERTY_SEMANTIC_TAG) {
            const struct scene_delta_text_option *text = &property->string.second;
            struct time_write tag = {.kind = TIME_WRITE_TAG};
            if (text->some)
                tag.tag = (struct slice_option){true, text->value.value};
            f(context, id, tag);
            continue;
        }
        if (property->kind != PROPERTY_WRITE_SECTION)
            continue;
        struct u16_columns_value_ref_pair_option staged = property->section->column(property->section->self);
        if (!staged.some)
            continue;
        uint16_t col = staged.value.first;
        const struct columns_value *value = staged.value.second;
        if (col == datetime_col || col == start || col == end) {
            struct f64_option when = {};
            if (value && value->kind == COLUMNS_VALUE_FLOAT)
                when = (struct f64_option){true, bits_double(value->float_)};
            if (col == datetime_col) {
                f(context, id, (struct time_write){.kind = TIME_WRITE_DATETIME, .datetime = when});
            } else if (layout_seam_is_progress(&session->layout, id)) {
                struct time_write bound = {.kind = col == start ? TIME_WRITE_START : TIME_WRITE_END};
                if (col == start)
                    bound.start = when;
                else
                    bound.end = when;
                f(context, id, bound);
            }
        } else if (col == format_col) {
            if (value && value->kind == COLUMNS_VALUE_STR)
                f(context, id,
                  (struct time_write){.kind = TIME_WRITE_FORMAT, .format = {true, value->str.value}});
            else
                f(context, id, (struct time_write){.kind = TIME_WRITE_FORMAT});
        }
    }
}

// The closure of set_column (lib.rs:812-839).
struct set_column_call {
    const struct columns_link *link;
    struct slot_id id;
    uint16_t column;
    enum columns_kind kind;
    struct operand_option value;
};
static bool set_column_text(void *context, struct slice text, struct scene_delta_text *out,
                            struct core_fault *error) {
    return core_session_text(context, text, out, error);
}
static bool set_column_in_session(void *context, struct core_session *s, bool *out,
                                  struct core_fault *error) {
    const struct set_column_call *call = context;
    struct columns_value_option value = {};
    bool held = true;
    if (call->value.some) {
        struct columns_value found = {};
        if (call->link->value(call->link, call->kind, call->value.value, set_column_text, s, &found, error))
            value = (struct columns_value_option){true, found};
        else if (error->kind == CORE_FAULT_TYPE_MISMATCH)
            held = false;
        else
            return false;
    }
    struct columns_staged *staged = BOX((struct columns_staged){call->link, call->column, value, !held});
    struct properties_change *section = BOX(columns_staged_as_properties_change(staged));
    struct property_write_call write = {call->id, {.kind = PROPERTY_WRITE_SECTION, .section = section}};
    if (!property_write_in_session(&write, s, error))
        return false;
    *out = held;
    return true;
}

// lib.rs:812-839
// Set or clear a carried column of the node. A value of another kind refuses its own write and
// nothing else: the column is unset and the answer is `false`.
bool core_turn_set_column(struct core_turn *self, const struct columns_link *link, struct slot_id id,
                          uint16_t column, enum columns_kind kind, struct operand_option value, bool *out,
                          struct core_fault *error) {
    struct set_column_call call = {link, id, column, kind, value};
    return core_turn_stage_bool(self, set_column_in_session, &call, out, error);
}

// lib.rs:840-842
bool core_turn_set_role(struct core_turn *self, struct slot_id id, struct u32_option role,
                        struct core_fault *error) {
    struct property_write_call call = {id, {.kind = PROPERTY_WRITE_ROLE, .role = role}};
    return core_turn_stage_unit(self, property_write_in_session, &call, error);
}

// lib.rs:843-845
bool core_turn_clear_heading_level(struct core_turn *self, struct slot_id id, struct core_fault *error) {
    struct property_write_call call = {id, {.kind = PROPERTY_WRITE_HEADING}};
    return core_turn_stage_unit(self, property_write_in_session, &call, error);
}

// lib.rs:846-848
bool core_turn_set_heading_level(struct core_turn *self, struct slot_id id, uint32_t level,
                                 struct core_fault *error) {
    struct property_write_call call = {id, {.kind = PROPERTY_WRITE_HEADING, .heading = {true, level}}};
    return core_turn_stage_unit(self, property_write_in_session, &call, error);
}

// The closure of issue_work (lib.rs:883-888).
static bool issue_work_in_session([[maybe_unused]] void *context, struct core_session *s,
                                  struct capability_record *out, struct core_fault *error) {
    return completion_door_issue_ui(&s->door, CAPABILITY_CLASS_RESOURCE, &s->scratch.journal, out, error);
}

// lib.rs:883-888
bool core_turn_issue_work(struct core_turn *self, struct capability_record *out, struct core_fault *error) {
    return core_turn_stage_capability_record(self, issue_work_in_session, nullptr, out, error);
}

// The closure of cancel_work (lib.rs:889-891).
struct cancel_work_call {
    struct capability_record cap;
};
static bool cancel_work_in_session(void *context, struct core_session *s, struct core_fault *error) {
    const struct cancel_work_call *call = context;
    return completion_door_cancel_in_turn(&s->door, call->cap, &s->scratch.journal, error);
}

// lib.rs:889-891
bool core_turn_cancel_work(struct core_turn *self, struct capability_record cap, struct core_fault *error) {
    struct cancel_work_call call = {cap};
    return core_turn_stage_unit(self, cancel_work_in_session, &call, error);
}

// lib.rs:910-933
const struct scene_delta_text *core_session_current_text(const struct core_session *self, struct slot_id id) {
    const struct scene_delta_text *text = layout_seam_current_text(&self->layout, id);
    if (text)
        return text;
    struct size_option staged = paged_column_size_get(&self->staged_text, id);
    if (staged.some && staged.value == REMOVED_TEXT)
        return nullptr;
    if (staged.some) {
        struct scene_delta_text_ref_option found =
            core_session_inspect_text_write(self, &self->scratch.writes.at[staged.value], id);
        if (!found.some)
            UNREACHABLE("called `Option::unwrap()` on a `None` value");
        return found.value;
    }
    const struct scene_delta_text_properties_properties_pair *node =
        paged_column_scene_delta_text_properties_properties_pair_get(&self->nodes, id);
    return node ? &node->first : nullptr;
}

// lib.rs:942-950
static struct scene_delta_text_ref_option core_session_inspect_text_write(const struct core_session *self,
                                                                          const struct journal_write *write,
                                                                          struct slot_id id) {
    (void)self;
    if ((write->kind == JOURNAL_WRITE_CREATE || write->kind == JOURNAL_WRITE_SET)
        && slot_id_equal(write->create.first, id))
        return (struct scene_delta_text_ref_option){true, &write->create.second};
    if (write->kind == JOURNAL_WRITE_REMOVE && slot_id_equal(write->remove, id))
        return (struct scene_delta_text_ref_option){true, nullptr};
    return (struct scene_delta_text_ref_option){};
}

// lib.rs:952-962
void core_session_reset_writes(struct core_session *self, struct watermark mark) {
    for (size_t i = mark.writes; i < self->scratch.writes.count; i++) {
        const struct journal_write *write = &self->scratch.writes.at[i];
        switch (write->kind) {
        case JOURNAL_WRITE_CREATE:
        case JOURNAL_WRITE_SET:
            paged_column_size_remove(&self->staged_text, write->create.first);
            break;
        case JOURNAL_WRITE_REMOVE:
            paged_column_size_remove(&self->staged_text, write->remove);
            break;
        case JOURNAL_WRITE_PROPERTY:
            break;
        }
    }
    turn_scratch_reset(&self->scratch, mark);
}

// lib.rs:964-976
bool core_session_text(struct core_session *self, struct slice s, struct scene_delta_text *out,
                       struct core_fault *error) {
    const struct slice_list *memos = &self->scratch.text_memos;
    uint32_t start = memos->count > 24 ? memos->count - 24 : 0;
    if (start > 0 && s.length == 0 && slice_equal(memos->at[0], s)) {
        *out = (struct scene_delta_text){memos->at[0]};
        return true;
    }
    for (uint32_t i = memos->count; i-- > start;) {
        if (slice_equal(memos->at[i], s)) {
            *out = (struct scene_delta_text){memos->at[i]};
            return true;
        }
    }
    struct slice owned = {};
    TRY(scene_delta_owned_text(s, &owned, error));
    PUSH(&self->scratch.text_memos, owned);
    *out = (struct scene_delta_text){owned};
    return true;
}

// lib.rs:977-991
bool core_session_unmount_node(struct core_session *self, struct slot_id id,
                               struct slot_id_option handled_parent, struct core_fault *error) {
    TRY(core_session_end_bindings(self, id, error));
    TRY(core_session_detach_order(self, id, handled_parent, error));
    TRY(layout_seam_unmount(&self->layout, id, &self->scratch.journal, self->layout_links.driver, error));
    if (slot_allocator_contains(&self->arena, id))
        TRY(paged_column_size_insert(&self->staged_text, id, REMOVED_TEXT, error));
    return true;
}

// lib.rs:992-1028
bool core_session_stage(struct core_session *self, struct journal_write write, struct core_fault *error) {
#if !EXACT_CORE_PRODUCT || EXACT_NATIVE || EXACT_BUTTON_METRICS || EXACT_CANVAS_IMAGES
    if (write.kind == JOURNAL_WRITE_PROPERTY && write.property.second.kind == PROPERTY_WRITE_STRING) {
        const struct scene_delta_text_option *value = &write.property.second.string.second;
        TRY(core_session_project_control_content(self, write.property.first,
                                                 write.property.second.string.first,
                                                 value->some ? &value->value : nullptr, error));
    }
#endif
    switch (write.kind) {
    case JOURNAL_WRITE_SET:
        TRY(layout_seam_set_text(&self->layout, write.set.first, &write.set.second, &self->scratch.journal,
                                 self->layout_links.driver, error));
        break;
    case JOURNAL_WRITE_PROPERTY:
#if EXACT_SELECT_CONTROL && !EXACT_HOST_APPKIT
        if (write.property.second.kind == PROPERTY_WRITE_STRING
            && write.property.second.string.first == STRING_PROPERTY_VALUE) {
            const struct scene_delta_text_option *value = &write.property.second.string.second;
            TRY(core_session_reserve_select_value(self, write.property.first,
                                                  value->some ? &value->value : nullptr, error));
        }
#endif
        break;
    case JOURNAL_WRITE_REMOVE:
        TRY(core_session_unmount_node(self, write.remove, (struct slot_id_option){}, error));
        break;
    case JOURNAL_WRITE_CREATE:
        break;
    }
    if (write.kind == JOURNAL_WRITE_CREATE || write.kind == JOURNAL_WRITE_SET) {
        struct slot_id id = write.create.first;
        if (slot_allocator_contains(&self->arena, id))
            TRY(paged_column_size_insert(&self->staged_text, id, self->scratch.writes.count, error));
    }
    PUSH(&self->scratch.writes, write);
    return true;
}
