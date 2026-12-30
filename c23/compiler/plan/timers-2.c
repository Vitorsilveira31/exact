// plan/src/timers.rs
#include "plan.h"

// timers.rs:18-24
struct plan_code_option plan_delay_for_timer(const struct plan *self, uint32_t timer) {
    // The rows are sorted by timer, so a binary search finds the one row for it.
    uint32_t low = 0, high = self->timer_delays.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        uint32_t key = self->timer_delays.at[mid].timer;
        if (key == timer)
            return (struct plan_code_option){true, self->timer_delays.at[mid].delay};
        if (key < timer)
            low = mid + 1;
        else
            high = mid;
    }
    return (struct plan_code_option){};
}
