// contract/lower/src/termination.rs
#include "lower.h"

// The bindings ranges of one node's `looks`, in the order of the plan.
LIST(termination_looks, struct bindings_range);
LIST(termination_looks_by_node, struct termination_looks);

static struct render_scope termination_pass_empty_scope(void);
static struct render_scope termination_pass_uses_scope(struct termination_pass *self, uint32_t region);
static size_t termination_pass_clock_steps_1(struct termination_pass *self, enum coverage_kind kind,
                                             size_t row, struct plan_code_x1 codes);
static size_t termination_pass_clock_steps_2(struct termination_pass *self, enum coverage_kind kind,
                                             size_t row, struct plan_code_x2 codes);
static size_t termination_pass_clock_steps_8(struct termination_pass *self, enum coverage_kind kind,
                                             size_t row, struct plan_code_x8 codes);

// The maximum of the steps of each code, each visited as an expression of `row`.
static size_t termination_pass_clock_codes(struct termination_pass *self, enum coverage_kind kind, size_t row,
                                           const struct plan_code *codes, uint32_t count) {
    size_t steps = ZERO;
    for (uint32_t i = 0; i < count; i++) {
        termination_pass_visit_expression(self, kind, (uint64_t)row * 16 + i);
        values_graph_count(&self->graph, 1);
        struct evaluation evaluation = termination_pass_evaluate(self, codes[i], (struct lower_code_scope){});
        steps = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, steps, evaluation.steps);
    }
    return steps;
}

// termination.rs:573-578
static struct render_scope termination_pass_empty_scope(void) {
    return (struct render_scope){.instances = ONE};
}

// termination.rs:580-590
struct render_scope termination_pass_owner(struct termination_pass *self, struct u32_option arm) {
    if (!arm.some)
        return termination_pass_empty_scope();
    size_t i = self->plan->nodes.count + plan_arm(self->plan, arm.value)->region;
    struct render_scope_option *scope = &self->scopes.at[i];
    if (!scope->some)
        UNREACHABLE("render scopes are prepared before their owner");
    values_graph_count(&self->graph, scope->value.frames.count);
    return render_scope_clone(&scope->value);
}

// termination.rs:593-600
struct render_scope termination_pass_use_scope(struct termination_pass *self,
                                               const struct component_uses_row *u) {
    if (u->parent.some) {
        struct render_scope_option *scope = &self->scopes.at[u->parent.value];
        if (!scope->some)
            UNREACHABLE("render scopes are prepared before their uses");
        return render_scope_clone(&scope->value);
    }
    return termination_pass_owner(self, u->arm);
}

// termination.rs:603-624
void termination_pass_passed_actions(struct termination_pass *self) {
    const struct plan *plan = self->plan;
    EACH (frame, plan->component_use_frames) {
        struct render_scope scope = termination_pass_use_scope(self, plan_component_use(plan, frame->use_id));
        EACH (id, component_use_actions_range_iter(frame->action_args)) {
            const struct component_use_actions_row *row = plan_component_use_action(plan, *id);
            if (args_range_is_empty(row->curried))
                continue;
            struct lower_code_scope code_scope = {.frames = scope.frames};
            size_t steps = termination_pass_argument_steps(self, args_range_iter(row->curried), code_scope);
            PUSH(&self->sites, {{TERMINATION_SITE_ACTION, .action = row->target}, steps, scope.instances});
        }
    }
}

// The scope of a render site's parent: its node or region, or else its arm's region. `None` at the top.
static struct size_option termination_pass_parent(const struct plan *plan, size_t site) {
    size_t first_region = plan->nodes.count;
    struct u32_option node, arm;
    if (site < first_region) {
        struct nodes_row row = plan_node(plan, (uint32_t)site);
        node = row.parent;
        arm = row.arm;
    } else {
        const struct regions_row *row = plan_region(plan, (uint32_t)(site - first_region));
        node = row->parent;
        arm = row->arm;
    }
    if (node.some)
        return (struct size_option){true, node.value};
    if (arm.some)
        return (struct size_option){true, first_region + plan_arm(plan, arm.value)->region};
    return (struct size_option){};
}

// Whether a render site is a compiled component's body, which renders once per use.
static bool termination_pass_is_body(const struct plan *plan, size_t site) {
    size_t first_region = plan->nodes.count;
    return site >= first_region && plan_is_component_region(plan, (uint32_t)(site - first_region));
}

// termination.rs:627-650
// A compiled body's root scope: no frames, and the sum of its uses' instances.
static struct render_scope termination_pass_uses_scope(struct termination_pass *self, uint32_t region) {
    const struct plan *plan = self->plan;
    struct render_scope scope = termination_pass_empty_scope();
    scope.instances = ZERO;
    struct size_option def = {};
    for (uint32_t i = 0; i < plan->component_defs.count && !def.some; i++)
        if (plan_arm(plan, plan->component_defs.at[i].arm)->region == region)
            def = (struct size_option){true, i};
    EACH (u, plan->component_uses) {
        if (!def.some || u->def != def.value)
            continue;
        struct size_option site = {};
        if (u->parent.some)
            site = (struct size_option){true, u->parent.value};
        else if (u->arm.some)
            site = (struct size_option){true, plan->nodes.count + plan_arm(plan, u->arm.value)->region};
        values_graph_count(&self->graph, 1);
        size_t at = ONE;
        if (site.some && self->scopes.at[site.value].some)
            at = self->scopes.at[site.value].value.instances;
        scope.instances = values_graph_pair(&self->graph, VALUES_OP_SUM, scope.instances, at);
    }
    return scope;
}

