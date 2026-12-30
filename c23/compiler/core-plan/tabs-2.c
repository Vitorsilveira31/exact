// engine/core-plan/src/tabs.rs
#include "core-plan.h"

// Arguments of a render through the panel gate, for the collection of the facts it leaves.
struct tabs_render_call {
    struct forest *forest;
    const struct plan *p;
    struct core_eval_scope *scope;
    const struct instances_instances_plan_value *previous;
    struct slice_u32_plan_value_map_map now;
    struct tabs_waiting *gate;
    struct sole *hook;
};

// One render of the region through the hook: a kept window renders through the hook, the rest
// through the gate.
static bool tabs_render_pass(void *context,
                             struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out,
                             struct trap *error) {
    struct tabs_render_call *c = context;
    struct u32_option region = forest_rows_region(c->forest);
    if (c->hook && region.some && c->hook->keeps_window(c->hook->self, region.value)) {
        struct sole_site site = sole_site_root(region.value);
        struct instances_instances_plan_value live = instances_instances_plan_value_default();
        struct core_tree_node_plan_value_list_size_pair kept = {};
        TRY(c->hook->render(c->hook->self, c->forest, site, c->p, c->scope, c->now, &live, &kept, error));
        out->first = kept.first;
        out->second = live;
        return true;
    }
    return gated_render_tabs_waiting(c->forest, c->p, c->scope, c->previous, c->now, c->gate, c->hook, out,
                                     error);
}

// tabs.rs:467-552
bool tabs_render(struct any program, const struct plan *p, struct core_eval_scope *scope,
                 const struct instances_instances_plan_value *previous,
                 struct slice_u32_plan_value_map_map writes, struct sole *hook,
                 struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out,
                 struct trap *error) {
    struct forest *forest = nullptr;
    TRY(tabs_forest(program, &forest, error));
    if (program.kind != ANY_TABBED)
        return forest_render(forest, p, scope, previous, writes, hook, out, error);
    struct tabbed *tabbed = program.at;
    struct slice_set asked = {}, seen = {};
    for (;;) {
        if (hook)
            hook->begin(hook->self);
        struct slice_u32_plan_value_map_map now = tabs_asking(writes, asked);
        struct tabs_waiting gate = {.tabbed = tabbed};
        struct core_tree_node_plan_value_list_instances_instances_plan_value_pair rows = {};
        if (tabbed->root
            && !(instances_instances_plan_value_made(previous, TEXT(""))
                 || slice_u32_plan_value_map_map_has(now, TEXT("")))) {
            PUSH(&gate.sites, TEXT(""));
            rows.second = instances_instances_plan_value_default();
        } else {
            if (hook) {
                struct tabs_render_call call = {forest, p, scope, previous, now, &gate, hook};
                struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_slice_slice_tabs_facts_triple_list_pair
                    ran =
                        tabs_collecting_core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result(
                            tabbed, tabs_render_pass, &call);
                for (uint32_t i = 0; i < ran.second.count; i++)
                    for (uint32_t k = 0; k < ran.second.at[i].third.waiting.count; k++)
                        PUSH(&gate.sites, ran.second.at[i].third.waiting.at[k]);
                if (!ran.first.ok) {
                    *error = ran.first.error;
                    return false;
                }
                rows = ran.first.value;
            } else {
                TRY(gated_render_tabs_waiting(forest, p, scope, previous, now, &gate, hook, &rows, error));
            }
            if (tabbed->root)
                instances_instances_plan_value_make(&rows.second, TEXT(""));
        }
        bool keep = hook && hook->collects_panel_facts(hook->self);
        if (!gate.sites.count && !keep) {
            *out = rows;
            return true;
        }
        struct siblings_plan_value_mut_size_set_mut_pair_option siblings = scope->siblings(scope->self);
        if (siblings.some && siblings_plan_value_require_complete(siblings.value.first))
            continue;
        EACH (site, gate.sites)
            slice_set_add(&seen, *site);
        struct tabs_facts facts = tabs_facts_of(rows.first, tabbed, gate.sites, (struct slice_list){});
        size_t before = asked.count;
        if (facts.waiting.count && (!hook || hook->selects_panels(hook->self))) {
            struct tabs_blocks blocks = {};
            PUSH(&blocks.top, &facts);
            if (hook)
                blocks.windows =
                    (struct window_facts_option){true, {.kind = WINDOW_FACTS_HOOK, .hook = hook}};
            struct tabs_tree_size_set_pair tree = {};
            TRY(tabbed_tree(tabbed, p, scope, &blocks, (struct slice_set){}, &tree, error));
            struct slice_list open = tabs_tree_to_open(&tree.first);
            EACH (site, open)
                slice_set_add(&asked, *site);
        }
        if (asked.count == before || asked.count > seen.count) {
            if (hook && keep)
                hook->panel_facts(hook->self, (struct any){BOX(facts), ANY_TABS_FACTS});
            *out = rows;
            return true;
        }
    }
}

