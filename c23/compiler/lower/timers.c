// contract/lower/src/timers.rs
#include "lower.h"

// Whether `ms` is a whole number of milliseconds, from `least` up to the largest u32.
static bool timers_whole(double ms, double least) {
    return isfinite(ms) && trunc(ms) == ms && ms >= least && ms <= 4294967295.0;
}

// The plan code of an optional expression; `out` is absent when the expression is not written.
static bool timers_code(struct lower_lowerer *self, const struct expr_option *e,
                        const struct types_scope *scope, struct plan_code_option *out,
                        struct lower_error_list *error) {
    *out = (struct plan_code_option){};
    if (!e->some)
        return true;
    struct lower_error refusal;
    struct plan_code code;
    if (!lower_lowerer_expr_code(self, &e->value, scope, 0, &code, &refusal)) {
        *error = LIST_OF(struct lower_error_list, refusal);
        return false;
    }
    *out = (struct plan_code_option){true, code};
    return true;
}

static bool timers_wait_invalid(struct syntax_span span, struct lower_error_list *error) {
    *error =
        error_err_one(TEXT("lower-timer-wait"),
                      TEXT("Use one `wait=frame|update|scrollend|idle` with optional `max=1..4294967295` for "
                           "scrollend or idle, or `tolerance=0..4294967295`. Values must be literal whole "
                           "milliseconds; specify each option once"),
                      span);
    return false;
}

// timers.rs:11-31
bool timers_timer_interval(const struct task *t, double ms, uint32_t *out, struct lower_error_list *error) {
    if (timers_whole(ms, 1.0)) {
        *out = (uint32_t)ms;
        return true;
    }
    struct slice word = t->kind == TASK_KIND_EVERY ? TEXT("every") : TEXT("after");
    struct slice hint = TEXT("");
    if (t->kind == TASK_KIND_AFTER && ms < 1.0)
        hint = TEXT(
            ": write `after(1, …)`, the soonest, which runs a commit after the one that armed it, as the "
            "web's `setTimeout(f, 0)` runs after the current task");
    else if (t->kind == TASK_KIND_EVERY && ms < 1.0)
        hint = TEXT(": a tick each display frame is `every(frame, …)`");
    else if (ms > 4294967295.0)
        hint = TEXT(". Use at most 4,294,967,295 ms");
    *error = error_err_one(
        TEXT("lower-timer-interval"),
        format("`{}` needs a whole number of milliseconds, at least 1; given {}{}", word, ms, hint),
        t->timer.third);
    return false;
}

// timers.rs:35-40
bool lower_lowerer_timers(struct lower_lowerer *self, const struct types_scope *scope,
                          struct lower_error_list *error) {
    EACH (t, self->root->tasks)
        TRY(lower_lowerer_task(self, t, scope, error));
    return true;
}

// timers.rs:44-58
bool lower_lowerer_def_timers(struct lower_lowerer *self, uint32_t def, struct task_list tasks,
                              const struct types_scope *scope, struct lower_error_list *error) {
    uint32_t start = plan_builder_plan(&self->b)->timers.count;
    EACH (t, tasks)
        TRY(lower_lowerer_task(self, t, scope, error));
    uint32_t len = plan_builder_plan(&self->b)->timers.count - start;
    plan_builder_component_def_timers(&self->b, def, (struct timers_range){start, len});
    return true;
}

// timers.rs:61-156
bool lower_lowerer_task(struct lower_lowerer *self, const struct task *t, const struct types_scope *scope,
                        struct lower_error_list *error) {
    uint32_t action = self->actions.at[*slice_size_map_get(self->action_names, t->timer.second)];
    bool computed = false;
    uint32_t id;
    if (t->kind == TASK_KIND_CHANGE) {
        if (!t->key.some || t->options.count) {
            *error =
                error_err_one(TEXT("lower-change-task"),
                              TEXT("`change(action)` requires `task NAME [when COND] key=EXPR` and takes no "
                                   "scheduling options"),
                              t->span);
            return false;
        }
        id = plan_builder_change_task(&self->b, action);
    } else if (t->kind == TASK_KIND_FRAME) {
        id = plan_builder_frame_timer(&self->b, action);
    } else if (t->timer.first.kind == EXPR_NUMBER) {
        uint32_t ms;
        if (!timers_timer_interval(t, t->timer.first.number.value, &ms, error))
            return false;
        id = plan_builder_timer(&self->b, ms, action, t->kind == TASK_KIND_AFTER);
    } else {
        struct plan_code delay;
        struct lower_error refusal;
        if (!lower_lowerer_expr_code(self, &t->timer.first, scope, 0, &delay, &refusal)) {
            *error = LIST_OF(struct lower_error_list, refusal);
            return false;
        }
        struct task delayed = task_clone(t);
        PUSH(&self->cx.delays, delayed);
        computed = true;
        id = plan_builder_computed_timer(&self->b, delay, action, t->kind == TASK_KIND_AFTER);
    }

    uint8_t wait = 0;
    uint32_t maximum = 0;
    uint32_t tolerance = 0;
    struct slice_set seen = {};
    EACH (o, t->options) {
        if (!slice_set_add(&seen, o->first))
            return timers_wait_invalid(o->third, error);
        if (slice_is(o->first, "wait") && o->second.kind == EXPR_IDENT) {
            struct slice word = o->second.ident.name;
            if (slice_is(word, "frame"))
                wait = 1;
            else if (slice_is(word, "update"))
                wait = 2;
            else if (slice_is(word, "scrollend"))
                wait = 3;
            else if (slice_is(word, "idle"))
                wait = 4;
            else
                return timers_wait_invalid(o->third, error);
        } else if (slice_is(o->first, "max") && o->second.kind == EXPR_NUMBER
                   && timers_whole(o->second.number.value, 1.0)) {
            maximum = (uint32_t)o->second.number.value;
        } else if (slice_is(o->first, "tolerance") && o->second.kind == EXPR_NUMBER
                   && timers_whole(o->second.number.value, 0.0)) {
            tolerance = (uint32_t)o->second.number.value;
        } else {
            return timers_wait_invalid(o->third, error);
        }
    }
    if ((tolerance != 0 && (wait != 0 || t->kind == TASK_KIND_FRAME))
        || (wait != 0 && t->kind == TASK_KIND_FRAME) || (maximum != 0 && wait < 3)) {
        *error =
            error_err_one(TEXT("lower-timer-wait"),
                          TEXT("Use `wait=` on a millisecond timer and `max=` only with scrollend or idle. "
                               "Positive `tolerance=` is an alternative to `wait=`, and cannot be used on a "
                               "frame task"),
                          t->timer.third);
        return false;
    }
    plan_builder_set_timer_wait(&self->b, id, wait, maximum);
    plan_builder_set_timer_tolerance(&self->b, id, tolerance);
    plan_builder_set_timer_name(&self->b, id, t->name);

    struct plan_code_option gate = {};
    if (!timers_code(self, &t->gate, scope, &gate, error))
        return false;
    if (!gate.some && (t->key.some || computed)) {
        struct plan_value yes = {.kind = PLAN_VALUE_BOOL, .bool_ = true};
        gate = (struct plan_code_option){true, plan_builder_constant(&self->b, &yes)};
    }
    struct plan_code_option key = {};
    if (!timers_code(self, &t->key, scope, &key, error))
        return false;
    plan_builder_set_timer_gate(&self->b, id, gate, key);
    return true;
}

