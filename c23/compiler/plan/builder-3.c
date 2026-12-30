// plan/src/builder.rs
#include "plan.h"

static int looks_by_state(const void *a, const void *b) {
    const struct u8_bindings_row_list_pair *x = a, *y = b;
    if (x->first == y->first)
        return 0;
    return x->first < y->first ? -1 : 1;
}

static uint64_t params_word(const struct params_row *r) {
    return ((uint64_t)r->name.value << 32) | r->ty;
}

// builder.rs:874-891
void plan_builder_route_result(struct plan_builder *self, uint32_t action, struct u32_option receiver,
                               struct args_range args) {
    // Mutation continuations lower after the other actions. Dispatch searches by action.
    struct route_results_row_list *rows = &self->plan.route_results;
    uint32_t lo = 0, hi = rows->count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (rows->at[mid].action < action)
            lo = mid + 1;
        else
            hi = mid;
    }
    INSERT(rows, lo, (struct route_results_row){.action = action, .receiver = receiver, .args = args});
}

// builder.rs:894-927
uint32_t plan_builder_action(struct plan_builder *self, struct slice name, struct slice_u32_pair_list params,
                             struct u32_list writes, struct plan_code body) {
    struct params_row_list run = {};
    EACH (param, params) {
        struct str_id param_name = plan_builder_str(self, param->first);
        PUSH(&run, ((struct params_row){.name = param_name, .ty = param->second}));
    }
    uint32_t pstart = runs_share_params_row(&self->params_by, &self->plan.params, run, params_word);
    uint32_t wstart = self->plan.writes.count;
    EACH (slot, writes)
        PUSH(&self->plan.writes, ((struct writes_row){.slot = *slot}));
    struct str_id action_name = plan_builder_str(self, name);
    PUSH(&self->plan.actions, ((struct actions_row){
                                  .name = action_name,
                                  .params = {.start = pstart, .len = params.count},
                                  .writes = {.start = wstart, .len = writes.count},
                                  .body = body,
                              }));
    return self->plan.actions.count - 1;
}

// builder.rs:930-933
uint32_t plan_builder_sequence(struct plan_builder *self, struct sequences_row row) {
    PUSH(&self->plan.sequences, row);
    return self->plan.sequences.count - 1;
}

// builder.rs:938-968
struct u32_u32_list_pair plan_builder_region(struct plan_builder *self, enum region_kind kind,
                                             struct u32_option parent, struct u32_option arm, uint32_t order,
                                             struct plan_code subject, struct plan_code key,
                                             uint32_t arm_count) {
    uint32_t region = self->plan.regions.count;
    uint32_t start = self->plan.arms.count;
    struct u32_list arms = {};
    for (uint32_t i = 0; i < arm_count; i++) {
        PUSH(&self->plan.arms, ((struct arms_row){.region = region}));
        PUSH(&arms, self->plan.arms.count - 1);
    }
    PUSH(&self->plan.regions, ((struct regions_row){
                                  .kind = kind,
                                  .parent = parent,
                                  .arm = arm,
                                  .order = order,
                                  .subject = subject,
                                  .key = key,
                                  .arms = {.start = start, .len = arm_count},
                              }));
    return (struct u32_u32_list_pair){.first = region, .second = arms};
}

// builder.rs:972-997
uint32_t plan_builder_surface(struct plan_builder *self, struct slice name,
                              struct slice_plan_code_pair_list args) {
    uint32_t start = self->plan.surface_args.count;
    EACH (arg, args) {
        struct str_id arg_name = plan_builder_str(self, arg->first);
        PUSH(&self->plan.surface_args, ((struct surface_args_row){.name = arg_name, .expr = arg->second}));
    }
    struct surface_args_range range = {.start = start, .len = args.count};
    struct str_id surface_name = plan_builder_str(self, name);
    enum surface_args_mode mode = SURFACE_ARGS_MODE_NAMED;
    if (range.len != 0 && plan_str(&self->plan, self->plan.surface_args.at[range.start].name).length == 0)
        mode = SURFACE_ARGS_MODE_POSITIONAL;
    PUSH(&self->plan.surfaces, ((struct surfaces_row){.mode = mode, .name = surface_name, .args = range}));
    return self->plan.surfaces.count - 1;
}

