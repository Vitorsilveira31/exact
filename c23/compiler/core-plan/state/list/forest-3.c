// engine/core-plan/src/state/list/forest.rs
#include "../../core-plan.h"

MAP(slot_id_forest_window_map, struct slot_id, struct forest_window, slot_id_order);

static void count_ports_visited(void *context, struct table_counters *count) {
    (void)context;
    count->ports_visited += 1;
}

static void count_registry_entries(void *context, struct table_counters *count) {
    (void)context;
    count->port_registry_entries += 2;
}

static void count_new_window(void *context, struct table_counters *count) {
    struct list_list *list = context;
    count->keys_compared += list_list_len(list);
    EACH (row, *list->mounted) {
        if (row->child.kind == CORE_PLAN_LIST_CHILD_ROW)
            count->rows_rendered += 1;
    }
}

// forest.rs:896-988
bool forest_sites_stage_ready(struct forest_sites self, struct ready ready, struct core_turn *turn,
                              struct forest_changes *out, struct rows_failure *error) {
    if (ready.openings.count)
        panic(TEXT("selected enclosing panels must be staged"));
    const struct windows *windows = self.windows;
    const struct table_work_table_work *work = core_turn_table_work(turn);
    struct forest_changes result = {};
    struct slot_id_forest_window_map mounted = {};
    EACH (entry, ready.pending) {
        struct slot_id id = entry->key;
        struct forest_pending *change = &entry->value;
        table_work_table_work_count(work, count_ports_visited, nullptr);
        switch (change->kind) {
        case FOREST_PENDING_KEPT:
            if (change->kept.second.some)
                PUSH(&result.sites, {id, change->kept.second.value});
            break;
        case FOREST_PENDING_NEW: {
            struct forest_window window = change->new.first;
            table_work_table_work_count(work, count_new_window, &window.list);
            struct core_fault fault = {};
            if (!core_turn_collection(turn, id) && !tree_attach(turn, id, &fault)) {
                *error = rows_failure_from_core_fault(fault);
                return false;
            }
            struct instances_instances_plan_value no_previous = instances_instances_plan_value_default();
            if (!tree_reconcile(turn, id, change->new.second, &no_previous, &window.live, plan_value_text,
                                links_held, self.program.publish, self.program.publish_context, &fault)) {
                *error = rows_failure_from_core_fault(fault);
                return false;
            }
            list_list_prime(&window.list, turn, id);
            slot_id_forest_window_map_put(&mounted, id, window);
            break;
        }
        case FOREST_PENDING_EDIT: {
            struct forest_window *old = windows_get(windows, id);
            if (!old) {
                *error = rows_failure_from_core_fault((struct core_fault){.kind = CORE_FAULT_INVALID_PLAN});
                return false;
            }
            struct list_patch patch = {};
            if (!prepared_list_place(change->edit.first, change->edit.second, &old->list, &self.program, turn,
                                     id, &old->live, &patch, error))
                return false;
            PUSH(&result.edited, {id, patch});
            break;
        }
        }
    }
    if (mounted.count || ready.retired.count) {
        struct forest_registry registry = forest_registry_clone(&windows->registry);
        EACH (retired_id, ready.retired) {
            struct slot_id id = *retired_id;
            struct forest_window *old = windows_get(windows, id);
            if (!old)
                UNREACHABLE("retired window");
            forest_subscriptions_change(&result.reads, windows, id, &old->list, nullptr, work);
            forest_registry_remove(&registry, id, old->list.site->node, work);
        }
        EACH (entry, mounted) {
            forest_subscriptions_change(&result.reads, windows, entry->key, nullptr, &entry->value.list,
                                        work);
            forest_registry_insert(&registry, entry->key, entry->value, work);
        }
        result.registry = (struct forest_registry_option){true, registry};
    }
    EACH (edit, result.edited) {
        struct forest_window *old = windows_get(windows, edit->first);
        forest_subscriptions_change(&result.reads, windows, edit->first, old ? &old->list : nullptr,
                                    &edit->second.list, work);
    }
    if (ready.budget.outer != windows->budget.outer || ready.budget.windows != windows->budget.windows)
        result.budget = (struct forest_budget_option){true, ready.budget};
    result.panels = self.landing.panels;
    result.selection_cells = ready.selection_cells;
    *out = result;
    return true;
}

// forest.rs:1005-1007
uint64_t forest_slot_key(struct slot_id id) {
    return (((uint64_t)id.slot) << 32) | id.generation;
}

// forest.rs:1009-1014
struct slot_id forest_slot(uint64_t key) {
    return (struct slot_id){.slot = (uint32_t)(key >> 32), .generation = (uint32_t)key};
}

