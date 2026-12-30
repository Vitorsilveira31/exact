// engine/core-engine/src/publication/structure.rs
#include "../core-engine.h"
#include "../delta.h"

static struct scene_item_ref_list_scene_sides_removal_list_triple structure_built_build_delta_parts(
    struct structure_built *self);

// A held item with its place in the new preorder, for the order of a revision's items.
struct structure_placed {
    struct size_size_size_triple place;
    const struct scene_item *item;
};
LIST(structure_placed_list, struct structure_placed);

// The items that replace one range of the old items, with that range.
struct structure_region {
    struct size_range range;
    struct scene_item_list run;
};
LIST(structure_region_list, struct structure_region);

static size_t range_len(struct size_range r) {
    return r.end - r.start;
}

static int compare_size(size_t a, size_t b) {
    return a < b ? -1 : a > b;
}

static int triple_order(struct size_size_size_triple a, struct size_size_size_triple b) {
    if (a.first != b.first)
        return compare_size(a.first, b.first);
    if (a.second != b.second)
        return compare_size(a.second, b.second);
    return compare_size(a.third, b.third);
}

static int held_range_order(const void *a, const void *b) {
    const struct size_size_size_triple *x = a, *y = b;
    return triple_order(*x, *y);
}

static int held_order(const void *a, const void *b) {
    const struct size_size_size_size_tuple *x = a, *y = b;
    if (x->first != y->first)
        return compare_size(x->first, y->first);
    if (x->second != y->second)
        return compare_size(x->second, y->second);
    if (x->third != y->third)
        return compare_size(x->third, y->third);
    return compare_size(x->fourth, y->fourth);
}

static int placed_order(const void *a, const void *b) {
    const struct structure_placed *x = a, *y = b;
    return triple_order(x->place, y->place);
}