// tabs.rs:556-593
bool tabs_occurrence(struct any program, const struct template_occurrence *input,
                     struct core_eval_scope *scope, struct instances_instances_plan_value *live,
                     struct sole *hook, struct rendered *out, struct trap *error) {
    struct forest *forest = nullptr;
    TRY(tabs_forest(program, &forest, error));
    if (program.kind != ANY_TABBED)
        return forest_occurrence(forest, input, scope, live, hook, out, error);
    struct tabbed *tabbed = program.at;
    struct slice_list holes = {}, waiting = {};
    struct tabs_waiting gate = {.tabbed = tabbed, .nested = {true, {&holes, &waiting}}};
    struct rendered r = {};
    TRY(gated_occurrence_tabs_waiting(forest, input, scope, live, &gate, hook, &r, error));
    bool row = hook && hook->collects_panel_facts(hook->self);
    if (row || tabbed->seen.some) {
        struct slice_list sites = gate.sites;
        EACH (site, waiting)
            PUSH(&sites, *site);
        struct tabs_facts facts = tabs_facts_of(r.nodes, tabbed, sites, holes);
        if (tabbed->seen.some) {
            struct slice_slice_tabs_facts_triple entry = {input->at.second, input->keyed->identity,
                                                          row ? tabs_facts_clone(&facts) : facts};
            PUSH(&tabbed->seen.value, entry);
        }
        if (row)
            hook->panel_facts(hook->self, (struct any){BOX(facts), ANY_TABS_FACTS});
    }
    *out = r;
    return true;
}

// tabs.rs:621-626
struct bool_rows_failure_result_slice_slice_tabs_facts_triple_list_pair
tabs_collecting_bool_rows_failure_result(struct tabbed *tabbed,
                                         bool (*render)(void *context, bool *out, struct rows_failure *error),
                                         void *context) {
    tabbed->seen = (struct slice_slice_tabs_facts_triple_list_option){true, {}};
    struct bool_rows_failure_result result = {};
    result.ok = render(context, &result.value, &result.error);
    struct slice_slice_tabs_facts_triple_list seen = tabbed->seen.value;
    tabbed->seen = (struct slice_slice_tabs_facts_triple_list_option){};
    return (struct bool_rows_failure_result_slice_slice_tabs_facts_triple_list_pair){result, seen};
}

// tabs.rs:621-626
struct core_tree_node_plan_value_list_any_box_pair_trap_result_slice_slice_tabs_facts_triple_list_pair
tabs_collecting_core_tree_node_plan_value_list_any_box_pair_trap_result(
    struct tabbed *tabbed,
    bool (*render)(void *context, struct core_tree_node_plan_value_list_any_box_pair *out,
                   struct trap *error),
    void *context) {
    tabbed->seen = (struct slice_slice_tabs_facts_triple_list_option){true, {}};
    struct core_tree_node_plan_value_list_any_box_pair_trap_result result = {};
    result.ok = render(context, &result.value, &result.error);
    struct slice_slice_tabs_facts_triple_list seen = tabbed->seen.value;
    tabbed->seen = (struct slice_slice_tabs_facts_triple_list_option){};
    return (struct
            core_tree_node_plan_value_list_any_box_pair_trap_result_slice_slice_tabs_facts_triple_list_pair){
        result, seen};
}

