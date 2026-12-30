// engine/core-plan/src/state/timers.rs
#include "../core-plan.h"

const double FRAME_MS = 16.666666666666668;

// timers.rs:8-14
double timers_row_interval(const struct timers_row *row) {
    return row->frame ? FRAME_MS : (double)row->interval_ms;
}

// timers.rs:19-21
double timers_virtual_frame(double base, uint64_t k) {
    return base + (double)k * 1000.0 / 60.0;
}

// timers.rs:42-48
double timer_slot_interval(const struct timer_slot *self, const struct timers_row *row) {
    if (row->interval_ms == 0 && !row->frame)
        return self->computed_ms;
    return timers_row_interval(row);
}

static bool timers_fail(enum action_fault_u32_event_error_trap_kind kind,
                        struct action_fault_u32_event_error_trap *error) {
    *error = (struct action_fault_u32_event_error_trap){.kind = kind};
    return false;
}

static bool timers_trap(struct trap trap, struct action_fault_u32_event_error_trap *error) {
    *error = (struct action_fault_u32_event_error_trap){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP,
                                                        .trap = trap};
    return false;
}

// timers.rs:62-110
bool timers_init(const struct plan *p,
                 bool (*lower)(struct u8_list, struct core_eval_step_list *out, struct slice *error),
                 struct state_state *state, struct size_core_data_question_map questions,
                 struct slice *error) {
    size_t root = plan_root_timers(p);
    if (!root)
        return true;
    double now = state->now_ms;
    struct timer_slot_list slots = {};
    for (size_t i = 0; i < root; i++) {
        const struct timers_row *row = &p->timers.at[i];
        bool immediate = !(row->gated || row->keyed || row->change);
        struct core_eval_step_list gate = {};
        struct core_eval_step_list key = {};
        if (row->gated && !lower(plan_code_at(p, row->gate), &gate, error))
            return false;
        if (row->keyed && !lower(plan_code_at(p, row->key), &key, error))
            return false;
        double next_ms = INFINITY;
        if (immediate)
            next_ms = row->frame ? timers_virtual_frame(now, 1) : now + timers_row_interval(row);
        struct timer_slot slot = {
            .computed_ms = 0.0,
            .gate = gate,
            .key = key,
            .armed = immediate,
            .next_ms = next_ms,
            .frame_base = now,
            .frame_k = 1,
            .rearmed_live = false,
        };
        PUSH(&slots, slot);
    }
    state->timers = slots;
    struct size_plan_value_map changes = {};
    struct timer_update_list updates = {};
    struct action_fault_u32_event_error_trap gate_error = {};
    if (!timers_gate_step(p, state, changes, (struct size_core_data_question_map_option){true, questions},
                          now, &updates, &gate_error)) {
        struct builder b = {};
        put(&b, TEXT("timer boot: "));
        action_fault_u32_event_error_trap_debug(&b, &gate_error);
        *error = built(&b);
        return false;
    }
    timers_apply(&state->timers, updates);
    return true;
}

// timers.rs:114-140
bool timers_gate_step(const struct plan *p, struct state_state *state, struct size_plan_value_map changes,
                      struct size_core_data_question_map_option questions, double now_ms,
                      struct timer_update_list *out, struct action_fault_u32_event_error_trap *error) {
    if (!state->timers.count) {
        *out = (struct timer_update_list){};
        return true;
    }
    struct timer_update_list updates = {};
    struct image_option scope = {};
    // The rows and the slots pair up in order, as `zip` pairs them.
    for (size_t i = 0; i < p->timers.count && i < state->timers.count; i++) {
        const struct timers_row *row = &p->timers.at[i];
        if (!(row->gated || row->keyed))
            continue;
        if (!scope.some) {
            // `Image<'_, DATA>` in the signatures of this file has the default SELECT, 0.
            scope = (struct image_option){true, image_new(0, state, changes)};
            scope.value.questions = questions;
        }
        struct timer_update_option update = {};
        if (!timers_transition(p, state, i, &state->timers.at[i], &scope.value, now_ms, &update, error))
            return false;
        if (update.some)
            PUSH(&updates, update.value);
    }
    *out = updates;
    return true;
}

