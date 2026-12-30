// engine/core-plan/src/state/timers.rs
#include "../core-plan.h"

struct u32_size_pair_list timers_mount_path(const struct plan *p,
                                                   const struct instances_context_plan_value *context);

// A mounted instance timer with the path of its mount and its key, sorted by both.
struct timers_mounted {
    struct u32_size_pair_list path;
    struct size_slice_pair key;
};
LIST(timers_mounted_list, struct timers_mounted);

// f64::total_cmp
static int timers_total_cmp(double a, double b) {
    int64_t x = (int64_t)double_bits(a);
    int64_t y = (int64_t)double_bits(b);
    x ^= (int64_t)(((uint64_t)(x >> 63)) >> 1);
    y ^= (int64_t)(((uint64_t)(y >> 63)) >> 1);
    return (x > y) - (x < y);
}

// Whether a timer comes before another: the earlier time first, then the earlier mount.
static bool timers_sooner(double at, uint64_t order, double best_at, uint64_t best_order) {
    int by_time = timers_total_cmp(at, best_at);
    return by_time < 0 || (by_time == 0 && order < best_order);
}

// The position of a def's row in `component_def_timers`, which is sorted by def.
static bool timers_def_row(const struct plan *p, uint32_t def, uint32_t *at) {
    uint32_t low = 0, high = p->component_def_timers.count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        uint32_t found = p->component_def_timers.at[middle].def;
        if (found == def) {
            *at = middle;
            return true;
        }
        if (found < def)
            low = middle + 1;
        else
            high = middle;
    }
    return false;
}

// The steps of a gate or key. A body that does not resolve is a malformed trap.
static bool timers_code(struct state_state *state, const struct plan *p, bool on, struct plan_code code,
                        struct core_eval_step_list *out, struct action_fault_u32_event_error_trap *error) {
    if (!on) {
        *out = (struct core_eval_step_list){};
        return true;
    }
    struct slice text = {};
    if (!mounted_bodies_resolve(&state->bodies, p, code, out, &text)) {
        *error = (struct action_fault_u32_event_error_trap){
            .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP,
            .trap = {TRAP_MALFORMED, .malformed = {.pc = 0}},
        };
        return false;
    }
    *out = core_eval_step_list_clone(*out);
    return true;
}

// The action of a timer's own turn settles with no hook.
static bool timers_step_settled(void *context, struct core_turn *turn, struct state_state *state,
                                struct core_fault *error) {
    (void)context;
    (void)turn;
    (void)state;
    (void)error;
    return true;
}

