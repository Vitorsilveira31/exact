// contract/lower/src/termination.rs
#include "lower.h"

static struct termination_input_option termination_pass_external_slot(const struct plan *plan, uint32_t id,
                                                                      const struct slots_row *row,
                                                                      struct bool_list panels);
static struct evaluation termination_pass_read_action(struct termination_pass *self, uint32_t action);
static void termination_pass_collect_writer_shapes(struct termination_pass *self);
static void termination_pass_read_derive(struct termination_pass *self, size_t i,
                                         const struct derives_row *row);

// termination.rs:142-148
bool site_bound_holds_for_all_admitted_values(const struct site_bound *self) {
    // Assumptions has one variant, so the match is this arm alone.
    return self->steps.kind == TERMINATION_BOUND_AT_MOST && self->steps.at_most <= LIST_STEP_LIMIT;
}

// termination.rs:168-170
struct termination_check termination_check_new(const struct plan *plan) {
    return termination_check_with_render_bindings(plan, true);
}

// termination.rs:174-187
struct termination_check termination_check_with_render_bindings(const struct plan *plan,
                                                                bool render_bindings) {
    struct termination_pass pass = termination_pass_new(plan);
    pass.iterations = (struct u32_set_option){true};
    pass.visited = (struct visited_option){true};
    pass.render_bindings = render_bindings;
    struct site_bound_list_visits_size_coverage_option_tuple analysis = termination_pass_analyze(pass);
    if (!analysis.fourth.some)
        UNREACHABLE("verification requests body coverage");
    return (struct termination_check){plan, analysis.first, analysis.second, analysis.third,
                                      analysis.fourth.value};
}

// termination.rs:212-223
void termination_check_warnings(struct termination_check self, const struct sites *mapped,
                                void (*emit)(void *context, struct termination_site, struct warnings_finding),
                                void *context) {
    warnings_format_for(self.plan, (struct types_checked_ref_sites_ref_pair){nullptr, mapped}, self.bounds,
                        true, emit, context, &self.visits);
}

// termination.rs:261-326
struct termination_pass termination_pass_new(const struct plan *plan) {
    struct termination_pass pass = {.plan = plan, .graph = values_graph_new(), .render_bindings = true};
    pass.owned_slots.count = pass.owned_slots.room = plan->regions.count;
    pass.owned_slots.at = allocate(pass.owned_slots.count * sizeof *pass.owned_slots.at);
    pass.scopes.count = pass.scopes.room = plan->nodes.count + plan->regions.count;
    pass.scopes.at = allocate(pass.scopes.count * sizeof *pass.scopes.at);
    struct bool_list panels = inputs_carried_panels(plan, &pass.graph);
    for (uint32_t i = 0; i < plan->slots.count; i++) {
        const struct slots_row *row = &plan->slots.at[i];
        struct termination_input_option external = termination_pass_external_slot(plan, i, row, panels);
        struct termination_input input =
            external.some ? external.value : (struct termination_input){TERMINATION_INPUT_SLOT, .slot = i};
        struct lower_values_value value =
            termination_pass_unknown(&pass, (struct values_form){VALUES_FORM_TYPED, .typed = row->ty}, input);
        if (row->owner.some && !external.some && !plan_list_maximum(plan, row->ty).some)
            PUSH(&pass.owned_slots.at[plan_arm(plan, row->owner.value)->region], i);
        PUSH(&pass.slots, ((struct termination_slot){value, ZERO, {}, external}));
    }
    EACH (row, plan->derives) {
        size_t size =
            values_graph_input(&pass.graph, (struct termination_input){TERMINATION_INPUT_PLAN_VALUE});
        struct lower_values_value value =
            lower_values_value_measured(size, (struct values_form){VALUES_FORM_TYPED, .typed = row->ty},
                                        (struct termination_input){TERMINATION_INPUT_PLAN_VALUE});
        termination_pass_note_length(&pass, value);
        size_t steps =
            values_graph_input(&pass.graph, (struct termination_input){TERMINATION_INPUT_PLAN_VALUE});
        PUSH(&pass.derives, ((struct evaluation){value, steps}));
    }
    for (uint32_t i = 0; i < plan->resources.count; i++) {
        const struct resources_row *row = &plan->resources.at[i];
        struct termination_input input = {TERMINATION_INPUT_REPLY, .reply = i};
        struct lower_values_value value =
            termination_pass_unknown(&pass, (struct values_form){VALUES_FORM_TYPED, .typed = row->ty}, input);
        if (row->each.len) {
            // The subject bounds the number of members; a reply
            // supplies each member's payload independently.
            struct u32_option elem = plan_type(plan, row->ty)->elem;
            struct values_form form = elem.some ? (struct values_form){VALUES_FORM_TYPED, .typed = elem.value}
                                                : (struct values_form){VALUES_FORM_UNKNOWN};
            struct lower_values_value item = termination_pass_unknown(&pass, form, input);
            value = termination_pass_list(&pass, value.size, item, input);
        }
        PUSH(&pass.resources, value);
    }
    return pass;
}