// tabs.rs:621-626
struct rows_patch_option_rows_failure_result_slice_slice_tabs_facts_triple_list_pair
tabs_collecting_rows_patch_option_rows_failure_result(
    struct tabbed *tabbed,
    bool (*render)(void *context, struct rows_patch_option *out, struct rows_failure *error), void *context) {
    tabbed->seen = (struct slice_slice_tabs_facts_triple_list_option){true, {}};
    struct rows_patch_option_rows_failure_result result = {};
    result.ok = render(context, &result.value, &result.error);
    struct slice_slice_tabs_facts_triple_list seen = tabbed->seen.value;
    tabbed->seen = (struct slice_slice_tabs_facts_triple_list_option){};
    return (struct rows_patch_option_rows_failure_result_slice_slice_tabs_facts_triple_list_pair){result,
                                                                                                  seen};
}

// tabs.rs:633-635
bool tabs_facts_informs_selection(const struct tabs_facts *self) {
    return self->nodes.count != 0;
}

// tabs.rs:638-640
bool tabs_facts_waits(const struct tabs_facts *self) {
    return self->waiting.count != 0;
}

// tabs.rs:643-647
bool tabs_collecting_rows(struct any program) {
    return program.kind == ANY_TABBED && ((struct tabbed *)program.at)->seen.some;
}

// tabs.rs:649-651
struct window_link_option tabs_window_link(struct any program) {
    if (program.kind != ANY_TABBED)
        return (struct window_link_option){};
    return ((struct tabbed *)program.at)->window_link;
}

// tabs.rs:653-656
struct slice_tabs_facts_pair_list tabs_addressed(struct slice_slice_tabs_facts_triple_list seen) {
    struct slice_tabs_facts_pair_list out = {};
    EACH (item, seen) {
        PUSH(&out, {template_address(item->first, item->second), item->third});
    }
    return out;
}

// The facts of the occurrences a render saw, by their addresses.
static struct slice_tabs_facts_map addressed_map(struct slice_slice_tabs_facts_triple_list seen) {
    struct slice_tabs_facts_map out = {};
    struct slice_tabs_facts_pair_list pairs = tabs_addressed(seen);
    EACH (pair, pairs)
        slice_tabs_facts_map_put(&out, pair->first, pair->second);
    return out;
}

// tabs.rs:670-672
bool tab_rows_waits(const struct tab_rows *self) {
    EACH (entry, self->facts) {
        if (entry->value.waiting.count)
            return true;
    }
    return false;
}

// The occurrence `id` of `rows`, then the occurrences kept inside it, in document order.
static void tab_rows_visit(struct tabs_blocks *blocks, struct slice_tabs_facts_map fresh,
                           const struct tab_rows *self, const struct core_plan_rows_rows *rows,
                           const struct rows_patch *patch, struct slice id, struct slice_option parent) {
    struct slice address = core_plan_rows_rows_address(rows, id);
    struct tabs_facts *facts = slice_tabs_facts_map_get(fresh, address);
    if (!facts)
        facts = slice_tabs_facts_map_get(self->facts, address);
    if (!facts)
        return;
    PUSH(&blocks->order, address);
    if (parent.some) {
        bool created = false;
        struct tabs_facts_ref_list *holes =
            slice_tabs_facts_ref_list_map_entry(&blocks->below, parent.value, &created);
        PUSH(holes, facts);
    } else {
        PUSH(&blocks->top, facts);
    }
    EACH (node, facts->nodes) {
        struct slice_option hole = tabs_fact_keyed(node);
        if (!hole.some)
            continue;
        struct core_plan_rows_rows_ref_rows_patch_ref_pair_option kept =
            core_plan_rows_rows_kept_under(rows, patch, id, hole.value);
        if (!kept.some)
            continue;
        const struct core_plan_rows_rows *inner = kept.value.first;
        const struct rows_patch *edit = kept.value.second;
        struct slice_list children = core_plan_rows_rows_identities(inner, edit);
        EACH (child, children)
            tab_rows_visit(blocks, fresh, self, inner, edit, *child, hole);
    }
}

