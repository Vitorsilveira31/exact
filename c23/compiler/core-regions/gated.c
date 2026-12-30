// engine/core-regions/src/gated.rs
#include "../core-plan/core-plan.h"

// Shared by the two walks: their nodes, arms and occurrences differ only in the gate type.

struct gated_node_eval {
    const struct plan *p;
    struct core_eval_scope *scope;
    struct core_regions_run *run;
    struct u32_option row_region;
    bool reuse;
    bool has_last;
    struct plan_code last_expr;
    struct plan_value value_last;
};

struct gated_arm_init {
    struct forest *forest;
    uint32_t arm;
    const struct plan *p;
    struct core_regions_item *frame;
};

struct gated_arm_children {
    struct forest *forest;
    const struct plan *p;
    uint32_t arm;
    struct arm at;
    struct core_regions_item *frame;
    const struct instances_context_plan_value *context;
    struct core_tree_node_plan_value_list *rows;
    struct core_regions_run *run;
    struct scope_path slots;
};

struct gated_emit_frame {
    enum stand stand;
    struct core_tree_node_plan_value *node;
    uint32_t id;
    struct core_eval_scope *scope;
    const struct instances_context_plan_value *context;
    struct core_regions_run *run;
    struct scope_path slots;
};

static struct plan_value_option gated_cloned_value(const struct plan_value *value) {
    if (!value)
        return (struct plan_value_option){};
    return (struct plan_value_option){true, plan_value_clone(value)};
}

static bool gated_arm_init_call(void *context, struct u32_plan_value_map *out, struct trap *error) {
    struct gated_arm_init *init = context;
    return forest_initialize_arm(init->forest, init->arm, init->p, init->frame, out, error);
}

// The arm's own state in its frame: a scoped arm has locals and sites of its own.
static bool gated_arm_state(struct gated_arm_children *a, struct instances_instances_plan_value *live,
                            const struct instances_instances_plan_value *previous,
                            struct slice_u32_plan_value_map_map writes, struct trap *error) {
    if (!forest_scoped(a->forest, a->arm)) {
        a->frame->context = instances_context_plan_value_clone(a->context);
        return true;
    }
    struct gated_arm_init init = {a->forest, a->arm, a->p, a->frame};
    struct instances_context_plan_value entered = {};
    if (!instances_instances_plan_value_enter_in(live, previous, writes, a->context, a->at.prefix,
                                                 gated_cloned_value(a->frame->value), a->frame->index,
                                                 (struct u32_option){true, a->at.region}, gated_arm_init_call,
                                                 &init, &entered, error))
        return false;
    a->frame->context = entered;
    return true;
}

// The enclosing frame that a render keeping nested regions replays.
static struct template_link gated_arm_link(const struct gated_arm_children *a,
                                           const struct instances_context_plan_value *inner) {
    return (struct template_link){
        .frame =
            {
                .region = a->at.region,
                .value = gated_cloned_value(a->frame->value),
                .index = a->frame->index,
                .context = instances_context_plan_value_clone(inner),
                .lazy = nullptr,
            },
        .up = a->slots.chain,
    };
}

static bool gated_node_field(void *context, struct field_entry_u32 entry, const struct exec_body *steps,
                             struct plan_value_option *out, struct trap *error) {
    struct gated_node_eval *n = context;
    uint32_t bid = entry.binding;
    struct plan_code expr = plan_binding(n->p, bid).expr;
    bool text = properties_field_unsets_on_refusal(entry.field);
    if (!text && n->reuse && n->has_last && n->last_expr.offset == expr.offset
        && n->last_expr.len == expr.len) {
        if (n->run->hook) {
            struct trap charge = {};
            if (!n->run->hook->charge_outer(n->run->hook->self, n->p, plan_value_text_len(&n->value_last),
                                            &charge)) {
                *error = trap_at(charge, (struct read_site){.kind = READ_SITE_BINDING, .binding = bid});
                return false;
            }
        }
        *out = (struct plan_value_option){true, plan_value_clone(&n->value_last)};
        return true;
    }
    struct plan_value value = {};
    struct trap failure = {};
    bool evaluated;
    size_t pc;
    if (steps) {
        evaluated = core_regions_run_evaluate(n->run, steps, n->p, n->scope, n->row_region, &value, &failure);
        pc = exec_body_return_pc(steps);
    } else {
        evaluated = store_eval_literal(n->p, expr, &value, &failure);
        pc = (size_t)expr.len - 1;
    }
    struct plan_value_trap_result result = {.ok = evaluated};
    if (evaluated)
        result.value = value;
    else
        result.error = failure;
    struct plan_value_option bound = {};
    struct trap binding_error = {};
    if (!gated_binding_value(result, text, pc, &bound, &binding_error)) {
        *error = trap_at(binding_error, (struct read_site){.kind = READ_SITE_BINDING, .binding = bid});
        return false;
    }
    if (!bound.some) {
        *out = (struct plan_value_option){};
        return true;
    }
    if (!core_regions_run_charge(n->run, n->p, plan_value_text_len(&bound.value), pc, &binding_error)) {
        *error = trap_at(binding_error, (struct read_site){.kind = READ_SITE_BINDING, .binding = bid});
        return false;
    }
    if (!text && n->reuse) {
        n->has_last = true;
        n->last_expr = expr;
        n->value_last = plan_value_clone(&bound.value);
    }
    *out = bound;
    return true;
}

