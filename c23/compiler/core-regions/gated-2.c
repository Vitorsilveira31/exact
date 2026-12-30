// engine/core-regions/src/gated.rs
#include "../core-plan/core-plan.h"

// What a kept region's site renders with, after the gate has chosen to keep it.
struct gated_keep_site {
    struct forest *forest;
    const struct plan *p;
    struct core_eval_scope *scope;
    struct slice_u32_plan_value_map_map writes;
    struct instances_instances_plan_value *live;
    // The waiting panel's gate; null for the ungated walk.
    struct tabs_waiting *tabs;
    uint16_t depth;
    struct scope_path slots;
    const struct instances_context_plan_value *context;
    struct core_tree_node_plan_value_list *rows;
    struct core_regions_run *run;
    struct sole *keep;
    uint32_t region;
    struct slice path;
    size_t holder;
    bool sole;
    // Whether the walk's least list clears the siblings before the site renders.
    bool clears;
};

// The facts of one branch of a region that its visit needs, shared by the two walks.
struct gated_branch {
    struct forest *forest;
    const struct plan *p;
    uint32_t region;
    struct slice path;
    bool split_rows;
    bool split_when;
    bool forward_row;
    struct arms_range arms;
    size_t subject_pc;
    struct slice_list_option selected;
    struct empty_guard_option guard;
    struct scope_path slots;
    const struct instances_context_plan_value *context;
    struct core_tree_node_plan_value_list *rows;
};

struct gated_branch_ungated {
    struct gated_walk_ungated *walk;
    struct gated_branch b;
};

struct gated_branch_tabs {
    struct gated_walk_tabs_waiting *walk;
    struct gated_branch b;
};

struct gated_use_call {
    struct forest *forest;
    const struct plan *p;
    uint32_t id;
    struct slice path;
    struct scope_path slots;
    const struct instances_context_plan_value *context;
    struct core_eval_scope *scope;
    struct core_tree_node_plan_value_list *rows;
    struct core_regions_run *run;
    bool available;
};

struct gated_slot_call {
    struct slice slot_path;
    uint32_t fill_arm;
    struct caller_scope *caller;
    const struct instances_context_plan_value *context;
    struct scope_path caller_path;
    struct core_tree_node_plan_value_list *rows;
    struct core_regions_run *run;
};

// gated.rs:424-470 (the rows of a kept region): the place of a site is its node's key, its path and
// the bytes charged so far.
static struct slice gated_child_path(struct slice prefix, uint32_t position) {
    return format("{}/{}", prefix, position);
}

static struct slice gated_slot_address(struct slice path, uint32_t slot) {
    return template_address(path, format("s{}", slot));
}

static bool gated_forwards_branch(struct forest *forest, struct arms_range arms, size_t branch) {
    return branch < arms.len && forest_forwards(forest, arms.start + (uint32_t)branch);
}

// gated.rs:590-598: a row whose first branch was selected keeps its keys, and an empty guard still
// stands.
static bool gated_row_unchanged(const struct slice_list_option *selected, struct slice prefix,
                                struct slice path, struct empty_guard_option *guard, const struct plan *p,
                                struct core_regions_item *frame, size_t index) {
    bool unchanged = false;
    if (selected->some) {
        struct slice_list ids = template_occurrences(slice_from(prefix, (uint32_t)path.length));
        if (ids.count) {
            struct slice id = ids.at[0];
            unchanged = !slice_starts(id, TEXT("d")) && !slice_list_has(selected->value, id);
        }
    }
    if (!unchanged && guard->some)
        unchanged = empty_guard_still_empty(&guard->value, p, frame, index);
    return unchanged;
}

// gated.rs:446-469: the rows of a kept region render with the node they stand in.
static bool gated_keep_render(void *context, struct sole *keep, struct sole_site site,
                              struct core_tree_node_plan_value_list_size_pair *out, struct trap *error) {
    struct gated_keep_site *k = context;
    return keep->render(keep->self, k->forest, site, k->p, k->scope, k->writes, k->live, out, error);
}

