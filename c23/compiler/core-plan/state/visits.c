// engine/core-plan/src/state/visits.rs
#include "../core-plan.h"

static void visits_watch_outlet(const struct plan *plan, uint32_t slot, struct state_state *state,
                                struct core_eval_scope *root);
static struct u64_option visits_visit_around(const struct plan *plan, struct visit_inputs_row_list inputs,
                                             const struct instances_context_plan_value *place);
static struct core_eval_scope visits_scope(struct visits_frame *self);
static bool visits_malformed(size_t pc, struct trap *error);

// The arm of the region that encloses `arm`, which is the parent of the arm's own region.
static struct u32_option visits_parent_arm(const struct plan *plan, struct u32_option arm) {
    if (!arm.some)
        return arm;
    return plan_region(plan, plan_arm(plan, arm.value)->region)->arm;
}

// The cell that a bytecode instruction reads, when it reads one.
static struct size_option visits_watch_cell(const struct plan *plan, struct state_state *state,
                                            const struct bytecode_instruction *step) {
    size_t id = step->args.at[0];
    if (step->op == OPCODE_LOAD_SLOT)
        return (struct size_option){true, id};
    if (step->op == OPCODE_LOAD_DERIVE) {
        const struct derived_option *derive = &state->derives.at[id];
        return derive->some ? (struct size_option){true, derive->value.slot} : (struct size_option){};
    }
    if (opcode_reads_mutation(step->op)) {
        bool failed = step->op == OPCODE_FAILED_MUTATION || step->op == OPCODE_FAILURE_MUTATION;
        return (struct size_option){true, data_mutation_cell(state->mutation_start, id, failed)};
    }
    if (step->op == OPCODE_FAILURE_RESOURCE)
        return state_state_failure_cell(state, id);
    if (step->op == OPCODE_CALL && id == STDLIB_PERFORMANCE_NOW)
        return (struct size_option){
            true, bindings_bindings_plan_value_unit_destination_clock_source(&state->graph)};
    struct resource_part_option part = resource_part_from_opcode(step->op);
    if (!part.some)
        return (struct size_option){};
    return (struct size_option){true, core_data_cell(plan, id, part.value)};
}

// visits.rs:70-100
static void visits_watch_outlet(const struct plan *plan, uint32_t slot, struct state_state *state,
                                struct core_eval_scope *root) {
    struct size_set *reads = root->reads(root->self);
    if (!reads)
        return;
    struct u32_option outer = visits_parent_arm(plan, visits_parent_arm(plan, plan_slot(plan, slot)->owner));
    while (outer.some) {
        const struct regions_row *region = plan_region(plan, plan_arm(plan, outer.value)->region);
        outer = region->arm;
        if (region->kind == REGION_KIND_EACH)
            continue;
        struct u8_list code = plan_code_at(plan, region->subject);
        struct bytecode_instruction_list steps = code_scan_instructions(code);
        EACH (step, steps) {
            struct size_option cell = visits_watch_cell(plan, state, step);
            if (cell.some)
                size_set_add(reads, cell.value);
        }
    }
}

// visits.rs:103-108
// The visit that this place is in.
static struct u64_option visits_visit_around(const struct plan *plan, struct visit_inputs_row_list inputs,
                                             const struct instances_context_plan_value *place) {
    struct u32_option arm = plan_slot(plan, inputs.at[0].slot)->owner;
    if (!arm.some)
        return (struct u64_option){};
    // The route arm sits immediately inside the visit walk.
    struct u16_option cut =
        instances_context_plan_value_cut(place, (struct u32_option){true, plan_arm(plan, arm.value)->region});
    if (!cut.some || cut.value == UINT16_MAX)
        return (struct u64_option){};
    struct plan_value_ref_size_pair_option item = instances_context_plan_value_item(place, cut.value + 1);
    if (!item.some)
        return (struct u64_option){};
    return core_route_visit_id(item.value.first);
}

