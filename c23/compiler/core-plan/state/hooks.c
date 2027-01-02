// engine/core-plan/src/state/hooks.rs
#include "failure-read.h"

static bool state_state_resource_flag(struct state_state *self, size_t index, enum resource_part part);
static struct size_option state_session_resource_index(struct state_session *self, struct slice name);
static struct failure_target_slice_pair_option state_session_failed_resource(struct state_session *self,
                                                                             size_t index);
static struct slice_option failure_text_at(const struct state_state *state, size_t cell);
static const struct plan_value *stand_in_of(struct book *data, size_t index);

// hooks.rs:40-45
static bool state_state_resource_flag(struct state_state *self, size_t index, enum resource_part part) {
    if (!self->data)
        return false;
    size_t cell = self->data->cell(self->data->self, index, part);
    if (cell >= self->graph.slots.count)
        return false;
    const struct plan_value *value = &self->graph.slots.at[cell].value;
    return value->kind == PLAN_VALUE_BOOL && value->bool_;
}

// hooks.rs:50-52
void boot_admitted_set_root_settings(struct boot_admitted *self, struct root_settings *settings) {
    self->settings = settings;
}

// hooks.rs:86-90
void state_session_open_modal(struct state_session *self, struct slice id) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (state)
        modals_show(&state->modals, id);
}

// hooks.rs:101-112
struct layout_reads state_session_layout_reads(struct state_session *self) {
    const struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state)
        return (struct layout_reads){};
    bool hooked = state->action_hook != nullptr;
    return (struct layout_reads){
        .any = state->layout_reads.any || hooked,
        .langs = state->layout_reads.langs || hooked,
#if EXACT_SCROLL_METRICS || !EXACT_CORE_PRODUCT
        .scrollers = state->layout_reads.scrollers || hooked,
#endif
    };
}

// hooks.rs:115-119
void state_session_set_action_geometry(struct state_session *self, struct geometry_geometry geometry) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (state)
        state->action_geometry = BOX(geometry);
}

#if EXACT_SELECTION_EVENTS || !EXACT_CORE_PRODUCT
// hooks.rs:123-129
bool state_session_observe_selection(struct state_session *self, uint64_t revision) {
    struct state_state *state = mounted_state_as_mut(&self->state);
    if (!state)
        return false;
    bool newer = revision > state->selection_revision;
    if (newer)
        state->selection_revision = revision;
    return newer;
}
#endif

// hooks.rs:152-179
bool state_session_write_slots(struct state_session *self, struct u32_plan_value_pair_list writes,
                               struct slice_list journal, struct u32_list *out,
                               struct action_fault_u32_event_error_trap *error) {
    // The language slot holds a table's name. A write of it is a choice.
#if CORE_PLAN_LOCALIZED
    struct state_state *state = mounted_state_as_ref(&self->state);
    struct device *device = state ? state->locale : nullptr;
    struct u32_option slot = self->plan->locale;
    bool found = false;
    uint32_t at = 0;
    for (uint32_t k = 0; k < writes.count && !found; k++) {
        if (slot.some && writes.at[k].first == slot.value) {
            found = true;
            at = k;
        }
    }
    struct choice_option locale_choice = {};
    if (found && device) {
        struct u32_plan_value_pair tag = writes.at[at];
        REMOVE(&writes, at, 1);
        struct choice choice = {};
        struct trap trap = {};
        if (!device_command(device, self->plan, LIST_OF(struct plan_value_list, tag.second), 0, &writes,
                            &choice, &trap)) {
            *error = (struct action_fault_u32_event_error_trap){
                .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP, .trap = trap};
            return false;
        }
        locale_choice = (struct choice_option){true, choice};
    }
    struct action_intents intents = {.locale_choice = locale_choice, .writes = writes, .journal = journal};
#else
    struct action_intents intents = {.writes = writes, .journal = journal};
#endif
    return state_session_settle_intents(self, intents, out, error);
}