// termination.rs:652-796
void termination_pass_render(struct termination_pass *self) {
    const struct plan *plan = self->plan;
    size_t first_region = plan->nodes.count;
    struct termination_looks_by_node looks = {};
    looks.count = looks.room = (uint32_t)first_region;
    looks.at = allocate(first_region * sizeof *looks.at);
    EACH (look, plan->looks) {
        values_graph_count(&self->graph, 1);
        PUSH(&looks.at[look->node], look->bindings);
    }
    size_t sites = self->scopes.count;
    struct size_list pending = {};
    for (int deferred = 0; deferred < 2; deferred++)
        for (size_t start = 0; start < sites; start++) {
            values_graph_count(&self->graph, 1);
            struct size_option at = {true, start};
            while (at.some && !self->scopes.at[at.value].some) {
                values_graph_count(&self->graph, 1);
                PUSH(&pending, at.value);
                at = termination_pass_parent(plan, at.value);
            }
            // A compiled body waits until the instances of all its uses are known.
            if (!deferred && !at.some && pending.count && termination_pass_is_body(plan, *LAST(pending))) {
                pending.count = 0;
                continue;
            }
            while (pending.count) {
                size_t id = *POP(&pending);
                values_graph_count(&self->graph, 1);
                struct render_scope scope;
                struct size_option parent = termination_pass_parent(plan, id);
                if (parent.some) {
                    struct render_scope_option *parent_scope = &self->scopes.at[parent.value];
                    if (!parent_scope->some)
                        UNREACHABLE("validated render ancestry");
                    values_graph_count(&self->graph, parent_scope->value.frames.count);
                    scope = render_scope_clone(&parent_scope->value);
                } else if (termination_pass_is_body(plan, id)) {
                    scope = termination_pass_uses_scope(self, (uint32_t)(id - first_region));
                } else {
                    scope = termination_pass_empty_scope();
                }
                if (id < first_region) {
                    uint32_t node = (uint32_t)id;
                    struct nodes_row row = plan_node(plan, node);
                    size_t steps = termination_pass_bindings(self, row.bindings, scope.frames);
                    EACH (bindings, looks.at[id]) {
                        size_t cost = termination_pass_bindings(self, *bindings, scope.frames);
                        steps = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, steps, cost);
                    }
                    if (row.surface.some) {
                        EACH (arg, surface_args_range_iter(plan_surface(plan, row.surface.value)->args)) {
                            termination_pass_visit_body(self, COVERAGE_KIND_SURFACE_ARGUMENT, *arg);
                            struct lower_code_scope arg_scope = {.frames = scope.frames};
                            struct evaluation cost = termination_pass_evaluate(
                                self, plan_surface_arg(plan, *arg)->expr, arg_scope);
                            steps = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, steps, cost.steps);
                        }
                    }
                    size_t instances = scope.instances;
                    EACH (handler_id, handlers_range_iter(row.handlers)) {
                        termination_pass_visit_body(self, COVERAGE_KIND_HANDLER, *handler_id);
                        const struct handlers_row *handler = plan_handler(plan, *handler_id);
                        struct lower_code_scope handler_scope = {.frames = scope.frames};
                        size_t handler_steps = termination_pass_argument_steps(
                            self, args_range_iter(handler->args), handler_scope);
                        PUSH(&self->sites, {{TERMINATION_SITE_HANDLER, .handler = {node, *handler_id}},
                                            handler_steps,
                                            instances});
                    }
                    PUSH(&self->sites,
                         {{TERMINATION_SITE_RENDER_NODE, .render_node = node}, steps, scope.instances});
                } else {
                    uint32_t region = (uint32_t)(id - first_region);
                    const struct regions_row *row = plan_region(plan, region);
                    termination_pass_visit_body(self, COVERAGE_KIND_REGION, region);
                    struct lower_code_scope subject_scope = {.frames = scope.frames};
                    struct evaluation subject = termination_pass_evaluate(self, row->subject, subject_scope);
                    struct termination_input source =
                        values_prefer(subject.value.input, (struct termination_input){TERMINATION_INPUT_ROW,
                                                                                      .row = {true, region}});
                    struct lower_values_value fallback = termination_pass_opaque(self, source);
                    size_t steps = subject.steps;
                    struct code_frame frame = {
                        .region = region, .item = fallback, .index = fallback, .bound = fallback};
                    switch (row->kind) {
                    case REGION_KIND_EACH: {
                        size_t len = subject.value.size;
                        values_graph_count(&self->graph, 7);
                        struct u64_option limit = code_guarded_length(plan, row->arm, row->subject);
                        if (limit.some) {
                            size_t cap = values_graph_number(&self->graph, limit.value);
                            len = values_graph_pair(&self->graph, VALUES_OP_MINIMUM, len, cap);
                        }
                        frame.item = termination_pass_element(self, subject.value);
                        frame.index = lower_values_value_measured(
                            len, (struct values_form){VALUES_FORM_NONNEGATIVE}, source);
                        size_t rows = values_graph_rows(&self->graph, len);
                        scope.instances =
                            values_graph_pair(&self->graph, VALUES_OP_PRODUCT, scope.instances, rows);
                        break;
                    }
                    case REGION_KIND_MATCH:
                        frame.bound = termination_pass_element(self, subject.value);
                        break;
                    case REGION_KIND_WHEN:
                        break;
                    }
                    PUSH(&scope.frames, frame);
                    termination_pass_prepare_owned_slots(self, region, scope.frames);
                    if (row->kind == REGION_KIND_EACH) {
                        termination_pass_visit_body(self, COVERAGE_KIND_KEY, region);
                        struct lower_code_scope key_scope = {.frames = scope.frames};
                        struct evaluation key = termination_pass_evaluate(self, row->key, key_scope);
                        steps = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, steps, key.steps);
                    }
                    PUSH(&self->sites,
                         {{TERMINATION_SITE_RENDER_REGION, .render_region = region}, steps, scope.instances});
                }
                self->scopes.at[id] = (struct render_scope_option){true, scope};
            }
        }
}