// visits.rs:28-65
struct core_eval_scope *visits_frame(const struct plan *plan, struct visit_inputs_row_list inputs,
                                     struct core_eval_scope *root, struct visits_edits_option edits,
                                     struct mounted_bodies *bodies,
                                     bool (*run)(struct core_eval_step_list, const struct plan *,
                                                 struct core_eval_scope *, struct plan_value *out,
                                                 struct trap *error)) {
    if (edits.some)
        // The edit's state is only read here.
        visits_watch_outlet(plan, inputs.at[0].slot, (struct state_state *)edits.value.state, root);
    // A field edit already carries its visit. Avoid scanning the mounted scene on each keystroke.
    struct u64_instances_context_plan_value_map owners = {};
    if (edits.some && !edits.value.only && edits.value.state->region.some) {
        struct plan_value_ref_instances_context_plan_value_pair_list rows =
            instances_instances_plan_value_row_owners(&edits.value.state->region.value.live,
                                                      inputs.at[0].slot);
        EACH (row, rows) {
            struct u64_option id = core_route_visit_id(row->first);
            if (id.some)
                u64_instances_context_plan_value_map_put(&owners, id.value,
                                                         instances_context_plan_value_clone(&row->second));
        }
    }
#if CORE_PLAN_LIST_SELECTION
    if (edits.some)
        EACH (opened, edits.value.opened) {
            struct u64_option id = visits_visit_around(plan, inputs, opened);
            if (id.some)
                u64_instances_context_plan_value_map_put(&owners, id.value,
                                                         instances_context_plan_value_clone(opened));
        }
#endif
    struct visits_frame *frame = BOX((struct visits_frame){
        .plan = plan,
        .inputs = inputs,
        .root = root,
        .owners = owners,
        .edits = edits,
        .bodies = bodies,
        .run = run,
        .entry = {.kind = PLAN_VALUE_UNIT},
    });
    return BOX(visits_scope(frame));
}

// visits.rs:123-165
bool visits_frame_enter_visit(struct visits_frame *self, const struct plan_value *entry, bool *out,
                              struct trap *error) {
    struct u64_option id = core_route_visit_id(entry);
    if (!id.some)
        return visits_malformed(0, error);
    const struct instances_context_plan_value *owner = nullptr;
    if (self->edits.some && self->edits.value.only) {
        const struct instances_context_plan_value *context = self->edits.value.only;
        struct u64_option edited = visits_visit_around(self->plan, self->inputs, context);
        if (!edited.some)
            return visits_malformed(0, error);
        if (edited.value != id.value) {
            *out = false;
            return true;
        }
        owner = context;
    } else {
        owner = u64_instances_context_plan_value_map_get(self->owners, id.value);
    }
    self->entry = plan_value_clone(entry);
    self->values = (struct u32_plan_value_map){};
    if (owner) {
        EACH (input, self->inputs) {
            if (input->initial_only)
                continue;
            uint32_t slot = input->slot;
            struct slice_plan_value_ref_pair_option owned =
                instances_context_plan_value_owner_slot(owner, slot);
            if (!owned.some)
                return visits_malformed(0, error);
            const struct plan_value *edit = nullptr;
            if (self->edits.some) {
                struct u32_plan_value_map *by_slot =
                    slice_u32_plan_value_map_map_get(self->edits.value.writes, owned.value.first);
                if (by_slot)
                    edit = u32_plan_value_map_get(*by_slot, slot);
            }
            u32_plan_value_map_put(&self->values, slot, plan_value_clone(edit ? edit : owned.value.second));
        }
        *out = true;
        return true;
    }
    // Until the outlet mounts, changes to an initializer's root inputs
    // can still change the draft the visit will display.
    struct core_eval_scope scope = visits_scope(self);
    EACH (input, self->inputs) {
        const struct slots_row *slot = plan_slot(self->plan, input->slot);
        struct core_eval_step_list steps = {};
        struct slice lower_error = {};
        if (!mounted_bodies_resolve(self->bodies, self->plan, slot->init, &steps, &lower_error))
            return visits_malformed(0, error);
        struct plan_value value = {};
        if (!self->run(steps, self->plan, &scope, &value, error))
            return false;
        if (!plan_value_conforms(&value, self->plan, slot->ty)) {
            *error =
                (struct trap){.kind = TRAP_SLOT_VALUE,
                              .slot_value = {input->slot, plan_value_typed(&value, self->plan, slot->ty)}};
            return false;
        }
        u32_plan_value_map_put(&self->values, input->slot, value);
    }
    *out = true;
    return true;
}

// visits.rs:167-175
struct u16_option visits_frame_cut(const struct visits_frame *self, struct u32_option region) {
    const struct plan *plan = self->plan;
    struct u32_option arm = plan_slot(plan, self->inputs.at[0].slot)->owner;
    uint16_t depth = 0;
    for (;;) {
        struct u32_option arm_region = {};
        if (arm.some)
            arm_region = (struct u32_option){true, plan_arm(plan, arm.value)->region};
        if (u32_option_equal(arm_region, region))
            return (struct u16_option){true, depth};
        if (!arm.some || depth == UINT16_MAX)
            return (struct u16_option){};
        arm = plan_region(plan, plan_arm(plan, arm.value)->region)->arm;
        depth++;
    }
}