// tabs.rs:676-710
struct tabs_blocks tab_rows_blocks(const struct tab_rows *self, struct slice_tabs_facts_map fresh,
                                   struct any patch) {
    struct tabs_blocks blocks = {};
    if (self->rows.kind != ANY_CORE_PLAN_ROWS_ROWS)
        return blocks;
    const struct core_plan_rows_rows *rows = self->rows.at;
    const struct rows_patch *edit = patch.kind == ANY_ROWS_PATCH ? patch.at : nullptr;
    struct slice_list roots = core_plan_rows_rows_identities(rows, edit);
    EACH (root, roots)
        tab_rows_visit(&blocks, fresh, self, rows, edit, *root, (struct slice_option){});
    return blocks;
}

// tabs.rs:713-735
void tab_rows_install(struct tab_rows *self, struct any patch, struct instances_instances_plan_value *live,
                      struct siblings_subscriptions_plan_value *reads) {
    struct tab_patch done = *(struct tab_patch *)patch.at;
    ROWS_FNS.install(self->rows, done.rows, live, reads);
    if (done.replacement_facts.some) {
        self->facts = done.replacement_facts.value;
    } else {
        EACH (retired, done.retired_facts) {
            slice_tabs_facts_map_remove(&self->facts, *retired, nullptr);
        }
        EACH (entry, done.facts) {
            *slice_tabs_facts_map_get(self->facts, entry->key) = entry->value;
        }
    }
    self->order = done.order;
    if (done.cells.some)
        self->cells = done.cells.value;
}

// The placement a window hook lends, as the `Sole` it extends: the same methods over the same self.
static struct sole placement_as_sole(const struct core_plan_rows_placement *placement) {
    return (struct sole){
        .self = placement->self,
        .keeps = placement->keeps,
        .beside = placement->beside,
        .roots = placement->roots,
        .tracks_owned = placement->tracks_owned,
        .row_style = placement->row_style,
        .entered_fill = placement->entered_fill,
        .keeps_window = placement->keeps_window,
        .begin = placement->begin,
        .charge_outer = placement->charge_outer,
        .release_outer = placement->release_outer,
        .outer_bytes = placement->outer_bytes,
        .retain = placement->retain,
        .panel_facts = placement->panel_facts,
        .collects_panel_facts = placement->collects_panel_facts,
        .window_facts = placement->window_facts,
        .selects_panels = placement->selects_panels,
        .render = placement->render,
    };
}

// tabs.rs:744-798
bool tabs_whole(const struct rows_program *program, const struct plan *p, uint32_t region,
                struct core_eval_scope *scope, const struct instances_instances_plan_value *previous,
                struct slice_u32_plan_value_map_map writes, struct instances_instances_plan_value *live,
                struct core_tree_node_plan_value_list_any_pair *out, struct trap *error) {
    struct any authored = cells_authored(program->program);
    if (authored.kind != ANY_TABBED)
        return ROWS_FNS.whole(program, p, region, scope, previous, writes, live, out, error);
    struct tabbed *tabbed = authored.at;
    struct slice_set seen = {}, asked = {};
    size_t passes = 0;
    for (;;) {
        if (program->hook) {
            struct core_plan_rows_placement *begun = program->hook->borrow(program->hook->self);
            begun->begin(begun->self);
        }
        passes++;
        struct instances_instances_plan_value made = {};
        struct slice_u32_plan_value_map_map now = tabs_asking(writes, asked);
        tabbed->seen = (struct slice_slice_tabs_facts_triple_list_option){true, {}};
        struct core_tree_node_plan_value_list_any_pair whole = {};
        struct trap trap = {};
        bool ok = ROWS_FNS.whole(program, p, region, scope, previous, now, &made, &whole, &trap);
        struct slice_slice_tabs_facts_triple_list rendered = tabbed->seen.value;
        tabbed->seen = (struct slice_slice_tabs_facts_triple_list_option){};
        if (!ok) {
            *error = trap;
            return false;
        }
        struct tab_rows kept = {
            .rows = whole.second,
            .facts = addressed_map(rendered),
            .passes = passes,
        };
        struct tabs_blocks blocks = tab_rows_blocks(&kept, (struct slice_tabs_facts_map){}, (struct any){});
        struct core_plan_rows_placement *hook =
            program->hook ? program->hook->borrow(program->hook->self) : nullptr;
        struct sole hook_sole = hook ? placement_as_sole(hook) : (struct sole){};
        if (hook)
            blocks.windows =
                (struct window_facts_option){true, {.kind = WINDOW_FACTS_HOOK, .hook = &hook_sole}};
        struct slice_list waiting = tabs_blocks_waiting(&blocks);
        EACH (w, waiting)
            slice_set_add(&seen, *w);
        struct size_set cells = {};
        size_t before = asked.count;
        bool selects = !hook || hook->selects_panels(hook->self);
        if (selects && waiting.count) {
            struct tabs_tree_size_set_pair tree = {};
            if (!tabbed_tree(tabbed, p, scope, &blocks, (struct slice_set){}, &tree, error))
                return false;
            cells = tree.second;
            struct slice_list open = tabs_tree_to_open(&tree.first);
            EACH (site, open)
                slice_set_add(&asked, *site);
        }
        if (asked.count == before || asked.count > seen.count) {
            *live = made;
            kept.order = blocks.order;
            kept.cells = cells;
            out->first = whole.first;
            out->second = (struct any){BOX(kept), ANY_TAB_ROWS};
            return true;
        }
    }
}

