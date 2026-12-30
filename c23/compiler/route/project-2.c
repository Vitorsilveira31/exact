// route/src/project.rs
#include "route.h"

enum : uint32_t { VIEWPORT_GEOMETRY_COMPACT_MAX_PX = 600 };

static bool project_is_descendant(const struct route_table *table, size_t ancestor, size_t route);
static struct size_option project_route_index(const struct route_table *table, struct slice name);

// project.rs:361-452
struct active_split_layout project_active_split_layout(
    const struct router *router, struct projected_visit_list projected, struct split_panes splits,
    struct viewport_geometry geom, uint32_t outlet_x, uint32_t outlet_width, bool rtl, bool has_placeholder) {
    size_t start = 0, end = 0;
    EACH (tab, router->tabs) {
        size_t len = tab->stack.count;
        if (slice_equal(tab->name, router->tab)) {
            end = start + len < projected.count ? start + len : projected.count;
            break;
        }
        start += len;
    }
    struct projected_visit_list active = {};
    if (start < end)
        active = SUBLIST(projected, start, end);
    bool has_modal = false;
    EACH (item, active)
        has_modal |= item->modal_group.some;
    uint8_t max_col = 0;
    struct split_spec_option panes[3] = {};
    const struct projected_visit *top_split = nullptr;
    EACH (item, active) {
        if (item->modal_group.some)
            continue;
        uint8_t col = item->column < 2 ? item->column : 2;
        max_col = max_col > col ? max_col : col;
        struct split_spec_option spec = {};
        if (item->route)
            spec = split_panes_open(splits, item->route - 1, item->visit_id, geom);
        panes[col] = spec;
        top_split = spec.some ? item : nullptr;
    }
    struct u32_u8_pair_option placeholder = {};
    if (top_split && !has_modal && top_split->column < 2) {
        uint8_t next_col = top_split->column + 1;
        max_col = max_col > next_col ? max_col : next_col;
        if (has_placeholder)
            placeholder = (struct u32_u8_pair_option){true, {top_split->route, next_col}};
    }
    size_t num_cols = (size_t)max_col + 1;
    if (num_cols > 3)
        num_cols = 3;
    bool hidden =
        num_cols > 1 && panes[0].some && viewport_geometry_hides(geom, splits.specs, panes[0].value.route);
    // Give a nested column its minimum before fitting either preference.
    uint32_t room = outlet_width;
    struct u32_x2 pane_room = {};
    struct u32_option col_specs[3] = {};
    for (size_t i = 0; i + 1 < num_cols; i++) {
        if (!panes[i].some)
            continue;
        struct split_spec pane = panes[i].value;
        uint32_t reserved = 0;
        if (i + 2 < num_cols && panes[i + 1].some)
            reserved =
                panes[i + 1].value.max_pane == 0 ? panes[i + 1].value.width : panes[i + 1].value.min_pane;
        pane_room.at[i] = room > reserved ? room - reserved : 0;
        uint32_t width = split_spec_fitted(pane, pane.width, pane_room.at[i]);
        col_specs[i] = (struct u32_option){true, width};
        if (i > 0 || !hidden)
            room = room > width ? room - width : 0;
    }
    struct u32_option_list all = {col_specs, 3, 3};
    struct u32_option_list shown = SUBLIST(all, hidden, num_cols);
    struct column_rect_list columns = project_compute_column_rects(outlet_x, outlet_width, shown, geom, rtl);
    if (hidden) {
        uint32_t width_px = col_specs[0].some ? col_specs[0].value : 0;
        width_px = width_px < outlet_width ? width_px : outlet_width;
        EACH (c, columns)
            c->column += 1;
        struct column_rect pane = {.x_px = rtl ? outlet_width - width_px : 0, .width_px = width_px};
        INSERT(&columns, 0, pane);
    }
    return (struct active_split_layout){
        .columns = columns,
        .pane_room = pane_room,
        .placeholder = placeholder,
        .active_start = start,
        .active_end = end,
    };
}

// project.rs:471-477
uint32_t split_spec_fitted(struct split_spec self, uint32_t proposal, uint32_t room) {
    if (self.max_pane == 0)
        return self.width;
    uint32_t room_left = room > 240 ? room - 240 : 0;
    uint32_t limit = self.max_pane < room_left ? self.max_pane : room_left;
    uint32_t fitted = proposal < limit ? proposal : limit;
    return fitted > self.min_pane ? fitted : self.min_pane;
}

// project.rs:480-487
bool split_spec_is_open(struct split_spec self, struct viewport_geometry geom) {
    if (geom.dual_screen)
        return true;
    if (self.min_width == 0)
        return !geom.compact_split && geom.width_px >= VIEWPORT_GEOMETRY_COMPACT_MAX_PX;
    return geom.width_px >= self.min_width;
}

// project.rs:519-521
struct u32_option split_panes_asked(struct split_panes self, uint64_t visit) {
    if (!self.requests.some)
        return (struct u32_option){};
    const struct pane_request *request = u64_pane_request_map_get(self.requests.value, visit);
    if (!request)
        return (struct u32_option){};
    return request->width;
}