// gated.rs:446-469
static bool gated_keep_finish(struct gated_keep_site *k, struct trap *error) {
    if (k->clears) {
        struct siblings_plan_value_mut_size_set_mut_pair_option sib = k->scope->siblings(k->scope->self);
        if (sib.some)
            siblings_plan_value_clear(sib.value.first);
    }
    struct slice node = slice_to(k->path, (uint32_t)k->holder);
    struct slice_slice_u32_size_tuple place = {node, k->path, (uint32_t)k->rows->count, k->run->budget.value};
    struct sole_site site = scope_path_site(k->slots, k->region, place, k->context, k->depth);
    struct core_tree_node_plan_value_list_size_pair rendered = {};
    bool ok = k->tabs ? tabs_waiting_nested(k->tabs, k->keep, site, gated_keep_render, k, &rendered, error)
                      : gated_keep_render(k, k->keep, site, &rendered, error);
    if (!ok)
        return false;
    struct trap failure = {};
    if (!core_regions_budget_charge_pc(&k->run->budget, rendered.second, 0, &failure)) {
        *error = trap_at(failure, (struct read_site){.kind = READ_SITE_REGION, .region = k->region});
        return false;
    }
    if (k->sole)
        *k->rows = rendered.first;
    else
        EXTEND(k->rows, rendered.first);
    return true;
}

// gated.rs:425-470
bool gated_walk_ungated_keep(struct gated_walk_ungated *self, struct u32_slice_bool_triple arg1,
                             struct core_eval_scope *scope,
                             const struct instances_context_plan_value *context,
                             struct core_tree_node_plan_value_list *rows, struct core_regions_run *run,
                             struct scope_path slots, struct slice_plan_value_option_pair_option *out,
                             struct trap *error) {
    struct forest *forest = self->forest;
    const struct plan *p = self->p;
    uint32_t region = arg1.first;
    bool needs_parent = slots.call != nullptr || self->inside_panel;
    struct size_option holder = self->holder;
    struct size_option least = self->least;
    self->holder = least.some ? holder : (struct size_option){};
    bool refreshes = least.some && gated_walk_ungated_refreshes(self, region, run);
    struct sole *keep = run->hook;
    bool kept_by_hook = keep && holder.some && !refreshes && keep->keeps(keep->self, p, region, needs_parent)
                        && (arg1.third || (ungated_beside(self->gate) && keep->beside(keep->self, region)));
    struct plan_value_option subject = {};
    if (kept_by_hook && least.some)
        subject = forest_short(forest, region, least.value, p, scope);
    *out = (struct slice_plan_value_option_pair_option){};
    if (!kept_by_hook || subject.some) {
        out->some = true;
        out->value = (struct slice_plan_value_option_pair){arg1.second, subject};
        return true;
    }
    struct gated_keep_site site = {
        .forest = forest,
        .p = p,
        .scope = scope,
        .writes = self->writes,
        .live = self->live,
        .tabs = nullptr,
        .depth = self->depth,
        .slots = slots,
        .context = context,
        .rows = rows,
        .run = run,
        .keep = keep,
        .region = region,
        .path = arg1.second,
        .holder = holder.value,
        .sole = arg1.third,
        .clears = least.some,
    };
    return gated_keep_finish(&site, error);
}

// gated.rs:425-470
bool gated_walk_tabs_waiting_keep(struct gated_walk_tabs_waiting *self, struct u32_slice_bool_triple arg1,
                                  struct core_eval_scope *scope,
                                  const struct instances_context_plan_value *context,
                                  struct core_tree_node_plan_value_list *rows, struct core_regions_run *run,
                                  struct scope_path slots, struct slice_plan_value_option_pair_option *out,
                                  struct trap *error) {
    struct forest *forest = self->forest;
    const struct plan *p = self->p;
    uint32_t region = arg1.first;
    bool needs_parent = slots.call != nullptr || self->inside_panel;
    struct size_option holder = self->holder;
    struct size_option least = self->least;
    self->holder = least.some ? holder : (struct size_option){};
    bool refreshes = least.some && gated_walk_tabs_waiting_refreshes(self, region, run);
    struct sole *keep = run->hook;
    // The waiting panel's gate keeps a region only as its node's sole child: its beside() is the default.
    bool kept_by_hook =
        keep && holder.some && !refreshes && keep->keeps(keep->self, p, region, needs_parent) && arg1.third;
    struct plan_value_option subject = {};
    if (kept_by_hook && least.some)
        subject = forest_short(forest, region, least.value, p, scope);
    *out = (struct slice_plan_value_option_pair_option){};
    if (!kept_by_hook || subject.some) {
        out->some = true;
        out->value = (struct slice_plan_value_option_pair){arg1.second, subject};
        return true;
    }
    struct gated_keep_site site = {
        .forest = forest,
        .p = p,
        .scope = scope,
        .writes = self->writes,
        .live = self->live,
        .tabs = self->gate,
        .depth = self->depth,
        .slots = slots,
        .context = context,
        .rows = rows,
        .run = run,
        .keep = keep,
        .region = region,
        .path = arg1.second,
        .holder = holder.value,
        .sole = arg1.third,
        .clears = least.some,
    };
    return gated_keep_finish(&site, error);
}