// hooks.rs:271-278
const struct plan_value *state_session_slot_by_name(struct state_session *self, struct slice name) {
    for (uint32_t i = 0; i < self->plan->slots.count; i++) {
        const struct slots_row *row = &self->plan->slots.at[i];
        if (!row->owner.some && slice_equal(plan_str(self->plan, row->name), name))
            return state_session_slot(self, i);
    }
    return nullptr;
}

// hooks.rs:281-288
const struct plan_value *state_session_derive_by_name(struct state_session *self, struct slice name) {
    for (uint32_t i = 0; i < self->plan->derives.count; i++) {
        const struct derives_row *row = &self->plan->derives.at[i];
        if (!row->owner.some && slice_equal(plan_str(self->plan, row->name), name))
            return state_session_derive(self, i);
    }
    return nullptr;
}

// hooks.rs:290-298
static struct size_option state_session_resource_index(struct state_session *self, struct slice name) {
    for (size_t i = 0; i < self->plan->resources.count; i++) {
        if (slice_equal(plan_str(self->plan, self->plan->resources.at[i].name), name))
            return (struct size_option){true, i};
    }
    return (struct size_option){};
}

// hooks.rs:307-309
const struct plan_value *state_session_resource_by_name(struct state_session *self, struct slice name) {
    struct size_option index = state_session_resource_index(self, name);
    if (!index.some)
        return nullptr;
    return state_session_resource_value(self, index.value);
}

// hooks.rs:330-338
struct bool_bool_bool_plan_value_slice_option_tuple_option state_session_resource_snapshot(
    struct state_session *self, struct slice name) {
    struct size_option index = state_session_resource_index(self, name);
    if (!index.some)
        return (struct bool_bool_bool_plan_value_slice_option_tuple_option){};
    struct bool_bool_bool_plan_value_option_slice_option_tuple_option snapshot =
        state_session_resource_snapshot_at(self, index.value);
    if (!snapshot.some)
        return (struct bool_bool_bool_plan_value_slice_option_tuple_option){};
    struct bool_bool_bool_plan_value_option_slice_option_tuple parts = snapshot.value;
    struct plan_value value = {};
    if (parts.fourth.some) {
        value = parts.fourth.value;
    } else {
        const struct plan_value *stored = state_session_resource_value(self, index.value);
        if (!stored)
            return (struct bool_bool_bool_plan_value_slice_option_tuple_option){};
        value = plan_value_clone(stored);
    }
    struct bool_bool_bool_plan_value_slice_option_tuple tuple = {parts.first, parts.fifth.some, parts.third,
                                                                 value, parts.fifth};
    return (struct bool_bool_bool_plan_value_slice_option_tuple_option){true, tuple};
}

// hooks.rs:353-376
struct bool_bool_bool_plan_value_option_slice_option_tuple_option state_session_resource_snapshot_at(
    struct state_session *self, size_t i) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state || !state->data || i >= self->plan->resources.count)
        return (struct bool_bool_bool_plan_value_option_slice_option_tuple_option){};
    struct slice_option failure = {};
    struct failure_target_slice_pair_option target = state_session_failed_resource(self, i);
    if (target.some && target.value.first.kind == FAILURE_TARGET_HEAD)
        failure = (struct slice_option){true, target.value.second};
    bool pending = state_state_resource_flag(state, i, RESOURCE_PART_PENDING);
    struct data_baked *baked = state_state_released_baked(state, i);
    bool released = baked && !baked->kept;
    struct plan_value_option value = {};
    if (!(released && !pending)) {
        const struct plan_value *stored = state_session_resource_value(self, i);
        if (stored)
            value = (struct plan_value_option){true, plan_value_clone(stored)};
    }
    bool placeholder =
        !failure.some
        && (state_state_resource_flag(state, i, RESOURCE_PART_FAILED)
            || (pending && value.some && plan_value_equal(&value.value, stand_in_of(state->data, i))));
    bool current = state_state_resource_flag(state, i, RESOURCE_PART_CURRENT);
    struct bool_bool_bool_plan_value_option_slice_option_tuple tuple = {pending, placeholder, current, value,
                                                                        failure};
    return (struct bool_bool_bool_plan_value_option_slice_option_tuple_option){true, tuple};
}

