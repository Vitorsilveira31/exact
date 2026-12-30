// engine/core-link/src/style.rs
#include "core-link.h"

// style.rs:359-365
struct slice_u32_x2_pair_list style_theme_pairs(const struct plan *plan) {
    struct slice_u32_x2_pair_list out = {};
    EACH (row, plan->theme) {
        if (row->kind != 0 || row->slices.len != 0)
            continue;
        struct slice name = plan_str(plan, row->name);
        struct u32_x2_option colour = style_literal_role(plan, name);
        if (colour.some) {
            PUSH(&out, {name, colour.value});
        }
    }
    return out;
}
