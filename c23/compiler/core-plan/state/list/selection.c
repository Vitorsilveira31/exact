// engine/core-plan/src/state/list/selection.rs
#include "selection.h"

#if CORE_PLAN_LIST_SELECTION

static struct size_set list_list_selected_positions(struct list_list *self, struct plan_value_list values);
bool state_session_refuses_selection(struct state_session *self, struct list_list *list, size_t row);

#if EXACT_IOS
bool list_list_read_editing(struct list_list *self, const struct plan *p, struct core_eval_scope *scope,
                            struct trap *error) {
    struct selection_binding_option binding = selection_binding_at(p, self->site->region);
    if (!binding.some)
        return true;
    // UIKit selects a single row outside editing mode.
    if (binding.value.single) {
        self->editing = false;
        return true;
    }
    struct plan_value value;
    TRY(scope->slot(scope->self, binding.value.keys, 0, &value, error));
    self->editing = selection_binding_held(&binding.value, &value).some;
    return true;
}
#endif

// The order of a row's position against `i`, as Rust orders `Option<usize>` against `Some(i)`: a key
// without a position comes first.
static int selection_position_order(struct list_list *self, const struct plan_value *v, size_t i) {
    struct slice_option key = core_regions_key_identity(v);
    struct size_option position = {};
    if (key.some)
        position = size_index_position(self->index, key.value);
    if (!position.some)
        return -1;
    return position.value < i ? -1 : position.value > i;
}

// `binary_search_by_key(&Some(i), …).is_ok()` over the keys of a selection, in Rust's probe order.
static bool selection_search(struct list_list *self, struct plan_value_list values, size_t i) {
    size_t size = values.count, base = 0;
    if (!size)
        return false;
    while (size > 1) {
        size_t half = size / 2, mid = base + half;
        if (selection_position_order(self, &values.at[mid], i) <= 0)
            base = mid;
        size -= half;
    }
    return selection_position_order(self, &values.at[base], i) == 0;
}

// selection.rs:23-29
static struct size_set list_list_selected_positions(struct list_list *self, struct plan_value_list values) {
    struct size_set rows = {};
    EACH (v, values) {
        struct slice_option key = core_regions_key_identity(v);
        if (!key.some)
            continue;
        struct size_option position = size_index_position(self->index, key.value);
        if (position.some)
            size_set_add(&rows, position.value);
    }
    return rows;
}

// selection.rs:31-38
struct plan_value list_list_ordered(struct list_list *self, const struct selection_binding *binding,
                                    const struct plan_value *previous, struct plan_value_list values) {
    struct size_set selected = list_list_selected_positions(self, values);
    struct plan_value_list keys = {};
    EACH (i, selected)
        PUSH(&keys, plan_value_clone(&list_list_row(self, *i)->key));
    return selection_binding_selection(binding, previous, keys);
}

// selection.rs:42-78
bool list_list_project_selection(struct list_list *self, const struct plan *p, struct core_eval_scope *scope,
                                 size_t i, struct size_set_option *initial,
                                 struct core_tree_node_plan_value_list *nodes, struct size_set *reads,
                                 struct trap *error) {
    struct selection_binding_option binding = selection_binding_at(p, self->site->region);
    if (!binding.some)
        return true;
    struct plan_value value;
    if (!scope->slot(scope->self, binding.value.keys, 0, &value, error))
        return false;
    size_set_add(reads, binding.value.keys);
    struct plan_value_list_option bound = selection_binding_held(&binding.value, &value);
    bool selected = false;
    if (bound.some) {
        // Restored keys can arrive out of order. Index them once for the first window.
        if (initial) {
            if (!initial->some)
                *initial = (struct size_set_option){true, list_list_selected_positions(self, bound.value)};
            selected = size_set_has(initial->value, i);
        } else {
            selected = selection_search(self, bound.value, i);
        }
    }
    if (!nodes->count) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {.pc = 0}};
        return false;
    }
    struct core_tree_node_plan_value *row = &nodes->at[0];
    struct properties_field_plan_value_option_pair *field = nullptr;
    EACH (f, row->fields) {
        if (f->first.kind == PROPERTIES_FIELD_COLUMN
            && f->first.column.first == GENERATED_PROP_ID_ACCESSIBILITY_SELECTED) {
            field = f;
            break;
        }
    }
    if (!field) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {.pc = 0}};
        return false;
    }
    field->second = (struct plan_value_option){bound.some, {.kind = PLAN_VALUE_BOOL, .bool_ = selected}};
    return true;
}