// gated.rs:273-332, the Use site: the component body appends its nodes under the call's own frame.
static bool gated_use_ungated(void *context, struct gated_walk_ungated *this, struct trap *error) {
    struct gated_use_call *u = context;
    struct caller_scope caller = core_regions_run_caller(u->run, u->context, u->scope);
    struct component_call call = {};
    if (!forest_enter_component(u->forest, u->p,
                                (struct u32_slice_scope_path_triple){u->id, u->path, u->slots}, caller,
                                this->previous, this->writes, this->live, u->run, &call, error))
        return false;
    struct instances_context_plan_value child = instances_context_plan_value_clone(&call.frame.context);
    struct scope_path next_slots = scope_path_enter(&call.link);
    call.frame.forward_siblings =
        u->available && call.can_split && template_single_node(u->forest, call.body).some;
    struct core_eval_scope view = component_frame_as_core_eval_scope(&call.frame);
    bool result = gated_walk_ungated_append(this, (struct schedule_group_slice_pair){call.body, call.path},
                                            &view, &child, u->rows, u->run, next_slots, error);
    if (call.frame.props.kind == PROPS_LAZY) {
        struct plan_value_size_set_pair_option_list cache = call.frame.props.lazy.cache;
        cache.count = 0;
        u->run->props = cache;
    }
    return result;
}

// gated.rs:273-332, the Use site of the waiting gate.
static bool gated_use_tabs(void *context, struct gated_walk_tabs_waiting *this, struct trap *error) {
    struct gated_use_call *u = context;
    struct caller_scope caller = core_regions_run_caller(u->run, u->context, u->scope);
    struct component_call call = {};
    if (!forest_enter_component(u->forest, u->p,
                                (struct u32_slice_scope_path_triple){u->id, u->path, u->slots}, caller,
                                this->previous, this->writes, this->live, u->run, &call, error))
        return false;
    struct instances_context_plan_value child = instances_context_plan_value_clone(&call.frame.context);
    struct scope_path next_slots = scope_path_enter(&call.link);
    call.frame.forward_siblings =
        u->available && call.can_split && template_single_node(u->forest, call.body).some;
    struct core_eval_scope view = component_frame_as_core_eval_scope(&call.frame);
    bool result =
        gated_walk_tabs_waiting_append(this, (struct schedule_group_slice_pair){call.body, call.path}, &view,
                                       &child, u->rows, u->run, next_slots, error);
    if (call.frame.props.kind == PROPS_LAZY) {
        struct plan_value_size_set_pair_option_list cache = call.frame.props.lazy.cache;
        cache.count = 0;
        u->run->props = cache;
    }
    return result;
}

// gated.rs:273-332, a fill of a component slot: the caller's rows render in the fill's arm.
static bool gated_slot_ungated(void *context, struct gated_walk_ungated *this, struct trap *error) {
    struct gated_slot_call *s = context;
    struct core_eval_scope view = caller_scope_as_core_eval_scope(s->caller);
    return gated_walk_ungated_append(
        this,
        (struct schedule_group_slice_pair){{.kind = SCHEDULE_GROUP_ARM, .arm = s->fill_arm}, s->slot_path},
        &view, s->context, s->rows, s->run, s->caller_path, error);
}