// termination.rs:328-331
struct site_bound_list_visits_pair termination_pass_run(struct termination_pass self) {
    struct site_bound_list_visits_size_coverage_option_tuple analysis = termination_pass_analyze(self);
    return (struct site_bound_list_visits_pair){analysis.first, analysis.second};
}

// termination.rs:333-419
struct site_bound_list_visits_size_coverage_option_tuple termination_pass_analyze(
    struct termination_pass self) {
    const struct plan *plan = self.plan;
    termination_pass_collect_writer_shapes(&self);
    for (uint32_t i = 0; i < plan->derives.count; i++)
        if (!plan->derives.at[i].owner.some)
            termination_pass_read_derive(&self, i, &plan->derives.at[i]);
    termination_pass_render(&self);
    termination_pass_passed_actions(&self);
    termination_pass_requests(&self);
    termination_pass_clocks(&self);
    for (uint32_t i = 0; i < plan->derives.count; i++)
        if (plan->derives.at[i].owner.some)
            termination_pass_read_derive(&self, i, &plan->derives.at[i]);
    for (uint32_t i = 0; i < plan->actions.count; i++) {
        termination_pass_visit_body(&self, COVERAGE_KIND_ACTION, i);
        struct evaluation evaluation = termination_pass_read_action(&self, i);
        PUSH(&self.sites, ((struct termination_site_size_size_triple){
                              {TERMINATION_SITE_ACTION, .action = i}, evaluation.steps, ONE}));
    }
    for (uint32_t i = 0; i < plan->mutations.count; i++) {
        struct lower_values_value value = termination_pass_opaque(
            &self, (struct termination_input){TERMINATION_INPUT_MUTATION, .mutation = i});
        termination_pass_record_write(&self, plan->mutations.at[i].slot, value);
    }
    for (uint32_t i = 0; i < plan->slots.count; i++) {
        const struct slots_row *row = &plan->slots.at[i];
        struct render_scope scope = termination_pass_owner(&self, row->owner);
        termination_pass_visit_body(&self, COVERAGE_KIND_STATE, i);
        struct evaluation output =
            termination_pass_evaluate(&self, row->init, (struct lower_code_scope){.frames = scope.frames});
        struct termination_slot *entry = &self.slots.at[i];
        if (!plan_list_maximum(plan, row->ty).some) {
            size_t initial = entry->external.some ? values_graph_input(&self.graph, entry->external.value)
                                                  : output.value.size;
            size_t size = values_graph_pair(&self.graph, VALUES_OP_MAXIMUM, initial, entry->writes);
            values_graph_link(&self.graph, entry->value.size, size, entry->value.input);
        }
        PUSH(&self.sites, ((struct termination_site_size_size_triple){
                              {TERMINATION_SITE_STATE, .state = i}, output.steps, scope.instances}));
    }
    struct values_cause_list sources = values_graph_solve(&self.graph);
    values_graph_count(&self.graph, self.sites.count);
    struct site_bound_list bounds = {};
    EACH (s, self.sites) {
        struct site_bound bound = {};
        bound.site = s->first;
        bound.steps = values_graph_bound(&self.graph, s->second, sources);
        bound.instances = values_graph_bound(&self.graph, s->third, sources);
        bound.assumptions = ASSUMPTIONS_ADMITTED_VALUES;
        bound.row_remedies = values_graph_remedies(&self.graph, s->third);
        if (!site_bound_holds_for_all_admitted_values(&bound)) {
            bound.remedies = values_graph_step_remedies(&self.graph, s->second);
            bound.repeated = values_graph_repeated_derive(&self.graph, s->second);
            if (bound.steps.kind != TERMINATION_BOUND_AT_MOST)
                bound.rows = values_graph_rows_at_limit(&self.graph, s->second);
        }
        PUSH(&bounds, bound);
    }
    size_t iteration_sites = self.iterations.some ? self.iterations.value.count : 0;
    struct coverage_option coverage = {};
    if (self.visited.some)
        coverage = (struct coverage_option){true, visited_finish(self.visited.value, plan)};
    return (struct site_bound_list_visits_size_coverage_option_tuple){bounds, self.graph.work,
                                                                      iteration_sites, coverage};
}

