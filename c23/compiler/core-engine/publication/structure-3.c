// engine/core-engine/src/publication/structure.rs
#include "../core-engine.h"

#if EXACT_NATIVE
static bool publication_sites_stage_native_host(struct publication_sites *self,
                                                const struct core_plan_paint_reader *core, uint32_t node,
                                                const struct host_row *host,
                                                struct u32_list_option nav_children,
                                                struct structure_built *built, struct slice *error);

// structure.rs:1048-1072
static bool publication_sites_stage_native_host(struct publication_sites *self,
                                                const struct core_plan_paint_reader *core, uint32_t node,
                                                const struct host_row *host,
                                                struct u32_list_option nav_children,
                                                struct structure_built *built, struct slice *error) {
    if (self->navigation) {
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(self, core_plan_paint_reader_deref(core), host->row.id);
        if (!site.some) {
            *error = TEXT("missing mounted site");
            return false;
        }
        struct nav_update update = {};
        if (!core_engine_navigation_navigation_extract(node, &host->row, site.value.second, self->plan,
                                                       nav_children, &update, error))
            return false;
        PUSH(&built->nav_updates, ((struct u32_nav_update_pair){node, update}));
    }
    if (self->dialogs) {
        struct dialog_entry entry = {};
        if (!publication_sites_dialog_entry(self, core, host, &entry, error))
            return false;
        PUSH(&built->dialog_updates, ((struct u32_dialog_entry_pair){node, entry}));
    }
    return true;
}
#endif

static bool structure_created_has(struct slot_id_list created, struct slot_id id) {
    uint32_t low = 0, high = created.count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        int order = slot_id_compare(created.at[middle], id);
        if (order == 0)
            return true;
        if (order < 0)
            low = middle + 1;
        else
            high = middle;
    }
    return false;
}

static void structure_count_projected(void *context, struct table_counters *c) {
    (void)context;
    c->sites_projected += 1;
}

// The counters of a rebuilt node: one projected row and one compared entry.
static void structure_count_rebuilt(void *context, struct table_counters *c) {
    (void)context;
    c->sites_projected += 1;
    c->entries_compared += 1;
}

static void structure_count_bytes(void *context, struct table_counters *c) {
    c->bytes_copied += *(uint64_t *)context;
}

static void structure_count_compared(void *context, struct table_counters *c) {
    c->entries_compared += *(uint64_t *)context;
}

