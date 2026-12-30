// engine/core-regions/src/template/leaves.rs
#include "../core-regions.h"

static bool forest_arm_contains_node(struct forest *self, const struct plan *p, struct schedule_group group,
                                     uint32_t target);
static bool leaves_code_reads_external(struct u8_list code);

// leaves.rs:301-335
bool leaves_styles_refresh(struct leaves_styles *self, const struct plan *p, struct core_eval_scope *scope,
                           const struct plan_value *item, size_t index,
                           struct properties_field_plan_value_option_pair_list_option fields,
                           struct f64_list *values, struct u32_number_evaluator_pair_list numbers, bool *out,
                           struct trap *error) {
    if (fields.some && fields.value.count != self->fields.count) {
        *out = false;
        return true;
    }
    struct core_regions_item frame =
        core_regions_item_row(scope, (struct u32_option){true, self->region}, item, index);
    struct core_eval_scope frame_scope = core_regions_item_as_core_eval_scope(&frame);
    for (uint32_t k = 0; k < self->dynamic.count; k++) {
        size_t i = self->dynamic.at[k];
        struct properties_field_u32_exec_body_option_triple *binding = &self->fields.at[i];
        if (fields.some) {
            struct properties_field_plan_value_option_pair *given = &fields.value.at[i];
            if (!properties_field_equal(given->first, binding->first) || !given->second.some
                || given->second.value.kind != PLAN_VALUE_NUMBER) {
                *out = false;
                return true;
            }
        }
        const struct number_evaluator *number = nullptr;
        EACH (pair, numbers)
            if (pair->first == binding->second) {
                number = &pair->second;
                break;
            }
        struct plan_value value = {};
        struct trap failure = {};
        bool done = number ? number->call(number->context, p, &frame_scope, item, &value, &failure)
                           : exec_body_run_with(&binding->third.value, &self->scratch, p, &frame_scope,
                                                &value, &failure);
        if (!done) {
            *error = trap_at(failure, (struct read_site){READ_SITE_BINDING, .binding = binding->second});
            return false;
        }
        struct plan_value number_value = core_eval_one_nan(value);
        if (number_value.kind != PLAN_VALUE_NUMBER) {
            *out = false;
            return true;
        }
        PUSH(values, number_value.number);
    }
    *out = true;
    return true;
}

// leaves.rs:338-340
struct size_properties_field_pair_list leaves_styles_bindings(const struct leaves_styles *self) {
    struct size_properties_field_pair_list out = {};
    EACH (i, self->dynamic)
        PUSH(&out, {*i, self->fields.at[*i].first});
    return out;
}

// leaves.rs:365-445
struct leaf_binding_plan_option forest_prepare_leaf_plan(struct forest *self, uint32_t region,
                                                         uint32_t declaration, const struct plan *p) {
    if (p->theme.count || plan_node(p, declaration).handlers.len
        || topology_children(&self->tree, (struct schedule_group){SCHEDULE_GROUP_NODE, .node = declaration})
               .count)
        return (struct leaf_binding_plan_option){};
    if (region >= p->regions.count || !p->regions.at[region].arms.len)
        return (struct leaf_binding_plan_option){};
    uint32_t arm = p->regions.at[region].arms.start;
    if (!forest_checked(self, arm) || forest_scoped(self, arm))
        return (struct leaf_binding_plan_option){};
    struct schedule_group group = {SCHEDULE_GROUP_ARM, .arm = arm};
    struct u32_list branch_regions = {};
    for (;;) {
        struct packed_site_list sites = topology_children(&self->tree, group);
        if (sites.count != 1)
            return (struct leaf_binding_plan_option){};
        struct schedule_site site = packed_site_unpack(sites.at[0]);
        if (site.kind == SCHEDULE_SITE_NODE && site.node == declaration)
            break;
        if (site.kind != SCHEDULE_SITE_BRANCH)
            return (struct leaf_binding_plan_option){};
        uint32_t branch_region = site.branch;
        const struct regions_row *r = plan_region(p, branch_region);
        if (r->kind != REGION_KIND_WHEN || leaves_code_reads_external(plan_code_at(p, r->subject)))
            return (struct leaf_binding_plan_option){};
        bool found = false;
        uint32_t next = 0;
        for (uint32_t k = 0; k < r->arms.len && !found; k++) {
            uint32_t candidate = r->arms.start + k;
            if (forest_arm_contains_node(
                    self, p, (struct schedule_group){SCHEDULE_GROUP_ARM, .arm = candidate}, declaration)) {
                next = candidate;
                found = true;
            }
        }
        if (!found || !forest_checked(self, next) || forest_scoped(self, next))
            return (struct leaf_binding_plan_option){};
        PUSH(&branch_regions, branch_region);
        group = (struct schedule_group){SCHEDULE_GROUP_ARM, .arm = next};
    }
    struct field_run entry = {};
    struct trap failure = {};
    if (!forest_ensure_node(self, p, declaration, &entry, &failure))
        return (struct leaf_binding_plan_option){};
    struct field_entry_u32_list raw_fields = tree_declarations_u32_fields(&self->nodes, entry);
    struct leaf_binding_list bindings = {};
    struct u32_exec_body_pair_list primary_bodies = {};
    size_t stored_len = 0, primary_count = 0;
    bool have_last = false;
    struct plan_code last_expr = {};
    EACH (fe, raw_fields) {
        struct plan_code expr = plan_binding(p, fe->binding).expr;
        bool is_stored = !properties_field_unsets_on_refusal(fe->field);
        bool reuses_previous =
            is_stored && have_last && last_expr.offset == expr.offset && last_expr.len == expr.len;
        if (is_stored && !reuses_previous) {
            have_last = true;
            last_expr = expr;
        }
        size_t field_index = stored_len;
        stored_len += is_stored;
        if (fe->body == LITERAL_BODY)
            continue;
        if (fe->field.kind != PROPERTIES_FIELD_HOST_STYLE)
            return (struct leaf_binding_plan_option){};
        if (!reuses_previous) {
            primary_count++;
            const struct exec_body *body = step_arena_entry(&self->bodies, fe->body);
            if (!body)
                return (struct leaf_binding_plan_option){};
            PUSH(&primary_bodies, {fe->binding, exec_body_clone(body)});
        }
        PUSH(&bindings, {field_index, fe->field, reuses_previous});
    }
    return (struct leaf_binding_plan_option){
        true, {branch_regions, stored_len, primary_count, bindings, primary_bodies}};
}