static bool gated_node_evaluate(struct forest *forest, const struct plan *p, bool reuse,
                                struct u32_option row_region, uint32_t declaration, struct slice path,
                                struct core_eval_scope *scope, struct core_regions_run *run,
                                struct core_tree_node_plan_value *out, struct trap *error) {
    struct gated_node_eval n = {.p = p, .scope = scope, .run = run, .row_region = row_region, .reuse = reuse};
    return forest_evaluate_node(forest, p, declaration, path, gated_node_field, &n, out, error);
}

static struct u32_option gated_occurrence_row_region(struct sole *hook, uint32_t region) {
    struct row_style_option *style = hook ? hook->row_style(hook->self, region) : nullptr;
    return style ? (struct u32_option){true, region} : (struct u32_option){};
}

static bool gated_arm_ungated_children(void *context, struct gated_walk_ungated *this, struct trap *error);
static bool gated_arm_tabs_children(void *context, struct gated_walk_tabs_waiting *this, struct trap *error);
static bool gated_emit_ungated_children(void *context, struct gated_walk_ungated *this, struct trap *error);
static bool gated_emit_tabs_children(void *context, struct gated_walk_tabs_waiting *this, struct trap *error);

static bool gated_occurrence_ungated_walk(struct gated_walk_ungated *walk,
                                          const struct template_occurrence *row,
                                          struct core_regions_item *frame,
                                          struct core_tree_node_plan_value_list *rows,
                                          struct core_regions_run *run, struct trap *error) {
    const struct plan *p = row->plan;
    uint32_t region = row->at.first;
    run->budget.value = row->charged;
    if (!core_regions_run_charge(run, p, row->keyed->bytes, 0, error))
        return false;
    struct core_regions_region exec = {};
    if (!forest_region_exec(walk->forest, p, region, &exec, error))
        return false;
    struct arm at = {
        .region = region,
        .branch = 0,
        .prefix = template_address(row->at.second, row->keyed->identity),
        .subject_pc = exec_body_return_pc(&exec.subject),
    };
    return gated_walk_ungated_arm(walk, at, frame, row->at.third, rows, run, (struct scope_path){}, error);
}

static bool gated_occurrence_tabs_walk(struct gated_walk_tabs_waiting *walk,
                                       const struct template_occurrence *row, struct core_regions_item *frame,
                                       struct core_tree_node_plan_value_list *rows,
                                       struct core_regions_run *run, struct trap *error) {
    const struct plan *p = row->plan;
    uint32_t region = row->at.first;
    run->budget.value = row->charged;
    if (!core_regions_run_charge(run, p, row->keyed->bytes, 0, error))
        return false;
    struct core_regions_region exec = {};
    if (!forest_region_exec(walk->forest, p, region, &exec, error))
        return false;
    struct arm at = {
        .region = region,
        .branch = 0,
        .prefix = template_address(row->at.second, row->keyed->identity),
        .subject_pc = exec_body_return_pc(&exec.subject),
    };
    return gated_walk_tabs_waiting_arm(walk, at, frame, row->at.third, rows, run, (struct scope_path){},
                                       error);
}

// gated.rs:70-72
bool ungated_reuse_fields(const struct ungated *self) {
    (void)self;
    return true;
}

// gated.rs:74-76
bool ungated_beside(const struct ungated *self) {
    (void)self;
    return true;
}

