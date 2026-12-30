// engine/core-plan/src/state/list/forest.rs
#include "../../core-plan.h"

// forest.rs:50-56
size_t forest_pending_bytes(struct forest_pending *self) {
    switch (self->kind) {
    case FOREST_PENDING_NEW:
        return self->new.first.list.bytes;
    case FOREST_PENDING_EDIT:
        return self->edit.second.bytes;
    case FOREST_PENDING_KEPT:
        return self->kept.first;
    }
    UNREACHABLE("forest pending kind");
}

// forest.rs:58-70
struct slice_tabs_facts_ref_list_pair_option forest_pending_panel_facts(struct forest_pending *self,
                                                                        struct forest_window *old) {
    switch (self->kind) {
    case FOREST_PENDING_EDIT: {
        if (!old)
            UNREACHABLE("edited window");
        struct list_list *list = &old->list;
        return (struct slice_tabs_facts_ref_list_pair_option){
            true, {list_list_node_path(list), realized_panel_facts(&self->edit.second, list)}};
    }
    case FOREST_PENDING_NEW:
        return (struct slice_tabs_facts_ref_list_pair_option){
            true, {list_list_node_path(&self->new.first.list), list_list_panel_facts(&self->new.first.list)}};
    case FOREST_PENDING_KEPT:
        return (struct slice_tabs_facts_ref_list_pair_option){};
    }
    UNREACHABLE("forest pending kind");
}

// forest.rs:75-83
struct window_hook *forest_row_hook(struct forest_sites *sites) {
    // Converting even an empty option through a closure can keep the renderer's vtable alive.
    // Mount and replay both select the hook before the cast.
    if (!sites)
        return nullptr;
    return BOX(forest_sites_as_window_hook(sites));
}

// forest.rs:86-88
bool forest_sites_keeps(const struct forest_sites *self, const struct plan *arg1, uint32_t region,
                        bool arg3) {
    (void)arg1;
    (void)arg3;
    return forest_sites_keeps_window(self, region);
}

// forest.rs:90-92
bool forest_sites_tracks_owned(const struct forest_sites *self) {
    (void)self;
    return false;
}

// forest.rs:94-94
void forest_sites_entered_fill(const struct forest_sites *self) {
    (void)self;
}

// forest.rs:96-98
bool forest_sites_selects_panels(const struct forest_sites *self) {
    return !self->preserved.some;
}

// forest.rs:100-102
bool forest_sites_keeps_window(const struct forest_sites *self, uint32_t region) {
    return u32_set_has(self->windows->regions, region);
}

// forest.rs:104-113
void forest_sites_begin(struct forest_sites *self) {
#if CORE_PLAN_LIST_SELECTION
    if (self->selection_sites.some)
        self->selection_sites.value.count = 0;
#endif
    self->landing = (struct forest_landing){.whole = true};
}

// forest.rs:116-123
// The refusal is bare: the binding or region that charged it names its site.
bool forest_sites_charge_outer(struct forest_sites *self, const struct plan *arg1, size_t bytes,
                               struct trap *error) {
    (void)arg1;
    struct forest_budget *budget = &self->landing.budget;
    budget->outer = budget->outer > SIZE_MAX - bytes ? SIZE_MAX : budget->outer + bytes;
    if (budget->outer > forest_budget_remaining_for_outer(*budget)) {
        *error = (struct trap){.kind = TRAP_VALUE_TOO_LARGE, .value_too_large = {.pc = 0}};
        return false;
    }
    return true;
}

// forest.rs:125-127
void forest_sites_release_outer(struct forest_sites *self, size_t bytes) {
    self->landing.budget.outer -= bytes;
}

// forest.rs:129-131
size_t forest_sites_outer_bytes(const struct forest_sites *self) {
    return self->landing.budget.outer;
}

