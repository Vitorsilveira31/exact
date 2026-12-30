// engine/core-plan/src/state/list/forest.rs
#include "../../core-plan.h"

static bool forest_sites_open_window_panels(
    const struct forest_sites *self, const struct plan *p, const struct core_turn *turn,
    struct core_eval_scope *scope, struct window_selection selection, bool whole,
    struct forest_budget *budget, struct slot_id_forest_pending_map *pending, struct size_set_option *read,
    struct slice_u32_plan_value_map_map *out, struct rows_failure *error);

// Prepares a kept window's rows in the scope its frames enclose.
struct forest_kept_prepare {
    const struct forest_sites *self;
    struct forest_window *old;
    const struct sole_site *site;
    const struct plan *p;
    struct slice_u32_plan_value_map_map writes;
    size_t limit;
};

static bool forest_kept_prepare_in(void *context, struct core_eval_scope *scope, struct forest_pending *out,
                                   struct trap *error) {
    struct forest_kept_prepare *k = context;
    struct sole_site *site = k->site ? BOX(*k->site) : nullptr;
    struct prepared_list prepared = {};
    if (!list_list_prepare(&k->old->list, site, &k->self->program, k->p, scope, k->self->changed, k->writes,
                           &prepared, error))
        return false;
    struct realized realized = {};
    if (!forest_sites_realize(k->self, k->old, &prepared, k->p, scope, k->writes, k->limit, &realized, error))
        return false;
    *out = (struct forest_pending){.kind = FOREST_PENDING_EDIT, .edit = {prepared, realized}};
    return true;
}

// Counts one entry put in the affected windows' document order.
static void forest_count_port_schedule(void *context, struct table_counters *count) {
    (void)context;
    count->port_schedule_entries++;
}

static int forest_port_order(const void *a, const void *b) {
    return u32_list_slot_id_pair_compare(a, b);
}

// Stands for the closure `|key, id| self.placed(key, id)`.
static bool forest_place_owned(void *context, struct slice key, struct slot_id id) {
    return forest_sites_placed(context, key, id);
}

static struct rows_failure forest_failure_fault(struct core_fault fault) {
    return (struct rows_failure){.kind = ROWS_FAILURE_FAULT, .fault = fault};
}

static struct rows_failure forest_failure_trap(struct trap trap) {
    return (struct rows_failure){.kind = ROWS_FAILURE_TRAP, .trap = trap};
}

// Whether two lists of facts give the same facts that inform the selection, in order.
static bool forest_informing_facts_equal(struct tabs_facts_ref_list a, struct tabs_facts_ref_list b) {
    uint32_t i = 0, j = 0;
    for (;;) {
        while (i < a.count && !tabs_facts_informs_selection(a.at[i]))
            i++;
        while (j < b.count && !tabs_facts_informs_selection(b.at[j]))
            j++;
        if (i == a.count || j == b.count)
            return i == a.count && j == b.count;
        if (!tabs_facts_equal(a.at[i], b.at[j]))
            return false;
        i++;
        j++;
    }
}

// The writes of each window the selection asks for, by window.
MAP(asked_window_writes, struct slot_id, struct slice_u32_plan_value_map_map, slot_id_order);
LIST(affected_window, struct u32_list_slot_id_pair);

// Prepares an edited window again in the scope its frames enclose.
struct reopen_edit {
    const struct forest_sites *self;
    struct forest_window *old;
    struct prepared_list *prepared;
    const struct plan *p;
    struct slice_u32_plan_value_map_map writes;
    struct forest_budget *budget;
};

static bool reopen_edit_run(void *context, struct core_eval_scope *scope, struct realized *out,
                            struct trap *error) {
    struct reopen_edit *c = context;
    return forest_sites_realize(c->self, c->old, c->prepared, c->p, scope, c->writes,
                                forest_budget_remaining(*c->budget), out, error);
}

// Opens a new window again in the scope its frames enclose.
struct reopen_new {
    const struct forest_sites *self;
    struct sole_site *site;
    const struct plan *p;
    struct slice_u32_plan_value_map_map writes;
    struct forest_budget *budget;
};

static bool reopen_new_run(void *context, struct core_eval_scope *scope,
                           struct forest_window_core_tree_node_plan_value_list_pair *out,
                           struct trap *error) {
    struct reopen_new *c = context;
    return forest_sites_new_window(c->self, c->site, c->p, scope, c->writes,
                                   forest_budget_remaining(*c->budget), out, error);
}