static bool gated_slot_tabs(void *context, struct gated_walk_tabs_waiting *this, struct trap *error) {
    struct gated_slot_call *s = context;
    struct core_eval_scope view = caller_scope_as_core_eval_scope(s->caller);
    return gated_walk_tabs_waiting_append(
        this,
        (struct schedule_group_slice_pair){{.kind = SCHEDULE_GROUP_ARM, .arm = s->fill_arm}, s->slot_path},
        &view, s->context, s->rows, s->run, s->caller_path, error);
}

// gated.rs:306-318 (the emit closure of a branch's visit), for the ungated walk.
static bool gated_branch_emit_ungated(void *context, size_t branch, struct slice prefix,
                                      struct core_regions_item *frame, struct core_regions_run *run,
                                      struct trap *error) {
    struct gated_branch_ungated *u = context;
    struct gated_walk_ungated *self = u->walk;
    struct gated_branch *b = &u->b;
    struct size_option enclosing = self->first_branch;
    struct size_option row = b->split_rows ? frame->index : (struct size_option){};
    if (row.some) {
        struct siblings_plan_value_mut_size_set_mut_pair_option sib =
            frame->outer->siblings(frame->outer->self);
        if (row.value == 0 && sib.some && siblings_plan_value_can_select(sib.value.first, *sib.value.second))
            b->selected = forest_selected_keys(b->forest, b->p, b->region, frame->outer);
        bool unchanged =
            gated_row_unchanged(&b->selected, prefix, b->path, &b->guard, b->p, frame, row.value);
        if (core_regions_run_reuse(run, frame->outer, row.value, prefix, b->rows->count, unchanged))
            return true;
        self->first_branch = (struct size_option){};
    } else if (!self->first_branch.some) {
        self->first_branch = (struct size_option){true, branch};
    }
    if (b->forward_row || b->split_when) {
        struct siblings_plan_value *parts = frame->outer->siblings(frame->outer->self).value.first;
        siblings_plan_value_enter_arm(parts, prefix);
        frame->forward_siblings = b->forward_row || gated_forwards_branch(b->forest, b->arms, branch);
    }
    struct arm at = {.region = b->region, .branch = branch, .prefix = prefix, .subject_pc = b->subject_pc};
    if (!gated_walk_ungated_arm(self, at, frame, b->context, b->rows, run, b->slots, error))
        return false;
    if (row.some) {
        core_regions_run_finish(run, frame->outer, row.value, b->rows->count,
                                self->first_branch.some && self->first_branch.value == 1);
        self->first_branch = enclosing;
    }
    return true;
}

// gated.rs:306-318, for the waiting gate.
static bool gated_branch_emit_tabs(void *context, size_t branch, struct slice prefix,
                                   struct core_regions_item *frame, struct core_regions_run *run,
                                   struct trap *error) {
    struct gated_branch_tabs *u = context;
    struct gated_walk_tabs_waiting *self = u->walk;
    struct gated_branch *b = &u->b;
    struct size_option enclosing = self->first_branch;
    struct size_option row = b->split_rows ? frame->index : (struct size_option){};
    if (row.some) {
        struct siblings_plan_value_mut_size_set_mut_pair_option sib =
            frame->outer->siblings(frame->outer->self);
        if (row.value == 0 && sib.some && siblings_plan_value_can_select(sib.value.first, *sib.value.second))
            b->selected = forest_selected_keys(b->forest, b->p, b->region, frame->outer);
        bool unchanged =
            gated_row_unchanged(&b->selected, prefix, b->path, &b->guard, b->p, frame, row.value);
        if (core_regions_run_reuse(run, frame->outer, row.value, prefix, b->rows->count, unchanged))
            return true;
        self->first_branch = (struct size_option){};
    } else if (!self->first_branch.some) {
        self->first_branch = (struct size_option){true, branch};
    }
    if (b->forward_row || b->split_when) {
        struct siblings_plan_value *parts = frame->outer->siblings(frame->outer->self).value.first;
        siblings_plan_value_enter_arm(parts, prefix);
        frame->forward_siblings = b->forward_row || gated_forwards_branch(b->forest, b->arms, branch);
    }
    struct arm at = {.region = b->region, .branch = branch, .prefix = prefix, .subject_pc = b->subject_pc};
    if (!gated_walk_tabs_waiting_arm(self, at, frame, b->context, b->rows, run, b->slots, error))
        return false;
    if (row.some) {
        core_regions_run_finish(run, frame->outer, row.value, b->rows->count,
                                self->first_branch.some && self->first_branch.value == 1);
        self->first_branch = enclosing;
    }
    return true;
}