// The code of one playback argument, or the constant `fallback` when it is not written.
static bool sequences_code(struct lower_lowerer *self, const struct expr *e, const struct types_scope *scope,
                           struct plan_value fallback, struct plan_code *out,
                           struct lower_error_list *error) {
    if (!e) {
        *out = plan_builder_constant(&self->b, &fallback);
        return true;
    }
    struct lower_error refusal;
    if (!lower_lowerer_expr_code(self, e, scope, 0, out, &refusal)) {
        *error = LIST_OF(struct lower_error_list, refusal);
        return false;
    }
    return true;
}

// The root's action that a sequence's `ended=` names.
static uint32_t sequences_action(const struct lower_lowerer *self, struct slice name) {
    for (uint32_t i = 0; i < self->root->actions.count; i++)
        if (slice_equal(self->root->actions.at[i].name, name))
            return self->actions.at[i];
    UNREACHABLE("a sequence's `ended=` names an action of the root");
}

// timers.rs:162-207
bool lower_lowerer_sequences(struct lower_lowerer *self, struct sequence_list sequences,
                             const struct types_scope *scope, struct lower_error_list *error) {
    EACH (q, sequences) {
        struct plan_value always = {.kind = PLAN_VALUE_BOOL, .bool_ = true};
        struct plan_value zero = {.kind = PLAN_VALUE_NUMBER, .number = 0.0};
        bool gated = q->gate.some || q->key.some;
        struct plan_code gate, key, tracks, bpm, from, count_in, clock, clock_out;
        if (!sequences_code(self, q->gate.some ? &q->gate.value : nullptr, scope, always, &gate, error))
            return false;
        if (!sequences_code(self, q->key.some ? &q->key.value : nullptr, scope, always, &key, error))
            return false;
        if (!sequences_code(self, &q->tracks, scope, zero, &tracks, error))
            return false;
        struct plan_value bpm_default = {.kind = PLAN_VALUE_NUMBER, .number = 120.0};
        if (!sequences_code(self, sequence_option(q, TEXT("bpm")), scope, bpm_default, &bpm, error))
            return false;
        if (!sequences_code(self, sequence_option(q, TEXT("from")), scope, zero, &from, error))
            return false;
        if (!sequences_code(self, sequence_option(q, TEXT("countIn")), scope,
                            plan_value_list((struct plan_value_list){}), &count_in, error))
            return false;
        if (!sequences_code(self, sequence_option(q, TEXT("clock")), scope, plan_value_str(TEXT("")), &clock,
                            error))
            return false;
        if (!sequences_code(self, sequence_option(q, TEXT("clockOut")), scope, plan_value_str(TEXT("")),
                            &clock_out, error))
            return false;
        struct u32_option ended = {};
        if (q->ended.some)
            ended = (struct u32_option){true, sequences_action(self, q->ended.value.first)};
        struct str_id name = plan_builder_str(&self->b, q->name);
        plan_builder_sequence(&self->b, (struct sequences_row){
                                            .name = name,
                                            .gated = gated,
                                            .gate = gate,
                                            .keyed = q->key.some,
                                            .key = key,
                                            .tracks = tracks,
                                            .bpm = bpm,
                                            .from = from,
                                            .count_in = count_in,
                                            .clock = clock,
                                            .clock_out = clock_out,
                                            .ended = ended,
                                        });
    }
    return true;
}