// selection.rs:82-92
struct selection_binding_option selection_binding_at(const struct plan *p, uint32_t region) {
    struct u32_option parent = p->regions.at[region].parent;
    if (!parent.some)
        return (struct selection_binding_option){};
    struct nodes_row node = plan_node(p, parent.value);
    struct u32_option action = lists_selection(p, &node);
    if (!action.some)
        return (struct selection_binding_option){};
    struct u32_list writes = writes_range_iter(plan_action(p, action.value)->writes);
    if (writes.count < 2)
        return (struct selection_binding_option){};
    return (struct selection_binding_option){true,
                                             {
                                                 .action = action.value,
                                                 .keys = plan_write(p, writes.at[0])->slot,
                                                 .anchor = plan_write(p, writes.at[1])->slot,
                                                 .single = lists_selects_one(p, action.value),
                                             }};
}

// selection.rs:95-103
struct plan_value_list_option selection_binding_held(const struct selection_binding *self,
                                                     const struct plan_value *value) {
    if (value->kind == PLAN_VALUE_OPTION && value->option && self->single)
        return (struct plan_value_list_option){true, {value->option, 1, 0}};
    if (value->kind == PLAN_VALUE_OPTION && !value->option && self->single)
        return (struct plan_value_list_option){true, {}};
    if (value->kind == PLAN_VALUE_OPTION && value->option)
        return selection_binding_held(self, value->option);
    if (value->kind == PLAN_VALUE_LIST)
        return (struct plan_value_list_option){true, value->list};
    return (struct plan_value_list_option){};
}

// selection.rs:105-115
struct plan_value selection_binding_selection(const struct selection_binding *self,
                                              const struct plan_value *previous,
                                              struct plan_value_list keys) {
    if (self->single)
        return keys.count ? plan_value_some(keys.at[0]) : (struct plan_value){.kind = PLAN_VALUE_OPTION};
    struct plan_value next = {.kind = PLAN_VALUE_LIST, .list = keys};
    return previous->kind == PLAN_VALUE_OPTION ? plan_value_some(next) : next;
}

// selection.rs:119-131
struct plan_value_option selection_bound(struct state_state *state, struct size_plan_value_map changes,
                                         const struct instances_context_plan_value *context, uint32_t slot) {
    struct slice_plan_value_ref_pair_option owner = instances_context_plan_value_owner_slot(context, slot);
    if (owner.some)
        return (struct plan_value_option){true, plan_value_clone(owner.value.second)};
    const struct plan_value *changed = size_plan_value_map_get(changes, slot);
    if (changed)
        return (struct plan_value_option){true, plan_value_clone(changed)};
    if (slot < state->graph.slots.count)
        return (struct plan_value_option){true, plan_value_clone(&state->graph.slots.at[slot].value)};
    return (struct plan_value_option){};
}

// selection.rs:135-147
struct size_option selection_retained_position(size_t i, const struct occurrences *edit) {
    if (edit->runs.some) {
        EACH (run, edit->runs.value) {
            if (i >= run->first && i < run->first + run->third)
                return (struct size_option){true, run->second + (i - run->first)};
        }
        return (struct size_option){};
    }
    if (i >= edit->len)
        return (struct size_option){};
    EACH (pair, edit->keyed) {
        if (pair->first == i)
            return (struct size_option){};
    }
    return (struct size_option){true, i};
}