// forest.rs:1025-1027
struct slot_id_option forest_registry_find(const struct forest_registry *self, struct slice path) {
    return ordered_ordered_slice_slot_id_get_slice(&self->paths, path);
}

// forest.rs:1029-1034
void forest_registry_insert(struct forest_registry *self, struct slot_id id, struct forest_window window,
                            const struct table_work_table_work *work) {
    table_work_table_work_count(work, count_registry_entries, nullptr);
    ordered_ordered_slice_slot_id_insert(&self->paths, window.list.site->node, id);
    directory_directory_forest_window_shared_put(&self->mounted, forest_slot_key(id), BOX(window));
}

// forest.rs:1036-1042
void forest_registry_remove(struct forest_registry *self, struct slot_id id, struct slice path,
                            const struct table_work_table_work *work) {
    table_work_table_work_count(work, count_registry_entries, nullptr);
    struct slot_id_option held = ordered_ordered_slice_slot_id_get_slice(&self->paths, path);
    if (!held.some || !slot_id_equal(held.value, id))
        UNREACHABLE("a retired window's path");
    ordered_ordered_slice_slot_id_remove_slice(&self->paths, path);
    directory_directory_forest_window_shared_remove(&self->mounted, forest_slot_key(id));
}

// forest.rs:1078-1086
bool windows_waits(const struct windows *self) {
    if (self->panels.some && tabs_facts_waits(&self->panels.value))
        return true;
    EACH (pair, windows_lists(self)) {
        EACH (row, *pair->second->mounted) {
            struct tabs_facts *panels = row->facts->panels;
            if (panels && tabs_facts_waits(panels))
                return true;
        }
    }
    return false;
}

// forest.rs:1088-1099
struct windows windows_new(struct u32_set regions, size_t sources, struct window_link_option select) {
    struct windows out = windows_default();
    out.regions = regions;
    for (size_t i = 0; i < sources; i++)
        PUSH(&out.readers, directory_directory_unit_default());
    out.select = select;
    return out;
}

// forest.rs:1101-1124
struct forest_sites windows_sites(const struct windows *self, struct rows_program program,
                                  struct size_set changed, struct slice_u32_plan_value_map_map writes,
                                  struct any kept) {
    return (struct forest_sites){.windows = self,
                                 .program = program,
                                 .changed = changed,
                                 .writes = writes,
                                 .kept = kept,
#if CORE_PLAN_LIST_SELECTION
                                 .selection_sites = {},
#endif
                                 .landing = {.budget = self->budget}};
}

#if CORE_PLAN_LIST_SELECTION
// forest.rs:1127-1129
struct list_list *windows_at_site(const struct windows *self, const struct sole_site *site) {
    struct slot_id_option id = forest_registry_find(&self->registry, site->node);
    struct forest_window *window = id.some ? windows_get(self, id.value) : nullptr;
    return window ? &window->list : nullptr;
}
#endif

// forest.rs:1131-1135
struct slot_id_option windows_write_owner(const struct windows *self, struct slice address) {
    // The last "/0:" before `end` gives the owner first; the next one must end before it.
    uint32_t end = address.length;
    for (;;) {
        uint32_t at = slice_rfind(slice_to(address, end), TEXT("/0:"));
        if (at == NONE)
            return (struct slot_id_option){};
        struct slot_id_option owner = forest_registry_find(&self->registry, slice_to(address, at));
        if (owner.some)
            return owner;
        end = at;
    }
}

// forest.rs:1139-1144
bool windows_reads_changed(const struct windows *self, struct size_set changed) {
    EACH (cell, changed) {
        if (size_set_has(self->selection_cells, *cell))
            return true;
        if (*cell < self->readers.count && !directory_directory_unit_is_empty(&self->readers.at[*cell]))
            return true;
    }
    return false;
}

// forest.rs:1146-1177
struct slot_id_set windows_affected(const struct windows *self, struct size_set changed,
                                    struct slice_u32_plan_value_map_map writes,
                                    const struct table_work_table_work *_work) {
    (void)_work;
    struct slot_id_set out = {};
    EACH (cell, changed) {
        if (*cell >= self->readers.count)
            continue;
        EACH (key, directory_directory_unit_iter(&self->readers.at[*cell]))
            slot_id_set_add(&out, forest_slot(*key));
    }
    EACH (write, writes) {
        struct slot_id_option owner = windows_write_owner(self, write->key);
        if (owner.some)
            slot_id_set_add(&out, owner.value);
    }
    return out;
}

// forest.rs:1179-1181
struct forest_window *windows_get(const struct windows *self, struct slot_id id) {
    return directory_directory_forest_window_shared_get(&self->registry.mounted, forest_slot_key(id));
}

