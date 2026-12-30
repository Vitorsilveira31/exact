// engine/core-regions/src/template/components.rs
#include "../core-regions.h"

static struct component_scope_list components_use_frames(const struct plan *p);
static struct bool_list components_reachable_outlets(const struct plan *p, struct component_scope_list uses);
static bool forest_ensure_call(struct forest *self, const struct plan *p, uint32_t id,
                               struct components_call **out, struct trap *error);

LIST(components_edges, struct u32_u32_pair_list);
LIST(components_groups, struct schedule_group);

static struct bool_list components_falses(uint32_t count) {
    struct bool_list list = {};
    for (uint32_t i = 0; i < count; i++)
        PUSH(&list, false);
    return list;
}

// components.rs:13-15
bool component_scope_lazy(struct component_scope self, const struct component_uses_row *call) {
    return !self.captured && call->args.len != 0;
}

// components.rs:18-20
bool component_scope_links_caller(struct component_scope self, const struct component_uses_row *call) {
    return component_scope_lazy(self, call) || self.slot_arm.some;
}

// components.rs:23-25
uint32_t component_scope_pack(struct component_scope self) {
    uint32_t slot = self.slot_arm.some ? (self.slot_arm.value + 1) << 1 : 0;
    return slot | (uint32_t)self.captured;
}

// components.rs:27-32
struct component_scope component_scope_unpack(uint32_t bits) {
    uint32_t arm = bits >> 1;
    return (struct component_scope){
        .captured = (bits & 1) != 0,
        .slot_arm = arm ? (struct u32_option){true, arm - 1} : (struct u32_option){},
    };
}

// components.rs:36-49
struct component_scope_list components_component_scopes(const struct plan *p) {
    struct component_scope_list scopes = components_use_frames(p);
    if (p->component_def_frames.count == 0)
        return scopes;
    struct bool_list defs = components_falses(p->component_defs.count);
    for (uint32_t i = 0; i < p->component_def_frames.count; i++)
        defs.at[p->component_def_frames.at[i].def] = true;
    for (uint32_t i = 0; i < scopes.count && i < p->component_uses.count; i++)
        scopes.at[i].captured |= defs.at[p->component_uses.at[i].def];
    return scopes;
}

// components.rs:51-69
static struct component_scope_list components_use_frames(const struct plan *p) {
    struct component_scope_list uses = {};
    for (uint32_t i = 0; i < p->component_uses.count; i++)
        PUSH(&uses, (struct component_scope){});
    // Plan::use_frame takes the first matching row.
    for (uint32_t i = p->component_use_frames.count; i-- > 0;) {
        const struct component_use_frames_row *frame = &p->component_use_frames.at[i];
        uses.at[frame->use_id] = (struct component_scope){.captured = true, .slot_arm = frame->slot_arm};
    }
    bool any_fill = false;
    for (uint32_t i = 0; i < uses.count && !any_fill; i++)
        any_fill = uses.at[i].slot_arm.some;
    if (any_fill) {
        struct bool_list outlets = components_reachable_outlets(p, uses);
        for (uint32_t i = 0; i < uses.count && i < p->component_uses.count; i++)
            if (!outlets.at[p->component_uses.at[i].def])
                uses.at[i].slot_arm = (struct u32_option){};
    }
    return uses;
}

// components.rs:73-117
static struct bool_list components_reachable_outlets(const struct plan *p, struct component_scope_list uses) {
    struct bool_list open = components_falses(p->component_defs.count);
    struct u32_u32_pair_list pending = {};
    for (uint32_t i = 0; i < p->component_slots.count; i++) {
        const struct component_slots_row *slot = &p->component_slots.at[i];
        struct u32_option owner = {true, plan_component_def(p, slot->def)->arm};
        if (plan_frame_cut(p, slot->arm, owner).some)
            open.at[slot->def] = true;
        else if (slot->arm.some)
            PUSH(&pending, ((struct u32_u32_pair){slot->def, slot->arm.value}));
    }
    if (pending.count == 0)
        return open;
    struct components_edges callers = {};
    for (uint32_t i = 0; i < p->arms.count; i++)
        PUSH(&callers, (struct u32_u32_pair_list){});
    for (uint32_t i = 0; i < uses.count && i < p->component_uses.count; i++) {
        struct component_scope scope = uses.at[i];
        const struct component_uses_row *caller = &p->component_uses.at[i];
        if (scope.slot_arm.some && caller->arm.some)
            PUSH(&callers.at[scope.slot_arm.value], ((struct u32_u32_pair){caller->def, caller->arm.value}));
    }
    struct components_edges waiting = {};
    for (uint32_t i = 0; i < open.count; i++)
        PUSH(&waiting, (struct u32_u32_pair_list){});
    struct u32_u32_pair_set seen = {};
    for (;;) {
        struct u32_u32_pair *top = POP(&pending);
        if (!top)
            break;
        struct u32_u32_pair item = *top;
        uint32_t def = item.first;
        uint32_t arm = item.second;
        if (open.at[def] || !u32_u32_pair_set_add(&seen, item))
            continue;
        if (arm == plan_component_def(p, def)->arm) {
            open.at[def] = true;
            struct u32_u32_pair_list taken = TAKE(&waiting.at[def]);
            EXTEND(&pending, taken);
        } else if (plan_region(p, plan_arm(p, arm)->region)->arm.some) {
            struct u32_option parent = plan_region(p, plan_arm(p, arm)->region)->arm;
            PUSH(&pending, ((struct u32_u32_pair){def, parent.value}));
        } else {
            EACH (edge, callers.at[arm]) {
                if (open.at[edge->first])
                    PUSH(&pending, ((struct u32_u32_pair){def, edge->second}));
                else
                    PUSH(&waiting.at[edge->first], ((struct u32_u32_pair){def, edge->second}));
            }
        }
    }
    return open;
}