// hooks.rs:410-419
struct u64_option state_session_last_write_pc(struct state_session *self, uint32_t slot) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state)
        return (struct u64_option){};
    struct u32_u64_pair_list *pcs = &state->last_write_pcs;
    for (uint32_t k = pcs->count; k-- > 0;) {
        if (pcs->at[k].first == slot)
            return (struct u64_option){true, pcs->at[k].second};
    }
    return (struct u64_option){};
}

// hooks.rs:422-426
void state_session_clear_last_write_pcs(struct state_session *self) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (state)
        state->last_write_pcs.count = 0;
}

// The text of a failure message: the text in the second field of the record that the cell's option holds.
static struct slice_option failure_text_at(const struct state_state *state, size_t cell) {
    if (cell >= state->graph.slots.count)
        return (struct slice_option){};
    const struct plan_value *option = &state->graph.slots.at[cell].value;
    if (option->kind != PLAN_VALUE_OPTION || !option->option)
        return (struct slice_option){};
    const struct plan_value *record = option->option;
    if (record->kind != PLAN_VALUE_RECORD || record->record.count < 2)
        return (struct slice_option){};
    const struct plan_value *text = &record->record.at[1];
    if (text->kind != PLAN_VALUE_STR)
        return (struct slice_option){};
    return (struct slice_option){true, text->str};
}

struct failure_target_slice_pair_option state_session_target_failure(struct state_session *self,
                                                                    struct slice name) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (!state)
        return (struct failure_target_slice_pair_option){};
    for (uint32_t i = 0; i < self->plan->mutations.count; i++) {
        if (!slice_equal(plan_str(self->plan, self->plan->mutations.at[i].name), name))
            continue;
        size_t cell = data_mutation_cell(state->mutation_start, i, true);
        if (cell >= state->graph.slots.count)
            break;
        const struct plan_value *failure = &state->graph.slots.at[cell].value;
        if (failure->kind != PLAN_VALUE_OPTION || !failure->option)
            break;
        struct slice_option message = failure_text_at(state, cell);
        return (struct failure_target_slice_pair_option){
            true, {{.kind = FAILURE_TARGET_MUTATION, .mutation = i},
                   message.some ? message.value : TEXT("failed")}};
    }
    struct size_option index = state_session_resource_index(self, name);
    return index.some ? state_session_failed_resource(self, index.value)
                      : (struct failure_target_slice_pair_option){};
}

// The placeholder that a resource shows until it has a value.
static const struct plan_value *stand_in_of(struct book *data, size_t index) {
    struct resource_rows rows = data->resources(data->self);
    return &rows.rows.at[index].placeholder;
}

// hooks.rs:428-463
static struct failure_target_slice_pair_option state_session_failed_resource(struct state_session *self,
                                                                             size_t index) {
    struct state_state *state = mounted_state_as_ref(&self->state);
    if (index >= self->plan->resources.count || !state || !state->data)
        return (struct failure_target_slice_pair_option){};
    struct book *data = state->data;
    if (state_state_resource_flag(state, index, RESOURCE_PART_FAILED)) {
        struct slice_option detail = {};
        struct size_option cell = state_state_failure_cell(state, index);
        if (cell.some)
            detail = failure_text_at(state, cell.value);
        if (!detail.some)
            detail = data->failure_message(data->self, index);
        struct slice text = detail.some ? detail.value : TEXT("failed");
        struct failure_target_slice_pair pair = {
            (struct failure_target){.kind = FAILURE_TARGET_HEAD, .head = index}, text};
        return (struct failure_target_slice_pair_option){true, pair};
    }
    if (plan_pagination(self->plan, (uint32_t)index)
        && state_state_resource_flag(state, index, RESOURCE_PART_FAILED_MORE)) {
        struct slice_option detail =
            failure_text_at(state, data->cell(data->self, index, RESOURCE_PART_FAILURE_MORE));
        struct slice text = detail.some ? detail.value : TEXT("failed");
        struct failure_target_slice_pair pair = {
            (struct failure_target){.kind = FAILURE_TARGET_TAIL, .tail = index}, text};
        return (struct failure_target_slice_pair_option){true, pair};
    }
    return (struct failure_target_slice_pair_option){};
}