// gated.rs:362-637 (the Branch site of append, with its closure): the rows of a region stand in its
// branches. Errors leave the region as Region(i).
static bool gated_branch_body_ungated(struct gated_walk_ungated *self, uint32_t i, struct slice path,
                                      struct plan_value_option *subject, bool split, bool available,
                                      struct core_eval_scope *scope,
                                      const struct instances_context_plan_value *context,
                                      struct core_tree_node_plan_value_list *rows,
                                      struct core_regions_run *run, struct scope_path slots,
                                      struct trap *error) {
    struct forest *forest = self->forest;
    const struct plan *p = self->p;
    struct core_regions_region region = {};
    if (!forest_region_exec(forest, p, i, &region, error))
        return false;
    size_t start_budget = run->budget.value;
    size_t start_rows = rows->count;
    struct plan_value_option list = TAKE(subject);
    struct plan_value_option leaves = {};
    if (gated_walk_ungated_leaves(self, i, run)) {
        struct plan_value items = {};
        if (list.some)
            items = list.value;
        else if (!core_regions_region_subject(&region, p, scope, &run->scratch, &items, error))
            return false;
        list = (struct plan_value_option){};
        bool refreshed = false;
        if (!gated_walk_ungated_refresh(self, i, &region, path, &items, scope, context, run, &refreshed,
                                        error))
            return false;
        if (refreshed)
            return true;
        run->budget.value = start_budget;
        leaves = (struct plan_value_option){true, plan_value_clone(&items)};
        list = (struct plan_value_option){true, items};
    }
    size_t subject_pc = exec_body_return_pc(&region.subject);
    bool split_rows = split && region.key.some;
    struct empty_guard_option guard = {};
    if (split_rows)
        guard = forest_empty_guard(forest, i, p);
    const struct regions_row *spec = &p->regions.at[i];
    bool forward_row = split_rows && forest_forwards(forest, spec->arms.start);
    bool is_when = spec->kind == REGION_KIND_WHEN;
    bool split_when = available && is_when;
    struct u32_option watch_row = is_when ? self->row_region : (struct u32_option){};
    struct gated_branch_ungated u = {
        .walk = self,
        .b =
            {
                .forest = forest,
                .p = p,
                .region = i,
                .path = path,
                .split_rows = split_rows,
                .split_when = split_when,
                .forward_row = forward_row,
                .arms = spec->arms,
                .subject_pc = subject_pc,
                .guard = guard,
                .slots = slots,
                .context = context,
                .rows = rows,
            },
    };
    struct u32_slice_u32_option_plan_value_option_tuple visit = {i, path, watch_row, list};
    if (!core_regions_region_visit(&region, p, scope, visit, run, gated_branch_emit_ungated, &u, error))
        return false;
    if (leaves.some) {
        size_t spent = run->budget.value - start_budget;
        struct core_tree_node_plan_value_list tail = {.at = rows->at + start_rows,
                                                      .count = rows->count - (uint32_t)start_rows};
        gated_walk_ungated_hold(self, i, path, leaves.value, spent, tail);
    }
    return true;
}