// The created subtree under `id`, numbered `n`, in preorder: the indices of its items
// in `built.fresh`, or `None` where it holds a node the delta did not create.
// structure.rs:1077-1149
bool publication_sites_created(struct publication_sites *self, const struct core_plan_paint_reader *core,
                               const struct node_numbers *numbers, struct staged_numbers *staged,
                               struct slot_id_list created, struct slot_id id, uint32_t n,
                               struct slot_id_u32_pair_list *pending, struct slot_id_list *ids,
                               struct structure_built *built, struct size_range_option *out,
                               struct slice *error) {
    struct reader_projection reader = core_session_reader(core_plan_paint_reader_deref(core));
    size_t start = built->fresh.count;
    pending->count = 0;
    PUSH(pending, ((struct slot_id_u32_pair){id, n}));
    while (pending->count) {
        struct slot_id_u32_pair current = *POP(pending);
        struct slot_id cur = current.first;
        uint32_t node = current.second;
        if (!structure_created_has(created, cur)) {
            *out = (struct size_range_option){};
            return true;
        }
        struct text_node_option row = reader_projection_get(&reader, cur);
        if (!row.some) {
            *error = TEXT("a created node is not mounted");
            return false;
        }
        struct child_order order = reader_projection_child_order(&reader, cur);
        struct u32_list children = {};
        if (child_order_len(&order) != 0) {
            ids->count = 0;
            for (uint32_t i = 0; i < child_order_len(&order); i++) {
                struct slot_id_option child = child_order_get(&order, i);
                if (child.some)
                    PUSH(ids, child.value);
            }
            if (!structure_stage_children(numbers, &reader, staged, *ids, &children, error))
                return false;
            for (uint32_t i = ids->count; i-- > 0;)
                PUSH(pending, ((struct slot_id_u32_pair){ids->at[i], children.at[i]}));
        }
        if (helpers_has_back_action(&row.value))
            PUSH(&built->backs, ((struct u32_bool_pair){node, true}));
        struct u64_option key = structure_key_of(&row.value);
        if (key.some) {
            struct u32_option outlet_number = {};
            if (!structure_outlet(&reader, numbers, staged, &row.value, &outlet_number, error))
                return false;
            if (outlet_number.some)
                u32_u64_u32_pair_option_map_put(
                    &built->keyed, node,
                    (struct u64_u32_pair_option){true, {key.value, outlet_number.value}});
        }
        struct host_row host = {
            .node = node,
            .generation = row.value.mount_generation,
            .children = children,
            .row = row.value,
        };
#if EXACT_NATIVE
        if (!publication_sites_stage_native_host(self, core, node, &host,
                                                 (struct u32_list_option){true, children}, built, error))
            return false;
#endif
        if (!built->fresh_rows)
            built->fresh_rows = NEW(struct scene_sides);
        struct scene_sides *sides = built->fresh_rows;
#if EXACT_NATIVE
        built->list_changed |= self->reorder && publication_sites_starts_reorder(self, &host.row);
        if (self->snap)
            publication_sites_snap_row(self, core, &reader, &host.row, sides);
#endif
        struct scene_item item = {};
        if (!publication_sites_row(self, core, host, sides, &item, error))
            return false;
        table_work_table_work_count(core_session_table_work(core_plan_paint_reader_deref(core)),
                                    structure_count_projected, nullptr);
        PUSH(&built->fresh, ((struct structure_fresh){cur, item}));
    }
    *out = (struct size_range_option){true, {start, built->fresh.count}};
    return true;
}

