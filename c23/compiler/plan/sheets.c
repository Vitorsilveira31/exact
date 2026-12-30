// plan/src/sheets.rs
#include "plan.h"


static bool reference_err(struct plan_error *error, struct slice table, uint32_t row, struct slice field) {
    *error = (struct plan_error){.kind = PLAN_ERROR_BAD_REFERENCE, .bad_reference = {table, row, field}};
    return false;
}

// The index of the first form-size row at or after `from`, or the count of rows.
static uint32_t next_form_size(const struct route_sheet_sizes_row_list *sizes, uint32_t from) {
    while (from < sizes->count && !sizes->at[from].form)
        from++;
    return from;
}

// sheets.rs:28-33
struct size_u32_pair_list plan_pane_slots(const struct plan *self) {
    struct size_u32_pair_list slots = {};
    for (uint32_t at = 0; at < self->slots.count; at++) {
        struct slice rest;
        if (!slice_strip_prefix(plan_str(self, self->slots.at[at].name), PLAN_PANE_HIDDEN, &rest))
            continue;
        size_t split;
        if (slice_size(rest, &split))
            PUSH(&slots, {split, at});
    }
    return slots;
}

// sheets.rs:61-65
// The authored order is stable even when the host sorts the stops by height.
struct slice_list plan_sheet_stops(const struct plan *self, const struct routes_row *route) {
    struct slice text = plan_str(self, route->detents);
    struct slice_list stops = {};
    uint32_t start = 0;
    for (uint32_t i = 0; i <= text.length; i++) {
        bool separator = i < text.length && (text.at[i] == ',' || is_ascii_space((uint8_t)text.at[i]));
        if (i < text.length && !separator)
            continue;
        if (i > start)
            PUSH(&stops, slice_range(text, start, i));
        start = i + 1;
    }
    return stops;
}

// sheets.rs:68-72
// Only an unambiguous request can select a stop.
struct size_option plan_sheet_stop(const struct plan *self, const struct routes_row *route,
                                          struct slice word) {
    struct slice_list stops = plan_sheet_stops(self, route);
    uint32_t declared = 0;
    while (declared < stops.count && !slice_equal(stops.at[declared], word))
        declared++;
    if (declared == stops.count)
        return (struct size_option){};
    for (uint32_t i = declared + 1; i < stops.count; i++)
        if (slice_equal(stops.at[i], word))
            return (struct size_option){};
    return (struct size_option){true, declared};
}

// sheets.rs:83-161
bool plan_validate_sheet_routes(const struct plan *self, struct plan_error *error) {
    const struct route_inspectors_row_list *inspectors = &self->route_inspectors;
    const struct route_sheet_sizes_row_list *sizes = &self->route_sheet_sizes;
    const struct route_sheet_options_row_list *options = &self->route_sheet_options;
    for (uint32_t i = 0; i < inspectors->count; i++) {
        uint32_t slot = inspectors->at[i].route;
        const struct routes_row *r = slot < self->routes.count ? &self->routes.at[slot] : nullptr;
        bool sheet = r && r->parent.some && r->presentation == ROUTE_PRESENTATION_SHEET;
        if (!sheet || (i > 0 && inspectors->at[i - 1].route >= slot))
            return reference_err(error, TEXT("route_inspectors"), i, TEXT("route"));
    }
    uint32_t next_inspector = 0;
    for (uint32_t i = 0; i < sizes->count; i++) {
        uint32_t slot = sizes->at[i].route;
        while (next_inspector < inspectors->count && inspectors->at[next_inspector].route < slot)
            next_inspector++;
        const struct routes_row *r = slot < self->routes.count ? &self->routes.at[slot] : nullptr;
        bool sheet = r
                     && (r->presentation == ROUTE_PRESENTATION_SHEET
                         || r->presentation == ROUTE_PRESENTATION_MODAL_ON_COMPACT);
        bool inspected = next_inspector < inspectors->count && inspectors->at[next_inspector].route == slot;
        if (!sheet || (i > 0 && sizes->at[i - 1].route >= slot) || inspected)
            return reference_err(error, TEXT("route_sheet_sizes"), i, TEXT("route"));
    }
    uint32_t form = next_form_size(sizes, 0);
    for (uint32_t i = 0; i < self->route_form_widths.count; i++) {
        const struct route_form_widths_row *row = &self->route_form_widths.at[i];
        while (form < sizes->count && sizes->at[form].route < row->route)
            form = next_form_size(sizes, form + 1);
        if (row->width <= 0. || form == sizes->count || sizes->at[form].route != row->route)
            return reference_err(error, TEXT("route_form_widths"), i, TEXT("width"));
        form = next_form_size(sizes, form + 1);
    }
    for (uint32_t i = 0; i < options->count; i++) {
        const struct route_sheet_options_row *row = &options->at[i];
        uint32_t slot = row->route;
        struct slice limit = plan_str(self, row->undimmed);
        const struct routes_row *r = slot < self->routes.count ? &self->routes.at[slot] : nullptr;
        bool valid =
            r
            && (r->presentation == ROUTE_PRESENTATION_SHEET
                || r->presentation == ROUTE_PRESENTATION_MODAL_ON_COMPACT)
            && row->scroll_expands <= 2 && row->width_follows <= 2
            && (limit.length == 0 ? row->edge_attached || row->scroll_expands != 0 || row->width_follows != 0
                                  : plan_sheet_stop(self, r, limit).some);
        // The inspectors are strictly increasing (checked above), so a linear search agrees with a binary one.
        bool inspected = false;
        for (uint32_t j = 0; j < inspectors->count; j++)
            inspected = inspected || inspectors->at[j].route == slot;
        if (!valid || (i > 0 && options->at[i - 1].route >= slot) || inspected)
            return reference_err(error, TEXT("route_sheet_options"), i, TEXT("route"));
    }
    return true;
}
