// plan/src/builder/sheets.rs
#include "../plan.h"

// A sheet preference is 0 when unset, 1 for false and 2 for true.
static uint8_t sheet_preference(struct bool_option p) {
    return p.some ? (uint8_t)(1 + p.value) : 0;
}

// sheets.rs:5-14
void plan_builder_route_sheet_size(struct plan_builder *self, uint32_t route, bool form,
                                   struct f64_option width) {
    struct route_sheet_sizes_row row = {.route = route, .form = form};
    PUSH(&self->plan.route_sheet_sizes, row);
    if (width.some) {
        struct route_form_widths_row form_width = {.route = route, .width = width.value};
        PUSH(&self->plan.route_form_widths, form_width);
    }
}

// sheets.rs:17-41
void plan_builder_route_sheet_options(struct plan_builder *self, uint32_t route, struct slice undimmed,
                                      bool edge_attached, struct bool_option scroll_expands,
                                      struct bool_option width_follows) {
    if (!undimmed.length && !edge_attached && !scroll_expands.some && !width_follows.some)
        return;
    struct str_id undimmed_id = plan_builder_str(self, undimmed);
    struct route_sheet_options_row row = {
        .route = route,
        .undimmed = undimmed_id,
        .edge_attached = edge_attached,
        .scroll_expands = sheet_preference(scroll_expands),
        .width_follows = sheet_preference(width_follows),
    };
    PUSH(&self->plan.route_sheet_options, row);
}

// sheets.rs:44-48
void plan_builder_route_inspector(struct plan_builder *self, uint32_t route) {
    struct route_inspectors_row row = {.route = route};
    PUSH(&self->plan.route_inspectors, row);
}