// timers.rs:145-224
bool timers_transition(const struct plan *p, struct state_state *state, size_t index,
                       const struct timer_slot *slot, struct image *scope, double now_ms,
                       struct timer_update_option *out, struct action_fault_u32_event_error_trap *error) {
    const struct timers_row *row = &p->timers.at[index];
    if (!state->run)
        return timers_fail(ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER, error);
    struct core_eval_scope eval = image_as_core_eval_scope(0, scope);
    bool on = true;
    if (row->gated) {
        struct plan_value gate = {};
        struct trap trap = {};
        if (!state_eval(state->run, slot->gate, p, &eval, &gate, &trap))
            return timers_trap(trap, error);
        on = gate.kind == PLAN_VALUE_BOOL && gate.bool_;
    }
    struct plan_value_option key = {};
    if (row->keyed && on) {
        // Scalar equality treats signed zeros alike and compares text by bytes.
        struct plan_value value = {};
        struct trap trap = {};
        if (!state_eval(state->run, slot->key, p, &eval, &value, &trap))
            return timers_trap(trap, error);
        switch (value.kind) {
        case PLAN_VALUE_NUMBER:
            if (!isfinite(value.number))
                return timers_trap((struct trap){.kind = TRAP_NON_FINITE_KEY, .non_finite_key = {.pc = 0}},
                                   error);
            key = (struct plan_value_option){true, value};
            break;
        case PLAN_VALUE_BOOL:
        case PLAN_VALUE_STR:
            key = (struct plan_value_option){true, value};
            break;
        default:
            return timers_trap(
                (struct trap){.kind = TRAP_TYPE_MISMATCH, .type_mismatch = {.pc = 0, .op = OPCODE_RETURN}},
                error);
        }
    }
    if (slot->armed == on && plan_value_option_equal(slot->current_key, key)) {
        *out = (struct timer_update_option){};
        return true;
    }
    double computed_ms = 0.0;
    double next_ms;
    if (!on) {
        next_ms = INFINITY;
    } else if (row->change && row->interval_ms == 0) {
        next_ms = state->change_key.some ? state->change_key.value : now_ms;
    } else if (row->frame) {
        next_ms = timers_virtual_frame(now_ms, 1);
    } else {
        double interval = timers_row_interval(row);
        if (row->interval_ms == 0) {
            struct plan_code_option code = plan_delay_for_timer(p, (uint32_t)index);
            if (!code.some)
                return timers_fail(ACTION_FAULT_U32_EVENT_ERROR_TRAP_TASK_INTERVAL, error);
            struct slice resolve_error = {};
            struct core_eval_step_list delay = {};
            if (!mounted_bodies_resolve(&state->bodies, p, code.value, &delay, &resolve_error))
                return timers_trap((struct trap){.kind = TRAP_MALFORMED, .malformed = {.pc = 0}}, error);
            struct plan_value ms = {};
            struct trap trap = {};
            if (!state_eval(state->run, delay, p, &eval, &ms, &trap))
                return timers_trap(trap, error);
            if (ms.kind != PLAN_VALUE_NUMBER)
                return timers_fail(ACTION_FAULT_U32_EVENT_ERROR_TRAP_TASK_INTERVAL, error);
            // Rounding up keeps a timer from firing early. A one-shot below 1 is a deadline
            // that has passed. An interval below 1 is a fault (LLP 1172.013 step 7).
            double whole = fmax(ceil(ms.number), 1.0);
            if (!isfinite(ms.number) || whole > (double)UINT32_MAX || (!row->once && ms.number < 1.0))
                return timers_fail(ACTION_FAULT_U32_EVENT_ERROR_TRAP_TASK_INTERVAL, error);
            computed_ms = whole;
            interval = whole;
        }
        next_ms = now_ms + interval;
    }
    struct timer_update update = {
        .computed_ms = computed_ms,
        .index = index,
        .armed = on,
        .key = key,
        .next_ms = next_ms,
        .frame_base = now_ms,
    };
    *out = (struct timer_update_option){true, update};
    return true;
}

// timers.rs:226-230
void timers_apply(struct timer_slot_list *timers, struct timer_update_list updates) {
    EACH (u, updates)
        timers_apply_update(&timers->at[u->index], *u);
}

// timers.rs:232-243
void timers_apply_update(struct timer_slot *slot, struct timer_update u) {
    slot->computed_ms = u.computed_ms;
    slot->armed = u.armed;
    slot->current_key = u.key;
    slot->next_ms = u.next_ms;
    slot->frame_base = u.frame_base;
    slot->frame_k = 1;
    slot->rearmed_live = false;
}

// `f64::total_cmp` for times that are finite: -0.0 sorts before 0.0.
static int timers_total_cmp(double a, double b) {
    if (a < b)
        return -1;
    if (a > b)
        return 1;
    if (signbit(a) == signbit(b))
        return 0;
    return signbit(a) ? -1 : 1;
}

// The order of `timers_due`: the time, then the timers whose wait is not 4, then the index.
static int timers_due_compare(double a, size_t ia, struct f64_size_pair b, const struct plan *plan) {
    int by_time = timers_total_cmp(a, b.first);
    if (by_time)
        return by_time;
    bool a_wait = plan->timers.at[ia].wait == 4;
    bool b_wait = plan->timers.at[b.second].wait == 4;
    if (a_wait != b_wait)
        return a_wait ? 1 : -1;
    return (ia > b.second) - (ia < b.second);
}

// timers.rs:245-257
struct f64_size_pair_option timers_due(struct timer_slot_list timers, const struct plan *plan, bool pending) {
    struct f64_size_pair_option best = {};
    for (size_t i = 0; i < timers.count; i++) {
        const struct timer_slot *t = &timers.at[i];
        if (!t->armed || !isfinite(t->next_ms))
            continue;
        if (pending && plan->timers.at[i].wait == 2)
            continue;
        if (best.some && timers_due_compare(t->next_ms, i, best.value, plan) >= 0)
            continue;
        best = (struct f64_size_pair_option){true, {t->next_ms, i}};
    }
    return best;
}

// timers.rs:260-269
double timers_beat_after(double beat, double interval, double t) {
    double k = fmax(floor((t - beat) / interval) + 1.0, 1.0);
    while (k > 1.0 && beat + (k - 1.0) * interval > t)
        k -= 1.0;
    while (beat + k * interval <= t)
        k += 1.0;
    return beat + k * interval;
}

// timers.rs:274-281
struct timer_slot *timers_slot_mut(struct state_state *state, struct size_slice_option_pair key) {
    if (!key.second.some)
        return key.first < state->timers.count ? &state->timers.at[key.first] : nullptr;
    struct timers_instance *t = size_slice_pair_timers_instance_map_get(
        state->instance_timers, (struct size_slice_pair){key.first, key.second.value});
    return t ? &t->slot : nullptr;
}