// gated.rs:78-87
enum stand ungated_holds(struct ungated *self, uint32_t arg1, struct slice arg2,
                         const struct instances_instances_plan_value *arg3,
                         struct slice_u32_plan_value_map_map arg4,
                         struct instances_instances_plan_value *arg5) {
    (void)self;
    (void)arg1;
    (void)arg2;
    (void)arg3;
    (void)arg4;
    (void)arg5;
    return STAND_FREE;
}

// gated.rs:129-164
bool gated_render_tabs_waiting(struct forest *forest, const struct plan *p, struct core_eval_scope *scope,
                               const struct instances_instances_plan_value *previous,
                               struct slice_u32_plan_value_map_map writes, struct tabs_waiting *gate,
                               struct sole *hook,
                               struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out,
                               struct trap *error) {
    struct size_option least = {};
    if (hook)
        least = hook->roots(hook->self);
    struct instances_instances_plan_value live = instances_instances_plan_value_default();
    struct core_regions_run run = core_regions_run_new(hook);
    struct gated_walk_tabs_waiting walk = {
        .forest = forest,
        .p = p,
        .previous = previous,
        .writes = writes,
        .live = &live,
        .gate = gate,
        .holder = least.some ? (struct size_option){true, 0} : (struct size_option){},
        .least = least,
    };
    struct core_tree_node_plan_value_list rows = {};
    struct instances_context_plan_value root = instances_context_plan_value_default();
    struct schedule_group_slice_pair group = {forest->tree.root, TEXT("")};
    if (!gated_walk_tabs_waiting_append(&walk, group, scope, &root, &rows, &run, (struct scope_path){},
                                        error))
        return false;
    *out = (struct core_tree_node_plan_value_list_instances_instances_plan_value_pair){rows, live};
    return true;
}

// gated.rs:129-164
bool gated_render_ungated(struct forest *forest, const struct plan *p, struct core_eval_scope *scope,
                          const struct instances_instances_plan_value *previous,
                          struct slice_u32_plan_value_map_map writes, struct ungated *gate, struct sole *hook,
                          struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out,
                          struct trap *error) {
    struct size_option least = {};
    if (hook)
        least = hook->roots(hook->self);
    struct instances_instances_plan_value live = instances_instances_plan_value_default();
    struct core_regions_run run = core_regions_run_new(hook);
    struct gated_walk_ungated walk = {
        .forest = forest,
        .p = p,
        .previous = previous,
        .writes = writes,
        .live = &live,
        .gate = gate,
        .holder = least.some ? (struct size_option){true, 0} : (struct size_option){},
        .least = least,
    };
    struct core_tree_node_plan_value_list rows = {};
    struct instances_context_plan_value root = instances_context_plan_value_default();
    struct schedule_group_slice_pair group = {forest->tree.root, TEXT("")};
    if (!gated_walk_ungated_append(&walk, group, scope, &root, &rows, &run, (struct scope_path){}, error))
        return false;
    *out = (struct core_tree_node_plan_value_list_instances_instances_plan_value_pair){rows, live};
    return true;
}

// gated.rs:168-231
bool gated_occurrence_tabs_waiting(struct forest *forest, const struct template_occurrence *row,
                                   struct core_eval_scope *scope, struct instances_instances_plan_value *live,
                                   struct tabs_waiting *gate, struct sole *hook, struct rendered *out,
                                   struct trap *error) {
    uint32_t region = row->at.first;
    struct gated_walk_tabs_waiting walk = {
        .forest = forest,
        .p = row->plan,
        .previous = row->previous,
        .writes = row->writes,
        .live = live,
        .gate = gate,
        .depth = row->depth,
        .row_region = gated_occurrence_row_region(hook, region),
    };
    struct size_set_option earlier = {};
    struct size_set *taken = scope->reads(scope->self);
    if (taken)
        earlier = (struct size_set_option){true, TAKE(taken)};
    struct core_regions_item frame =
        core_regions_item_row(scope, (struct u32_option){true, region}, &row->keyed->item, row->index);
    frame.context = instances_context_plan_value_clone(row->at.third);
    struct core_tree_node_plan_value_list rows = {};
    struct core_regions_run run = core_regions_run_new(hook);
    struct trap failure = {};
    bool ok = gated_occurrence_tabs_walk(&walk, row, &frame, &rows, &run, &failure);
    struct size_set reads = core_regions_finish_reads(scope, earlier);
    if (!ok) {
        *error = trap_at(failure, (struct read_site){.kind = READ_SITE_REGION, .region = region});
        return false;
    }
    *out = (struct rendered){
        .first_else = walk.first_branch.some && walk.first_branch.value == 1,
        .nodes = rows,
        .reads = reads,
        .bytes = run.budget.value - row->charged,
    };
    return true;
}