// builder.rs:1001-1038
uint32_t plan_builder_node(struct plan_builder *self, uint8_t node_type, struct u32_option parent,
                           struct u32_option arm, uint32_t order, struct bindings_row_list bindings,
                           struct event_kind_u32_plan_code_list_triple_list handlers,
                           struct u32_option surface) {
    uint32_t bstart = self->plan.bindings.count;
    EXTEND(&self->plan.bindings, bindings);
    uint32_t hstart = self->plan.handlers.count;
    EACH (handler, handlers) {
        struct args_range args = plan_builder_args(self, handler->third);
        PUSH(&self->plan.handlers,
             ((struct handlers_row){.event = handler->first, .action = handler->second, .args = args}));
    }
    PUSH(&self->plan.nodes, ((struct nodes_row){
                                .node_type = node_type,
                                .parent = parent,
                                .arm = arm,
                                .order = order,
                                .bindings = {.start = bstart, .len = bindings.count},
                                .handlers = {.start = hstart, .len = handlers.count},
                                .surface = surface,
                            }));
    return self->plan.nodes.count - 1;
}

// builder.rs:1044-1059
void plan_builder_set_looks(struct plan_builder *self, uint32_t id,
                            struct u8_bindings_row_list_pair_list looks) {
    struct u8_bindings_row_list_pair_list sorted = COPY(looks);
    SORT(&sorted, looks_by_state);
    EACH (look, sorted) {
        uint32_t bstart = self->plan.bindings.count;
        EXTEND(&self->plan.bindings, look->second);
        PUSH(&self->plan.looks, ((struct looks_row){
                                    .node = id,
                                    .state = look->first,
                                    .bindings = {.start = bstart, .len = look->second.count},
                                }));
    }
}

// builder.rs:1062-1064
void plan_builder_set_slot_init(struct plan_builder *self, uint32_t id, struct plan_code init) {
    self->plan.slots.at[id].init = init;
}

// builder.rs:1069-1071
void plan_builder_set_slot_owner(struct plan_builder *self, uint32_t id, uint32_t arm) {
    self->plan.slots.at[id].owner = (struct u32_option){.some = true, .value = arm};
}

// builder.rs:1075-1077
void plan_builder_set_slot_late(struct plan_builder *self, uint32_t id) {
    self->plan.slots.at[id].late = true;
}

// builder.rs:1080-1082
void plan_builder_set_slot_persist(struct plan_builder *self, uint32_t id, bool persist) {
    self->plan.slots.at[id].persist = persist;
}

// builder.rs:1085-1087
void plan_builder_set_derive_body(struct plan_builder *self, uint32_t id, struct plan_code body) {
    self->plan.derives.at[id].body = body;
}

// builder.rs:1090-1092
void plan_builder_set_resource_args(struct plan_builder *self, uint32_t id, struct args_range args) {
    self->plan.resources.at[id].args = args;
}

// builder.rs:1095-1098
void plan_builder_set_resource_each(struct plan_builder *self, uint32_t id, struct plan_code list,
                                    struct plan_code key) {
    struct args_range each = plan_builder_args(self, LIST_OF(struct plan_code_list, list, key));
    self->plan.resources.at[id].each = each;
}

// builder.rs:1102-1117
void plan_builder_resource_pages(struct plan_builder *self, uint32_t resource, uint32_t cursor_ty,
                                 struct plan_code query_key_expr, struct plan_code next_expr,
                                 uint32_t max_pages) {
    PUSH(&self->plan.resource_pages, ((struct resource_pages_row){
                                         .resource = resource,
                                         .cursor_ty = cursor_ty,
                                         .query_key_expr = query_key_expr,
                                         .next_expr = next_expr,
                                         .max_pages = max_pages,
                                     }));
}

// builder.rs:1121-1123
void plan_builder_set_resource_context(struct plan_builder *self, uint32_t id, uint16_t context) {
    self->plan.resources.at[id].context = context;
}

// builder.rs:1126-1129
void plan_builder_set_resource_placeholder_value(struct plan_builder *self, uint32_t id,
                                                 const struct plan_value *v) {
    struct bytes bytes = plan_builder_data(self, v);
    self->plan.resources.at[id].placeholder_value = bytes;
}