// gated.rs:362-637, for the waiting gate.
static bool gated_branch_body_tabs(struct gated_walk_tabs_waiting *self, uint32_t i, struct slice path,
                                   struct plan_value_option *subject, bool split, bool available,
                                   struct core_eval_scope *scope,
                                   const struct instances_context_plan_value *context,
                                   struct core_tree_node_plan_value_list *rows, struct core_regions_run *run,
                                   struct scope_path slots, struct trap *error) {
    struct forest *forest = self->forest;
    const struct plan *p = self->p;
    struct core_regions_region region = {};
    if (!forest_region_exec(forest, p, i, &region, error))
        return false;
    size_t start_budget = run->budget.value;
    size_t start_rows = rows->count;
    struct plan_value_option list = TAKE(subject);
    struct plan_value_option leaves = {};
    if (gated_walk_tabs_waiting_leaves(self, i, run)) {
        struct plan_value items = {};
        if (list.some)
            items = list.value;
        else if (!core_regions_region_subject(&region, p, scope, &run->scratch, &items, error))
            return false;
        list = (struct plan_value_option){};
        bool refreshed = false;
        if (!gated_walk_tabs_waiting_refresh(self, i, &region, path, &items, scope, context, run, &refreshed,
                                             error))
            return false;
        if (refreshed)
            return true;
        run->budget.value = start_budget;
        leaves = (struct plan_value_option){true, plan_value_clone(&items)};
        list = (struct plan_value_option){true, items};
    }
    size_t subject_pc = exec_body_return_pc(&region.subject);
    bool split_rows = split && region.key.some;
    struct empty_guard_option guard = {};
    if (split_rows)
        guard = forest_empty_guard(forest, i, p);
    const struct regions_row *spec = &p->regions.at[i];
    bool forward_row = split_rows && forest_forwards(forest, spec->arms.start);
    bool is_when = spec->kind == REGION_KIND_WHEN;
    bool split_when = available && is_when;
    struct u32_option watch_row = is_when ? self->row_region : (struct u32_option){};
    struct gated_branch_tabs u = {
        .walk = self,
        .b =
            {
                .forest = forest,
                .p = p,
                .region = i,
                .path = path,
                .split_rows = split_rows,
                .split_when = split_when,
                .forward_row = forward_row,
                .arms = spec->arms,
                .subject_pc = subject_pc,
                .guard = guard,
                .slots = slots,
                .context = context,
                .rows = rows,
            },
    };
    struct u32_slice_u32_option_plan_value_option_tuple visit = {i, path, watch_row, list};
    if (!core_regions_region_visit(&region, p, scope, visit, run, gated_branch_emit_tabs, &u, error))
        return false;
    if (leaves.some) {
        size_t spent = run->budget.value - start_budget;
        struct core_tree_node_plan_value_list tail = {.at = rows->at + start_rows,
                                                      .count = rows->count - (uint32_t)start_rows};
        gated_walk_tabs_waiting_hold(self, i, path, leaves.value, spent, tail);
    }
    return true;
}