// termination.rs:798-839
void termination_pass_clocks(struct termination_pass *self) {
    const struct plan *plan = self->plan;
    uint32_t next_delay = 0;
    for (uint32_t i = 0; i < plan->timers.count; i++) {
        const struct timers_row *row = &plan->timers.at[i];
        size_t steps = termination_pass_clock_steps_2(self, COVERAGE_KIND_TIMER, i,
                                                      (struct plan_code_x2){.at = {row->gate, row->key}});
        if (next_delay < plan->timer_delays.count && plan->timer_delays.at[next_delay].timer == i) {
            const struct timer_delays_row *delay = &plan->timer_delays.at[next_delay++];
            size_t bound = termination_pass_clock_steps_1(self, COVERAGE_KIND_DELAY, i,
                                                          (struct plan_code_x1){.at = {delay->delay}});
            steps = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, steps, bound);
        }
        PUSH(&self->sites, {{TERMINATION_SITE_TIMER, .timer = i}, steps, ONE});
    }
    for (uint32_t i = 0; i < plan->sequences.count; i++) {
        const struct sequences_row *row = &plan->sequences.at[i];
        size_t steps = termination_pass_clock_steps_8(
            self, COVERAGE_KIND_SEQUENCE, i,
            (struct plan_code_x8){.at = {row->gate, row->key, row->tracks, row->bpm, row->from, row->count_in,
                                         row->clock, row->clock_out}});
        PUSH(&self->sites, {{TERMINATION_SITE_SEQUENCE, .sequence = i}, steps, ONE});
    }
    EACH (row, plan->route_results) {
        uint32_t action = row->action;
        struct lower_code_scope action_scope = {.action = {true, action}};
        size_t steps = termination_pass_argument_steps(self, args_range_iter(row->args), action_scope);
        PUSH(&self->sites, {{TERMINATION_SITE_ACTION, .action = action}, steps, ONE});
    }
    for (uint32_t i = 0; i < plan->route_guards.count; i++)
        (void)termination_pass_clock_steps_1(
            self, COVERAGE_KIND_ROUTE_GUARD, i,
            (struct plan_code_x1){.at = {plan->route_guards.at[i].predicate}});
}

// termination.rs:841-855
static size_t termination_pass_clock_steps_1(struct termination_pass *self, enum coverage_kind kind,
                                             size_t row, struct plan_code_x1 codes) {
    return termination_pass_clock_codes(self, kind, row, codes.at, 1);
}

// termination.rs:841-855
static size_t termination_pass_clock_steps_2(struct termination_pass *self, enum coverage_kind kind,
                                             size_t row, struct plan_code_x2 codes) {
    return termination_pass_clock_codes(self, kind, row, codes.at, 2);
}

// termination.rs:841-855
static size_t termination_pass_clock_steps_8(struct termination_pass *self, enum coverage_kind kind,
                                             size_t row, struct plan_code_x8 codes) {
    return termination_pass_clock_codes(self, kind, row, codes.at, 8);
}

// termination.rs:857-870
size_t termination_pass_argument_steps(struct termination_pass *self, struct u32_list args,
                                       struct lower_code_scope scope) {
    size_t steps = ZERO;
    EACH (id, args) {
        termination_pass_visit_body(self, COVERAGE_KIND_ARGUMENT, *id);
        values_graph_count(&self->graph, 1);
        struct evaluation evaluation =
            termination_pass_evaluate(self, plan_arg(self->plan, *id)->expr, scope);
        steps = values_graph_pair(&self->graph, VALUES_OP_MAXIMUM, steps, evaluation.steps);
    }
    return steps;
}