// forest.rs:625-735
static bool forest_sites_open_window_panels(
    const struct forest_sites *self, const struct plan *p, const struct core_turn *turn,
    struct core_eval_scope *scope, struct window_selection selection, bool whole,
    struct forest_budget *budget, struct slot_id_forest_pending_map *pending, struct size_set_option *read,
    struct slice_u32_plan_value_map_map *out, struct rows_failure *error) {
    struct window_link_option select = self->windows->select;
    if (!select.some) {
        *out = (struct slice_u32_plan_value_map_map){};
        return true;
    }
    bool changed = false;
    EACH (e, *pending) {
        struct slice_tabs_facts_ref_list_pair_option waiting =
            forest_pending_panel_facts(&e->value, windows_get(self->windows, e->key));
        if (!waiting.some)
            continue;
        struct forest_window *w = windows_get(self->windows, e->key);
        struct tabs_facts_ref_list held =
            w ? list_list_panel_facts(&w->list) : (struct tabs_facts_ref_list){};
        if (!forest_informing_facts_equal(held, waiting.value.second)) {
            changed = true;
            break;
        }
    }
    if (!whole && !changed) {
        *out = (struct slice_u32_plan_value_map_map){};
        return true;
    }
    struct asked_window_writes asked = {};
    struct slice_u32_plan_value_map_map enclosing = {};
    for (;;) {
        struct slice_tabs_facts_ref_list_pair_list fact_entries = {};
        EACH (e, *pending) {
            struct slice_tabs_facts_ref_list_pair_option waiting =
                forest_pending_panel_facts(&e->value, windows_get(self->windows, e->key));
            if (waiting.some)
                PUSH(&fact_entries, waiting.value);
        }
        struct slice_tabs_facts_ref_list_map facts =
            ordered_small_map_slice_tabs_facts_ref_list(fact_entries);
        struct slice_list_size_set_pair opened = {};
        struct trap trap = {};
        if (!select.value.value(selection, scope, facts, &opened, &trap)) {
            *error = forest_failure_trap(trap);
            return false;
        }
        if (!read->some)
            *read = (struct size_set_option){true, {}};
        EACH (cell, opened.second)
            size_set_add(&read->value, *cell);

        struct slice_slot_id_pair_list path_entries = {};
        EACH (e, *pending) {
            if (e->value.kind == FOREST_PENDING_NEW)
                PUSH(&path_entries, {list_list_node_path(&e->value.new.first.list), e->key});
        }
        struct slice_slot_id_map paths = ordered_small_map_slice_slot_id(path_entries);

        struct affected_window affected = {};
        EACH (site, opened.first) {
            // The last window whose path is a prefix of the site before a `/0:` in it.
            struct slot_id_option fresh = {};
            uint32_t end = site->length;
            for (;;) {
                uint32_t at = slice_rfind(slice_to(*site, end), TEXT("/0:"));
                if (at == NONE)
                    break;
                struct slot_id *found = slice_slot_id_map_get(paths, slice_to(*site, at));
                if (found) {
                    fresh = (struct slot_id_option){true, *found};
                    break;
                }
                end = at;
            }
            struct slot_id_option owner = fresh.some ? fresh : windows_write_owner(self->windows, *site);
            if (!owner.some) {
                slice_u32_plan_value_map_map_entry(&enclosing, *site, nullptr);
                continue;
            }
            if (!fresh.some && !core_turn_collection(turn, owner.value))
                continue;
            bool added = false;
            struct slice_u32_plan_value_map_map *asks =
                asked_window_writes_entry(&asked, owner.value, &added);
            if (added)
                *asks = slice_u32_plan_value_map_map_clone(self->writes);
            bool was = slice_u32_plan_value_map_map_has(*asks, *site);
            slice_u32_plan_value_map_map_put(asks, *site, (struct u32_plan_value_map){});
            if (!was) {
                struct u32_list order = {};
                struct core_fault fault = {};
                if (!core_turn_document_order(turn, owner.value, &order, &fault)) {
                    *error = forest_failure_fault(fault);
                    return false;
                }
                PUSH(&affected, {order, owner.value});
            }
        }
        if (!affected.count) {
            *out = enclosing;
            return true;
        }
        SORT(&affected, forest_port_order);
        DEDUP(&affected, forest_port_order);
        EACH (x, affected) {
            struct slot_id id = x->second;
            struct forest_window *old = windows_get(self->windows, id);
            struct forest_pending prior = {};
            bool had = slot_id_forest_pending_map_remove(pending, id, &prior);
            size_t was = had ? forest_pending_bytes(&prior) : old->list.bytes;
            struct core_fault fault = {};
            if (!forest_budget_remove(budget, was, &fault)) {
                *error = forest_failure_fault(fault);
                return false;
            }
            struct slice_u32_plan_value_map_map writes = *asked_window_writes_get(asked, id);
            struct forest_pending change = {};
            size_t region = 0;
            struct trap reopen_trap = {};
            if (had && prior.kind == FOREST_PENDING_EDIT) {
                struct prepared_list prepared = prior.edit.first;
                realized_count_superseded(&prior.edit.second, core_turn_table_work(turn));
                struct sole_site *site = prepared.next.site;
                struct reopen_edit ctx = {self, old, &prepared, p, writes, budget};
                struct realized realized = {};
                if (!template_within_realized_trap_result(site->frames, scope, reopen_edit_run, &ctx,
                                                          &realized, &reopen_trap)) {
                    *error = forest_failure_trap(reopen_trap);
                    return false;
                }
                region = site->region;
                change = (struct forest_pending){.kind = FOREST_PENDING_EDIT, .edit = {prepared, realized}};
            } else if (had && prior.kind == FOREST_PENDING_NEW) {
                struct sole_site *site = prior.new.first.list.site;
                struct reopen_new ctx = {self, site, p, writes, budget};
                struct forest_window_core_tree_node_plan_value_list_pair opened_window = {};
                if (!template_within_forest_window_core_tree_node_plan_value_list_pair_trap_result(
                        site->frames, scope, reopen_new_run, &ctx, &opened_window, &reopen_trap)) {
                    *error = forest_failure_trap(reopen_trap);
                    return false;
                }
                region = site->region;
                change = (struct forest_pending){.kind = FOREST_PENDING_NEW,
                                                 .new = {opened_window.first, opened_window.second}};
            } else {
                const struct sole_site *site = nullptr;
                if (had && prior.kind == FOREST_PENDING_KEPT && prior.kept.second.some)
                    site = &prior.kept.second.value;
                region = old->list.site->region;
                if (!forest_sites_prepare_kept(self, id, site, p, scope, writes,
                                               forest_budget_remaining(*budget), &change, &reopen_trap)) {
                    *error = forest_failure_trap(reopen_trap);
                    return false;
                }
            }
            struct trap charge_trap = {};
            if (!forest_budget_charge(budget, forest_pending_bytes(&change), region, &charge_trap)) {
                *error = forest_failure_trap(charge_trap);
                return false;
            }
            slot_id_forest_pending_map_put(pending, id, change);
        }
    }
}