// gated.rs:168-231
bool gated_occurrence_ungated(struct forest *forest, const struct template_occurrence *row,
                              struct core_eval_scope *scope, struct instances_instances_plan_value *live,
                              struct ungated *gate, struct sole *hook, struct rendered *out,
                              struct trap *error) {
    uint32_t region = row->at.first;
    struct gated_walk_ungated walk = {
        .forest = forest,
        .p = row->plan,
        .previous = row->previous,
        .writes = row->writes,
        .live = live,
        .gate = gate,
        .depth = row->depth,
        .row_region = gated_occurrence_row_region(hook, region),
    };
    struct size_set_option earlier = {};
    struct size_set *taken = scope->reads(scope->self);
    if (taken)
        earlier = (struct size_set_option){true, TAKE(taken)};
    struct core_regions_item frame =
        core_regions_item_row(scope, (struct u32_option){true, region}, &row->keyed->item, row->index);
    frame.context = instances_context_plan_value_clone(row->at.third);
    struct core_tree_node_plan_value_list rows = {};
    struct core_regions_run run = core_regions_run_new(hook);
    struct trap failure = {};
    bool ok = gated_occurrence_ungated_walk(&walk, row, &frame, &rows, &run, &failure);
    struct size_set reads = core_regions_finish_reads(scope, earlier);
    if (!ok) {
        *error = trap_at(failure, (struct read_site){.kind = READ_SITE_REGION, .region = region});
        return false;
    }
    *out = (struct rendered){
        .first_else = walk.first_branch.some && walk.first_branch.value == 1,
        .nodes = rows,
        .reads = reads,
        .bytes = run.budget.value - row->charged,
    };
    return true;
}

// gated.rs:233-247
bool gated_binding_value(struct plan_value_trap_result result, bool text, size_t pc,
                         struct plan_value_option *out, struct trap *error) {
    if (result.ok && !text) {
        *out = (struct plan_value_option){true, core_eval_one_nan(result.value)};
        return true;
    }
    if (result.ok && plan_value_is_str(&result.value)) {
        *out = (struct plan_value_option){true, result.value};
        return true;
    }
    if (!result.ok && text && trap_refused(&result.error)) {
        *out = (struct plan_value_option){};
        return true;
    }
    if (result.ok)
        *error = (struct trap){.kind = TRAP_TYPE_MISMATCH, .type_mismatch = {pc, OPCODE_RETURN}};
    else
        *error = result.error;
    return false;
}

// gated.rs:252-269
bool gated_walk_tabs_waiting_descend(struct gated_walk_tabs_waiting *self, bool clear_row,
                                     bool (*f)(void *context, struct gated_walk_tabs_waiting *,
                                               struct trap *error),
                                     void *context, struct trap *error) {
    // Admission visits a shared arm once. Its depth at another call or
    // slot outlet depends on the branches selected for this render.
    if (self->depth >= MAX_KEYED_DEPTH) {
        *error = DEPTH_TRAP;
        return false;
    }
    self->depth++;
    struct u32_option saved = self->row_region;
    if (clear_row)
        self->row_region = (struct u32_option){};
    bool out = f(context, self, error);
    self->row_region = saved;
    self->depth--;
    return out;
}

// gated.rs:252-269
bool gated_walk_ungated_descend(struct gated_walk_ungated *self, bool clear_row,
                                bool (*f)(void *context, struct gated_walk_ungated *, struct trap *error),
                                void *context, struct trap *error) {
    // Admission visits a shared arm once. Its depth at another call or
    // slot outlet depends on the branches selected for this render.
    if (self->depth >= MAX_KEYED_DEPTH) {
        *error = DEPTH_TRAP;
        return false;
    }
    self->depth++;
    struct u32_option saved = self->row_region;
    if (clear_row)
        self->row_region = (struct u32_option){};
    bool out = f(context, self, error);
    self->row_region = saved;
    self->depth--;
    return out;
}

