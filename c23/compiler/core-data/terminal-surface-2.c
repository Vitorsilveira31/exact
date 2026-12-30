// engine/core-data/src/terminal_surface.rs
#include "core-data.h"

static struct plan_value_option terminal_field(void *context, struct slice name, uint32_t ty) {
    const struct core_data_terminal_surface_sample *sample = context;
    (void)ty;
    if (slice_is(name, "mode"))
        return (struct plan_value_option){true, plan_value_str(sample->mode)};
    if (slice_is(name, "images"))
        return (struct plan_value_option){true, plan_value_str(sample->images)};
    if (slice_is(name, "colors"))
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_NUMBER, .number = sample->colors}};
    if (slice_is(name, "log"))
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_NUMBER, .number = (double)sample->log}};
    if (slice_is(name, "printed"))
        return (struct plan_value_option){true, plan_value_str(sample->printed)};
    if (slice_is(name, "seq"))
        return (struct plan_value_option){true, {.kind = PLAN_VALUE_NUMBER, .number = (double)sample->seq}};
    return (struct plan_value_option){};
}

// terminal_surface.rs:36-48
struct plan_value_option terminal_surface_project(const struct plan *plan, uint32_t ty,
                                                  const struct core_data_terminal_surface_sample *sample) {
    return viewport_project_record(6, plan, ty, terminal_field, (void *)sample);
}