// visits.rs:177-184
bool visits_frame_item(const struct visits_frame *self, uint16_t depth, size_t pc, struct plan_value *out,
                       struct trap *error) {
    // The route arm sits immediately inside the visit walk.
    if (depth == 1) {
        *out = plan_value_clone(&self->entry);
        return true;
    }
    *error = (struct trap){.kind = TRAP_BAD_SCOPE, .bad_scope = {pc, depth}};
    return false;
}

// visits.rs:186-191
bool visits_frame_slot(struct visits_frame *self, uint32_t id, size_t pc, struct plan_value *out,
                       struct trap *error) {
    const struct plan_value *value = u32_plan_value_map_get(self->values, id);
    if (value) {
        *out = plan_value_clone(value);
        return true;
    }
    return self->root->slot(self->root->self, id, pc, out, error);
}

// visits.rs:193-196
struct f64_option visits_frame_clock(struct visits_frame *self) {
    return self->root->clock(self->root->self);
}

// visits.rs:193-196
bool visits_frame_derive(struct visits_frame *self, uint32_t id, size_t pc, struct plan_value *out,
                         struct trap *error) {
    return self->root->derive(self->root->self, id, pc, out, error);
}

// visits.rs:193-196
struct core_eval_step_list_option visits_frame_executable(const struct visits_frame *self, uint32_t id) {
    return self->root->executable(self->root->self, id);
}

// visits.rs:193-196
bool visits_frame_mutation(struct visits_frame *self, size_t id, bool failed, size_t pc,
                           struct plan_value *out, struct trap *error) {
    return self->root->mutation(self->root->self, id, failed, pc, out, error);
}

// visits.rs:193-196
bool visits_frame_mutation_failure(struct visits_frame *self, size_t id, size_t pc, struct plan_value *out,
                                   struct trap *error) {
    return self->root->mutation_failure(self->root->self, id, pc, out, error);
}

// visits.rs:193-196
struct size_set *visits_frame_reads(struct visits_frame *self) {
    return self->root->reads(self->root->self);
}

// visits.rs:193-196
bool visits_frame_resource(struct visits_frame *self, uint32_t id, enum resource_part part, size_t pc,
                           struct plan_value *out, struct trap *error) {
    return self->root->resource(self->root->self, id, part, pc, out, error);
}

// visits.rs:193-196
bool visits_frame_resource_failure(struct visits_frame *self, size_t id, size_t pc, struct plan_value *out,
                                   struct trap *error) {
    return self->root->resource_failure(self->root->self, id, pc, out, error);
}

// visits.rs:193-196
struct core_route_routes *visits_frame_routes(const struct visits_frame *self) {
    return self->root->routes(self->root->self);
}

// The scope of a frame: the methods that Frame defines, the methods it forwards to its root, and
// the defaults of the `Scope` trait for the rest.
static bool visits_malformed(size_t pc, struct trap *error) {
    *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {pc}};
    return false;
}

static bool visits_no_component_prop(void *, const struct plan *, uint32_t, size_t, size_t,
                                     struct plan_value_option *out, struct trap *) {
    *out = (struct plan_value_option){};
    return true;
}

static bool visits_no_indexes_derives(void *) {
    return false;
}

static void visits_no_note_route_reset(void *) {}

static bool visits_no_geometry(void *, enum stdlib, struct plan_value_list, size_t pc, struct plan_value *,
                               struct trap *error) {
    *error = (struct trap){.kind = TRAP_MISSING_CAPABILITY, .missing_capability = {pc, TEXT("geometry")}};
    return false;
}

static struct bindings_source_plan_value_list_size_plan_value_map_pair_option visits_no_slot_changes(void *) {
    return (struct bindings_source_plan_value_list_size_plan_value_map_pair_option){};
}

static struct shareable *visits_no_shareable(void *) {
    return nullptr;
}

static struct cache_shared *visits_no_values(void *, struct u32_option) {
    return nullptr;
}

static bool visits_no_param(void *, uint16_t index, size_t pc, struct plan_value *, struct trap *error) {
    *error = (struct trap){.kind = TRAP_BAD_PARAM, .bad_param = {pc, index}};
    return false;
}

static bool visits_no_index(void *, uint16_t depth, size_t pc, struct plan_value *, struct trap *error) {
    *error = (struct trap){.kind = TRAP_BAD_SCOPE, .bad_scope = {pc, depth}};
    return false;
}

static bool visits_no_store(void *, uint32_t slot, struct plan_value, size_t pc, struct trap *error) {
    *error = (struct trap){.kind = TRAP_WRITE_NOT_DECLARED, .write_not_declared = {pc, slot}};
    return false;
}

