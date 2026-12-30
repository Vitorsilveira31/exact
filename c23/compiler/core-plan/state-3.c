// engine/core-plan/src/state.rs
#include "core-plan.h"

static struct trap image_call_trap(struct action_fault_u32_event_error_trap error, size_t pc) {
    if (error.kind == ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP)
        return error.trap;
    if (error.kind == ACTION_FAULT_U32_EVENT_ERROR_TRAP_EVENT && error.event.kind == EVENT_ERROR_ARGUMENT)
        return error.event.argument;
    return (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
}

// state.rs:1019-1021
struct siblings_plan_value_mut_size_set_mut_pair_option image_siblings(uint32_t select, struct image *self) {
    (void)select;
    if (!self->siblings)
        return (struct siblings_plan_value_mut_size_set_mut_pair_option){};
    return (struct siblings_plan_value_mut_size_set_mut_pair_option){true, {self->siblings, &self->reads}};
}

// state.rs:1022-1024
void image_note_route_reset(uint32_t select, struct image *self) {
    (void)select;
    self->turn.did_reset = true;
}

// state.rs:1026-1039
bool image_geometry(uint32_t select, struct image *self, enum stdlib op, struct plan_value_list args,
                    size_t pc, struct plan_value *out, struct trap *error) {
    (void)select;
    if (self->siblings)
        siblings_plan_value_invalidate(self->siblings);
    if (self->state->action_geometry)
        return geometry_geometry_read(self->state->action_geometry, op, args, pc, out, error);
    struct geometry_geometry none = {};
    return geometry_geometry_read(&none, op, args, pc, out, error);
}

// state.rs:1040-1042
struct size_set *image_reads(uint32_t select, struct image *self) {
    (void)select;
    return &self->reads;
}

// state.rs:1043-1051
bool image_component_prop(uint32_t select, struct image *self, const struct plan *_plan, uint32_t derive,
                          size_t _pc, size_t _depth, struct plan_value_option *out, struct trap *error) {
    (void)select;
    (void)_plan;
    (void)_pc;
    (void)_depth;
    (void)error;
    const struct plan_value *value = instances_context_plan_value_component_prop(&self->context, derive);
    *out = value ? (struct plan_value_option){true, plan_value_clone(value)} : (struct plan_value_option){};
    return true;
}

// state.rs:1052-1064
bool image_mutation(uint32_t select, struct image *self, size_t index, bool failed, size_t pc,
                    struct plan_value *out, struct trap *error) {
    if (failed) {
        struct plan_value failure;
        if (!image_mutation_failure(select, self, index, pc, &failure, error))
            return false;
        *out = (struct plan_value){PLAN_VALUE_BOOL,
                                   .bool_ = failure.kind == PLAN_VALUE_OPTION && failure.option};
        return true;
    }
    size_t cell = data_mutation_cell(self->state->mutation_start, index, false);
    return image_read_cell(select, self, cell, pc, out, error);
}

// state.rs:1066-1075
bool image_resource_failure(uint32_t select, struct image *self, size_t index, size_t pc,
                            struct plan_value *out, struct trap *error) {
    struct size_option cell = state_state_failure_cell(self->state, index);
    if (!cell.some) {
        *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
        return false;
    }
    return image_read_cell(select, self, cell.value, pc, out, error);
}

// state.rs:1077-1083
bool image_mutation_failure(uint32_t select, struct image *self, size_t index, size_t pc,
                            struct plan_value *out, struct trap *error) {
    size_t cell = data_mutation_cell(self->state->mutation_start, index, true);
    return image_read_cell(select, self, cell, pc, out, error);
}

// state.rs:1085-1110
bool image_send(uint32_t select, struct image *self, size_t index, struct str_id source,
                struct plan_value_list args, size_t pc, struct trap *error) {
    (void)select;
    bool declared = false;
    if (self->state->data && self->allowed.some) {
        const struct plan *plan = self->allowed.value.first;
        uint32_t slot = plan->mutations.at[index].slot;
        struct writes_range range = self->allowed.value.second;
        for (uint32_t i = 0; i < range.len && !declared; i++)
            declared = plan_write(plan, range.start + i)->slot == slot;
    }
    if (!declared) {
        *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
        return false;
    }
    struct plan_value_option key = TAKE(&self->turn.send_key);
    struct send send = {.pc = pc, .index = index, .source = source, .args = args, .key = key};
    PUSH(&self->turn.sends, send);
    return true;
}

// state.rs:1112-1115
bool image_send_key(uint32_t select, struct image *self, struct plan_value key, size_t _pc,
                    struct trap *error) {
    (void)select;
    (void)_pc;
    (void)error;
    self->turn.send_key = (struct plan_value_option){true, key};
    return true;
}

// state.rs:1116-1145
bool image_call_action_prop(uint32_t select, struct image *self, uint32_t prop, struct plan_value_list args,
                            size_t pc, struct trap *error) {
    if ((select & COMPONENTS) == 0) {
        *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
        return false;
    }
    if (!self->allowed.some) {
        *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
        return false;
    }
    const struct plan *plan = self->allowed.value.first;
    if (self->call_depth >= 16) {
        *error = (struct trap){TRAP_CALL_DEPTH, .call_depth = {.pc = pc}};
        return false;
    }
    struct image callee = image_new(select, self->state, self->changes);
    callee.questions = self->questions;
    callee.context = instances_context_plan_value_clone(&self->context);
    // Each resolved frame encloses this one. The same turn can settle
    // every local through the original caller's frame chain.
    callee.turn = TAKE(&self->turn);
    callee.call_depth = self->call_depth + 1;
    struct u32_plan_value_list_pair resolved;
    struct action_fault_u32_event_error_trap fault;
    if (!actions_resolve_action_prop(select, plan, &callee, prop, args, &resolved, &fault)) {
        *error = image_call_trap(fault, pc);
        return false;
    }
    struct actions_call call;
    if (!actions_call_new(plan, resolved.first, resolved.second, &call, &fault)) {
        *error = image_call_trap(fault, pc);
        return false;
    }
    if (!image_evaluate(&callee, plan, call, &fault)) {
        *error = image_call_trap(fault, pc);
        return false;
    }
    self->turn = callee.turn;
    return true;
}

// state.rs:1146-1180
bool image_command(uint32_t select, struct image *self, struct str_id name, struct plan_value_list args,
                   size_t pc, struct trap *error) {
    (void)select;
    if (!self->allowed.some) {
        *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
        return false;
    }
    const struct plan *plan = self->allowed.value.first;
#if CORE_PLAN_LOCALIZED
    if (slice_is(plan_str(plan, name), "setLocale")) {
        if (!self->state->locale) {
            *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
            return false;
        }
        struct choice choice;
        if (!device_command(self->state->locale, plan, args, pc, &self->turn.writes, &choice, error))
            return false;
        self->turn.locale_choice = (struct choice_option){true, choice};
        return true;
    }
#endif
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    if (plan_command_result(plan_str(plan, name)).some)
        PUSH(&self->turn.around, instances_context_plan_value_addresses(&self->context));
#endif
#if CORE_PLAN_CLIPBOARD_ORDER
    if (code_clipboard_command(plan, plan_str(plan, name))) {
        struct plan_value_list calls = {};
        for (size_t i = self->turn.carried; i < self->turn.sends.count; i++) {
            const struct send *s = &self->turn.sends.at[i];
            struct plan_value_list fields = {};
            PUSH(&fields, plan_value_str(plan_str(plan, s->source)));
            PUSH(&fields, plan_value_list(plan_value_list_clone(s->args)));
            PUSH(&calls, plan_value_record(fields));
        }
        PUSH(&args, plan_value_list(calls));
        self->turn.carried = self->turn.sends.count;
    }
#endif
    PUSH(&self->turn.commands, ((struct slice_plan_value_list_pair){plan_str(plan, name), args}));
    return true;
}

// state.rs:1181-1191
bool image_demand(uint32_t select, struct image *self, size_t index, enum demand demand, size_t pc,
                  struct trap *error) {
    (void)select;
    if (!self->allowed.some) {
        *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
        return false;
    }
    bool fresh;
    enum demand *merged = size_demand_map_entry(&self->turn.demands, index, &fresh);
    *merged = fresh ? demand : demand_merge(*merged, demand);
    return true;
}

// state.rs:1192-1199
void image_refuse(uint32_t select, struct image *self, struct slice intent, struct slice message) {
    (void)select;
    if (self->siblings)
        siblings_plan_value_invalidate(self->siblings);
    PUSH(&self->turn.journal, format("router {} refused: {}", intent, message));
}

// state.rs:1200-1205
bool image_param(uint32_t select, const struct image *self, uint16_t index, size_t pc, struct plan_value *out,
                 struct trap *error) {
    (void)select;
    if (index >= self->params.count) {
        *error = (struct trap){TRAP_BAD_PARAM, .bad_param = {.pc = pc, .index = index}};
        return false;
    }
    *out = plan_value_clone(&self->params.at[index]);
    return true;
}

// state.rs:1206-1227
bool image_store(uint32_t select, struct image *self, uint32_t slot, struct plan_value value, size_t pc,
                 struct trap *error) {
    (void)select;
    bool declared = false;
    if (self->allowed.some) {
        const struct plan *plan = self->allowed.value.first;
        struct writes_range range = self->allowed.value.second;
        for (uint32_t i = 0; i < range.len && !declared; i++)
            declared = plan_write(plan, range.start + i)->slot == slot;
    }
    if (!declared) {
        *error = (struct trap){TRAP_WRITE_NOT_DECLARED, .write_not_declared = {.pc = pc, .slot = slot}};
        return false;
    }
    if (!self->state->graph.slots.at[slot].cell.some
        && !instances_context_plan_value_owner_slot(&self->context, slot).some) {
        *error = (struct trap){TRAP_BAD_SCOPE, .bad_scope = {.pc = pc, .depth = 0}};
        return false;
    }
    if (self->state->running_action.some)
        PUSH(&self->state->last_write_pcs,
             ((struct u32_u64_pair){slot, ((uint64_t)self->state->running_action.value << 32) | pc}));
    PUSH(&self->turn.writes, ((struct u32_plan_value_pair){slot, value}));
    return true;
}

// state.rs:1228-1231
struct f64_option image_clock(uint32_t select, struct image *self) {
    (void)select;
    (void)size_set_add(&self->reads,
                       bindings_bindings_plan_value_unit_destination_clock_source(&self->state->graph));
    return (struct f64_option){true, self->state->now_ms};
}

// state.rs:1232-1234
struct core_route_routes *image_routes(uint32_t select, const struct image *self) {
    (void)select;
    struct core_route_routes_ref_route_links_pair_option routing = state_state_routing(self->state);
    return routing.some ? routing.value.first : nullptr;
}

// state.rs:1235-1260
bool image_slot(uint32_t select, struct image *self, uint32_t id, size_t pc, struct plan_value *out,
                struct trap *error) {
    if (id < self->state->graph.slots.count && !self->state->graph.slots.at[id].cell.some) {
        // The image holds a context for actions and their arguments.
        // Render scopes record their local reads before delegating here.
        struct slice_plan_value_ref_pair_option owner =
            instances_context_plan_value_owner_slot(&self->context, id);
        if (!owner.some) {
            *error = (struct trap){TRAP_BAD_SCOPE, .bad_scope = {.pc = pc, .depth = 0}};
            return false;
        }
        *out = plan_value_clone(owner.value.second);
        return true;
    }
    struct plan_value value;
    if (!image_read_cell(select, self, id, pc, &value, error))
        return false;
    if (!size_plan_value_map_has(self->changes, id)) {
        EACH (pending, self->state->pending_direct_slots) {
            if (pending->first == id) {
                *out = plan_value_clone(&pending->second);
                return true;
            }
        }
    }
    *out = value;
    return true;
}

// state.rs:1261-1261
bool image_bound(uint32_t select, const struct image *self, uint16_t depth, size_t pc, struct plan_value *out,
                 struct trap *error) {
    (void)select;
    const struct plan_value *value = instances_context_plan_value_bound(&self->context, depth);
    if (!value) {
        *error = (struct trap){TRAP_BAD_SCOPE, .bad_scope = {.pc = pc, .depth = depth}};
        return false;
    }
    *out = plan_value_clone(value);
    return true;
}

// state.rs:1261-1261
struct u16_option image_cut(uint32_t select, const struct image *self, struct u32_option region) {
    (void)select;
    return instances_context_plan_value_cut(&self->context, region);
}

// state.rs:1261-1261
bool image_index(uint32_t select, const struct image *self, uint16_t depth, size_t pc, struct plan_value *out,
                 struct trap *error) {
    (void)select;
    struct plan_value_ref_size_pair_option item = instances_context_plan_value_item(&self->context, depth);
    if (!item.some) {
        *error = (struct trap){TRAP_BAD_SCOPE, .bad_scope = {.pc = pc, .depth = depth}};
        return false;
    }
    *out = (struct plan_value){PLAN_VALUE_NUMBER, .number = (double)item.value.second};
    return true;
}

// state.rs:1261-1261
bool image_item(uint32_t select, const struct image *self, uint16_t depth, size_t pc, struct plan_value *out,
                struct trap *error) {
    (void)select;
    struct plan_value_ref_size_pair_option item = instances_context_plan_value_item(&self->context, depth);
    if (!item.some) {
        *error = (struct trap){TRAP_BAD_SCOPE, .bad_scope = {.pc = pc, .depth = depth}};
        return false;
    }
    *out = plan_value_clone(item.value.first);
    return true;
}

// state.rs:1262-1268
struct core_eval_step_list_option image_executable(uint32_t select, const struct image *self, uint32_t id) {
    (void)select;
    if (!self->state->plan)
        return (struct core_eval_step_list_option){};
    const struct plan *plan = self->state->plan;
    const struct derives_row *row = plan_unsettled_body(plan, id);
    if (!row)
        return (struct core_eval_step_list_option){};
    struct core_eval_step_list steps;
    struct slice error = {};
    if (!mounted_bodies_resolve(&self->state->bodies, plan, row->body, &steps, &error))
        return (struct core_eval_step_list_option){};
    return (struct core_eval_step_list_option){true, steps};
}

// state.rs:1270-1272
struct shareable *image_shareable(uint32_t select, const struct image *self) {
    (void)select;
    return &self->state->shareable;
}

// state.rs:1274-1276
struct cache_shared *image_values(uint32_t select, struct image *self, struct u32_option region) {
    (void)select;
    return region.some ? nullptr : &self->shared;
}

// state.rs:1277-1302
bool image_derive(uint32_t select, struct image *self, uint32_t i, size_t pc, struct plan_value *out,
                  struct trap *error) {
    if (i >= self->state->derives.count || !self->state->derives.at[i].some) {
        *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
        return false;
    }
    const struct derived *derived = &self->state->derives.at[i].value;
    if (i > self->deriving && derived->alias.some) {
        // The graph reserves a source per derive. An alias uses its original
        // slot, leaving the last reserved source free to record this wait.
        (void)size_set_add(&self->reads,
                           bindings_bindings_plan_value_unit_destination_clock_source(&self->state->graph)
                               - 1);
    }
    if (derived->alias.some && derived->alias.value == ALIAS_PROJECTION) {
        size_t cell = derived->slot;
        struct book *data = self->state->data;
        struct resource_rows rows = data ? data->resources(data->self) : (struct resource_rows){};
        struct plan_value_option value = {};
        if (data && rows.project)
            value = rows.project(rows.rows, data->cell(data->self, 0, RESOURCE_PART_VALUE), cell, i,
                                 self->questions);
        if (value.some) {
            (void)size_set_add(&self->reads, cell);
            *out = value.value;
            return true;
        }
    }
    return image_slot(select, self, derived->slot, pc, out, error);
}

// state.rs:1303-1327
bool image_resource(uint32_t select, struct image *self, uint32_t i, enum resource_part part, size_t pc,
                    struct plan_value *out, struct trap *error) {
    struct book *data = self->state->data;
    if (!data) {
        *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
        return false;
    }
    size_t cell = data->cell(data->self, i, part);
    if (cell > UINT32_MAX) {
        *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = pc}};
        return false;
    }
    struct plan_value value;
    if (!image_slot(select, self, (uint32_t)cell, pc, &value, error))
        return false;
    if (part == RESOURCE_PART_VALUE) {
        const struct core_data_question *question = nullptr;
        if (self->questions.some)
            question = size_core_data_question_map_get(self->questions.value, i);
        const struct plan_value *items = data->aggregate(data->self, i, question);
        if (items) {
            *out = plan_value_clone(items);
            return true;
        }
        if (value.kind == PLAN_VALUE_UNIT) {
            struct data_baked *baked = size_data_baked_map_get(self->state->baked, i);
            if (baked) {
                *out = plan_value_clone(data_baked_read(baked, self->state, i, true));
                return true;
            }
        }
    }
    *out = value;
    return true;
}

// engine/core-plan/src/state.rs:1331-1338
bool state_eval(bool (*run)(struct core_eval_step_list, const struct plan *, struct core_eval_scope *,
                            struct plan_value *out, struct trap *error),
                struct core_eval_step_list steps, const struct plan *plan, struct core_eval_scope *scope,
                struct plan_value *out, struct trap *error) {
    if (!run) {
        *error = (struct trap){TRAP_MALFORMED, .malformed = {.pc = 0}};
        return false;
    }
    return run(steps, plan, scope, out, error);
}

// state.rs:1360-1364
struct slice_list state_once(struct slice_list lines) {
    struct slice_set seen = {};
    RETAIN(line, &lines, slice_set_add(&seen, *line));
    return lines;
}