// gated.rs:273-332
bool gated_walk_tabs_waiting_arm(struct gated_walk_tabs_waiting *self, struct arm at,
                                 struct core_regions_item *frame,
                                 const struct instances_context_plan_value *context,
                                 struct core_tree_node_plan_value_list *rows, struct core_regions_run *run,
                                 struct scope_path slots, struct trap *error) {
    struct forest *forest = self->forest;
    const struct plan *p = self->p;
    frame->track_owned = run->hook && run->hook->tracks_owned(run->hook->self);
    struct arms_range arms = p->regions.at[at.region].arms;
    if (at.branch >= arms.len)
        return true;
    uint32_t arm = arms.start + (uint32_t)at.branch;
    if (!forest_check_arm(forest, p, arm, error))
        return false;
    if (!core_regions_run_charge(run, p, at.prefix.length, at.subject_pc, error))
        return false;
    // Checks replay in the row frame. Even a stateless branch shifts item depth.
    bool nested = !(self->row_region.some && self->row_region.value == at.region)
                  || forest_arm_slots(forest, arm).count != 0;
    struct gated_arm_children pending = {forest, p, arm, at, frame, context, rows, run, slots};
    return gated_walk_tabs_waiting_descend(self, nested, gated_arm_tabs_children, &pending, error);
}

// gated.rs:273-332
bool gated_walk_ungated_arm(struct gated_walk_ungated *self, struct arm at, struct core_regions_item *frame,
                            const struct instances_context_plan_value *context,
                            struct core_tree_node_plan_value_list *rows, struct core_regions_run *run,
                            struct scope_path slots, struct trap *error) {
    struct forest *forest = self->forest;
    const struct plan *p = self->p;
    frame->track_owned = run->hook && run->hook->tracks_owned(run->hook->self);
    struct arms_range arms = p->regions.at[at.region].arms;
    if (at.branch >= arms.len)
        return true;
    uint32_t arm = arms.start + (uint32_t)at.branch;
    if (!forest_check_arm(forest, p, arm, error))
        return false;
    if (!core_regions_run_charge(run, p, at.prefix.length, at.subject_pc, error))
        return false;
    // Checks replay in the row frame. Even a stateless branch shifts item depth.
    bool nested = !(self->row_region.some && self->row_region.value == at.region)
                  || forest_arm_slots(forest, arm).count != 0;
    struct gated_arm_children pending = {forest, p, arm, at, frame, context, rows, run, slots};
    return gated_walk_ungated_descend(self, nested, gated_arm_ungated_children, &pending, error);
}

static bool gated_arm_ungated_children(void *context, struct gated_walk_ungated *this, struct trap *error) {
    struct gated_arm_children *a = context;
    if (!gated_arm_state(a, this->live, this->previous, this->writes, error))
        return false;
    struct instances_context_plan_value inner = instances_context_plan_value_clone(&a->frame->context);
    struct template_link link = {};
    struct scope_path next = a->slots;
    if (a->run->hook) {
        link = gated_arm_link(a, &inner);
        next.chain = &link;
    } else {
        next.chain = nullptr;
    }
    struct core_eval_scope view = core_regions_item_as_core_eval_scope(a->frame);
    struct schedule_group_slice_pair group = {{.kind = SCHEDULE_GROUP_ARM, .arm = a->arm}, a->at.prefix};
    return gated_walk_ungated_append(this, group, &view, &inner, a->rows, a->run, next, error);
}

static bool gated_arm_tabs_children(void *context, struct gated_walk_tabs_waiting *this, struct trap *error) {
    struct gated_arm_children *a = context;
    if (!gated_arm_state(a, this->live, this->previous, this->writes, error))
        return false;
    struct instances_context_plan_value inner = instances_context_plan_value_clone(&a->frame->context);
    struct template_link link = {};
    struct scope_path next = a->slots;
    if (a->run->hook) {
        link = gated_arm_link(a, &inner);
        next.chain = &link;
    } else {
        next.chain = nullptr;
    }
    struct core_eval_scope view = core_regions_item_as_core_eval_scope(a->frame);
    struct schedule_group_slice_pair group = {{.kind = SCHEDULE_GROUP_ARM, .arm = a->arm}, a->at.prefix};
    return gated_walk_tabs_waiting_append(this, group, &view, &inner, a->rows, a->run, next, error);
}

// gated.rs:334-376
bool gated_walk_tabs_waiting_node(struct gated_walk_tabs_waiting *self, uint32_t declaration,
                                  struct slice path, struct core_eval_scope *scope,
                                  struct core_regions_run *run, struct core_tree_node_plan_value *out,
                                  struct trap *error) {
    // A waiting panel keeps the Gate default: fields are not reused.
    return gated_node_evaluate(self->forest, self->p, false, self->row_region, declaration, path, scope, run,
                               out, error);
}