#if EXACT_NATIVE
// One held node's record rebuilt, with its new child list where its children changed:
// published when it differs, with its children, and each side row that differs.
// structure.rs:1154-1217
bool publication_sites_rebuild(struct publication_sites *self, const struct core_plan_paint_reader *core,
                               const struct node_numbers *numbers, const struct helpers_projection *last,
                               size_t i, uint32_t node, struct text_node row, struct u32_list_option children,
                               struct scene_sides *fresh, struct structure_built *built,
                               struct slice *error) {
    const struct scene_item *held = &last->tables.items.at[i];
    // The record reads only whether the node has children.
    struct u32_list read = {};
    struct u32_list source = children.some ? children.value : held->children;
    if (source.count)
        PUSH(&read, source.at[0]);
    struct host_row host = {};
    struct core_fault host_error = {};
    if (!host_row_update(node, row, read, &host, &host_error)) {
        *error = helpers_fault(host_error);
        return false;
    }
    if (!publication_sites_stage_native_host(self, core, node, &host, children, built, error))
        return false;
    bool reordered = children.some;
    built->list_changed |=
        self->reorder && publication_sites_reads_reorder(self, core, numbers, last, &host.row, reordered);
    publication_sites_keep_reorder(self, node, &last->tables.sides, fresh);
    if (self->snap) {
        struct reader_projection reader = core_session_reader(core_plan_paint_reader_deref(core));
        publication_sites_snap_row(self, core, &reader, &host.row, fresh);
    }
    struct scene_item item = {};
    if (!publication_sites_row(self, core, host, fresh, &item, error))
        return false;
    struct scene_node record = item.node;
    publication_sites_keep_paint_order(self, node, &last->tables.sides, fresh);
    table_work_table_work_count(core_session_table_work(core_plan_paint_reader_deref(core)),
                                structure_count_rebuilt, nullptr);
    bool moved = children.some && !u32_list_equal(children.value, held->children);
    if (!scene_node_equal(&record, &held->node) || moved) {
        struct u32_list listed =
            children.some ? u32_list_clone(children.value) : u32_list_clone(held->children);
        uint64_t bytes = 4 * (uint64_t)listed.count;
        table_work_table_work_count(core_session_table_work(core_plan_paint_reader_deref(core)),
                                    structure_count_bytes, &bytes);
        PUSH(&built->items, ((struct size_scene_item_pair){i, {.node = record, .children = listed}}));
    }
    uint64_t compared = scene_sides_diff_node(&last->tables.sides, node, self->stacking, fresh, true,
                                              &built->rows, &built->rebuilt_removals);
    table_work_table_work_count(core_session_table_work(core_plan_paint_reader_deref(core)),
                                structure_count_compared, &compared);
    PUSH(&built->rebuilt, ((struct size_u32_scene_node_u32_list_option_tuple){i, node, record, children}));
    return true;
}
#else
// One held node's record rebuilt, with its new child list where its children changed:
// published when it differs, with its children, and each side row that differs.
// structure.rs:1154-1217
bool publication_sites_rebuild(struct publication_sites *self, const struct core_plan_paint_reader *core,
                               const struct helpers_projection *last, size_t i, uint32_t node,
                               struct text_node row, struct u32_list_option children,
                               struct scene_sides *fresh, struct structure_built *built,
                               struct slice *error) {
    const struct scene_item *held = &last->tables.items.at[i];
    // The record reads only whether the node has children.
    struct u32_list read = {};
    struct u32_list source = children.some ? children.value : held->children;
    if (source.count)
        PUSH(&read, source.at[0]);
    struct host_row host = {};
    struct core_fault host_error = {};
    if (!host_row_update(node, row, read, &host, &host_error)) {
        *error = helpers_fault(host_error);
        return false;
    }
    struct scene_item item = {};
    if (!publication_sites_row(self, core, host, fresh, &item, error))
        return false;
    struct scene_node record = item.node;
    publication_sites_keep_paint_order(self, node, &last->tables.sides, fresh);
    table_work_table_work_count(core_session_table_work(core_plan_paint_reader_deref(core)),
                                structure_count_rebuilt, nullptr);
    bool moved = children.some && !u32_list_equal(children.value, held->children);
    if (!scene_node_equal(&record, &held->node) || moved) {
        struct u32_list listed =
            children.some ? u32_list_clone(children.value) : u32_list_clone(held->children);
        uint64_t bytes = 4 * (uint64_t)listed.count;
        table_work_table_work_count(core_session_table_work(core_plan_paint_reader_deref(core)),
                                    structure_count_bytes, &bytes);
        PUSH(&built->items, ((struct size_scene_item_pair){i, {.node = record, .children = listed}}));
    }
    uint64_t compared = scene_sides_diff_node(&last->tables.sides, node, self->stacking, fresh, true,
                                              &built->rows, &built->rebuilt_removals);
    table_work_table_work_count(core_session_table_work(core_plan_paint_reader_deref(core)),
                                structure_count_compared, &compared);
    PUSH(&built->rebuilt, ((struct size_u32_scene_node_u32_list_option_tuple){i, node, record, children}));
    return true;
}
#endif

// The sorted fresh places of the nodes that a navigation entry may name, by node number.
struct structure_fresh_place {
    struct size_size_size_triple place;
    struct slot_id id;
};
MAP(structure_fresh_places, uint32_t, struct structure_fresh_place, u32_order);
MAP(structure_changed_keys, uint64_t, struct u32_u32_pair_list, u64_order);

struct structure_entries_places {
    struct structure_fresh_places fresh;
    const struct node_numbers *numbers;
    const struct helpers_projection *last;
    const struct structure_built *built;
};

// The candidates of one visit: the earliest place among those that match it.
struct structure_entries_pass {
    struct structure_entries_places *places;
    const struct reader_projection *reader;
    struct u64_scene_entry_slice_pair_map declared;
    struct scene_entry_slice_pair *row;
    uint64_t lookup_key;
    bool some;
    struct size_size_size_triple place;
    uint32_t node;
    uint32_t outlet;
    size_t inspected;
};

struct structure_fresh_runs_context {
    const struct publication_sites *self;
    const struct structure_built *built;
    struct structure_entries_places *places;
};