// forest.rs:438-553
bool forest_sites_prepare(const struct forest_sites *self, struct sole_site site, const struct plan *p,
                          struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes,
                          struct forest_pending_core_tree_node_plan_value_list_pair *out,
                          struct trap *error) {
    bool panels = tabs_collecting_rows(cells_authored(self->program.program));
    struct forest_window *old = nullptr;
    struct slot_id_option found = forest_registry_find(&self->windows->registry, site.node);
    if (found.some)
        old = windows_get(self->windows, found.value);
    if (!old) {
        struct forest_window_core_tree_node_plan_value_list_pair fresh = {};
        if (!forest_sites_new_window(self, BOX(site), p, scope, writes,
                                     forest_budget_remaining(self->landing.budget), &fresh, error))
            return false;
        struct core_tree_node_plan_value_list preview = {};
        if (panels)
            preview = core_tree_node_plan_value_list_clone(fresh.second);
        out->first = (struct forest_pending){.kind = FOREST_PENDING_NEW, .new = {fresh.first, fresh.second}};
        out->second = preview;
        return true;
    }
    // A row first reached on scroll may read a local that no mounted row
    // has read. Keep the new site even when the mounted rows can stand.
    bool enclosing_write = false;
    EACH (e, self->writes) {
        if (list_below(e->key, site.node)) {
            enclosing_write = true;
            break;
        }
    }
    enum enclosing_change change = list_list_enclosing_change(&old->list, p, &site);
    bool update_site = enclosing_write || change == ENCLOSING_CHANGE_CONTEXT;
    bool refresh_keys = false;
    if (enclosing_write) {
        struct size_list subject = {};
        EACH (x, *old->list.subject)
            PUSH(&subject, *x);
        refresh_keys = list_list_enclosing_reads(&old->list, subject, self->writes);
    }
    bool refresh_rows =
        (update_site && instances_instances_plan_value_binds(&old->live))
        || (enclosing_write
            && list_list_enclosing_reads(&old->list, list_list_body_cells(&old->list), self->writes));
    // A panel the render asks for inside the window is a write below its node. A window
    // at the region's root stands for the rows themselves, whose facts it previews.
    bool local = false;
    EACH (e, self->writes) {
        if (list_below(site.node, e->key)) {
            local = true;
            break;
        }
    }
    if (panels && !local) {
        EACH (e, writes) {
            if (list_below(site.node, e->key)) {
                local = true;
                break;
            }
        }
    }
    if (!(panels && site.node.length == 0) && !(update_site && old->list.options.follow_reader != nullptr)
        && !refresh_keys && !refresh_rows && !local && !enclosing_change_refreshes_rows(change)
        && !list_list_reads_any(&old->list, self->changed)) {
        // The selection reads the rows' retained facts through the hook.
        if (panels) {
            struct tabs_facts_ref_list rows = list_list_panel_facts(&old->list);
            windows_kept_window(cells_authored(self->program.program), site.node, rows);
        }
        struct sole_site_option kept_site = {};
        if (update_site)
            kept_site = (struct sole_site_option){true, site};
        out->first =
            (struct forest_pending){.kind = FOREST_PENDING_KEPT, .kept = {old->list.bytes, kept_site}};
        out->second = (struct core_tree_node_plan_value_list){};
        return true;
    }
    struct slice_u32_plan_value_map_map inside = slice_u32_plan_value_map_map_clone(self->writes);
    if (panels) {
        EACH (e, writes) {
            if (list_below(site.node, e->key))
                slice_u32_plan_value_map_map_put(&inside, e->key, u32_plan_value_map_clone(e->value));
        }
    }
    struct prepared_list pending = {};
    if (!list_list_prepare(&old->list, BOX(site), &self->program, p, scope, self->changed, inside, &pending,
                           error))
        return false;
    pending.enclosing_changed |= refresh_rows;
    struct realized realized = {};
    if (!forest_sites_realize(self, old, &pending, p, scope, inside,
                              forest_budget_remaining(self->landing.budget), &realized, error))
        return false;
    struct core_tree_node_plan_value_list preview = {};
    if (panels) {
        struct instances_instances_plan_value live = instances_instances_plan_value_default();
        EACH (child, realized.children) {
            struct core_tree_node_plan_value node = {};
            if (child->third.some) {
                node = core_tree_node_plan_value_clone(&child->third.value.node);
            } else {
                struct rendered_child rendered = {};
                if (!list_list_render(&pending.next, child->first, &self->program, p, scope, &old->live,
                                      inside, &live, MAX_STRING,
#if CORE_PLAN_LIST_SELECTION
                                      nullptr,
#endif
                                      &rendered, error))
                    return false;
                node = rendered.node;
            }
            PUSH(&preview, node);
        }
    }
    out->first = (struct forest_pending){.kind = FOREST_PENDING_EDIT, .edit = {pending, realized}};
    out->second = preview;
    return true;
}