// forest.rs:133-165
bool forest_sites_retain(struct forest_sites *self, struct slice path, size_t outer) {
    // A scroll can replace the mounted rows and their charge between whole renders. Consult the
    // current registry, including ports in keyed arms. If any charge would fail, replay in
    // declaration order.
    struct forest_budget budget = self->landing.budget;
    budget.outer += outer;
    if (budget.outer > forest_budget_remaining_for_outer(budget))
        return false;
    // The usual single port needs no allocation before all charges succeed.
    struct slot_id_option last = {};
    struct slot_id_list matched = {};
    struct slice_slot_id_pair_list entries =
        ordered_ordered_slice_slot_id_range_from(&self->windows->registry.paths, path);
    EACH (entry, entries) {
        struct slice key = entry->first;
        if (!slice_starts(key, path))
            break;
        if (key.length > path.length && key.at[path.length] != '/' && key.at[path.length] != ':')
            continue;
        struct list_list *list = &windows_get(self->windows, entry->second)->list;
        struct trap ignored = {};
        if (slot_id_set_has(self->wanted, entry->second)
            || !forest_budget_charge(&budget, list->bytes, list->site->region, &ignored))
            return false;
        if (last.some)
            PUSH(&matched, last.value);
        last = (struct slot_id_option){true, entry->second};
    }
    self->landing.budget = budget;
    EACH (id, matched)
        slot_id_set_add(&self->landing.retained, *id);
    if (last.some)
        slot_id_set_add(&self->landing.retained, last.value);
    return true;
}

// forest.rs:167-169
bool forest_sites_collects_panel_facts(const struct forest_sites *self) {
    return self->windows->select.some;
}

// forest.rs:171-173
void forest_sites_panel_facts(struct forest_sites *self, struct any facts) {
    self->landing.panels = (struct tabs_facts_option){true, *(struct tabs_facts *)facts.at};
}

// forest.rs:175-183
struct any_list_option forest_sites_window_facts(const struct forest_sites *self, struct slice node) {
    struct slot_id_option id = forest_registry_find(&self->windows->registry, node);
    struct forest_window *old = id.some ? windows_get(self->windows, id.value) : nullptr;
    struct forest_pending *found = slice_forest_pending_map_get(self->landing.found, node);
    struct slice_tabs_facts_ref_list_pair_option from = {};
    if (found)
        from = forest_pending_panel_facts(found, old);
    struct tabs_facts_ref_list facts = {};
    if (from.some) {
        facts = from.value.second;
    } else {
        if (!old)
            return (struct any_list_option){};
        facts = list_list_panel_facts(&old->list);
    }
    struct any_list out = {};
    EACH (fact, facts)
        PUSH(&out, ((struct any){(void *)*fact, ANY_TABS_FACTS}));
    return (struct any_list_option){true, out};
}

// forest.rs:185-234
bool forest_sites_render(struct forest_sites *self, struct forest *arg1, struct sole_site site,
                         const struct plan *p, struct core_eval_scope *scope,
                         struct slice_u32_plan_value_map_map writes,
                         struct instances_instances_plan_value *arg6,
                         struct core_tree_node_plan_value_list_size_pair *out, struct trap *error) {
    (void)arg1;
    (void)arg6;
#if CORE_PLAN_LIST_SELECTION
    if (self->selection_sites.some) {
        PUSH(&self->selection_sites.value, site);
        *out = (struct core_tree_node_plan_value_list_size_pair){};
        return true;
    }
#endif
    struct slice path = site.node;
    // Another panel pass can revisit a pending port. Drop its index journal first.
    struct forest_pending previous = {};
    if (slice_forest_pending_map_remove(&self->landing.found, path, &previous))
        forest_budget_uncharge(&self->landing.budget, forest_pending_bytes(&previous));
    struct slot_id_option id = forest_registry_find(&self->windows->registry, path);
    if (id.some) {
        struct forest_pending scheduled = {};
        if (slot_id_forest_pending_map_remove(&self->landing.scheduled, id.value, &scheduled))
            forest_budget_uncharge(&self->landing.budget, forest_pending_bytes(&scheduled));
        size_t old = windows_get(self->windows, id.value)->list.bytes;
        forest_sites_release(self, id.value, old);
    }
    uint32_t region = site.region;
    struct size_set *cells = scope->reads(scope->self);
    struct size_set_option earlier = {};
    if (cells)
        earlier = (struct size_set_option){true, TAKE(cells)};
    struct forest_pending_core_tree_node_plan_value_list_pair result = {};
    struct trap failure = {};
    bool prepared = true;
    struct forest_pending kept = {};
    if (self->preserved.some && slice_forest_pending_map_remove(&self->preserved.value, path, &kept))
        result = (struct forest_pending_core_tree_node_plan_value_list_pair){kept, {}};
    else
        prepared = forest_sites_prepare(self, site, p, scope, writes, &result, &failure);
    struct size_set *reads = scope->reads(scope->self);
    if (reads && earlier.some)
        *reads = earlier.value;
    if (!prepared) {
        *error = failure;
        return false;
    }
    struct forest_pending pending = result.first;
    struct core_tree_node_plan_value_list preview = result.second;
    size_t bytes = forest_pending_bytes(&pending);
    TRY(forest_budget_charge(&self->landing.budget, bytes, region, error));
    slice_forest_pending_map_put(&self->landing.found, path, pending);
    // The shared budget owns the port's bytes. The walk accounts for outer rows.
    *out = (struct core_tree_node_plan_value_list_size_pair){preview, 0};
    return true;
}