static bool never_equal_plan_value(void *context, const struct plan_value *a, const struct plan_value *b) {
    (void)context;
    (void)a;
    (void)b;
    return false;
}

// selection.rs:188-213
struct action_intents_option state_state_initial_selection(struct state_state *self,
                                                           const struct plan *plan) {
    struct action_intents intents = {};
    struct window_reader_option reader = window_reader_new(self);
    EACH (entry, window_reader_lists(reader)) {
        struct list_list *list = entry->second;
        struct selection_binding_option binding = selection_binding_at(plan, list->site->region);
        if (!binding.some)
            continue;
        const struct instances_context_plan_value *context = &list->site->context;
        struct plan_value_option value =
            selection_bound(self, (struct size_plan_value_map){}, context, binding.value.keys);
        if (!value.some)
            return (struct action_intents_option){};
        struct plan_value_list_option held = selection_binding_held(&binding.value, &value.value);
        if (!held.some || !held.value.count)
            continue;
        struct plan_value next = list_list_ordered(list, &binding.value, &value.value, held.value);
        if (plan_value_equal(&next, &value.value))
            continue;
        if (!plan_slot(plan, binding.value.keys)->owner.some) {
            PUSH(&intents.writes, {binding.value.keys, next});
        } else {
            struct core_fault fault = {};
            if (!instances_context_plan_value_stage(context, &intents.locals, binding.value.keys, next,
                                                    never_equal_plan_value, nullptr, &fault))
                return (struct action_intents_option){};
            PUSH(&intents.opened, instances_context_plan_value_clone(context));
        }
    }
    if (!intents.writes.count && !intents.locals.count)
        return (struct action_intents_option){};
    return (struct action_intents_option){true, intents};
}

static bool selection_settle(void *context, struct core_turn *turn, struct state_state *state,
                             struct core_fault *error) {
    (void)context;
    (void)turn;
    (void)state;
    (void)error;
    return true;
}

static bool selection_invoke(void *context, struct state_session *session, struct u32_list *out,
                             struct action_fault_u32_event_error_trap *error) {
    struct held_call *call = context;
    return state_session_invoke(session, call->first, call->second, call->third, selection_settle, nullptr,
                                out, error);
}

static void selection_apply(struct state_session *self, struct slot_id target, struct list_list *list,
                            struct u32_plan_value_list_size_option_triple change, struct f64_option now,
                            struct u32_list_action_fault_u32_event_error_trap_result *out) {
    struct held_call call = {change.first, change.second,
                             instances_context_plan_value_clone(&list->site->context)};
    struct action_fault_u32_event_error_trap missing = {
        .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_EVENT,
        .event = {.kind = EVENT_ERROR_UNKNOWN_TARGET, .unknown_target = target},
    };
    out->ok = state_session_sampled_u32_list(self, now, missing, selection_invoke, &call, &out->value,
                                             &out->error);
}

static bool selection_never_refuses(void *context, size_t row) {
    (void)context;
    (void)row;
    return false;
}

// A native gesture may cross the same row more than once. Toggle only when membership changes.
bool state_session_set_row_selected(struct state_session *self, struct slot_id target, bool selected,
                                    struct f64_option now,
                                    struct u32_list_action_fault_u32_event_error_trap_result *out) {
    struct row_selection_option row = state_session_row_selection(self, target);
    if (!row.some)
        return false;
    struct list_selection *list = &row.value.list;
    struct plan_value_list_option held = selection_binding_held(&list->binding, &list->value);
    bool before = held.some
                  && size_set_has(list_list_selected_positions(list->list, held.value), row.value.row);
    struct selection_step_option step = {before != selected, {SELECTION_STEP_TOGGLE, .toggle = row.value.row}};
    struct u32_plan_value_list_size_option_triple change =
        list_selection_change(list, step, selection_never_refuses, nullptr);
    selection_apply(self, target, list->list, change, now, out);
    return true;
}