// forest.rs:555-568
bool forest_sites_order_affected(const struct forest_sites *self, const struct core_turn *turn,
                                 struct u32_list_slot_id_pair_list *out, struct core_fault *error) {
    struct u32_list_slot_id_pair_list ports = {};
    EACH (x, self->wanted) {
        struct slot_id id = *x;
        if (slot_id_set_has(self->landing.retiring, id))
            continue;
        table_work_table_work_count(core_turn_table_work(turn), forest_count_port_schedule, nullptr);
        struct u32_list order = {};
        if (!core_turn_document_order(turn, id, &order, error))
            return false;
        PUSH(&ports, {order, id});
    }
    SORT(&ports, forest_port_order);
    *out = ports;
    return true;
}

// forest.rs:570-587
struct slice_u32_plan_value_map_map forest_sites_prepare_turn(struct forest_sites *self,
                                                              const struct table_work_table_work *work) {
    struct slice_u32_plan_value_map_map outer = {};
    EACH (e, self->writes) {
        if (!windows_write_owner(self->windows, e->key).some)
            slice_u32_plan_value_map_map_put(&outer, e->key, u32_plan_value_map_clone(e->value));
    }
    self->wanted = windows_affected(self->windows, self->changed, self->writes, work);
    EACH (x, self->wanted) {
        struct forest_window *window = windows_get(self->windows, *x);
        forest_budget_uncharge(&self->landing.budget, window->list.bytes);
        slot_id_set_add(&self->landing.released, *x);
    }
    return outer;
}