// forest.rs:238-245
bool forest_sites_placed(struct forest_sites *self, struct slice key, struct slot_id id) {
    if (!slice_forest_pending_map_has(self->landing.found, key))
        return false;
    slot_id_slice_map_put(&self->landing.placed, id, key);
    return true;
}

// forest.rs:247-251
void forest_sites_replaced(struct forest_sites *self, struct slot_id_list ids) {
    EACH (id, ids)
        if (windows_get(self->windows, *id))
            PUSH(&self->landing.replaced, *id);
}

// forest.rs:253-264
void forest_sites_retiring(struct forest_sites *self, struct slot_id_list ids) {
    EACH (id, ids) {
        struct forest_window *window = windows_get(self->windows, *id);
        if (!window)
            continue;
        if (slice_forest_pending_map_has(self->landing.found, list_list_node_path(&window->list)))
            continue;
        slot_id_set_add(&self->landing.retiring, *id);
        forest_sites_released(self, (struct slot_id_list){id, 1, 1});
    }
}

// forest.rs:266-276
void forest_sites_released(struct forest_sites *self, struct slot_id_list ids) {
    EACH (id, ids) {
        struct forest_window *window = windows_get(self->windows, *id);
        if (!window)
            continue;
        struct forest_pending pending = {};
        if (slot_id_forest_pending_map_remove(&self->landing.scheduled, *id, &pending))
            forest_budget_uncharge(&self->landing.budget, forest_pending_bytes(&pending));
        forest_sites_release(self, *id, window->list.bytes);
    }
}

// forest.rs:278-280
bool forest_sites_schedules(const struct forest_sites *self) {
    return self->wanted.count != 0;
}

static void count_port_schedule_entry(void *context, struct table_counters *count) {
    (void)context;
    count->port_schedule_entries += 1;
}

// forest.rs:282-343
bool forest_sites_before_kept(struct forest_sites *self, const struct plan *p, struct slot_id node,
                              struct u32_option child, struct core_eval_scope *scope,
                              const struct core_turn *turn, struct trap *error) {
    struct u32_list position = {};
    struct core_fault fault = {};
    if (!core_turn_document_order(turn, node, &position, &fault)) {
        *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {.pc = 0}};
        return false;
    }
    if (child.some)
        PUSH(&position, child.value);
    const struct table_work_table_work *work = core_turn_table_work(turn);
    if (!self->earlier.some) {
        struct u32_list_slot_id_pair_list affected = {};
        if (!forest_sites_order_affected(self, turn, &affected, &fault)) {
            *error = (struct trap){.kind = TRAP_MALFORMED, .malformed = {.pc = 0}};
            return false;
        }
        self->earlier = (struct u32_list_slot_id_pair_list_option){true, affected};
    }
    struct u32_list_slot_id_pair_list_option taken = TAKE(&self->earlier);
    if (!taken.some)
        UNREACHABLE("ordered window ports");
    struct u32_list_slot_id_pair_list earlier = taken.value;
    while (earlier.count && u32_list_compare(earlier.at[0].first, position) < 0) {
        struct u32_list_slot_id_pair front = *POP_FRONT(&earlier);
        table_work_table_work_count(work, count_port_schedule_entry, nullptr);
        struct slot_id id = front.second;
        struct slice path = windows_get(self->windows, id)->list.site->node;
        if (slot_id_set_has(self->landing.retiring, id)
            || slice_forest_pending_map_has(self->landing.found, path)
            || slot_id_slice_map_has(self->landing.placed, id)
            || slot_id_forest_pending_map_has(self->landing.scheduled, id) || !core_turn_collection(turn, id))
            continue;
        struct forest_pending pending = {};
        TRY(forest_sites_prepare_kept(self, id, nullptr, p, scope, self->writes,
                                      forest_budget_remaining(self->landing.budget), &pending, error));
        uint32_t region = windows_get(self->windows, id)->list.site->region;
        TRY(forest_budget_charge(&self->landing.budget, forest_pending_bytes(&pending), region, error));
        slot_id_forest_pending_map_put(&self->landing.scheduled, id, pending);
    }
    self->earlier = (struct u32_list_slot_id_pair_list_option){true, earlier};
    return true;
}