// gated.rs:334-376
bool gated_walk_ungated_node(struct gated_walk_ungated *self, uint32_t declaration, struct slice path,
                             struct core_eval_scope *scope, struct core_regions_run *run,
                             struct core_tree_node_plan_value *out, struct trap *error) {
    return gated_node_evaluate(self->forest, self->p, ungated_reuse_fields(self->gate), self->row_region,
                               declaration, path, scope, run, out, error);
}

// gated.rs:379-420
bool gated_walk_tabs_waiting_emit_node(struct gated_walk_tabs_waiting *self, uint32_t id, struct slice path,
                                       struct core_eval_scope *scope,
                                       const struct instances_context_plan_value *context,
                                       struct core_tree_node_plan_value_list *rows,
                                       struct core_regions_run *run, struct scope_path slots,
                                       struct trap *error) {
    const struct plan *p = self->p;
    struct nodes_row row = plan_node(p, id);
    if (template_reads_later(&row))
        instances_instances_plan_value_bind(self->live, path, id, context);
    if (!core_regions_run_charge(run, p, path.length, 0, error))
        return false;
    struct core_tree_node_plan_value node = {};
    if (!gated_walk_tabs_waiting_node(self, id, path, scope, run, &node, error))
        return false;
    enum stand stand =
        tabs_waiting_holds(self->gate, id, node.row.key, self->previous, self->writes, self->live);
    struct gated_emit_frame pending = {stand, &node, id, scope, context, run, slots};
    if (!gated_walk_tabs_waiting_descend(self, stand != STAND_FREE, gated_emit_tabs_children, &pending,
                                         error))
        return false;
    PUSH(rows, node);
    return true;
}

// gated.rs:379-420
bool gated_walk_ungated_emit_node(struct gated_walk_ungated *self, uint32_t id, struct slice path,
                                  struct core_eval_scope *scope,
                                  const struct instances_context_plan_value *context,
                                  struct core_tree_node_plan_value_list *rows, struct core_regions_run *run,
                                  struct scope_path slots, struct trap *error) {
    const struct plan *p = self->p;
    struct nodes_row row = plan_node(p, id);
    if (template_reads_later(&row))
        instances_instances_plan_value_bind(self->live, path, id, context);
    if (!core_regions_run_charge(run, p, path.length, 0, error))
        return false;
    struct core_tree_node_plan_value node = {};
    if (!gated_walk_ungated_node(self, id, path, scope, run, &node, error))
        return false;
    enum stand stand = ungated_holds(self->gate, id, node.row.key, self->previous, self->writes, self->live);
    struct gated_emit_frame pending = {stand, &node, id, scope, context, run, slots};
    if (!gated_walk_ungated_descend(self, stand != STAND_FREE, gated_emit_ungated_children, &pending, error))
        return false;
    PUSH(rows, node);
    return true;
}

static bool gated_emit_ungated_children(void *context, struct gated_walk_ungated *this, struct trap *error) {
    struct gated_emit_frame *e = context;
    if (e->stand == STAND_HELD)
        return true;
    struct size_option holder = this->holder;
    this->holder = (struct size_option){true, (size_t)e->node->row.key.length};
    bool inside = this->inside_panel;
    this->inside_panel = this->inside_panel || e->stand == STAND_OPEN;
    struct schedule_group_slice_pair group = {{.kind = SCHEDULE_GROUP_NODE, .node = e->id}, e->node->row.key};
    bool result = gated_walk_ungated_append(this, group, e->scope, e->context, &e->node->children, e->run,
                                            e->slots, error);
    this->inside_panel = inside;
    this->holder = holder;
    return result;
}

static bool gated_emit_tabs_children(void *context, struct gated_walk_tabs_waiting *this,
                                     struct trap *error) {
    struct gated_emit_frame *e = context;
    if (e->stand == STAND_HELD)
        return true;
    struct size_option holder = this->holder;
    this->holder = (struct size_option){true, (size_t)e->node->row.key.length};
    bool inside = this->inside_panel;
    this->inside_panel = this->inside_panel || e->stand == STAND_OPEN;
    struct schedule_group_slice_pair group = {{.kind = SCHEDULE_GROUP_NODE, .node = e->id}, e->node->row.key};
    bool result = gated_walk_tabs_waiting_append(this, group, e->scope, e->context, &e->node->children,
                                                 e->run, e->slots, error);
    this->inside_panel = inside;
    this->holder = holder;
    return result;
}