// forest.rs:589-593
void forest_sites_release(struct forest_sites *self, struct slot_id id, size_t bytes) {
    if (!self->landing.whole && slot_id_set_add(&self->landing.released, id))
        forest_budget_uncharge(&self->landing.budget, bytes);
}

// forest.rs:595-623
bool forest_sites_prepare_kept(const struct forest_sites *self, struct slot_id id,
                               const struct sole_site *site, const struct plan *p,
                               struct core_eval_scope *scope, struct slice_u32_plan_value_map_map writes,
                               size_t limit, struct forest_pending *out, struct trap *error) {
    struct forest_window *old = windows_get(self->windows, id);
    const struct sole_site *frames_site = site ? site : old->list.site;
    struct enclosing_list frames = frames_site->frames;
    struct size_set_option earlier = {};
    struct size_set *reads = scope->reads(scope->self);
    if (reads)
        earlier = (struct size_set_option){true, TAKE(reads)};
    struct forest_kept_prepare ctx = {self, old, site, p, writes, limit};
    struct forest_pending prepared = {};
    bool ok = template_within_forest_pending_trap_result(frames, scope, forest_kept_prepare_in, &ctx,
                                                         &prepared, error);
    reads = scope->reads(scope->self);
    if (reads && earlier.some)
        *reads = earlier.value;
    if (ok)
        *out = prepared;
    return ok;
}

// forest.rs:737-749
void forest_sites_preserve(struct forest_sites *self, struct ready prepared) {
    struct slice_forest_pending_pair_list entries = {};
    EACH (e, prepared.pending) {
        struct slice path;
        if (e->value.kind == FOREST_PENDING_NEW)
            path = e->value.new.first.list.site->node;
        else if (e->value.kind == FOREST_PENDING_EDIT)
            path = e->value.edit.first.next.site->node;
        else
            path = windows_get(self->windows, e->key)->list.site->node;
        PUSH(&entries, {path, e->value});
    }
    self->preserved =
        (struct slice_forest_pending_map_option){true, ordered_small_map_slice_forest_pending(entries)};
    forest_sites_begin(self);
}

// forest.rs:751-775
bool forest_sites_place(struct forest_sites *self, struct core_turn *turn, struct slot_id parent,
                        struct core_tree_node_plan_value_list nodes,
                        const struct instances_instances_plan_value *old,
                        struct instances_instances_plan_value *live,
                        const struct siblings_plan_value *siblings, struct core_fault *error) {
    if (forest_sites_placed(self, TEXT(""), parent))
        return true;
    return tree_reconcile_with(siblings, turn, parent, nodes, old, live, plan_value_text, links_held,
                               self->program.publish, self->program.publish_context, forest_place_owned, self,
                               error);
}

// forest.rs:777-786
bool forest_sites_stage(struct forest_sites self, bool whole, const struct plan *p, struct core_turn *turn,
                        struct core_eval_scope *scope, struct forest_changes *out,
                        struct rows_failure *error) {
    struct ready ready = {};
    if (!forest_sites_ready(&self, whole, p, turn, scope, nullptr, &ready, error))
        return false;
    return forest_sites_stage_ready(self, ready, turn, out, error);
}

