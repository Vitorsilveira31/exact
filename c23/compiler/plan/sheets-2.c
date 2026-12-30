// plan/src/sheets.rs
#include "plan.h"

// sheets.rs:5-7
struct bool_option route_sheet_options_row_scroll_expands(const struct route_sheet_options_row *self) {
    return route_sheet_options_row_preference(self->scroll_expands);
}

// sheets.rs:10-12
struct bool_option route_sheet_options_row_width_follows(const struct route_sheet_options_row *self) {
    return route_sheet_options_row_preference(self->width_follows);
}

// sheets.rs:14-16
struct bool_option route_sheet_options_row_preference(uint8_t value) {
    if (value == 0)
        return (struct bool_option){};
    return (struct bool_option){true, value == 2};
}

// sheets.rs:75-81
struct u32_bool_f64_option_triple_list plan_sheet_sizes(const struct plan *self) {
    struct u32_bool_f64_option_triple_list out = {};
    // The widths are in route order too: each one is taken only by the size of its own route.
    uint32_t next = 0;
    for (uint32_t i = 0; i < self->route_sheet_sizes.count; i++) {
        const struct route_sheet_sizes_row *size = &self->route_sheet_sizes.at[i];
        struct f64_option width = {};
        if (next < self->route_form_widths.count && self->route_form_widths.at[next].route == size->route) {
            width = (struct f64_option){true, self->route_form_widths.at[next].width};
            next++;
        }
        PUSH(&out, {size->route, size->form, width});
    }
    return out;
}