// forest.rs:1183-1188
struct slot_id_list_list_ref_pair_list windows_lists(const struct windows *self) {
    struct slot_id_list_list_ref_pair_list out = {};
    EACH (entry, directory_directory_forest_window_shared_iter(&self->registry.mounted))
        PUSH(&out, {forest_slot(entry->first), &entry->second->list});
    return out;
}

// forest.rs:1190-1192
struct forest_window *windows_get_mut(struct windows *self, struct slot_id id) {
    struct forest_window **slot =
        directory_directory_forest_window_shared_get_mut(&self->registry.mounted, forest_slot_key(id));
    return slot ? *slot : nullptr; // called only when no turn holds the window
}

// forest.rs:1194-1196
struct tabs_facts_ref_list_option windows_row_panel_facts(const struct windows *self, struct slice path) {
    struct slot_id_option id = forest_registry_find(&self->registry, path);
    struct forest_window *window = id.some ? windows_get(self, id.value) : nullptr;
    if (!window)
        return (struct tabs_facts_ref_list_option){};
    return (struct tabs_facts_ref_list_option){true, list_list_panel_facts(&window->list)};
}

// forest.rs:1198-1209
struct forest_window *windows_owner(const struct windows *self, const struct core_session *core,
                                    struct slot_id id) {
    if (directory_directory_forest_window_shared_is_empty(&self->registry.mounted))
        return nullptr;
    for (;;) {
        struct layout_output_option output = core_session_layout_output(core, id);
        if (!output.some || !output.value.parent.some)
            return nullptr;
        struct slot_id parent = output.value.parent.value;
        struct forest_window *window = windows_get(self, parent);
        if (window)
            return window;
        id = parent;
    }
}

// forest.rs:1211-1213
struct u32_option windows_generation(const struct windows *self, const struct core_session *core,
                                     struct slot_id id) {
    struct forest_window *owner = windows_owner(self, core, id);
    if (!owner)
        return (struct u32_option){};
    uint32_t *generation = slot_id_u32_map_get(owner->list.mounts->live, id);
    return generation ? (struct u32_option){true, *generation} : (struct u32_option){};
}

// forest.rs:1216-1225
struct instances_instances_plan_value_ref_list windows_lives(const struct windows *self,
                                                             const struct forest_changes *changes) {
    const struct forest_registry *registry = &self->registry;
    if (changes && changes->registry.some)
        registry = &changes->registry.value;
    struct instances_instances_plan_value_ref_list out = {};
    EACH (entry, directory_directory_forest_window_shared_iter(&registry->mounted)) {
        const struct instances_instances_plan_value *live = &entry->second->live;
        if (changes) {
            EACH (edited, changes->edited) {
                if (slot_id_equal(edited->first, forest_slot(entry->first))) {
                    live = &edited->second.live;
                    break;
                }
            }
        }
        PUSH(&out, live);
    }
    return out;
}

// forest.rs:1227-1233
const struct instances_instances_plan_value *windows_instances(const struct windows *self,
                                                               const struct core_session *core,
                                                               struct slot_id id) {
    struct forest_window *owner = windows_owner(self, core, id);
    return owner ? &owner->live : nullptr;
}

// forest.rs:1250-1252
size_t forest_budget_remaining(struct forest_budget self) {
    size_t left = forest_budget_remaining_for_outer(self);
    return left > self.outer ? left - self.outer : 0;
}

// forest.rs:1254-1256
size_t forest_budget_remaining_for_outer(struct forest_budget self) {
    return MAX_STRING > self.windows ? MAX_STRING - self.windows : 0;
}

// forest.rs:1257-1263
bool forest_budget_remove(struct forest_budget *self, size_t old, struct core_fault *error) {
    if (old > self->windows) {
        *error = (struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW};
        return false;
    }
    self->windows -= old;
    return true;
}

// forest.rs:1265-1267
void forest_budget_uncharge(struct forest_budget *self, size_t bytes) {
    struct core_fault fault = {};
    if (!forest_budget_remove(self, bytes, &fault))
        UNREACHABLE("previous window charge");
}

// forest.rs:1269-1272
bool forest_budget_charge(struct forest_budget *self, size_t bytes, uint32_t region, struct trap *error) {
    self->windows = bytes > SIZE_MAX - self->windows ? SIZE_MAX : self->windows + bytes;
    return forest_budget_check(*self, region, error);
}

// forest.rs:1274-1279
bool forest_budget_check(struct forest_budget self, uint32_t region, struct trap *error) {
    size_t used = self.outer > SIZE_MAX - self.windows ? SIZE_MAX : self.outer + self.windows;
    if (used > MAX_STRING) {
        *error = trap_at((struct trap){.kind = TRAP_VALUE_TOO_LARGE, .value_too_large = {.pc = 0}},
                         (struct read_site){.kind = READ_SITE_REGION, .region = region});
        return false;
    }
    return true;
}