// gated.rs:472-704
bool gated_walk_ungated_append(struct gated_walk_ungated *self, struct schedule_group_slice_pair arg1,
                               struct core_eval_scope *scope,
                               const struct instances_context_plan_value *context,
                               struct core_tree_node_plan_value_list *rows, struct core_regions_run *run,
                               struct scope_path slots, struct trap *error) {
    struct forest *forest = self->forest;
    const struct plan *p = self->p;
    struct schedule_group at = arg1.first;
    struct slice prefix = arg1.second;
    struct packed_site_list children = topology_children(&forest->tree, at);
    bool available = children.count != 0 && scope->siblings(scope->self).some;
    bool split = available && at.kind == SCHEDULE_GROUP_NODE;
    struct gated_list_option enclosing = {};
    if (at.kind == SCHEDULE_GROUP_NODE)
        enclosing = TAKE(&self->list);
    for (uint32_t position = 0; position < children.count; position++) {
        struct slice path = gated_child_path(prefix, position);
        struct schedule_site site = packed_site_unpack(children.at[position]);
        struct u32_option list = {};
        if (site.kind == SCHEDULE_SITE_BRANCH && p->regions.at[site.branch].kind == REGION_KIND_EACH)
            list = (struct u32_option){true, site.branch};
        bool condition = !list.some && site.kind == SCHEDULE_SITE_BRANCH;
        bool among = split && list.some && self->least.some;
        struct plan_value_option subject = {};
        if (among) {
            if (core_regions_run_reuse(run, scope, position, path, rows->count, false))
                continue;
            gated_walk_ungated_enter(self, scope, position);
        }
        if (list.some) {
            bool sole = children.count == 1 && at.kind == SCHEDULE_GROUP_NODE;
            struct u32_slice_bool_triple keep_arg = {list.value, path, sole};
            struct slice_plan_value_option_pair_option unkept = {};
            if (!gated_walk_ungated_keep(self, keep_arg, scope, context, rows, run, slots, &unkept, error))
                return false;
            if (!unkept.some) {
                if (among) {
                    self->list = (struct gated_list_option){};
                    core_regions_run_finish(run, scope, position, rows->count, false);
                }
                continue;
            }
            path = unkept.value.first;
            subject = unkept.value.second;
        }
        if (split && !among) {
            if (core_regions_run_reuse(run, scope, position, path, rows->count, false))
                continue;
            gated_walk_ungated_enter(self, scope, position);
        }
        struct size_option holder = self->holder;
        if (!condition)
            self->holder = (struct size_option){};
        switch (site.kind) {
        case SCHEDULE_SITE_NODE:
            if (!gated_walk_ungated_emit_node(self, site.node, path, scope, context, rows, run, slots, error))
                return false;
            break;
        case SCHEDULE_SITE_BRANCH: {
            struct trap failure = {};
            if (!gated_branch_body_ungated(self, site.branch, path, &subject, split, available, scope,
                                           context, rows, run, slots, &failure)) {
                *error =
                    trap_at(failure, (struct read_site){.kind = READ_SITE_REGION, .region = site.branch});
                return false;
            }
            break;
        }
        case SCHEDULE_SITE_USE: {
            struct gated_use_call use = {
                .forest = forest,
                .p = p,
                .id = site.use,
                .path = path,
                .slots = slots,
                .context = context,
                .scope = scope,
                .rows = rows,
                .run = run,
                .available = available,
            };
            if (!gated_walk_ungated_descend(self, true, gated_use_ungated, &use, error))
                return false;
            break;
        }
        case SCHEDULE_SITE_SLOT: {
            struct component_slots_row sl = p->component_slots.at[site.slot];
            struct instances_context_plan_value_ref_u32_scope_path_triple_option fill =
                scope_path_fill(slots, sl.def, run->hook);
            if (fill.some) {
                const struct instances_context_plan_value *fill_context = fill.value.first;
                uint32_t fill_arm = fill.value.second;
                if (!forest_check_arm(forest, p, fill_arm, error))
                    return false;
                struct slice slot_path = gated_slot_address(path, site.slot);
                struct caller_scope caller = core_regions_run_caller(run, fill_context, scope);
                struct gated_slot_call call = {
                    .slot_path = slot_path,
                    .fill_arm = fill_arm,
                    .caller = &caller,
                    .context = fill_context,
                    .caller_path = fill.value.third,
                    .rows = rows,
                    .run = run,
                };
                if (!gated_walk_ungated_descend(self, true, gated_slot_ungated, &call, error))
                    return false;
            }
            break;
        }
        }
        if (!condition)
            self->holder = holder;
        if (split) {
            core_regions_run_finish(run, scope, position, rows->count, false);
            struct gated_list_option held = TAKE(&self->list);
            if (held.some && held.value.next.some) {
                struct siblings_plan_value *parts = scope->siblings(scope->self).value.first;
                siblings_plan_value_hold(parts, position, held.value.next.value.first,
                                         held.value.next.value.second);
            }
        }
    }
    if (enclosing.some)
        self->list = enclosing;
    return true;
}