// project.rs:524-532
struct split_spec_option split_panes_open(struct split_panes self, size_t route, uint64_t visit,
                                          struct viewport_geometry geom) {
    EACH (s, self.specs) {
        if (s->route != route || !split_spec_is_open(*s, geom))
            continue;
        struct u32_option asked = split_panes_asked(self, visit);
        if (asked.some && asked.value == 0)
            return (struct split_spec_option){};
        struct split_spec spec = *s;
        if (asked.some)
            spec.width = asked.value;
        return (struct split_spec_option){true, spec};
    }
    return (struct split_spec_option){};
}

// The last declared route named `name`, or none.
static struct size_option project_route_index(const struct route_table *table, struct slice name) {
    for (uint32_t i = table->routes.count; i-- > 0;)
        if (slice_equal(table->routes.at[i].name, name))
            return (struct size_option){true, i};
    return (struct size_option){};
}

// project.rs:558-569
static bool project_is_descendant(const struct route_table *table, size_t ancestor, size_t route) {
    for (uint32_t i = 0; i < table->routes.count; i++) {
        if (route >= table->routes.count || !table->routes.at[route].parent.some)
            return false;
        size_t parent = table->routes.at[route].parent.value;
        if (parent == ancestor)
            return true;
        route = parent;
    }
    return false;
}

// project.rs:616-735
struct projected_visit_list project_stacks_with_presentation_requests(
    const struct route_table *table, const struct router *router,
    struct stack_presentation_list presentations, struct split_panes splits, struct viewport_geometry geom,
    struct stack_presentation_option (*requested)(void *context, uint64_t), void *context) {
    enum width_class wclass = viewport_geometry_width_class(geom);
    uint32_t selected_tab_index = 0;
    for (uint32_t i = 0; i < table->routes.count; i++)
        if (table->routes.at[i].tab && slice_equal(table->routes.at[i].name, router->tab))
            selected_tab_index = i + 1;
    struct projected_visit_list out = {};
    EACH (tab, router->tabs) {
        bool active = slice_equal(tab->name, router->tab);
        uint32_t tab_presented = active ? selected_tab_index : 0;
        uint32_t tab_start = out.count;
        struct u64_option modal_group = {};
        uint32_t modal_order = 0;
        uint8_t col = 0;
        struct size_option col_owner[3] = {};
        uint32_t col_order[3] = {};
        struct size_option col_top_out_idx[3] = {};
        struct size_option below = {};
        uint64_t below_visit = 0;
        for (uint32_t idx = 0; idx < tab->stack.count; idx++) {
            const struct route_entry *visit = &tab->stack.at[idx];
            struct size_option route_idx = project_route_index(table, visit->name);
            uint32_t route = route_idx.some ? (uint32_t)route_idx.value + 1 : 0;
            enum stack_presentation raw = STACK_PRESENTATION_PUSH;
            if (route_idx.some && route_idx.value < presentations.count)
                raw = presentations.at[route_idx.value];
            struct stack_presentation_option asked = requested(context, visit->id);
            enum stack_presentation presentation = raw;
            if (asked.some)
                presentation = asked.value;
            else if (raw == STACK_PRESENTATION_MODAL_ON_COMPACT)
                presentation =
                    wclass == WIDTH_CLASS_COMPACT ? STACK_PRESENTATION_SHEET : STACK_PRESENTATION_PUSH;
            bool starts_modal =
                presentation == STACK_PRESENTATION_SHEET || presentation == STACK_PRESENTATION_FULL_SCREEN;
            if (starts_modal) {
                modal_group = (struct u64_option){true, visit->id};
                modal_order = 0;
            }
            uint8_t visit_col = 0;
            uint32_t order = 0;
            if (modal_group.some) {
                order = modal_order++;
            } else {
                if (below.some && route_idx.some
                    && split_panes_open(splits, below.value, below_visit, geom).some
                    && (!col_owner[col].some || col_owner[col].value == below.value)
                    && project_is_descendant(table, below.value, route_idx.value)) {
                    col_owner[col] = (struct size_option){true, below.value};
                    if (col < 2)
                        col++;
                }
                below = route_idx;
                below_visit = visit->id;
                order = col_order[col]++;
                col_top_out_idx[col] = (struct size_option){true, out.count};
                visit_col = col;
            }
            bool is_top = active && idx + 1 == tab->stack.count;
            struct projected_visit row = {
                .visit_id = visit->id,
                .route = route,
                .presented_stack = tab_presented,
                .order = active ? order : 0,
                .column = visit_col,
                .modal_group = modal_group,
                .presentation = presentation,
                .is_top = is_top,
                .inert = !is_top,
            };
            PUSH(&out, row);
        }
        // Split active partition law: when no modal group covers the selected tab,
        // the topmost visit of each populated split column is non-inert.
        if (active && !modal_group.some)
            for (uint32_t c = 0; c < 3; c++)
                if (col_top_out_idx[c].some && col_top_out_idx[c].value >= tab_start)
                    out.at[col_top_out_idx[c].value].inert = false;
    }
    return out;
}