struct structure_counts {
    uint64_t compared;
    uint64_t inspected;
};

static void structure_count_entries(void *context, struct table_counters *c) {
    struct structure_counts *counts = context;
    c->entries_compared += counts->compared;
    c->keys_compared += counts->inspected;
}

static void structure_fresh_run(void *context, struct size_size_size_triple at, struct size_range range) {
    struct structure_fresh_runs_context *c = context;
    for (size_t k = range.start; k < range.end; k++) {
        const struct structure_fresh *row = &c->built->fresh.at[k];
        uint32_t n = row->item.node.node;
        if (c->self->back_guards || u32_u64_u32_pair_option_map_has(c->built->keyed, n)) {
            struct size_size_size_triple place = {at.first, at.second, at.third + (k - range.start)};
            structure_fresh_places_put(&c->places->fresh, n, (struct structure_fresh_place){place, row->id});
        }
    }
}

static struct slot_id_option structure_entries_slot(const struct structure_entries_places *places,
                                                    uint32_t node) {
    struct structure_fresh_place *fresh = structure_fresh_places_get(places->fresh, node);
    if (fresh)
        return (struct slot_id_option){true, fresh->id};
    return node_numbers_id(places->numbers, node);
}

static struct slot_id_option structure_entries_slot_of(void *context, uint32_t node) {
    return structure_entries_slot(context, node);
}

static bool structure_place_before(struct size_size_size_triple a, struct size_size_size_triple b) {
    if (a.first != b.first)
        return a.first < b.first;
    if (a.second != b.second)
        return a.second < b.second;
    return a.third < b.third;
}

// The place of a node in the new preorder: a fresh node's, or else its held item's.
static bool structure_entries_place(const struct structure_entries_places *places, uint32_t node,
                                    struct size_size_size_triple *out, struct slice *error) {
    struct structure_fresh_place *fresh = structure_fresh_places_get(places->fresh, node);
    if (fresh) {
        *out = fresh->place;
        return true;
    }
    struct slot_id_option id = node_numbers_id(places->numbers, node);
    if (!id.some) {
        *error = TEXT("a keyed number names no node");
        return false;
    }
    struct size_option index = published_rows_index(&places->last->rows, id.value);
    if (!index.some) {
        *error = TEXT("a keyed node was never published");
        return false;
    }
    *out = structure_built_place(places->built, index.value);
    return true;
}

// One candidate node of a visit: a pane candidate must match the pane, and the earliest place wins.
static bool structure_entries_offer(struct structure_entries_pass *pass, uint32_t node, uint32_t outlet,
                                    struct slice *error) {
    pass->inspected += 1;
    if (pass->lookup_key == PLACEHOLDER_VISIT_BIT) {
        struct slot_id_option slot = structure_entries_slot(pass->places, node);
        if (!slot.some) {
            *error = TEXT("a pane names no node");
            return false;
        }
        if (!publication_pane_matches(pass->reader, slot.value, &pass->row->first, pass->declared))
            return true;
    }
    struct size_size_size_triple place = {};
    if (!structure_entries_place(pass->places, node, &place, error))
        return false;
    if (!pass->some || structure_place_before(place, pass->place)) {
        pass->some = true;
        pass->place = place;
        pass->node = node;
        pass->outlet = outlet;
    }
    return true;
}