// termination.rs:421-423
void termination_pass_visit_body(struct termination_pass *self, enum coverage_kind kind, uint32_t id) {
    termination_pass_visit_expression(self, kind, id);
}

// termination.rs:425-430
void termination_pass_visit_expression(struct termination_pass *self, enum coverage_kind kind, uint64_t id) {
    if (self->visited.some) {
        visited_record(&self->visited.value, kind, id);
        values_graph_count(&self->graph, 1);
    }
}

// termination.rs:432-453
static struct termination_input_option termination_pass_external_slot(const struct plan *plan, uint32_t id,
                                                                      const struct slots_row *row,
                                                                      struct bool_list panels) {
    if (plan->router.some && plan->router.value == id)
        return (struct termination_input_option){true, {TERMINATION_INPUT_ROUTE}};
    if ((plan->locale.some && plan->locale.value == id) || (plan->format.some && plan->format.value == id))
        return (struct termination_input_option){true, {TERMINATION_INPUT_LOCALE, .locale = id}};
    if (plan->snapshot_entry.length
        && slice_in(plan_str(plan, row->name), "snapshot_props", "snapshot_state", "snapshot_configuration"))
        return (struct termination_input_option){true, {TERMINATION_INPUT_SNAPSHOT, .snapshot = id}};
    if (row->persist)
        return (struct termination_input_option){true,
                                                 {TERMINATION_INPUT_PERSISTED_STATE, .persisted_state = id}};
    if (row->late)
        return (struct termination_input_option){true, {TERMINATION_INPUT_LATE_STATE, .late_state = id}};
    if (!row->owner.some || panels.at[row->owner.value])
        return (struct termination_input_option){true,
                                                 {TERMINATION_INPUT_CARRIED_STATE, .carried_state = id}};
    return (struct termination_input_option){};
}

// termination.rs:455-463
static struct evaluation termination_pass_read_action(struct termination_pass *self, uint32_t action) {
    return termination_pass_evaluate(self, plan_action(self->plan, action)->body,
                                     (struct lower_code_scope){.action = {true, action}});
}

