// plan/src/builder/timers.rs
#include "../plan.h"

static uint32_t plan_builder_timer_row(struct plan_builder *self, uint32_t interval_ms, uint32_t action,
                                       bool once, bool frame);

// timers.rs:5-7
uint32_t plan_builder_timer(struct plan_builder *self, uint32_t interval_ms, uint32_t action, bool once) {
    return plan_builder_timer_row(self, interval_ms, action, once, false);
}

// timers.rs:10-12
uint32_t plan_builder_frame_timer(struct plan_builder *self, uint32_t action) {
    return plan_builder_timer_row(self, 0, action, false, true);
}

// timers.rs:15-19
uint32_t plan_builder_change_task(struct plan_builder *self, uint32_t action) {
    uint32_t id = plan_builder_timer_row(self, 0, action, true, false);
    self->plan.timers.at[id].change = true;
    return id;
}

// timers.rs:21-46
static uint32_t plan_builder_timer_row(struct plan_builder *self, uint32_t interval_ms, uint32_t action,
                                       bool once, bool frame) {
    struct plan_value always_value = {.kind = PLAN_VALUE_BOOL, .bool_ = true};
    struct plan_code always = plan_builder_constant(self, &always_value);
    struct str_id name = plan_builder_str(self, TEXT(""));
    struct timers_row row = {
        .change = false,
        .interval_ms = interval_ms,
        .wait = 0,
        .max_ms = 0,
        .tolerance_ms = 0,
        .action = action,
        .once = once,
        .frame = frame,
        .name = name,
        .gated = false,
        .gate = always,
        .keyed = false,
        .key = always,
    };
    PUSH(&self->plan.timers, row);
    return self->plan.timers.count - 1;
}

// timers.rs:49-53
void plan_builder_set_timer_wait(struct plan_builder *self, uint32_t timer, uint8_t wait, uint32_t max_ms) {
    struct timers_row *row = &self->plan.timers.at[timer];
    row->wait = wait;
    row->max_ms = max_ms;
}

// timers.rs:56-58
void plan_builder_set_timer_tolerance(struct plan_builder *self, uint32_t timer, uint32_t tolerance_ms) {
    self->plan.timers.at[timer].tolerance_ms = tolerance_ms;
}

// timers.rs:61-63
void plan_builder_set_timer_name(struct plan_builder *self, uint32_t timer, struct slice name) {
    struct str_id name_id = plan_builder_str(self, name);
    self->plan.timers.at[timer].name = name_id;
}

// timers.rs:66-76
void plan_builder_set_timer_gate(struct plan_builder *self, uint32_t timer, struct plan_code_option gate,
                                 struct plan_code_option key) {
    struct timers_row *row = &self->plan.timers.at[timer];
    if (gate.some) {
        row->gated = true;
        row->gate = gate.value;
    }
    if (key.some) {
        row->keyed = true;
        row->key = key.value;
    }
}

// timers.rs:80-84
uint32_t plan_builder_computed_timer(struct plan_builder *self, struct plan_code delay, uint32_t action,
                                     bool once) {
    uint32_t timer = plan_builder_timer(self, 0, action, once);
    struct timer_delays_row row = {.timer = timer, .delay = delay};
    PUSH(&self->plan.timer_delays, row);
    return timer;
}

// timers.rs:87-91
void plan_builder_component_def_timers(struct plan_builder *self, uint32_t def, struct timers_range timers) {
    struct component_def_timers_row row = {.def = def, .timers = timers};
    PUSH(&self->plan.component_def_timers, row);
}