// The number of held ranges that start at or before `i`; the ranges are sorted by their start.
static size_t held_starting_by(const struct size_size_size_size_tuple_list held, size_t i) {
    size_t lo = 0, hi = held.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (held.at[mid].first <= i)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

// The number of splices that start at or before `i`; the splices are sorted by their start.
static size_t splices_starting_by(const struct structure_splice_list splices, size_t i) {
    size_t lo = 0, hi = splices.count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (splices.at[mid].at <= i)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

// Reverses items[from..to).
static void reverse_items(struct scene_item *at, size_t from, size_t to) {
    for (size_t i = from, j = to; i + 1 < j; i++, j--) {
        struct scene_item kept = at[i];
        at[i] = at[j - 1];
        at[j - 1] = kept;
    }
}

// slice::rotate_left over the n items at `at`.
static void rotate_items_left(struct scene_item *at, size_t n, size_t k) {
    reverse_items(at, 0, k);
    reverse_items(at, k, n);
    reverse_items(at, 0, n);
}

// Moves items[from..to) to the end of `run`; the items they leave are zeroed.
static void take_items(struct scene_item_list *run, struct scene_item_list *items, size_t from, size_t to) {
    for (size_t i = from; i < to; i++) {
        struct scene_item moved = TAKE(&items->at[i]);
        PUSH(run, moved);
    }
}

// Vec::splice: replaces items[range] with `run`.
static void splice_items(struct scene_item_list *items, struct size_range range, struct scene_item_list run) {
    struct scene_item_list out = {};
    for (size_t i = 0; i < range.start; i++)
        PUSH(&out, items->at[i]);
    EXTEND(&out, run);
    for (size_t i = range.end; i < items->count; i++)
        PUSH(&out, items->at[i]);
    *items = out;
}

static void push_range(struct size_list *list, struct size_range r) {
    for (size_t i = r.start; i < r.end; i++)
        PUSH(list, i);
}

#if EXACT_NATIVE
// `side` for a context menu: its row, keyed by the menu's key, with no text.
static void structure_side_menu(struct scene_sides *sides, struct context_menu menu) {
    u64_context_menu_slice_pair_map_put(context_menu_of_mut(sides), context_menu_key(menu),
                                        (struct context_menu_slice_pair){menu, {}});
}

// A rebuilt removal of a context menu is dropped when the revision has a menu under that key. A
// menu equal to the last projection's is also taken out of the new rows: the projection keeps it.
static bool structure_keep_removal(struct u64_context_menu_slice_pair_map *menus,
                                   struct u64_context_menu_slice_pair_map before, struct removal r) {
    bool replaced = r.table == SCENE_TABLE_CONTEXT_MENU && u64_context_menu_slice_pair_map_has(*menus, r.key);
    if (replaced) {
        struct context_menu_slice_pair *now = u64_context_menu_slice_pair_map_get(*menus, r.key);
        struct context_menu_slice_pair *old = u64_context_menu_slice_pair_map_get(before, r.key);
        if (old && context_menu_slice_pair_equal(now, old))
            u64_context_menu_slice_pair_map_remove(menus, r.key, nullptr);
    }
    return !replaced;
}
#endif

// structure.rs:106-138
struct structure_splice structure_splice_new(size_t at, size_t end, size_t depth,
                                             struct structure_slot_list slots) {
    struct structure_splice splice = {.at = at, .end = end, .depth = depth};
    size_t offset = 0;
    EACH (slot, slots) {
        switch (slot->kind) {
        case STRUCTURE_SLOT_HELD:
            PUSH(&splice.held, {slot->held.start, slot->held.end, offset});
            offset += range_len(slot->held);
            PUSH(&splice.parts, ((struct structure_part){.kind = STRUCTURE_PART_HELD, .held = slot->held}));
            break;
        case STRUCTURE_SLOT_FRESH: {
            struct size_range r = slot->fresh;
            offset += range_len(r);
            struct structure_part *last = LAST(splice.parts);
            if (last && last->kind == STRUCTURE_PART_FRESH && last->fresh.end == r.start)
                last->fresh.end = r.end;
            else
                PUSH(&splice.parts, ((struct structure_part){.kind = STRUCTURE_PART_FRESH, .fresh = r}));
            break;
        }
        case STRUCTURE_SLOT_CREATED:
            UNREACHABLE("each created child is projected");
        }
    }
    SORT(&splice.held, held_range_order);
    return splice;
}

// structure.rs:140-142
size_t structure_splice_held(const struct structure_splice *self) {
    size_t kept = 0;
    EACH (h, self->held)
        kept += h->second - h->first;
    return kept;
}

// structure.rs:144-149
size_t structure_splice_len(const struct structure_splice *self) {
    size_t len = 0;
    EACH (part, self->parts)
        len += part->kind == STRUCTURE_PART_HELD ? range_len(part->held) : range_len(part->fresh);
    return len;
}

// structure.rs:153-155
size_t structure_spare(size_t len) {
    return len / 4 > 16 ? len / 4 : 16;
}

// structure.rs:159-242
struct slot_id_list_size_list_pair structure_install_splices(struct scene_item_list *items,
                                                             struct structure_fresh_list *fresh,
                                                             struct structure_splice_list splices) {
    struct slot_id_list placed = {};
    if (splices.count == 2) {
        struct structure_splice *first = &splices.at[0], *last = &splices.at[1];
        struct size_range window = {first->at, last->end};
        // The first splice has no parts for the first arm and one created part for the second; the
        // arms cannot both match.
        struct size_range moved = {};
        size_t from = 0;
        bool shift = false;
        if (!first->parts.count && last->parts.count == 1 && last->parts.at[0].kind == STRUCTURE_PART_FRESH) {
            moved = last->parts.at[0].fresh;
            if (last->at == last->end && range_len(moved) == first->end - first->at) {
                rotate_items_left(items->at + window.start, range_len(window), range_len(moved));
                from = last->end - range_len(moved);
                shift = true;
            }
        } else if (first->parts.count == 1 && first->parts.at[0].kind == STRUCTURE_PART_FRESH
                   && !last->parts.count) {
            moved = first->parts.at[0].fresh;
            if (first->at == first->end && range_len(moved) == last->end - last->at) {
                rotate_items_left(items->at + window.start, range_len(window),
                                  range_len(window) - range_len(moved));
                from = first->at;
                shift = true;
            }
        }
        if (shift) {
            for (size_t k = 0; k < range_len(moved) && from + k < items->count; k++) {
                struct structure_fresh *f = &fresh->at[moved.start + k];
                PUSH(&placed, f->id);
                items->at[from + k] = TAKE(&f->item);
            }
            struct size_list visits = {};
            push_range(&visits, window);
            return (struct slot_id_list_size_list_pair){placed, visits};
        }
    }
    // A region ends once its new run is as long as the old range it replaces.
    struct structure_region_list regions = {};
    struct structure_splice_list rest = splices;
    while (rest.count) {
        size_t start = rest.at[0].at;
        size_t end = start, len = 0, count = 0;
        EACH (s, rest) {
            len += s->at - end + structure_splice_len(s);
            end = s->end;
            count++;
            if (len == end - start)
                break;
        }
        struct scene_item_list run = {};
        size_t cursor = start;
        for (size_t k = 0; k < count; k++) {
            struct structure_splice *s = &rest.at[k];
            take_items(&run, items, cursor, s->at);
            EACH (part, s->parts) {
                if (part->kind == STRUCTURE_PART_HELD) {
                    take_items(&run, items, part->held.start, part->held.end);
                } else {
                    for (size_t f = part->fresh.start; f < part->fresh.end; f++) {
                        PUSH(&placed, fresh->at[f].id);
                        struct scene_item moved_item = TAKE(&fresh->at[f].item);
                        PUSH(&run, moved_item);
                    }
                }
            }
            cursor = s->end;
        }
        struct structure_region region = {{start, end}, run};
        PUSH(&regions, region);
        rest.at += count;
        rest.count -= count;
    }
    // A moved child can come from another region. Take all sources before
    // writing any destination, then reuse each range to index its new rows.
    for (size_t k = 0; k < regions.count; k++) {
        struct structure_region *region = &regions.at[k];
        if (range_len(region->range) != region->run.count) {
            splice_items(items, region->range, region->run);
            region->range.end = items->count;
        } else {
            for (size_t i = 0; i < region->run.count; i++)
                items->at[region->range.start + i] = region->run.at[i];
        }
    }
    struct size_list visits = {};
    EACH (region, regions)
        push_range(&visits, region->range);
    return (struct slot_id_list_size_list_pair){placed, visits};
}

// structure.rs:246-251
void structure_built_index_held(struct structure_built *self) {
    self->held = (struct size_size_size_size_tuple_list){};
    for (size_t j = 0; j < self->splices.count; j++) {
        EACH (h, self->splices.at[j].held)
            PUSH(&self->held, ((struct size_size_size_size_tuple){h->first, h->second, j, h->third}));
    }
    SORT(&self->held, held_order);
}

// structure.rs:253-257
struct size_size_pair_option structure_built_holder(const struct structure_built *self, size_t i) {
    size_t at = held_starting_by(self->held, i);
    if (!at)
        return (struct size_size_pair_option){};
    const struct size_size_size_size_tuple *h = &self->held.at[at - 1];
    if (i >= h->second)
        return (struct size_size_pair_option){};
    return (struct size_size_pair_option){true, {h->third, h->fourth + i - h->first}};
}

// structure.rs:259-264
bool structure_built_drops(const struct structure_built *self, size_t i) {
    // Splices do not overlap, and of two at one place the first is empty.
    size_t at = splices_starting_by(self->splices, i);
    bool within = at > 0 && i < self->splices.at[at - 1].end;
    return within && !structure_built_holder(self, i).some;
}

// structure.rs:268-273
struct size_size_size_triple structure_built_place(const struct structure_built *self, size_t i) {
    struct size_size_pair_option held = structure_built_holder(self, i);
    if (held.some)
        return (struct size_size_size_triple){2 * self->splices.at[held.value.first].at, held.value.first,
                                              held.value.second};
    return (struct size_size_size_triple){2 * i + 1, 0, 0};
}

// structure.rs:276-289
void structure_built_fresh_runs(const struct structure_built *self,
                                void (*visit)(void *context, struct size_size_size_triple, struct size_range),
                                void *context) {
    for (size_t j = 0; j < self->splices.count; j++) {
        const struct structure_splice *splice = &self->splices.at[j];
        size_t offset = 0;
        EACH (part, splice->parts) {
            if (part->kind == STRUCTURE_PART_FRESH) {
                visit(context, (struct size_size_size_triple){2 * splice->at, j, offset}, part->fresh);
                offset += range_len(part->fresh);
            } else {
                offset += range_len(part->held);
            }
        }
    }
}

struct structure_ordered {
    const struct structure_built *built;
    struct structure_placed_list held;
    size_t next;
    struct scene_item_ref_list items;
};

static void ordered_run(void *context, struct size_size_size_triple place, struct size_range fresh) {
    struct structure_ordered *o = context;
    while (o->next < o->held.count && triple_order(o->held.at[o->next].place, place) < 0) {
        PUSH(&o->items, o->held.at[o->next].item);
        o->next++;
    }
    for (size_t k = fresh.start; k < fresh.end; k++)
        PUSH(&o->items, &o->built->fresh.at[k].item);
}

// structure.rs:293-310
struct scene_item_ref_list structure_built_ordered_items(const struct structure_built *self) {
    struct structure_ordered o = {.built = self};
    EACH (entry, self->items)
        PUSH(&o.held, ((struct structure_placed){structure_built_place(self, entry->first), &entry->second}));
    SORT(&o.held, placed_order);
    structure_built_fresh_runs(self, ordered_run, &o);
    for (; o.next < o.held.count; o.next++)
        PUSH(&o.items, o.held.at[o.next].item);
    return o.items;
}

#if !EXACT_NATIVE
// structure.rs:316-323
struct publisher_change structure_built_change(struct structure_built *self) {
    struct scene_item_ref_list_scene_sides_removal_list_triple parts = structure_built_build_delta_parts(self);
    return (struct publisher_change){parts.first, parts.second, parts.third};
}
#else
// structure.rs:326-349
bool structure_built_stage_nav(struct structure_built *self, const struct helpers_projection *last,
                               struct u64_set pushed, const struct snapshot_snapshot *scene) {
    if (!last->nav.some)
        return false;
    if (self->rows.entries.count || self->backs.count)
        return false;
    EACH (r, self->removals)
        if (r->table == SCENE_TABLE_ENTRY)
            return false;
    struct u32_list rebuilt = {};
    EACH (r, self->rebuilt)
        PUSH(&rebuilt, r->second);
    self->nav_unchanged = core_engine_navigation_navigation_unchanged(
        &last->nav.value, self->removed, rebuilt, self->nav_updates, pushed, &last->tables.sides, scene);
    return self->nav_unchanged;
}

// structure.rs:354-384
bool structure_built_stage_menus(struct structure_built *self, const struct helpers_projection *last,
                                 const struct snapshot_snapshot *scene) {
    const struct dialogs *dialogs = &last->dialogs;
    EACH (r, self->removed)
        if (!dialogs_independent(dialogs, scene, r->second, nullptr))
            return false;
    struct context_menu_list resolved = {};
    EACH (update, self->dialog_updates) {
        if (!dialogs_independent(dialogs, scene, update->first, &update->second))
            return false;
        struct context_menu_option menu = dialogs_menu_for(dialogs, scene, update->first, &update->second);
        if (menu.some) {
            structure_side_menu(&self->rows, menu.value);
            PUSH(&resolved, menu.value);
        }
    }
    self->staged_menus = (struct context_menu_list_option){true, resolved};
    // The per-node diff ran before menu targets were resolved.
    struct u64_context_menu_slice_pair_map *menus = &self->rows.context_menus;
    RETAIN(r, &self->rebuilt_removals, structure_keep_removal(menus, last->tables.sides.context_menus, *r));
    return true;
}

// structure.rs:390-392
struct scene_item_ref_list_scene_sides_removal_list_triple structure_built_native_change(
    struct structure_built *self) {
    return structure_built_build_delta_parts(self);
}

// structure.rs:396-398
void structure_built_add_rows(struct structure_built *self, struct scene_sides rows) {
    scene_sides_merge(&self->rows, rows);
}

// structure.rs:403-406
void structure_built_retain_native_rows(struct structure_built *self, struct scene_sides rows) {
    self->fresh_rows = nullptr;
    self->rows = rows;
}
#endif

// structure.rs:409-432
static struct scene_item_ref_list_scene_sides_removal_list_triple structure_built_build_delta_parts(
    struct structure_built *self) {
#if EXACT_NATIVE
    struct scene_sides rows = TAKE(&self->rows);
#else
    struct scene_sides rows = scene_sides_clone(&self->rows);
#endif
    if (self->fresh_rows) {
#if EXACT_NATIVE
        struct scene_sides created = TAKE(self->fresh_rows);
#else
        struct scene_sides created = scene_sides_clone(self->fresh_rows);
#endif
        scene_sides_merge(&rows, created);
    }
    struct removal_list sides = TAKE(&self->removals);
    EXTEND(&sides, self->rebuilt_removals);
    helpers_sort_removals(&sides);
    struct removal_list removals = {};
    EACH (r, self->removed)
        PUSH(&removals, removal_new(r->third, SCENE_TABLE_NODE));
    EXTEND(&removals, sides);
    struct scene_item_ref_list items = structure_built_ordered_items(self);
    return (struct scene_item_ref_list_scene_sides_removal_list_triple){items, rows, removals};
}

struct structure_positions {
    uint64_t shifted;
    uint64_t visited;
};

static void structure_count_positions(void *context, struct table_counters *c) {
    struct structure_positions *p = context;
    c->positions_shifted += p->shifted;
    c->positions_visited += p->visited;
}

#if EXACT_NATIVE
// structure.rs:437-551
bool structure_built_install(struct structure_built self, const struct core_session *core,
                             struct node_numbers *numbers, struct helpers_projection *last,
                             struct u64_set pushed, const struct plan *plan, struct slice *error) {
    struct core_fault fault_error = {};
    if (!node_numbers_install(numbers, self.numbers, &fault_error)) {
        *error = helpers_fault(fault_error);
        return false;
    }
    struct scene_tables *tables = &last->tables;
    EACH (rebuilt, self.rebuilt) {
        tables->items.at[rebuilt->first].node = rebuilt->third;
        if (rebuilt->fourth.some)
            tables->items.at[rebuilt->first].children = rebuilt->fourth.value;
    }
    EACH (r, self.rebuilt_removals)
        scene_sides_remove(&tables->sides, *r);
    if (self.removed.count == 1) {
        scene_sides_remove(&tables->sides, removal_new(self.removed.at[0].second, SCENE_TABLE_NODE));
    } else if (self.removed.count > 1) {
        struct u32_set gone = {};
        EACH (r, self.removed)
            u32_set_add(&gone, r->second);
        scene_sides_remove_nodes(&tables->sides, gone);
    }
    EACH (r, self.removed) {
        struct slot_id id = {};
        if (!node_numbers_retire(numbers, r->second, &id, &fault_error)) {
            *error = helpers_fault(fault_error);
            return false;
        }
        published_rows_remove(&last->rows, id);
    }
    EACH (k, self.keyed)
        helpers_keyed_put(&last->keyed, k->key, k->value);
    EACH (b, self.backs) {
        if (b->second)
            u32_set_add(&last->keyed.backs, b->first);
        else
            u32_set_remove(&last->keyed.backs, b->first);
    }
    scene_sides_merge(&tables->sides, self.rows);
    if (self.fresh_rows)
        scene_sides_merge(&tables->sides, *self.fresh_rows);
    tables->sides.entries = self.entries;
    struct slot_id_list_size_list_pair placement =
        structure_install_splices(&tables->items, &self.fresh, self.splices);
    struct slot_id_list placed = placement.first;
    uint32_t next_placed = 0;
    struct structure_positions positions = {};
    for (size_t k = 0; k < placement.second.count; k++) {
        size_t i = placement.second.at[k];
        positions.visited += 1;
        uint32_t n = tables->items.at[i].node.node;
        struct slot_id_option found = node_numbers_id(numbers, n);
        if (!found.some) {
            *error = TEXT("a published number names no node");
            return false;
        }
        if (next_placed < placed.count && slot_id_equal(placed.at[next_placed], found.value)) {
            next_placed++;
            published_rows_insert(&last->rows, found.value, i);
        } else {
            positions.shifted += published_rows_place(&last->rows, found.value, i);
        }
    }
    if (next_placed < placed.count) {
        *error = TEXT("a created node was not placed among the items");
        return false;
    }
    table_work_table_work_count(core_session_table_work(core), structure_count_positions, &positions);
    struct core_engine_navigation_navigation *nav =
        navigation_with_bar_4294967295_core_engine_navigation_navigation_mut(last->nav.some ? &last->nav.value
                                                                                            : nullptr);
    if (nav) {
        EACH (r, self.removed)
            core_engine_navigation_navigation_remove(nav, r->second);
        EACH (u, self.nav_updates)
            core_engine_navigation_navigation_apply(nav, u->first, u->second);
    }
    bool rebuild_dialogs = self.has_dialogs && !self.staged_menus.some;
    if (self.has_dialogs) {
        EACH (r, self.removed)
            dialogs_remove(&last->dialogs, r->second);
        EACH (u, self.dialog_updates)
            dialogs_apply(&last->dialogs, u->first, u->second);
        if (self.staged_menus.some)
            EACH (menu, self.staged_menus.value)
                structure_side_menu(&last->tables.sides, *menu);
    }
    if (!self.nav_unchanged || rebuild_dialogs) {
        if (!helpers_projection_publish_bars_and_dialogs(last, core, numbers, pushed, plan, rebuild_dialogs,
                                                         self.links, error))
            return false;
    }
    return true;
}
#else
// structure.rs:437-551
bool structure_built_install(struct structure_built self, const struct core_session *core,
                             struct node_numbers *numbers, struct helpers_projection *last,
                             struct slice *error) {
    struct core_fault fault_error = {};
    if (!node_numbers_install(numbers, self.numbers, &fault_error)) {
        *error = helpers_fault(fault_error);
        return false;
    }
    struct scene_tables *tables = &last->tables;
    EACH (rebuilt, self.rebuilt) {
        tables->items.at[rebuilt->first].node = rebuilt->third;
        if (rebuilt->fourth.some)
            tables->items.at[rebuilt->first].children = rebuilt->fourth.value;
    }
    EACH (r, self.rebuilt_removals)
        scene_sides_remove(&tables->sides, *r);
    if (self.removed.count == 1) {
        scene_sides_remove(&tables->sides, removal_new(self.removed.at[0].second, SCENE_TABLE_NODE));
    } else if (self.removed.count > 1) {
        struct u32_set gone = {};
        EACH (r, self.removed)
            u32_set_add(&gone, r->second);
        scene_sides_remove_nodes(&tables->sides, gone);
    }
    EACH (r, self.removed) {
        struct slot_id id = {};
        if (!node_numbers_retire(numbers, r->second, &id, &fault_error)) {
            *error = helpers_fault(fault_error);
            return false;
        }
        published_rows_remove(&last->rows, id);
    }
    EACH (k, self.keyed)
        helpers_keyed_put(&last->keyed, k->key, k->value);
    EACH (b, self.backs) {
        if (b->second)
            u32_set_add(&last->keyed.backs, b->first);
        else
            u32_set_remove(&last->keyed.backs, b->first);
    }
    scene_sides_merge(&tables->sides, self.rows);
    if (self.fresh_rows)
        scene_sides_merge(&tables->sides, *self.fresh_rows);
    tables->sides.entries = self.entries;
    struct slot_id_list_size_list_pair placement =
        structure_install_splices(&tables->items, &self.fresh, self.splices);
    struct slot_id_list placed = placement.first;
    uint32_t next_placed = 0;
    struct structure_positions positions = {};
    for (size_t k = 0; k < placement.second.count; k++) {
        size_t i = placement.second.at[k];
        positions.visited += 1;
        uint32_t n = tables->items.at[i].node.node;
        struct slot_id_option found = node_numbers_id(numbers, n);
        if (!found.some) {
            *error = TEXT("a published number names no node");
            return false;
        }
        if (next_placed < placed.count && slot_id_equal(placed.at[next_placed], found.value)) {
            next_placed++;
            published_rows_insert(&last->rows, found.value, i);
        } else {
            positions.shifted += published_rows_place(&last->rows, found.value, i);
        }
    }
    if (next_placed < placed.count) {
        *error = TEXT("a created node was not placed among the items");
        return false;
    }
    table_work_table_work_count(core_session_table_work(core), structure_count_positions, &positions);
    return true;
}
#endif