// builder.rs:1146-1148
void plan_builder_set_resource_placeholder(struct plan_builder *self, uint32_t id, uint32_t placeholder) {
    self->plan.resources.at[id].placeholder = (struct u32_option){.some = true, .value = placeholder};
}

// builder.rs:1158-1160
void plan_builder_set_resource_transient(struct plan_builder *self, uint32_t id) {
    self->plan.resources.at[id].transient = true;
}

// builder.rs:1163-1165
void plan_builder_set_resource_keep(struct plan_builder *self, uint32_t id) {
    self->plan.resources.at[id].keep = true;
}

// builder.rs:1168-1171
void plan_builder_set_resource_gate(struct plan_builder *self, uint32_t id, struct plan_code gate) {
    struct args_range range = plan_builder_args(self, LIST_OF(struct plan_code_list, gate));
    self->plan.resources.at[id].gate = range;
}

// builder.rs:1176-1179
void plan_builder_set_resource_mount(struct plan_builder *self, uint32_t id, struct plan_code gate,
                                     struct plan_code mounts) {
    struct args_range range = plan_builder_args(self, LIST_OF(struct plan_code_list, gate, mounts));
    self->plan.resources.at[id].gate = range;
}

// builder.rs:1182-1184
void plan_builder_set_action_body(struct plan_builder *self, uint32_t id, struct plan_code body) {
    self->plan.actions.at[id].body = body;
}

// builder.rs:1187-1198
uint32_t plan_builder_component_def(struct plan_builder *self, struct slice name, uint32_t arm,
                                    struct derives_range props) {
    struct str_id def_name = plan_builder_str(self, name);
    PUSH(&self->plan.component_defs,
         ((struct component_defs_row){.name = def_name, .arm = arm, .props = props}));
    return self->plan.component_defs.count - 1;
}

// builder.rs:1201-1205
uint32_t plan_builder_component_use(struct plan_builder *self, struct component_uses_row row,
                                    struct plan_code_list args) {
    row.args = plan_builder_args(self, args);
    PUSH(&self->plan.component_uses, row);
    return self->plan.component_uses.count - 1;
}

// builder.rs:1208-1220
uint32_t plan_builder_component_def_frame(struct plan_builder *self, uint32_t def, struct slots_range slots,
                                          struct actions_range action_props) {
    PUSH(&self->plan.component_def_frames,
         ((struct component_def_frames_row){.def = def, .slots = slots, .action_props = action_props}));
    return self->plan.component_def_frames.count - 1;
}

// builder.rs:1223-1243
uint32_t plan_builder_component_use_frame(struct plan_builder *self, uint32_t use_id,
                                          struct u32_plan_code_list_pair_list actions,
                                          struct u32_option slot_arm) {
    uint32_t start = self->plan.component_use_actions.count;
    EACH (action, actions) {
        struct args_range curried = plan_builder_args(self, action->second);
        PUSH(&self->plan.component_use_actions,
             ((struct component_use_actions_row){.target = action->first, .curried = curried}));
    }
    struct component_use_actions_range action_args = {.start = start,
                                                      .len = self->plan.component_use_actions.count - start};
    PUSH(&self->plan.component_use_frames,
         ((struct component_use_frames_row){
             .use_id = use_id, .action_args = action_args, .slot_arm = slot_arm}));
    return self->plan.component_use_frames.count - 1;
}

// builder.rs:1246-1249
uint32_t plan_builder_component_slot(struct plan_builder *self, struct component_slots_row row) {
    PUSH(&self->plan.component_slots, row);
    return self->plan.component_slots.count - 1;
}

// builder.rs:1252-1262
bool plan_builder_finish(struct plan_builder self, struct plan *out, struct plan_error *error) {
    struct value_at_slice_pair_list values = TAKE(&self.values);
    EACH (value, values) {
        struct str_id id = plan_builder_str(&self, value->second);
        switch (value->first.kind) {
        case VALUE_AT_THEME:
            self.plan.theme.at[value->first.theme].value = id;
            break;
        case VALUE_AT_SLICE:
            self.plan.theme_slices.at[value->first.slice].value = id;
            break;
        }
    }
    if (!plan_validate(&self.plan, error))
        return false;
    *out = self.plan;
    return true;
}

// builder.rs:1265-1267
const struct plan *plan_builder_plan(const struct plan_builder *self) {
    return &self->plan;
}