// The navigation entries, each visit's naming the first keyed node in the new preorder
// whose key is the visit's, against the held ones.
// structure.rs:1221-1325
bool publication_sites_entries(struct publication_sites *self, const struct core_plan_paint_reader *core,
                               const struct helpers_projection *last, const struct node_numbers *numbers,
                               struct structure_built *built, struct u64_scene_entry_slice_pair_map declared,
                               struct slice *error) {
    if (!built->entries.count && !last->tables.sides.entries.count)
        return true;
    struct structure_entries_places places = {.numbers = numbers, .last = last, .built = built};
    bool any_keyed = false;
    EACH (k, built->keyed) {
        if (k->value.some)
            any_keyed = true;
    }
    if (built->fresh.count && any_keyed) {
        struct structure_fresh_runs_context runs = {.self = self, .built = built, .places = &places};
        structure_built_fresh_runs(built, structure_fresh_run, &runs);
    }
    struct u64_scene_entry_slice_pair_map entries = TAKE(&built->entries);
    // The changed keyed nodes by key, once: each visit reads only its own.
    struct structure_changed_keys changed = {};
    EACH (k, built->keyed) {
        if (k->value.some) {
            struct u32_u32_pair_list *nodes =
                structure_changed_keys_entry(&changed, k->value.value.first, nullptr);
            PUSH(nodes, ((struct u32_u32_pair){k->key, k->value.value.second}));
        }
    }
    struct reader_projection reader = core_session_reader(core_plan_paint_reader_deref(core));
    size_t inspected = 0;
    EACH (e, entries) {
        uint64_t lookup_key = (e->key & PLACEHOLDER_VISIT_BIT) != 0 ? PLACEHOLDER_VISIT_BIT : e->key;
        struct structure_entries_pass pass = {
            .places = &places,
            .reader = &reader,
            .declared = declared,
            .row = &e->value,
            .lookup_key = lookup_key,
            .inspected = inspected,
        };
        struct u32_set *held = u64_u32_set_map_get(last->keyed.by_key, lookup_key);
        struct u32_set staying = held ? *held : (struct u32_set){};
        EACH (n, staying) {
            if (u32_u64_u32_pair_option_map_has(built->keyed, *n))
                continue;
            struct u64_u32_pair *info = u32_u64_u32_pair_map_get(last->keyed.nodes, *n);
            if (!structure_entries_offer(&pass, *n, info->second, error))
                return false;
        }
        struct u32_u32_pair_list *changed_nodes = structure_changed_keys_get(changed, lookup_key);
        if (changed_nodes) {
            struct u32_u32_pair_list list = *changed_nodes;
            EACH (c, list) {
                if (!structure_entries_offer(&pass, c->first, c->second, error))
                    return false;
            }
        }
        inspected = pass.inspected;
        e->value.first.node = pass.some ? pass.node : 0;
        e->value.first.outlet = pass.some ? pass.outlet : 0;
        if (lookup_key == PLACEHOLDER_VISIT_BIT)
            structure_unstack_if_absent(&e->value.first);
    }
    built->entries = entries;
    publication_sites_apply_back_guards(self, core_plan_paint_reader_deref(core), structure_entries_slot_of,
                                        &places,
#if EXACT_NATIVE
                                        last->tables.sides.invocations,
#endif
                                        &built->entries);
    struct u64_scene_entry_slice_pair_map held_entries = last->tables.sides.entries;
    struct structure_counts counts = {};
    EACH (e, built->entries) {
        counts.compared += 1;
        struct scene_entry_slice_pair *old = u64_scene_entry_slice_pair_map_get(held_entries, e->key);
        if (!old || !scene_entry_slice_pair_equal(old, &e->value))
            u64_scene_entry_slice_pair_map_put(&built->rows.entries, e->key,
                                               scene_entry_slice_pair_clone(&e->value));
    }
    EACH (e, held_entries) {
        if (u64_scene_entry_slice_pair_map_has(built->entries, e->key))
            continue;
        counts.compared += 1;
        PUSH(&built->removals, ((struct removal){e->key, SCENE_TABLE_ENTRY}));
    }
    counts.inspected = inspected;
    table_work_table_work_count(core_session_table_work(core_plan_paint_reader_deref(core)),
                                structure_count_entries, &counts);
    return true;
}

// structure.rs:1328-1339
bool structure_stage_children(const struct node_numbers *numbers, const struct reader_projection *reader,
                              struct staged_numbers *staged, struct slot_id_list ids, struct u32_list *out,
                              struct slice *error) {
    *out = (struct u32_list){};
    for (uint32_t i = 0; i < ids.count; i++) {
        uint32_t number = 0;
        struct core_fault node_error = {};
        if (!node_numbers_stage(numbers, reader, staged, ids.at[i], &number, &node_error)) {
            *error = helpers_fault(node_error);
            return false;
        }
        PUSH(out, number);
    }
    return true;
}