// Evaluates the nested `when` branches, then the primary bodies, in the innermost frame.
// `*fits` is false when the budget is exceeded.
static bool leaves_eval_nested_when(struct u32_list branches, struct u32_exec_body_pair_list primary,
                                    const struct plan *p, struct core_eval_scope *scope,
                                    struct core_eval_scratch *scratch, struct core_regions_budget *budget,
                                    struct plan_value_list *out, bool *fits, struct trap *error) {
    if (branches.count) {
        struct core_regions_item inner =
            core_regions_item_branch(scope, (struct u32_option){true, branches.at[0]}, nullptr);
        struct core_eval_scope inner_scope = core_regions_item_as_core_eval_scope(&inner);
        return leaves_eval_nested_when(SUBLIST(branches, 1, branches.count), primary, p, &inner_scope,
                                       scratch, budget, out, fits, error);
    }
    EACH (entry, primary) {
        struct plan_value v = {};
        struct trap failure = {};
        if (!exec_body_run_with(&entry->second, scratch, p, scope, &v, &failure)) {
            *error = trap_at(failure, (struct read_site){READ_SITE_BINDING, .binding = entry->first});
            return false;
        }
        if (!core_regions_budget_charge_pc(budget, plan_value_text_len(&v),
                                           exec_body_return_pc(&entry->second), &failure)) {
            *fits = false;
            return true;
        }
        PUSH(out, core_eval_one_nan(v));
    }
    *fits = true;
    return true;
}

// leaves.rs:453-506
bool forest_run_leaf_plan(struct forest *self, uint32_t region, const struct leaf_binding_plan *plan,
                          const struct instances_context_plan_value *context, const struct plan *p,
                          struct core_eval_scope *scope, struct core_eval_scratch *scratch,
                          const struct plan_value *item, size_t index, size_t base_budget,
                          struct plan_value_list *out, struct size_option *result, struct trap *error) {
    (void)self;
    struct core_regions_budget budget = {base_budget};
    struct core_regions_item frame =
        core_regions_item_row(scope, (struct u32_option){true, region}, item, index);
    frame.context = instances_context_plan_value_clone(context);
    struct core_eval_scope frame_scope = core_regions_item_as_core_eval_scope(&frame);
    bool fits = false;
    struct trap failure = {};
    if (!leaves_eval_nested_when(plan->branch_regions, plan->primary_bodies, p, &frame_scope, scratch,
                                 &budget, out, &fits, &failure)) {
        *error = trap_at(failure, (struct read_site){READ_SITE_REGION, .region = region});
        return false;
    }
    *result = fits ? (struct size_option){true, budget.value} : (struct size_option){};
    return true;
}

// leaves.rs:508-525
static bool forest_arm_contains_node(struct forest *self, const struct plan *p, struct schedule_group group,
                                     uint32_t target) {
    struct packed_site_list sites = topology_children(&self->tree, group);
    EACH (packed, sites) {
        struct schedule_site site = packed_site_unpack(*packed);
        if (site.kind == SCHEDULE_SITE_NODE && site.node == target)
            return true;
        if (site.kind == SCHEDULE_SITE_BRANCH && site.branch < p->regions.count) {
            const struct regions_row *r = &p->regions.at[site.branch];
            for (uint32_t k = 0; k < r->arms.len; k++) {
                struct schedule_group arm = {SCHEDULE_GROUP_ARM, .arm = r->arms.start + k};
                if (forest_arm_contains_node(self, p, arm, target))
                    return true;
            }
        }
    }
    return false;
}

// leaves.rs:528-542
static bool leaves_code_reads_external(struct u8_list code) {
    struct bytes_reader r = bytes_reader_new(code);
    struct opcode_u64_x3_pair step = {};
    struct trap failure = {};
    while (steps_instruction(&r, &step, &failure)) {
        enum opcode op = step.first;
        if (op == OPCODE_LOAD_SLOT || op == OPCODE_LOAD_DERIVE || op == OPCODE_CALL
            || opcode_reads_mutation(op) || core_eval_reads_resource(op))
            return true;
        if (op == OPCODE_RETURN)
            break;
    }
    return false;
}
