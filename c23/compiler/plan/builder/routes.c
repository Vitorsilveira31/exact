// plan/src/builder/routes.rs
#include "../plan.h"

// routes.rs:6-9
void plan_builder_query_param(struct plan_builder *self, struct slice name) {
    struct str_id name_id = plan_builder_str(self, name);
    struct query_params_row row = {.name = name_id};
    PUSH(&self->plan.query_params, row);
}

// routes.rs:12-41
uint32_t plan_builder_route(struct plan_builder *self, struct slice name, struct slice pattern,
                            struct u32_option parent, bool tab, bool notfound) {
    struct str_id name_id = plan_builder_str(self, name);
    struct str_id pattern_id = plan_builder_str(self, pattern);
    struct routes_row row = {
        .name = name_id,
        .pattern = pattern_id,
        .parent = parent,
        .tab = tab,
        .notfound = notfound,
        .render = RENDER_POLICY_CLIENT,
        .activate = ACTIVATE_POLICY_INFERRED,
        .paint = PAINT_POLICY_SETTLED,
        .presentation = ROUTE_PRESENTATION_PUSH,
    };
    PUSH(&self->plan.routes, row);
    uint32_t id = self->plan.routes.count - 1;
    self->plan.routes.at[id].pages = plan_builder_str(self, TEXT(""));
    self->plan.routes.at[id].pages_args = plan_builder_no_data(self);
    self->plan.routes.at[id].detents = plan_builder_str(self, TEXT(""));
    return id;
}

// routes.rs:44-54
void plan_builder_set_route_presentation(struct plan_builder *self, uint32_t id,
                                         enum route_presentation presentation, struct slice detents) {
    struct str_id detents_id = plan_builder_str(self, detents);
    struct routes_row *row = &self->plan.routes.at[id];
    row->presentation = presentation;
    row->detents = detents_id;
}

// routes.rs:58-83
uint32_t plan_builder_route_param(struct plan_builder *self, uint32_t route, struct slice name, bool is_query,
                                  enum route_param_kind kind, bool identity, bool required,
                                  struct slice default_value, struct slice enum_values) {
    struct str_id name_id = plan_builder_str(self, name);
    struct str_id default_id = plan_builder_str(self, default_value);
    struct str_id enum_id = plan_builder_str(self, enum_values);
    struct route_params_row row = {
        .route = route,
        .name = name_id,
        .is_query = is_query,
        .kind = kind,
        .identity = identity,
        .required = required,
        .default_value = default_id,
        .enum_values = enum_id,
    };
    PUSH(&self->plan.route_params, row);
    return self->plan.route_params.count - 1;
}

// routes.rs:86-102
uint32_t plan_builder_redirect(struct plan_builder *self, struct slice from_pattern, uint32_t to_route,
                               struct slice param_map, uint32_t status) {
    struct str_id from_id = plan_builder_str(self, from_pattern);
    struct str_id map_id = plan_builder_str(self, param_map);
    struct redirects_row row = {
        .from_pattern = from_id,
        .to_route = to_route,
        .param_map = map_id,
        .status = status,
    };
    PUSH(&self->plan.redirects, row);
    return self->plan.redirects.count - 1;
}

// routes.rs:118-146
uint32_t plan_builder_route_guard_full(struct plan_builder *self, uint32_t route, struct plan_code predicate,
                                       uint32_t redirect_to, struct slice slot_name,
                                       struct u32_list resource_indices, struct slice pending_component,
                                       struct u32_option hold_slot) {
    struct str_id slot_id = plan_builder_str(self, slot_name);
    struct str_id pending_id = plan_builder_str(self, pending_component);
    struct builder resources_text = {};
    EACH (index, resource_indices) {
        if (index != resource_indices.at)
            put_byte(&resources_text, ',');
        put_format(&resources_text, "{}", *index);
    }
    struct str_id resources = plan_builder_str(self, built(&resources_text));
    struct route_guards_row row = {
        .route = route,
        .predicate = predicate,
        .redirect_to = redirect_to,
        .slot_name = slot_id,
        .resources = resources,
        .pending_component = pending_id,
        .hold_slot = hold_slot,
    };
    PUSH(&self->plan.route_guards, row);
    return self->plan.route_guards.count - 1;
}

// routes.rs:154-170
uint32_t plan_builder_route_split_bounds(struct plan_builder *self, uint32_t route, uint32_t width,
                                         uint32_t min_width, uint32_t min_pane, uint32_t max_pane) {
    struct route_splits_row row = {
        .route = route,
        .width = width,
        .min_width = min_width,
        .min_pane = min_pane,
        .max_pane = max_pane,
    };
    PUSH(&self->plan.route_splits, row);
    return self->plan.route_splits.count - 1;
}

// routes.rs:173-178
uint32_t plan_builder_route_window(struct plan_builder *self, uint32_t route, uint32_t policy) {
    struct route_windows_row row = {.route = route, .policy = policy};
    PUSH(&self->plan.route_windows, row);
    return self->plan.route_windows.count - 1;
}

// routes.rs:182-188
void plan_builder_set_route_pages(struct plan_builder *self, uint32_t id, struct slice source,
                                  struct plan_value_list args) {
    struct str_id source_id = plan_builder_str(self, source);
    struct plan_value list = plan_value_list(plan_value_list_clone(args));
    struct bytes args_data = plan_builder_data(self, &list);
    struct routes_row *row = &self->plan.routes.at[id];
    row->pages = source_id;
    row->pages_args = args_data;
}

// routes.rs:193-204
void plan_builder_set_route_policy(struct plan_builder *self, uint32_t id, enum render_policy render,
                                   enum activate_policy activate, enum paint_policy paint) {
    struct routes_row *row = &self->plan.routes.at[id];
    row->render = render;
    row->activate = activate;
    row->paint = paint;
}

// routes.rs:207-209
void plan_builder_set_router(struct plan_builder *self, uint32_t slot) {
    self->plan.router = (struct u32_option){true, slot};
}
