// engine/core-plan/src/state/mount.rs
#include "../core-plan.h"

// mount.rs:1118-1123
bool mount_windowed_parent(const struct plan *plan, uint32_t parent) {
    return lists_enabled(plan, parent);
}

// Apply a valid setting in declaration order, before any dependent initializer,
// route guard or first render. A stale type takes the declared default.
// mount.rs:1128-1141
struct plan_value_option mount_restored_setting(const struct plan *plan, struct state_state *state,
                                                size_t index) {
    if (!state->settings)
        return (struct plan_value_option){};
    const struct slots_row *row = &plan->slots.at[index];
    if (!row->persist || row->owner.some)
        return (struct plan_value_option){};
    struct plan_value_option loaded = state->settings->load(state->settings->self, plan, (uint32_t)index);
    if (!loaded.some || !plan_value_conforms(&loaded.value, plan, row->ty))
        return (struct plan_value_option){};
    return loaded;
}