// timers.rs:286-360
bool timers_step(struct state_session *session, size_t index, bool live, double cutoff, struct u32_list *out,
                 struct action_fault_u32_event_error_trap *error) {
    struct state_state *state = mounted_state_as_mut(&session->state);
    if (!state) {
        *error = (struct action_fault_u32_event_error_trap){
            .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
        return false;
    }
    struct size_slice_option_pair key = {index, {}};
    struct instances_context_plan_value context = instances_context_plan_value_default();
    if (index >= state->timers.count) {
        const struct size_slice_pair_timers_instance_map_entry *best = nullptr;
        EACH (entry, state->instance_timers) {
            if (entry->key.first != index || !entry->value.slot.armed || !isfinite(entry->value.slot.next_ms))
                continue;
            if (!best
                || timers_sooner(entry->value.slot.next_ms, entry->value.order, best->value.slot.next_ms,
                                 best->value.order))
                best = entry;
        }
        if (!best) {
            *out = (struct u32_list){};
            return true;
        }
        key = (struct size_slice_option_pair){index, {true, best->key.second}};
        context = instances_context_plan_value_clone(&best->value.context);
    }
    const struct timers_row *row = &session->plan->timers.at[index];
    bool once = row->once || row->change;
    bool is_frame = row->frame;
    uint32_t action = row->action;
    struct f64_option old_change_key = state->change_key;
    struct timer_slot *slot = timers_slot_mut(state, key);
    if (!slot) {
        *error = (struct action_fault_u32_event_error_trap){
            .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
        return false;
    }
    double nominal = slot->next_ms;
    double interval = timer_slot_interval(slot, row);
    struct plan_value_option old_key = plan_value_option_clone(slot->current_key);
    uint64_t next_k = slot->frame_k == UINT64_MAX ? UINT64_MAX : slot->frame_k + 1;
    double next_ms;
    if (once)
        next_ms = INFINITY;
    else if (live)
        next_ms = timers_beat_after(nominal, interval, fmax(session->now_ms, cutoff));
    else if (is_frame)
        next_ms = timers_virtual_frame(slot->frame_base, next_k);
    else
        next_ms = nominal + interval;
    if (!once && (!isfinite(next_ms) || next_ms <= nominal)) {
        *error = (struct action_fault_u32_event_error_trap){
            .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_CLOCK_OUT_OF_RANGE};
        return false;
    }
    slot->next_ms = next_ms;
    if (is_frame && !live)
        slot->frame_k = next_k;
    slot->rearmed_live = false;
    state->change_key = (struct f64_option){true, nominal};
    struct u32_list fired = {};
    struct action_fault_u32_event_error_trap fault = {};
    bool ok = state_session_invoke(session, action, (struct plan_value_list){}, context, timers_step_settled,
                                   nullptr, &fired, &fault);
    state = mounted_state_as_mut(&session->state);
    if (state)
        state->change_key = old_change_key;
    if (live && !once && ok) {
        double done = session->now_ms;
        state = mounted_state_as_mut(&session->state);
        if (state) {
            if (key.second.some) {
                struct timers_instance *t = size_slice_pair_timers_instance_map_get(
                    state->instance_timers, (struct size_slice_pair){index, key.second.value});
                if (t)
                    t->fired = (struct f64_option){true, nominal};
            }
            struct timer_slot *again = timers_slot_mut(state, key);
            if (again && again->armed) {
                if (plan_value_option_equal(again->current_key, old_key) && again->next_ms == next_ms) {
                    again->next_ms = timers_beat_after(nominal, interval, fmax(done, cutoff));
                } else {
                    again->rearmed_live = true;
                    // A changed key can bring another interval.
                    again->next_ms = done + timer_slot_interval(again, &session->plan->timers.at[index]);
                }
            }
        }
    }
    if (!ok) {
        *error = fault;
        return false;
    }
    *out = fired;
    return true;
}

// timers.rs:363-382
void timers_reschedule_live(const struct timers_row *row, struct timer_slot *slot, double nominal,
                            double done, double cutoff, double frame_ms) {
    if (row->once || row->change || !slot->armed)
        return;
    double interval = timer_slot_interval(slot, row);
    if (row->frame && frame_ms > 0.0) {
        // The frame it ran in began the next beat, however long its action took.
        slot->next_ms = cutoff + frame_ms;
    } else if (slot->rearmed_live) {
        slot->next_ms = done + interval;
    } else {
        slot->next_ms = timers_beat_after(nominal, interval, fmax(done, cutoff));
    }
}

// A frame timer that beats within `reach` after `at` beats at `at`.
static void timers_meet(struct timer_slot *slot, double at, double reach) {
    if (slot->next_ms > at && slot->next_ms <= at + reach)
        slot->next_ms = at;
}

// timers.rs:387-395
void timers_meet_frame(struct state_state *state, const struct plan *plan, double at, double reach) {
    for (size_t i = 0; i < state->timers.count; i++) {
        if (plan->timers.at[i].frame)
            timers_meet(&state->timers.at[i], at, reach);
    }
    EACH (entry, state->instance_timers) {
        if (plan->timers.at[entry->key.first].frame)
            timers_meet(&entry->value.slot, at, reach);
    }
}

// timers.rs:413-430
struct instances_instances_plan_value_ref_list timers_instance_lives(struct state_state *state,
                                                                     const struct region_change *change) {
    if (!state->region.some)
        return (struct instances_instances_plan_value_ref_list){};
    const struct region_change *outer = change;
    const struct forest_changes *windows = nullptr;
    if (change && change->kind == REGION_CHANGE_WITH_WINDOWS) {
        const struct region_change_option_forest_changes_pair *pair = change->with_windows.at;
        outer = pair->first.some ? &pair->first.value : nullptr;
        windows = &pair->second;
    }
    return timers_staged_lives(&state->region.value, outer, windows);
}

// timers.rs:432-450
struct instances_instances_plan_value_ref_list timers_staged_lives(struct mounted_region *region,
                                                                   const struct region_change *outer,
                                                                   const struct forest_changes *windows) {
    const struct instances_instances_plan_value *first = &region->live;
    if (outer && outer->kind == REGION_CHANGE_WHOLE) {
        first = &outer->whole.live;
    } else if (outer && outer->kind == REGION_CHANGE_ROWS && region->rows.some) {
        const struct instances_instances_plan_value *staged =
            region->rows.value.first.fns->staged(outer->rows);
        if (staged)
            first = staged;
    }
    struct instances_instances_plan_value_ref_list live = {};
    PUSH(&live, first);
    const struct windows *lists = mounted_region_windows(region);
    if (lists)
        EXTEND(&live, windows_lives(lists, windows));
    return live;
}

// timers.rs:453-464
bool timers_boot_instances(const struct plan *plan, struct state_state *state,
                           struct size_core_data_question_map questions,
                           struct action_fault_u32_event_error_trap *error) {
    if (plan->component_def_timers.count == 0)
        return true;
    struct instances_instances_plan_value_ref_list lives = timers_instance_lives(state, nullptr);
    struct size_slice_pair_timers_instance_map mounted = {};
    TRY(timers_mount(plan, state, lives, (struct size_core_data_question_map_option){true, questions},
                     &mounted, error));
    state->instance_timers = mounted;
    return true;
}

// timers.rs:467-482
bool timers_mount(const struct plan *p, struct state_state *state,
                  struct instances_instances_plan_value_ref_list live,
                  struct size_core_data_question_map_option questions,
                  struct size_slice_pair_timers_instance_map *out,
                  struct action_fault_u32_event_error_trap *error) {
    return timers_reconcile(p, state, live, (struct size_plan_value_map){},
                            (struct slice_u32_plan_value_map_map){}, questions, state->now_ms, out, error);
}

// timers.rs:486-510
struct u32_size_pair_list timers_mount_path(const struct plan *p,
                                                   const struct instances_context_plan_value *context) {
    struct u32_size_pair_list path = {};
    struct schedule_site_size_pair_list sites = instances_context_plan_value_mount_sites(context);
    EACH (entry, sites) {
        struct u32_option parent = {};
        uint32_t order = 0;
        switch (entry->first.kind) {
        case SCHEDULE_SITE_USE: {
            const struct component_uses_row *site = &p->component_uses.at[entry->first.use];
            parent = site->parent;
            order = site->order;
            break;
        }
        case SCHEDULE_SITE_BRANCH: {
            const struct regions_row *site = &p->regions.at[entry->first.branch];
            parent = site->parent;
            order = site->order;
            break;
        }
        default:
            UNREACHABLE("a mount site is a component use or a region branch");
        }
        PUSH(&path, {order, entry->second});
        while (parent.some) {
            struct nodes_row node = plan_node(p, parent.value);
            PUSH(&path, {node.order, 0});
            parent = node.parent;
        }
    }
    REVERSE(&path);
    return path;
}

// Orders mounted timers by their path, then by their key.
static int timers_mounted_order(const void *a, const void *b) {
    const struct timers_mounted *x = a;
    const struct timers_mounted *y = b;
    int by_path = u32_size_pair_list_compare(x->path, y->path);
    return by_path ? by_path : size_slice_pair_compare(x->key, y->key);
}

// timers.rs:516-601
bool timers_reconcile(const struct plan *p, struct state_state *state,
                      struct instances_instances_plan_value_ref_list live, struct size_plan_value_map changes,
                      struct slice_u32_plan_value_map_map locals,
                      struct size_core_data_question_map_option questions, double now_ms,
                      struct size_slice_pair_timers_instance_map *out,
                      struct action_fault_u32_event_error_trap *error) {
    struct size_slice_pair_timers_instance_map next = {};
    struct timers_mounted_list mounted = {};
    uint64_t last = 0;
    EACH (instances, live) {
        struct slice_u32_instances_context_plan_value_triple_list uses =
            instances_instances_plan_value_component_uses(*instances, locals);
        EACH (use, uses) {
            struct slice address = use->first;
            uint32_t def = p->component_uses.at[use->second].def;
            uint32_t at = 0;
            if (!timers_def_row(p, def, &at))
                continue;
            const struct component_def_timers_row *row = &p->component_def_timers.at[at];
            for (uint32_t i = row->timers.start; i < row->timers.start + row->timers.len; i++) {
                size_t index = i;
                struct size_slice_pair key = {index, address};
                const struct timers_row *t = &p->timers.at[index];
                struct timers_instance timer = {};
                struct timers_instance *old =
                    size_slice_pair_timers_instance_map_get(state->instance_timers, key);
                if (old) {
                    if (old->order > last)
                        last = old->order;
                    timer = timers_instance_clone(old);
                } else {
                    bool immediate = !(t->gated || t->keyed || t->change);
                    PUSH(&mounted, {timers_mount_path(p, &use->third), key});
                    struct core_eval_step_list gate = {};
                    struct core_eval_step_list key_steps = {};
                    if (!timers_code(state, p, t->gated, t->gate, &gate, error))
                        return false;
                    if (!timers_code(state, p, t->keyed, t->key, &key_steps, error))
                        return false;
                    double next_ms = INFINITY;
                    if (immediate && t->frame)
                        next_ms = timers_virtual_frame(now_ms, 1);
                    else if (immediate)
                        next_ms = now_ms + timers_row_interval(t);
                    timer = (struct timers_instance){
                        .slot =
                            {
                                .computed_ms = 0.0,
                                .gate = gate,
                                .key = key_steps,
                                .armed = immediate,
                                .next_ms = next_ms,
                                .frame_base = now_ms,
                                .frame_k = 1,
                                .rearmed_live = false,
                            },
                        .order = 0,
                    };
                }
                timer.context = instances_context_plan_value_clone(&use->third);
                if (t->gated || t->keyed) {
                    struct image scope = image_new(0, state, changes);
                    scope.questions = questions;
                    scope.context = instances_context_plan_value_clone(&use->third);
                    struct timer_update_option update = {};
                    TRY(timers_transition(p, state, index, &timer.slot, &scope, now_ms, &update, error));
                    if (update.some)
                        timers_apply_update(&timer.slot, update.value);
                }
                size_slice_pair_timers_instance_map_put(&next, key, timer);
            }
        }
    }
    // Addresses sort by key. Assign a position only on mount so moving a row
    // never changes the order of simultaneous callbacks.
    SORT(&mounted, timers_mounted_order);
    EACH (entry, mounted) {
        last += 1;
        size_slice_pair_timers_instance_map_get(next, entry->key)->order = last;
    }
    *out = next;
    return true;
}

// timers.rs:604-612
struct f64_size_pair_option timers_instance_due(struct size_slice_pair_timers_instance_map timers,
                                                const struct plan *plan, bool pending) {
    bool found = false;
    double best_at = 0.0;
    uint64_t best_order = 0;
    size_t best_index = 0;
    EACH (entry, timers) {
        size_t index = entry->key.first;
        if (!entry->value.slot.armed || !isfinite(entry->value.slot.next_ms))
            continue;
        if (pending && plan->timers.at[index].wait == 2)
            continue;
        double at = entry->value.slot.next_ms;
        if (!found || timers_sooner(at, entry->value.order, best_at, best_order)) {
            found = true;
            best_at = at;
            best_order = entry->value.order;
            best_index = index;
        }
    }
    if (!found)
        return (struct f64_size_pair_option){};
    return (struct f64_size_pair_option){true, {best_at, best_index}};
}