// components.rs:120-134
struct component_uses_row_ref_u32_pair_list components_component_fills(const struct plan *p) {
    struct component_uses_row_ref_u32_pair_list out = {};
    bool any_fill = false;
    for (uint32_t i = 0; i < p->component_use_frames.count && !any_fill; i++)
        any_fill = p->component_use_frames.at[i].slot_arm.some;
    if (p->component_slots.count == 0 || !any_fill)
        return out;
    struct component_scope_list frames = components_use_frames(p);
    for (uint32_t i = 0; i < frames.count && i < p->component_uses.count; i++)
        if (frames.at[i].slot_arm.some)
            PUSH(&out, ((struct component_uses_row_ref_u32_pair){&p->component_uses.at[i],
                                                                 frames.at[i].slot_arm.value}));
    return out;
}

// components.rs:144-171
struct component_frame components_call_frame(const struct components_call *self, uint32_t region,
                                             const struct instances_context_plan_value *context,
                                             struct core_eval_scope *outer, bool track_owned,
                                             struct plan_value_list_option captured,
                                             struct plan_value_size_set_pair_option_list *cache) {
    struct component_frame frame = {
        .carrier_region = region,
        .props_start = self->start,
        .context = instances_context_plan_value_clone(context),
        .outer = outer,
        .track_owned = track_owned,
    };
    if (captured.some)
        frame.props = (struct props){.kind = PROPS_CAPTURED, .captured = captured.value};
    else
        frame.props = (struct props){.kind = PROPS_LAZY, .lazy = {.args = self->args, .cache = TAKE(cache)}};
    return frame;
}

static bool components_node_binding(const struct plan *p, uint32_t node,
                                    bool (*test)(void *context, uint32_t), void *context) {
    struct u32_list ids = bindings_range_iter(plan_node(p, node).bindings);
    EACH (id, ids)
        if (test(context, *id))
            return true;
    return false;
}

// components.rs:176-210
bool forest_any_binding_under(struct forest *self, const struct plan *p, struct u32_list nodes,
                              bool (*test)(void *context, uint32_t), void *context) {
    struct components_groups stack = {};
    for (uint32_t i = 0; i < nodes.count; i++)
        PUSH(&stack, ((struct schedule_group){.kind = SCHEDULE_GROUP_NODE, .node = nodes.at[i]}));
    struct u64_list seen = {};
    for (;;) {
        struct schedule_group *top = POP(&stack);
        if (!top)
            break;
        struct schedule_group group = *top;
        if (group.kind == SCHEDULE_GROUP_NODE && components_node_binding(p, group.node, test, context))
            return true;
        if (group.kind == SCHEDULE_GROUP_ARM && !schedule_mark_visited(&seen, p->arms.count, group.arm))
            continue;
        EACH (child, topology_children(&self->tree, group)) {
            struct schedule_site site = packed_site_unpack(*child);
            switch (site.kind) {
            case SCHEDULE_SITE_NODE:
                PUSH(&stack, ((struct schedule_group){.kind = SCHEDULE_GROUP_NODE, .node = site.node}));
                break;
            case SCHEDULE_SITE_BRANCH: {
                struct u32_list arms = arms_range_iter(p->regions.at[site.branch].arms);
                EACH (arm, arms)
                    PUSH(&stack, ((struct schedule_group){.kind = SCHEDULE_GROUP_ARM, .arm = *arm}));
                break;
            }
            case SCHEDULE_SITE_USE: {
                const struct component_uses_row *caller = &p->component_uses.at[site.use];
                struct schedule_group caller_arm = {.kind = SCHEDULE_GROUP_ARM,
                                                    .arm = plan_component_def(p, caller->def)->arm};
                PUSH(&stack, caller_arm);
                struct u32_option fill = component_scope_unpack(self->scopes.at[site.use]).slot_arm;
                if (fill.some)
                    PUSH(&stack, ((struct schedule_group){.kind = SCHEDULE_GROUP_ARM, .arm = fill.value}));
                break;
            }
            case SCHEDULE_SITE_SLOT:
                break;
            }
        }
    }
    return false;
}

struct ensure_call_source {
    struct forest *self;
    const struct plan *p;
    uint32_t id;
};