// The realization of a scrolled window, run in the scope its site encloses.
struct scroll_realize {
    struct list_list *next;
    struct core_plan_list_child_list window;
    struct forest_window *old;
    const struct forest_sites *sites;
    const struct plan *p;
    struct forest_budget *budget;
};

static bool scroll_realize(void *context, struct core_eval_scope *scope, struct realized *out,
                           struct trap *error) {
    struct scroll_realize *c = context;
    return list_list_realize(c->next, c->window, &c->old->list, &c->sites->program, c->p, scope,
                             c->sites->changed, &c->old->live, c->sites->writes, false,
                             forest_budget_remaining(*c->budget), out, error);
}

// forest.rs:347-384
bool forest_sites_scroll(struct forest_sites *self, struct slot_id id, struct list_list next,
                         struct core_plan_list_child_list window, struct index_turn armed,
                         const struct plan *p, struct core_eval_scope *scope, struct rows_failure *error) {
    struct forest_window *old = windows_get(self->windows, id);
    struct forest_budget *budget = &self->landing.budget;
    struct core_fault fault = {};
    if (!forest_budget_remove(budget, old->list.bytes, &fault)) {
        *error = (struct rows_failure){.kind = ROWS_FAILURE_FAULT, .fault = fault};
        return false;
    }
    struct realized realized = {};
    struct trap failure = {};
    struct scroll_realize context = {&next, window, old, self, p, budget};
    if (!template_within_realized_trap_result(next.site->frames, scope, scroll_realize, &context, &realized,
                                              &failure)) {
        *error = (struct rows_failure){.kind = ROWS_FAILURE_TRAP, .trap = failure};
        return false;
    }
    struct trap charge_failure = {};
    if (!forest_budget_charge(budget, realized.bytes, next.site->region, &charge_failure)) {
        *error = (struct rows_failure){.kind = ROWS_FAILURE_TRAP, .trap = charge_failure};
        return false;
    }
    struct prepared_list prepared = {next, {true, armed}, {0, 0}, false};
    slot_id_forest_pending_map_put(
        &self->landing.scheduled, id,
        (struct forest_pending){.kind = FOREST_PENDING_EDIT, .edit = {prepared, realized}});
    return true;
}

// forest.rs:386-388
struct forest_landing forest_sites_into_landing(struct forest_sites self) {
    return self.landing;
}

// forest.rs:390-393
struct forest_sites forest_sites_resume(struct forest_sites self, struct forest_landing landing) {
    self.landing = landing;
    return self;
}

// forest.rs:395-415
bool forest_sites_new_window(const struct forest_sites *self, struct sole_site *site, const struct plan *p,
                             struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes,
                             size_t limit, struct forest_window_core_tree_node_plan_value_list_pair *out,
                             struct trap *error) {
    struct instances_instances_plan_value previous = instances_instances_plan_value_default();
    struct instances_instances_plan_value live = instances_instances_plan_value_default();
    struct core_tree_node_plan_value_list_list_list_pair built = {};
    if (!list_list_new(site, &self->program, p, scope, &previous, writes, &live, limit, &built, error))
        return false;
    *out = (struct forest_window_core_tree_node_plan_value_list_pair){{built.second, live}, built.first};
    return true;
}

// forest.rs:417-436
bool forest_sites_realize(const struct forest_sites *self, struct forest_window *old,
                          struct prepared_list *prepared, const struct plan *p, struct core_eval_scope *scope,
                          struct slice_u32_plan_value_map_map writes, size_t limit, struct realized *out,
                          struct trap *error) {
    return prepared_list_realize(prepared, &old->list, &self->program, p, scope, self->changed, &old->live,
                                 writes, limit, out, error);
}