// forest.rs:788-894
bool forest_sites_ready(struct forest_sites *self, bool whole, const struct plan *p,
                        const struct core_turn *turn, struct core_eval_scope *scope,
                        const struct region_change *change, struct ready *out, struct rows_failure *error) {
    const struct windows *windows = self->windows;
    struct slot_id_set retired = {};
    if (whole) {
        struct u64_forest_window_shared_pair_list mounted =
            directory_directory_forest_window_shared_iter(&windows->registry.mounted);
        EACH (entry, mounted) {
            struct slot_id id = forest_slot(entry->first);
            if (!slot_id_slice_map_has(self->landing.placed, id)
                && !slot_id_set_has(self->landing.retained, id))
                slot_id_set_add(&retired, id);
        }
    } else {
        EACH (id, self->landing.replaced) {
            if (core_turn_collection(turn, *id) == nullptr)
                slot_id_set_add(&retired, *id);
        }
    }
    struct forest_budget budget = self->landing.budget;
    if (!whole) {
        EACH (id, retired) {
            struct forest_pending previous = {};
            if (slot_id_forest_pending_map_remove(&self->landing.scheduled, *id, &previous))
                forest_budget_uncharge(&budget, forest_pending_bytes(&previous));
            if (!slot_id_set_has(self->landing.released, *id))
                forest_budget_uncharge(&budget, windows_get(windows, *id)->list.bytes);
        }
    }
    struct slot_id_forest_pending_map pending = TAKE(&self->landing.scheduled);
    struct slot_id_slice_map placed = TAKE(&self->landing.placed);
    EACH (entry, placed) {
        struct forest_pending found = {};
        if (!slice_forest_pending_map_remove(&self->landing.found, entry->value, &found)) {
            *error = forest_failure_fault((struct core_fault){.kind = CORE_FAULT_INVALID_PLAN});
            return false;
        }
        slot_id_forest_pending_map_put(&pending, entry->key, found);
    }
    if (whole && self->landing.found.count) {
        *error = forest_failure_fault((struct core_fault){.kind = CORE_FAULT_INVALID_PLAN});
        return false;
    }
    if (!whole) {
        EACH (id, retired)
            slot_id_set_add(&self->landing.retiring, *id);
        struct u32_list_slot_id_pair_list_option earlier = TAKE(&self->earlier);
        struct u32_list_slot_id_pair_list remaining = {};
        if (earlier.some) {
            remaining = earlier.value;
        } else {
            struct core_fault fault = {};
            if (!forest_sites_order_affected(self, turn, &remaining, &fault)) {
                *error = forest_failure_fault(fault);
                return false;
            }
        }
        EACH (entry, remaining) {
            struct slot_id id = entry->second;
            table_work_table_work_count(core_turn_table_work(turn), forest_count_port_schedule, nullptr);
            if (slot_id_set_has(retired, id) || slot_id_forest_pending_map_has(pending, id))
                continue;
            struct forest_pending kept = {};
            struct trap trap = {};
            if (!forest_sites_prepare_kept(self, id, nullptr, p, scope, self->writes,
                                           forest_budget_remaining(budget), &kept, &trap)) {
                *error = forest_failure_trap(trap);
                return false;
            }
            uint32_t region = windows_get(windows, id)->list.site->region;
            struct trap charge_trap = {};
            if (!forest_budget_charge(&budget, forest_pending_bytes(&kept), region, &charge_trap)) {
                *error = forest_failure_trap(charge_trap);
                return false;
            }
            slot_id_forest_pending_map_put(&pending, id, kept);
        }
    }
    struct any kept = self->kept;
    struct any patch = {};
    if (change && change->kind == REGION_CHANGE_WHOLE)
        kept = change->whole.rows.some ? change->whole.rows.value.second : (struct any){};
    else if (change && change->kind == REGION_CHANGE_ROWS)
        patch = change->rows;
    struct window_selection selection = {
        .program = self->program.program,
        .plan = p,
        .windows = windows,
        .kept = kept,
        .patch = patch,
        .outer = self->landing.panels.some ? &self->landing.panels.value : nullptr,
    };
    struct size_set_option selection_cells = {};
    struct slice_u32_plan_value_map_map openings = {};
    if (!whole || change != nullptr) {
        bool read = false;
        EACH (cell, windows->selection_cells) {
            if (size_set_has(self->changed, *cell)) {
                read = true;
                break;
            }
        }
        read = read && windows_waits(windows);
        bool force = whole || change != nullptr || retired.count > 0 || read;
        if (!forest_sites_open_window_panels(self, p, turn, scope, selection, force, &budget, &pending,
                                             &selection_cells, &openings, error))
            return false;
    }
    *out = (struct ready){.budget = budget,
                          .pending = pending,
                          .retired = retired,
                          .openings = openings,
                          .selection_cells = selection_cells};
    return true;
}