static bool forest_holds(struct list_list *list, size_t cell) {
    return list && list_list_subscribes(list, cell);
}

static bool forest_follow_reads_equal(const struct follow_reader *a, const struct follow_reader *b) {
    if (!a || !b)
        return a == b;
    return size_set_equal(a->reads, b->reads);
}

static void forest_add_reads(struct size_set *cells, struct list_list *list) {
    EACH (cell, *list->subject)
        size_set_add(cells, *cell);
    if (list->options.follow_reader) {
        EACH (cell, list->options.follow_reader->reads)
            size_set_add(cells, *cell);
    }
    EACH (cell, *list->body_reads)
        size_set_add(cells, *cell);
}

static void count_subscriber_cells(void *context, struct table_counters *count) {
    count->port_subscriber_cells += *(uint64_t *)context;
}

static void count_subscriber_entries(void *context, struct table_counters *count) {
    (void)context;
    count->port_subscriber_entries += 1;
}

// forest.rs:1286-1354
void forest_subscriptions_change(struct forest_subscriptions *self, const struct windows *windows,
                                 struct slot_id id, struct list_list *old, struct list_list *new,
                                 const struct table_work_table_work *work) {
    if (old && new && old->subject == new->subject && old->body_reads == new->body_reads
        && forest_follow_reads_equal(old->options.follow_reader, new->options.follow_reader)
        && !new->measured_reads.reset && !new->measured_reads.toggled.count)
        return;
    // The cells either list holds outside its measurements, and the measured cells that
    // came or went since `old`: a measurement history that did not change is not read.
    struct size_set cells = {};
    if (old)
        forest_add_reads(&cells, old);
    if (new)
        forest_add_reads(&cells, new);
    if (old && new && !new->measured_reads.reset) {
        EACH (cell, new->measured_reads.toggled)
            size_set_add(&cells, *cell);
    } else {
        struct list_list *lists[2] = {old, new};
        for (size_t i = 0; i < 2; i++) {
            if (!lists[i])
                continue;
            EACH (cell, directory_directory_size_iter(&lists[i]->measured_reads.cells))
                size_set_add(&cells, cell->first);
        }
    }
    uint64_t counted = cells.count;
    table_work_table_work_count(work, count_subscriber_cells, &counted);
    EACH (cell, cells) {
        if (forest_holds(old, *cell) == forest_holds(new, *cell))
            continue;
        // Owned slots share the source numbering but are delivered by address.
        if (*cell >= windows->readers.count)
            continue;
        const struct directory_directory_unit *current = &windows->readers.at[*cell];
        bool fresh = false;
        struct directory_directory_unit *readers =
            size_directory_directory_unit_map_entry(&self->value, *cell, &fresh);
        if (fresh)
            *readers = directory_directory_unit_clone(current);
        table_work_table_work_count(work, count_subscriber_entries, nullptr);
        if (forest_holds(new, *cell))
            directory_directory_unit_put(readers, forest_slot_key(id));
        else
            directory_directory_unit_remove(readers, forest_slot_key(id));
    }
}

// forest.rs:1356-1360
void forest_subscriptions_install(struct forest_subscriptions self, struct windows *windows) {
    EACH (entry, self.value)
        windows->readers.at[entry->key] = entry->value;
}

// forest.rs:1375-1383
struct list_list *forest_changes_edited_list(struct forest_changes *self, struct slot_id id) {
    EACH (edit, self->edited) {
        if (slot_id_equal(edit->first, id))
            return &edit->second.list;
    }
    UNREACHABLE("staged window feedback");
}

// forest.rs:1385-1391
bool forest_changes_is_empty(const struct forest_changes *self) {
    return !self->registry.some && !self->edited.count && !self->sites.count && !self->budget.some
           && !self->panels.some;
}

// forest.rs:1393-1414
void forest_changes_install(struct forest_changes self, struct windows *windows) {
    if (self.budget.some)
        windows->budget = self.budget.value;
    if (self.panels.some)
        windows->panels = self.panels;
    if (self.selection_cells.some)
        windows->selection_cells = self.selection_cells.value;
    if (self.registry.some)
        windows->registry = self.registry.value;
    forest_subscriptions_install(self.reads, windows);
    EACH (site, self.sites) {
        struct forest_window *window = windows_get_mut(windows, site->first);
        if (!window)
            UNREACHABLE("retained window");
        window->list.site = BOX(site->second);
    }
    EACH (edit, self.edited) {
        struct forest_window *window = windows_get_mut(windows, edit->first);
        if (!window)
            UNREACHABLE("retained window");
        list_patch_install(edit->second, &window->list, &window->live);
    }
}