static bool visits_no_demand(void *, size_t, enum demand, size_t pc, struct trap *error) {
    return visits_malformed(pc, error);
}

static bool visits_no_send(void *, size_t, struct str_id, struct plan_value_list, size_t pc,
                           struct trap *error) {
    return visits_malformed(pc, error);
}

static bool visits_no_send_key(void *, struct plan_value, size_t pc, struct trap *error) {
    return visits_malformed(pc, error);
}

static bool visits_no_command(void *, struct str_id, struct plan_value_list, size_t pc, struct trap *error) {
    return visits_malformed(pc, error);
}

static bool visits_no_call_action_prop(void *, uint32_t, struct plan_value_list, size_t pc,
                                       struct trap *error) {
    return visits_malformed(pc, error);
}

static void visits_no_refuse(void *, struct slice, struct slice) {}

static struct siblings_plan_value_mut_size_set_mut_pair_option visits_no_siblings(void *) {
    return (struct siblings_plan_value_mut_size_set_mut_pair_option){};
}

static struct core_route_routes *visits_scope_routes(void *self) {
    return visits_frame_routes(self);
}

static struct f64_option visits_scope_clock(void *self) {
    return visits_frame_clock(self);
}

static bool visits_scope_enter_visit(void *self, const struct plan_value *entry, bool *out,
                                     struct trap *error) {
    return visits_frame_enter_visit(self, entry, out, error);
}

static bool visits_scope_slot(void *self, uint32_t id, size_t pc, struct plan_value *out,
                              struct trap *error) {
    return visits_frame_slot(self, id, pc, out, error);
}

static bool visits_scope_derive(void *self, uint32_t id, size_t pc, struct plan_value *out,
                                struct trap *error) {
    return visits_frame_derive(self, id, pc, out, error);
}

static bool visits_scope_resource(void *self, uint32_t id, enum resource_part part, size_t pc,
                                  struct plan_value *out, struct trap *error) {
    return visits_frame_resource(self, id, part, pc, out, error);
}

static struct core_eval_step_list_option visits_scope_executable(void *self, uint32_t id) {
    return visits_frame_executable(self, id);
}

static struct u16_option visits_scope_cut(void *self, struct u32_option region) {
    return visits_frame_cut(self, region);
}

static bool visits_scope_item(void *self, uint16_t depth, size_t pc, struct plan_value *out,
                              struct trap *error) {
    return visits_frame_item(self, depth, pc, out, error);
}

static bool visits_scope_mutation(void *self, size_t id, bool failed, size_t pc, struct plan_value *out,
                                  struct trap *error) {
    return visits_frame_mutation(self, id, failed, pc, out, error);
}

static bool visits_scope_resource_failure(void *self, size_t id, size_t pc, struct plan_value *out,
                                          struct trap *error) {
    return visits_frame_resource_failure(self, id, pc, out, error);
}

static bool visits_scope_mutation_failure(void *self, size_t id, size_t pc, struct plan_value *out,
                                          struct trap *error) {
    return visits_frame_mutation_failure(self, id, pc, out, error);
}

static struct size_set *visits_scope_reads(void *self) {
    return visits_frame_reads(self);
}

static struct core_eval_scope visits_scope(struct visits_frame *self) {
    return (struct core_eval_scope){
        .self = self,
        .component_prop = visits_no_component_prop,
        .indexes_derives = visits_no_indexes_derives,
        .routes = visits_scope_routes,
        .note_route_reset = visits_no_note_route_reset,
        .clock = visits_scope_clock,
        .geometry = visits_no_geometry,
        .enter_visit = visits_scope_enter_visit,
        .slot = visits_scope_slot,
        .slot_changes = visits_no_slot_changes,
        .derive = visits_scope_derive,
        .resource = visits_scope_resource,
        .executable = visits_scope_executable,
        .shareable = visits_no_shareable,
        .values = visits_no_values,
        .cut = visits_scope_cut,
        .param = visits_no_param,
        .index = visits_no_index,
        .bound = visits_no_index,
        .item = visits_scope_item,
        .store = visits_no_store,
        .demand = visits_no_demand,
        .mutation = visits_scope_mutation,
        .resource_failure = visits_scope_resource_failure,
        .mutation_failure = visits_scope_mutation_failure,
        .send = visits_no_send,
        .send_key = visits_no_send_key,
        .command = visits_no_command,
        .call_action_prop = visits_no_call_action_prop,
        .refuse = visits_no_refuse,
        .siblings = visits_no_siblings,
        .reads = visits_scope_reads,
    };
}