// termination.rs:465-492
static void termination_pass_collect_writer_shapes(struct termination_pass *self) {
    const struct plan *plan = self->plan;
    // Read scoped writers before exposing any slot shape. Their own
    // reads see typed unknowns, so a writer cannot use its result as
    // evidence for what its next invocation receives.
    self->collecting_writer_shapes = true;
    for (uint32_t i = 0; i < plan->actions.count; i++) {
        values_graph_count(&self->graph, 1);
        bool scoped = false;
        EACH (id, writes_range_iter(plan->actions.at[i].writes)) {
            values_graph_count(&self->graph, 1);
            if (!self->slots.at[plan_write(plan, *id)->slot].external.some) {
                scoped = true;
                break;
            }
        }
        if (scoped)
            termination_pass_read_action(self, i);
    }
    for (uint32_t i = 0; i < plan->mutations.count; i++) {
        values_graph_count(&self->graph, 1);
        uint32_t slot = plan->mutations.at[i].slot;
        if (!self->slots.at[slot].external.some) {
            struct lower_values_value value = termination_pass_opaque(
                self, (struct termination_input){TERMINATION_INPUT_SLOT, .slot = slot});
            termination_pass_record_write(self, slot, value);
        }
    }
    self->collecting_writer_shapes = false;
    values_graph_count(&self->graph, self->code_cache.count);
    self->code_cache.count = 0;
}

// termination.rs:494-518
void termination_pass_prepare_owned_slots(struct termination_pass *self, uint32_t region,
                                          struct code_frame_list frames) {
    struct u32_list owned = TAKE(&self->owned_slots.at[region]);
    EACH (id, owned) {
        values_graph_count(&self->graph, 1);
        uint32_t i = *id;
        struct lower_values_value init =
            termination_pass_evaluate(self, plan_slot(self->plan, i)->init,
                                      (struct lower_code_scope){.frames = frames})
                .value;
        struct lower_values_value_option written = self->slots.at[i].writer_shape;
        struct lower_values_value shape =
            written.some ? termination_pass_join(self, init, written.value) : init;
        struct termination_slot *slot = &self->slots.at[i];
        struct lower_values_value value = shape;
        value.size = slot->value.size;
        value.input = values_prefer(shape.input, slot->value.input);
        slot->value = value;
    }
}

// termination.rs:520-571
static void termination_pass_read_derive(struct termination_pass *self, size_t i,
                                         const struct derives_row *row) {
    uint32_t id = (uint32_t)i;
    termination_pass_visit_body(self, COVERAGE_KIND_DERIVE, id);
    struct render_scope scope = termination_pass_owner(self, row->owner);
    struct evaluation evaluation = {};
    struct u32_u32_pair_option component = plan_component_prop(self->plan, id);
    if (component.some) {
        bool joined = false;
        EACH (u, self->plan->component_uses) {
            if (u->def != component.value.first)
                continue;
            uint32_t arg = u->args.start + component.value.second;
            termination_pass_visit_body(self, COVERAGE_KIND_ARGUMENT, arg);
            struct render_scope s = termination_pass_use_scope(self, u);
            struct evaluation eval = termination_pass_evaluate(self, plan_arg(self->plan, arg)->expr,
                                                               (struct lower_code_scope){.frames = s.frames});
            if (!joined) {
                evaluation = eval;
                joined = true;
            } else {
                struct lower_values_value value = termination_pass_join(self, evaluation.value, eval.value);
                size_t steps =
                    values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, evaluation.steps, eval.steps);
                evaluation = (struct evaluation){value, steps};
            }
        }
        if (!joined)
            evaluation = termination_pass_evaluate(self, row->body, (struct lower_code_scope){});
    } else {
        evaluation =
            termination_pass_evaluate(self, row->body, (struct lower_code_scope){.frames = scope.frames});
    }
    struct evaluation *placeholder = &self->derives.at[i];
    if (!row->owner.some) {
        struct lower_values_value value = evaluation.value;
        value.size = placeholder->value.size;
        placeholder->value = value;
    }
    values_graph_link(&self->graph, placeholder->value.size, evaluation.value.size, evaluation.value.input);
    values_graph_link(&self->graph, placeholder->steps, evaluation.steps,
                      (struct termination_input){TERMINATION_INPUT_PLAN_VALUE});
    PUSH(&self->sites, ((struct termination_site_size_size_triple){
                           {TERMINATION_SITE_DERIVE, .derive = id}, evaluation.steps, scope.instances}));
}
