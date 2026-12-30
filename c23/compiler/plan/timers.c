// plan/src/timers.rs
#include "plan.h"

// timers.rs:26-67
bool plan_validate_timers(const struct plan *self, struct plan_error *error) {
    // The delay rows are in timer order; each one matched by a timer is consumed.
    uint32_t delay = 0;
    for (uint32_t i = 0; i < self->timers.count; i++) {
        const struct timers_row *t = &self->timers.at[i];
        if (t->change
            && (!t->keyed || !t->once || t->frame || t->interval_ms != 0 || t->wait != 0 || t->max_ms != 0
                || t->tolerance_ms != 0)) {
            *error = (struct plan_error){.kind = PLAN_ERROR_TIMER_WAIT, .timer_wait = {i}};
            return false;
        }
        if ((t->tolerance_ms != 0 && (t->wait != 0 || t->frame)) || t->wait > 4 || (t->wait != 0 && t->frame)
            || (t->max_ms != 0 && t->wait < 3)) {
            *error = (struct plan_error){.kind = PLAN_ERROR_TIMER_WAIT, .timer_wait = {i}};
            return false;
        }
        if (t->frame && (t->interval_ms != 0 || t->once)) {
            *error = (struct plan_error){.kind = PLAN_ERROR_FRAME_TIMER, .frame_timer = {i}};
            return false;
        }
        if (!t->frame && !t->change && t->interval_ms == 0) {
            if (delay < self->timer_delays.count && self->timer_delays.at[delay].timer == i) {
                const struct timer_delays_row *row = &self->timer_delays.at[delay++];
                if (!(t->gated || t->keyed) || row->delay.len == 0) {
                    *error = (struct plan_error){.kind = PLAN_ERROR_TIMER_DELAY, .timer_delay = {i}};
                    return false;
                }
                continue;
            }
            *error = (struct plan_error){.kind = PLAN_ERROR_ZERO_INTERVAL, .zero_interval = {i}};
            return false;
        }
    }
    if (delay < self->timer_delays.count) {
        *error = (struct plan_error){.kind = PLAN_ERROR_TIMER_DELAY,
                                     .timer_delay = {self->timer_delays.at[delay].timer}};
        return false;
    }
    return true;
}