// An app can remove the empty pane of a split without a route change. The pane is then no
// visit that waits for its outlet, and on the selected stack it would hold back the root.
// structure.rs:1359-1363
void structure_unstack_if_absent(struct scene_entry *pane) {
    if (pane->node == 0)
        pane->presented_stack = 0;
}

static struct u64_option structure_parse_key(void *context, struct slice text) {
    (void)context;
    uint64_t key;
    return slice_u64(text, &key) ? (struct u64_option){true, key} : (struct u64_option){};
}

// A row's navigation key, as the walk reads it (including `navigationSplit="placeholder"`
// sentinels per `LLP 1212.003` D1).
// structure.rs:1367-1372
struct u64_option structure_key_of(const struct text_node *row) {
    struct scene_delta_text_option key =
        properties_properties_string(&row->properties, STRING_PROPERTY_NAVIGATION_KEY);
    if (key.some) {
        struct u64_option parsed =
            scene_delta_text_with_str_u64_option(&key.value, structure_parse_key, nullptr);
        if (parsed.some)
            return parsed;
    }
    if (helpers_is_split_placeholder(row))
        return (struct u64_option){true, PLACEHOLDER_VISIT_BIT};
    return (struct u64_option){};
}

// The number of the nearest strict ancestor of `row` with a back action.
// structure.rs:1375-1390
bool structure_outlet(const struct reader_projection *reader, const struct node_numbers *numbers,
                      struct staged_numbers *staged, const struct text_node *row, struct u32_option *out,
                      struct slice *error) {
    struct slot_id_option parent = row->layout.some ? row->layout.value.parent : (struct slot_id_option){};
    while (parent.some) {
        struct text_node_option above = reader_projection_get(reader, parent.value);
        if (!above.some) {
            *error = TEXT("an ancestor is not mounted");
            return false;
        }
        if (helpers_has_back_action(&above.value)) {
            uint32_t number = 0;
            struct core_fault node_error = {};
            if (!node_numbers_stage(numbers, reader, staged, parent.value, &number, &node_error)) {
                *error = helpers_fault(node_error);
                return false;
            }
            *out = (struct u32_option){true, number};
            return true;
        }
        parent = above.value.layout.some ? above.value.layout.value.parent : (struct slot_id_option){};
    }
    *out = (struct u32_option){};
    return true;
}

// For each entry, whether it lies on the heaviest strictly increasing run of the present
// values below `n`, by a prefix-maximum tree over the values.
// structure.rs:1394-1433
struct bool_list structure_heaviest_increasing(struct size_option_list values,
                                               uint64_t (*weight)(void *context, size_t), void *context,
                                               size_t n) {
    struct u64_size_pair_list tree = {};
    for (size_t k = 0; k <= n; k++)
        PUSH(&tree, ((struct u64_size_pair){0, SIZE_MAX}));
    struct size_list before = {};
    for (uint32_t i = 0; i < values.count; i++)
        PUSH(&before, SIZE_MAX);
    struct u64_size_pair best = {0, SIZE_MAX};
    for (size_t i = 0; i < values.count; i++) {
        if (!values.at[i].some)
            continue;
        size_t v = values.at[i].value;
        struct u64_size_pair q = {0, SIZE_MAX};
        for (size_t j = v; j > 0; j &= j - 1) {
            if (tree.at[j].first > q.first)
                q = tree.at[j];
        }
        uint64_t w = q.first + weight(context, i);
        before.at[i] = q.second;
        if (w > best.first)
            best = (struct u64_size_pair){w, i};
        for (size_t j = v + 1; j <= n; j += j & (0 - j)) {
            if (w > tree.at[j].first)
                tree.at[j] = (struct u64_size_pair){w, i};
        }
    }
    struct bool_list on = {};
    for (uint32_t i = 0; i < values.count; i++)
        PUSH(&on, false);
    for (size_t i = best.second; i != SIZE_MAX; i = before.at[i])
        on.at[i] = true;
    return on;
}