// The `flag` closure of a press: a record's field `i` is `true`.
static bool selection_flag(struct plan_value_option mouse, size_t i) {
    if (!mouse.some || mouse.value.kind != PLAN_VALUE_RECORD || i >= mouse.value.record.count)
        return false;
    const struct plan_value *field = &mouse.value.record.at[i];
    return field->kind == PLAN_VALUE_BOOL && field->bool_;
}

// The refusals of a list, as the row test that `list_selection_change` calls.
struct refusals_view {
    struct state_session *self;
    struct list_list *list;
};

static bool refusals_call(void *context, size_t row) {
    struct refusals_view *view = context;
    return state_session_refusals(view->self, view->list, row);
}

// selection.rs:267-289
struct u32_plan_value_list_instances_context_plan_value_triple state_session_press_row(
    struct state_session *self, const struct row_selection *row, struct plan_value_option mouse) {
    struct selection_step step = {SELECTION_STEP_ONLY, .only = row->row};
    if (selection_flag(mouse, 3))
        step = (struct selection_step){SELECTION_STEP_TOGGLE, .toggle = row->row};
    else if (selection_flag(mouse, 0))
        step = (struct selection_step){SELECTION_STEP_RANGE, .range = row->row};
    else if (EXACT_IOS && !row->list.binding.single)
        step = (struct selection_step){SELECTION_STEP_TOGGLE, .toggle = row->row};
    struct refusals_view view = {self, row->list.list};
    struct u32_plan_value_list_size_option_triple change =
        list_selection_change(&row->list, (struct selection_step_option){true, step}, refusals_call, &view);
    return (struct u32_plan_value_list_instances_context_plan_value_triple){
        change.first, change.second, instances_context_plan_value_clone(&row->list.list->site->context)};
}

// selection.rs:291-294
bool state_session_refusals(struct state_session *self, struct list_list *list, size_t arg2) {
    bool any = lists_refuses_rows(self->plan, list->site->region);
    return any && state_session_refuses_selection(self, list, arg2);
}

// selection.rs:350-358
struct row_selection_option state_session_row_selection(struct state_session *self, struct slot_id target) {
    struct layout_output_option output = core_session_layout_output(&self->core, target);
    if (!output.some || !output.value.parent.some)
        return (struct row_selection_option){};
    struct slot_id wrapper = output.value.parent.value;
    struct layout_output_option wrapper_output = core_session_layout_output(&self->core, wrapper);
    if (!wrapper_output.some || !wrapper_output.value.parent.some)
        return (struct row_selection_option){};
    struct list_list *list = state_session_list(self, wrapper_output.value.parent.value);
    if (!list)
        return (struct row_selection_option){};
    struct list_mounted *mounted = nullptr;
    EACH (m, *list->mounted) {
        if (m->slot.some && slot_id_equal(m->slot.value, wrapper)) {
            mounted = m;
            break;
        }
    }
    if (!mounted || mounted->child.kind != CORE_PLAN_LIST_CHILD_ROW)
        return (struct row_selection_option){};
    struct list_selection_option selection = state_session_list_selection(self, list);
    if (!selection.some)
        return (struct row_selection_option){};
    return (struct row_selection_option){true, {selection.value, mounted->child.row}};
}

// selection.rs:361-365
struct size_list_option state_session_selected_with(struct state_session *self, struct list_list *list,
                                                    size_t at) {
    struct list_selection_option selection = state_session_list_selection(self, list);
    if (!selection.some)
        return (struct size_list_option){};
    struct plan_value_list_option held =
        selection_binding_held(&selection.value.binding, &selection.value.value);
    if (!held.some)
        return (struct size_list_option){};
    struct size_set rows = list_list_selected_positions(list, held.value);
    if (!size_set_has(rows, at))
        return (struct size_list_option){};
    struct size_list out = {};
    EACH (i, rows)
        PUSH(&out, *i);
    return (struct size_list_option){true, out};
}