// The rows' render of one turn, for the collection of the facts it leaves.
struct tabs_turn_call {
    const struct core_plan_rows_rows *rows;
    const struct rows_program *program;
    const struct plan *p;
    struct core_turn *turn;
    struct slot_id parent;
    struct core_eval_scope *scope;
    struct size_set changed;
    const struct instances_instances_plan_value *previous;
    struct slice_u32_plan_value_map_map writes;
};

// The rows' remake of the panels at `sites`, for the collection of the facts it leaves.
struct tabs_remake_call {
    const struct core_plan_rows_rows *rows;
    struct rows_patch *patch;
    const struct rows_program *program;
    const struct plan *p;
    struct core_turn *turn;
    struct slot_id parent;
    struct core_eval_scope *scope;
    const struct instances_instances_plan_value *previous;
    struct slice_u32_plan_value_map_map writes;
    struct slice_list sites;
};

static bool tabs_turn_rows(void *context, struct rows_patch_option *out, struct rows_failure *error) {
    struct tabs_turn_call *c = context;
    return core_plan_rows_rows_turn(c->rows, c->program, c->p, c->turn, c->parent, c->scope, c->changed,
                                    c->previous, c->writes, out, error);
}

static bool tabs_remake_rows(void *context, bool *out, struct rows_failure *error) {
    struct tabs_remake_call *c = context;
    return core_plan_rows_rows_remake_at(c->rows, c->patch, c->program, c->p, c->turn, c->parent, c->scope,
                                         c->previous, c->writes, c->sites, out, error);
}

static void tabs_add_bindings_run(void *context, struct table_counters *counters) {
    counters->bindings_run += *(const uint64_t *)context;
}