// gated.rs:472-704, for the waiting gate.
bool gated_walk_tabs_waiting_append(struct gated_walk_tabs_waiting *self,
                                    struct schedule_group_slice_pair arg1, struct core_eval_scope *scope,
                                    const struct instances_context_plan_value *context,
                                    struct core_tree_node_plan_value_list *rows, struct core_regions_run *run,
                                    struct scope_path slots, struct trap *error) {
    struct forest *forest = self->forest;
    const struct plan *p = self->p;
    struct schedule_group at = arg1.first;
    struct slice prefix = arg1.second;
    struct packed_site_list children = topology_children(&forest->tree, at);
    bool available = children.count != 0 && scope->siblings(scope->self).some;
    bool split = available && at.kind == SCHEDULE_GROUP_NODE;
    struct gated_list_option enclosing = {};
    if (at.kind == SCHEDULE_GROUP_NODE)
        enclosing = TAKE(&self->list);
    for (uint32_t position = 0; position < children.count; position++) {
        struct slice path = gated_child_path(prefix, position);
        struct schedule_site site = packed_site_unpack(children.at[position]);
        struct u32_option list = {};
        if (site.kind == SCHEDULE_SITE_BRANCH && p->regions.at[site.branch].kind == REGION_KIND_EACH)
            list = (struct u32_option){true, site.branch};
        bool condition = !list.some && site.kind == SCHEDULE_SITE_BRANCH;
        bool among = split && list.some && self->least.some;
        struct plan_value_option subject = {};
        if (among) {
            if (core_regions_run_reuse(run, scope, position, path, rows->count, false))
                continue;
            gated_walk_tabs_waiting_enter(self, scope, position);
        }
        if (list.some) {
            bool sole = children.count == 1 && at.kind == SCHEDULE_GROUP_NODE;
            struct u32_slice_bool_triple keep_arg = {list.value, path, sole};
            struct slice_plan_value_option_pair_option unkept = {};
            if (!gated_walk_tabs_waiting_keep(self, keep_arg, scope, context, rows, run, slots, &unkept,
                                              error))
                return false;
            if (!unkept.some) {
                if (among) {
                    self->list = (struct gated_list_option){};
                    core_regions_run_finish(run, scope, position, rows->count, false);
                }
                continue;
            }
            path = unkept.value.first;
            subject = unkept.value.second;
        }
        if (split && !among) {
            if (core_regions_run_reuse(run, scope, position, path, rows->count, false))
                continue;
            gated_walk_tabs_waiting_enter(self, scope, position);
        }
        struct size_option holder = self->holder;
        if (!condition)
            self->holder = (struct size_option){};
        switch (site.kind) {
        case SCHEDULE_SITE_NODE:
            if (!gated_walk_tabs_waiting_emit_node(self, site.node, path, scope, context, rows, run, slots,
                                                   error))
                return false;
            break;
        case SCHEDULE_SITE_BRANCH: {
            struct trap failure = {};
            if (!gated_branch_body_tabs(self, site.branch, path, &subject, split, available, scope, context,
                                        rows, run, slots, &failure)) {
                *error =
                    trap_at(failure, (struct read_site){.kind = READ_SITE_REGION, .region = site.branch});
                return false;
            }
            break;
        }
        case SCHEDULE_SITE_USE: {
            struct gated_use_call use = {
                .forest = forest,
                .p = p,
                .id = site.use,
                .path = path,
                .slots = slots,
                .context = context,
                .scope = scope,
                .rows = rows,
                .run = run,
                .available = available,
            };
            if (!gated_walk_tabs_waiting_descend(self, true, gated_use_tabs, &use, error))
                return false;
            break;
        }
        case SCHEDULE_SITE_SLOT: {
            struct component_slots_row sl = p->component_slots.at[site.slot];
            struct instances_context_plan_value_ref_u32_scope_path_triple_option fill =
                scope_path_fill(slots, sl.def, run->hook);
            if (fill.some) {
                const struct instances_context_plan_value *fill_context = fill.value.first;
                uint32_t fill_arm = fill.value.second;
                if (!forest_check_arm(forest, p, fill_arm, error))
                    return false;
                struct slice slot_path = gated_slot_address(path, site.slot);
                struct caller_scope caller = core_regions_run_caller(run, fill_context, scope);
                struct gated_slot_call call = {
                    .slot_path = slot_path,
                    .fill_arm = fill_arm,
                    .caller = &caller,
                    .context = fill_context,
                    .caller_path = fill.value.third,
                    .rows = rows,
                    .run = run,
                };
                if (!gated_walk_tabs_waiting_descend(self, true, gated_slot_tabs, &call, error))
                    return false;
            }
            break;
        }
        }
        if (!condition)
            self->holder = holder;
        if (split) {
            core_regions_run_finish(run, scope, position, rows->count, false);
            struct gated_list_option held = TAKE(&self->list);
            if (held.some && held.value.next.some) {
                struct siblings_plan_value *parts = scope->siblings(scope->self).value.first;
                siblings_plan_value_hold(parts, position, held.value.next.value.first,
                                         held.value.next.value.second);
            }
        }
    }
    if (enclosing.some)
        self->list = enclosing;
    return true;
}