// selection.rs:367-393
struct list_selection_option state_session_list_selection(struct state_session *self,
                                                          struct list_list *list) {
    struct selection_binding_option binding = selection_binding_at(self->plan, list->site->region);
    if (!binding.some)
        return (struct list_selection_option){};
    // The session holds its State in a font wrapper, the State first; no value when there is none.
    struct any mounted = self->state.value;
    if (!mounted.at || mounted.kind != ANY_STATE_STATE_ROOT_FONT_OPTION_PAIR)
        return (struct list_selection_option){};
    struct state_state *state = &((struct state_state_root_font_option_pair *)mounted.at)->first;
    struct plan_value_option value =
        selection_bound(state, (struct size_plan_value_map){}, &list->site->context, binding.value.keys);
    if (!value.some)
        return (struct list_selection_option){};
    struct plan_value_option anchor =
        selection_bound(state, (struct size_plan_value_map){}, &list->site->context, binding.value.anchor);
    if (!anchor.some)
        return (struct list_selection_option){};
    uint32_t ty = plan_slot(self->plan, binding.value.keys)->ty;
    if (value.value.kind == PLAN_VALUE_OPTION) {
        struct u32_option elem = plan_type(self->plan, ty)->elem;
        if (!elem.some)
            return (struct list_selection_option){};
        ty = elem.value;
    }
    struct u32_option maximum = plan_list_maximum(self->plan, ty);
    return (struct list_selection_option){true,
                                          {
                                              .list = list,
                                              .binding = binding.value,
                                              .value = value.value,
                                              .anchor = anchor.value,
                                              .maximum = maximum.some ? maximum.value : SIZE_MAX,
                                          }};
}

// selection.rs:397-399
bool row_selection_editing(const struct row_selection *self) {
    return list_selection_editing(&self->list);
}

// selection.rs:403-405
bool list_selection_editing(const struct list_selection *self) {
    return selection_binding_held(&self->binding, &self->value).some;
}

// selection.rs:409-429
struct u32_plan_value_list_size_option_triple list_selection_change(const struct list_selection *self,
                                                                    struct selection_step_option step,
                                                                    bool (*refuses)(void *context, size_t),
                                                                    void *context) {
    struct list_list *list = self->list;
    uint32_t action = self->binding.action;
    struct plan_value_list_option held = selection_binding_held(&self->binding, &self->value);
    struct size_set before =
        list_list_selected_positions(list, held.some ? held.value : (struct plan_value_list){});
    struct size_set_size_option_size_option_triple_option stepped = {};
    if (step.some)
        stepped = list_selection_stepped(self, step.value, before, refuses, context);
    if (!stepped.some) {
        struct plan_value_list args = {};
        PUSH(&args, plan_value_clone(&self->value));
        PUSH(&args, plan_value_clone(&self->anchor));
        return (struct u32_plan_value_list_size_option_triple){action, args, {}};
    }
    struct size_set selected = stepped.value.first;
    struct size_option anchor = stepped.value.second, lead = stepped.value.third;
    struct plan_value_list keys = {};
    EACH (i, selected)
        PUSH(&keys, plan_value_clone(&list_list_row(list, *i)->key));
    struct plan_value next = selection_binding_selection(&self->binding, &self->value, keys);
    struct builder ends = {};
    if (anchor.some && lead.some && anchor.value != lead.value) {
        put(&ends, list_list_row(list, anchor.value)->identity);
        put_byte(&ends, '\0');
        put(&ends, list_list_row(list, lead.value)->identity);
    } else if (lead.some) {
        put(&ends, list_list_row(list, lead.value)->identity);
    }
    struct plan_value_list args = {};
    PUSH(&args, next);
    PUSH(&args, plan_value_str(built(&ends)));
    return (struct u32_plan_value_list_size_option_triple){action, args, lead};
}

#else

// feedback.rs:207-209
struct size_list_option state_session_selected_with([[maybe_unused]] struct state_session *self,
                                                    [[maybe_unused]] struct list_list *list,
                                                    [[maybe_unused]] size_t at) {
    return (struct size_list_option){};
}
#endif