// tabs.rs:805-902
bool tabs_turn(struct any kept, const struct rows_program *program, const struct plan *p,
               struct core_turn *turn, struct slot_id parent, struct core_eval_scope *scope,
               struct size_set changed, const struct instances_instances_plan_value *previous,
               struct slice_u32_plan_value_map_map writes, struct any *out, struct rows_failure *error) {
    struct any authored = cells_authored(program->program);
    if (kept.kind != ANY_TAB_ROWS || authored.kind != ANY_TABBED)
        return ROWS_FNS.turn(kept, program, p, turn, parent, scope, changed, previous, writes, out, error);
    struct tab_rows *tab = kept.at;
    struct tabbed *tabbed = authored.at;
    struct tabs_turn_call call = {tab->rows.at, program, p, turn, parent, scope, changed, previous, writes};
    struct rows_patch_option_rows_failure_result_slice_slice_tabs_facts_triple_list_pair ran =
        tabs_collecting_rows_patch_option_rows_failure_result(tabbed, tabs_turn_rows, &call);
    if (!ran.first.ok) {
        *error = ran.first.error;
        return false;
    }
    if (!ran.first.value.some) {
        *out = (struct any){};
        return true;
    }
    struct rows_patch patch = ran.first.value.value;
    struct slice_tabs_facts_map fresh = addressed_map(ran.second);
    struct tabs_blocks now = tab_rows_blocks(tab, fresh, (struct any){&patch, ANY_ROWS_PATCH});
    bool waits = tabs_blocks_waiting(&now).count > 0;
    struct slice_list order = now.order;
    bool moved = !slice_list_equal(order, tab->order);
    bool rendered = false;
    EACH (entry, fresh) {
        struct tabs_facts *old = slice_tabs_facts_map_get(tab->facts, entry->key);
        if (!old || !tabs_facts_equal(old, &entry->value)) {
            rendered = true;
            break;
        }
    }
    bool read = false;
    EACH (c, changed) {
        if (size_set_has(tab->cells, *c)) {
            read = true;
            break;
        }
    }
    struct size_set_option cells = {};
    bool windowed = tabbed->window_link.some && program->hook;
    if (waits && (moved || rendered || read) && !windowed) {
        // The selection runs the bindings it reads outside the regions.
        uint64_t runs = 0;
        for (uint32_t m = 0; m < tabbed->mounted.count; m++)
            runs += tabbed->mounted.at[m].reads.count;
        struct slice_set asked = {};
        struct slice_u32_plan_value_map_map local = slice_u32_plan_value_map_map_clone(writes);
        for (;;) {
            now = tab_rows_blocks(tab, fresh, (struct any){&patch, ANY_ROWS_PATCH});
            struct tabs_tree_size_set_pair tree = {};
            struct trap trap = {};
            if (!tabbed_tree(tabbed, p, scope, &now, (struct slice_set){}, &tree, &trap)) {
                *error = (struct rows_failure){.kind = ROWS_FAILURE_TRAP, .trap = trap};
                return false;
            }
            table_work_table_work_count(core_turn_table_work(turn), tabs_add_bindings_run, &runs);
            cells = (struct size_set_option){true, tree.second};
            struct slice_list to_open = tabs_tree_to_open(&tree.first);
            struct slice_list open = {};
            EACH (site, to_open) {
                if (!slice_set_has(asked, *site))
                    PUSH(&open, *site);
            }
            if (!open.count)
                break;
            EACH (site, open)
                slice_u32_plan_value_map_map_put(&local, *site, (struct u32_plan_value_map){});
            struct tabs_remake_call remake = {tab->rows.at, &patch, program,  p,     turn,
                                              parent,       scope,  previous, local, open};
            struct bool_rows_failure_result_slice_slice_tabs_facts_triple_list_pair made =
                tabs_collecting_bool_rows_failure_result(tabbed, tabs_remake_rows, &remake);
            if (!made.first.ok) {
                *error = made.first.error;
                return false;
            }
            if (!made.first.value) {
                *out = (struct any){};
                return true;
            }
            EACH (site, open)
                slice_set_add(&asked, *site);
            struct slice_tabs_facts_map more = addressed_map(made.second);
            EACH (entry, more)
                slice_tabs_facts_map_put(&fresh, entry->key, entry->value);
        }
    }
    core_plan_rows_rows_prepare_install(tab->rows.at, &patch, previous, true);
    struct slice_tabs_facts_map kept_fresh = {};
    EACH (entry, fresh) {
        if (slice_list_has(order, entry->key))
            slice_tabs_facts_map_put(&kept_fresh, entry->key, entry->value);
    }
    fresh = kept_fresh;
    struct slice_list retired = {};
    EACH (entry, tab->facts) {
        if (!slice_list_has(order, entry->key))
            PUSH(&retired, entry->key);
    }
    struct slice_tabs_facts_map_option replacement = {};
    bool added = false;
    EACH (entry, fresh) {
        if (!slice_tabs_facts_map_has(tab->facts, entry->key)) {
            added = true;
            break;
        }
    }
    if (added) {
        struct slice_tabs_facts_map next = slice_tabs_facts_map_clone(tab->facts);
        EACH (address, retired)
            slice_tabs_facts_map_remove(&next, *address, nullptr);
        EACH (entry, fresh)
            slice_tabs_facts_map_put(&next, entry->key, entry->value);
        replacement = (struct slice_tabs_facts_map_option){true, next};
        fresh = (struct slice_tabs_facts_map){};
    }
    struct tab_patch done = {
        .rows = (struct any){BOX(patch), ANY_ROWS_PATCH},
        .facts = fresh,
        .retired_facts = retired,
        .replacement_facts = replacement,
        .order = order,
        .cells = cells,
    };
    *out = (struct any){BOX(done), ANY_TAB_PATCH};
    return true;
}