static bool ensure_call_build(void *context, struct components_call **out, struct trap *error) {
    const struct ensure_call_source *source = context;
    struct forest *self = source->self;
    const struct plan *p = source->p;
    const struct component_uses_row *u = plan_component_use(p, source->id);
    struct exec_body_list args = {};
    struct u32_list arg_ids = args_range_iter(u->args);
    EACH (arg, arg_ids) {
        struct exec_body body;
        TRY(step_arena_program(&self->bodies, p, plan_arg(p, *arg)->expr, &body, error));
        PUSH(&args, body);
    }
    struct components_call call = {
        .scope = component_scope_unpack(self->scopes.at[source->id]),
        .start = plan_component_def(p, u->def)->props.start,
        .args = args,
    };
    *out = BOX(call);
    return true;
}

// components.rs:212-230
static bool forest_ensure_call(struct forest *self, const struct plan *p, uint32_t id,
                               struct components_call **out, struct trap *error) {
    struct ensure_call_source source = {self, p, id};
    struct components_call *call = nullptr;
    TRY(tree_sparse_components_call_shared_get_or_try_insert_trap(&self->calls, id, ensure_call_build,
                                                                  &source, &call, error));
    *out = SHARE(call);
    return true;
}

struct enter_init {
    struct forest *self;
    const struct plan *p;
    struct component_frame *frame;
    uint32_t arm;
};

// The initial slots of a component's arm, taken from the frame they are read in.
static bool enter_component_init(void *context, struct u32_plan_value_map *out, struct trap *error) {
    const struct enter_init *init = context;
    struct u32_u32_pair_list slots = forest_arm_slots(init->self, init->arm);
    EACH (pair, slots) {
        struct core_eval_scope scope = component_frame_as_core_eval_scope(init->frame);
        struct plan_value value;
        TRY(forest_initial_slot(init->self, pair->second, init->p, &scope, &value, error));
        u32_plan_value_map_put(&init->frame->initializing, pair->second, value);
    }
    *out = TAKE(&init->frame->initializing);
    return true;
}

// components.rs:233-326
bool forest_enter_component(struct forest *self, const struct plan *p,
                            struct u32_slice_scope_path_triple arg2, struct caller_scope caller,
                            const struct instances_instances_plan_value *previous,
                            struct slice_u32_plan_value_map_map writes,
                            struct instances_instances_plan_value *live, struct core_regions_run *run,
                            struct component_call *out, struct trap *error) {
    uint32_t id = arg2.first;
    struct scope_path slots = arg2.third;
    const struct component_uses_row *u = plan_component_use(p, id);
    const struct component_defs_row *def = plan_component_def(p, u->def);
    struct slice path = template_address_tag(arg2.second, 'u', id);
    struct components_call *call = nullptr;
    TRY(forest_ensure_call(self, p, id, &call, error));
    struct component_scope scope = call->scope;
    bool can_split =
        !scope.captured || (call->args.count == 0 && forest_arm_slots(self, def->arm).count == 0);
    // Handlers and fills retain the props captured before slot initialization.
    struct plan_value_list_option captured = {};
    if (scope.captured) {
        struct plan_value_list values = {};
        if (call->args.count <= 4) {
            EACH (arg, call->args) {
                struct plan_value v;
                TRY(exec_body_run_with(arg, &run->scratch, p, caller.base, &v, error));
                PUSH(&values, v);
            }
        } else {
            EACH (arg, call->args) {
                struct plan_value v;
                TRY(exec_body_run_with(arg, &run->scratch, p, caller.base, &v, error));
                PUSH(&run->args, v);
            }
            values = TAKE(&run->args);
        }
        captured = (struct plan_value_list_option){true, values};
    }
    struct component_frame frame =
        components_call_frame(call, p->arms.at[def->arm].region, caller.context, caller.base,
                              caller.track_owned, captured, &run->props);
    if (captured.some) {
        struct enter_init init = {self, p, &frame, def->arm};
        struct instances_context_plan_value context = {};
        TRY(instances_instances_plan_value_enter_component(
            live, previous, writes, caller.context, path, frame.carrier_region, id, def->props.start,
            captured.value, enter_component_init, &init, &context, error));
        frame.context = context;
    }
    bool lazy = component_scope_lazy(scope, u);
    struct slot_link_option call_link = {};
    if (component_scope_links_caller(scope, u))
        call_link = (struct slot_link_option){
            true,
            {
                .def = u->def,
                .use_id = id,
                .slot_arm = scope.slot_arm,
                .context = caller.context,
                .caller = slots,
            },
        };
    out->body = (struct schedule_group){.kind = SCHEDULE_GROUP_ARM, .arm = def->arm};
    out->path = path;
    out->frame = frame;
    out->link = (struct component_link){
        .frame =
            {
                .frame =
                    {
                        .region = frame.carrier_region,
                        .context = instances_context_plan_value_clone(&frame.context),
                        .lazy = lazy ? SHARE(call) : nullptr,
                    },
                .up = slots.chain,
            },
        .call = call_link,
    };
    out->can_split = can_split;
    return true;
}
