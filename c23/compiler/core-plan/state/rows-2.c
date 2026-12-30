// engine/core-plan/src/state/rows.rs
#include "../core-plan.h"

static struct template_keyed rows_kept_with_item(const struct rows_kept *self,
                                                 const struct plan_value *replacement);
static const struct rows_kept *core_plan_rows_rows_get_at(const struct core_plan_rows_rows *self,
                                                          size_t index, struct slice identity);

// rows.rs:595-603
struct size_set *rows_share_reads(struct size_set **prev, struct size_set reads) {
    if (!*prev || !size_set_equal(**prev, reads))
        *prev = BOX(reads);
    return SHARE(*prev);
}

// rows.rs:609-612
void recurring_visit(struct recurring *self) {
    (void)self;
}

// rows.rs:616-624
bool rows_kept_same_keys(const struct rows_kept *self, const struct core_turn *turn, struct slot_id parent,
                         struct core_tree_node_plan_value_list nodes) {
    if (self->slots.count != nodes.count)
        return false;
    const struct keyed_collection *collection = core_turn_collection(turn, parent);
    for (uint32_t i = 0; i < nodes.count; i++) {
        const struct keyed_row *row =
            collection ? keyed_collection_row(collection, self->slots.at[i]) : nullptr;
        const struct keyed_scalar *key = row ? keyed_row_key(row, 0) : nullptr;
        if (!key || key->kind != KEYED_SCALAR_UTF8 || !slice_equal(key->utf8, nodes.at[i].row.key))
            return false;
    }
    return true;
}

// rows.rs:627-629
struct template_keyed rows_kept_keyed(const struct rows_kept *self) {
    return rows_kept_with_item(self, nullptr);
}

// rows.rs:631-639
static struct template_keyed rows_kept_with_item(const struct rows_kept *self,
                                                 const struct plan_value *replacement) {
    return (struct template_keyed){
        .identity = self->identity,
        .key = plan_value_clone(&self->key),
        .item = plan_value_clone(replacement ? replacement : &self->item),
        .bytes = self->key_bytes,
        .own = self->own && !replacement,
    };
}

// rows.rs:1350-1352: an occurrence copied into a new order is read again.
struct template_keyed rows_copied(struct recurring *kept, const struct rows_kept *old) {
    recurring_visit(kept);
    return rows_kept_keyed(old);
}

// Appends the kept occurrences from the end of `out` up to `to`, each copied.
static void rows_fill_copies(const struct core_plan_rows_rows *self, struct template_keyed_list *out,
                             size_t to, struct recurring *kept) {
    if (out->count < to && to > self->kept.count)
        UNREACHABLE("kept range");
    for (size_t i = out->count; i < to; i++)
        PUSH(out, rows_copied(kept, &self->kept.at[i]));
}

// rows.rs:644-657
struct template_keyed_list core_plan_rows_rows_every(const struct core_plan_rows_rows *self,
                                                     struct occurrences items, struct recurring *kept) {
    struct template_keyed_list out = {};
    EACH (pair, items.keyed) {
        rows_fill_copies(self, &out, pair->first, kept);
        PUSH(&out, pair->second);
    }
    rows_fill_copies(self, &out, items.len, kept);
    return out;
}

// Adds the cells that a readers table reads to `into`.
static void rows_add_cells(struct size_set *into, const struct readers_readers *readers) {
    struct size_list cells = readers_readers_cells(readers);
    EACH (cell, cells)
        size_set_add(into, *cell);
}

// rows.rs:660-668
void core_plan_rows_rows_cells(const struct core_plan_rows_rows *self, const struct rows_patch *patch,
                               struct size_set *into) {
    const struct size_set *subject = patch && patch->subject.some ? &patch->subject.value : &self->subject;
    EACH (cell, *subject)
        size_set_add(into, *cell);
    const struct install_staged *staged = patch ? &patch->staged : nullptr;
    const struct readers_readers *readers =
        staged && staged->readers.some ? &staged->readers.value : &self->readers;
    rows_add_cells(into, readers);
    const struct readers_readers *inner = staged && staged->inner.some ? &staged->inner.value : &self->inner;
    rows_add_cells(into, inner);
}

// rows.rs:671-682
void core_plan_rows_rows_placed(struct core_plan_rows_rows *self, const struct core_turn *turn,
                                struct slot_id parent) {
    const struct keyed_collection *collection = core_turn_collection(turn, parent);
    if (!collection)
        return;
    struct slot_id_list ids = keyed_collection_iter(collection);
    size_t next = self->before;
    size_t width = self->width.some ? self->width.value : 0;
    EACH (kept, self->kept) {
        kept->slots.count = 0;
        for (size_t n = 0; n < width && next < ids.count; n++)
            PUSH(&kept->slots, ids.at[next++]);
        rows_nested_placed(turn, parent, kept->slots, &kept->nested);
    }
}

// rows.rs:685-689
bool core_plan_rows_rows_reads_any(const struct core_plan_rows_rows *self, struct size_list cells) {
    EACH (cell, cells) {
        if (size_set_has(self->subject, *cell) || readers_readers_contains(&self->readers, *cell)
            || readers_readers_contains(&self->inner, *cell))
            return true;
    }
    return false;
}

// rows.rs:692-694
size_t core_plan_rows_rows_position(const struct core_plan_rows_rows *self, struct slice identity) {
    struct size_option index = core_ordered_ordered_slice_size_get_slice(&self->at, identity);
    if (!index.some)
        UNREACHABLE("indexed occurrence");
    return index.value;
}

// rows.rs:696-698
const struct rows_kept *core_plan_rows_rows_get(const struct core_plan_rows_rows *self,
                                                struct slice identity) {
    struct size_option index = core_ordered_ordered_slice_size_get_slice(&self->at, identity);
    return index.some ? &self->kept.at[index.value] : nullptr;
}

// rows.rs:701-706
// The kept occurrence with this identity, which while the order stands is the one kept at
// `index`: one comparison in place of a search among every identity.
static const struct rows_kept *core_plan_rows_rows_get_at(const struct core_plan_rows_rows *self,
                                                          size_t index, struct slice identity) {
    if (index < self->kept.count && slice_equal(self->kept.at[index].identity, identity))
        return &self->kept.at[index];
    return core_plan_rows_rows_get(self, identity);
}

// The table work of one step of a turn, added to the turn's counters at once.
struct rows_turn_work {
    uint64_t keys_compared, rows_visited, rows_rendered;
};

static void rows_turn_add_work(void *context, struct table_counters *c) {
    const struct rows_turn_work *work = context;
    c->keys_compared += work->keys_compared;
    c->rows_visited += work->rows_visited;
    c->rows_rendered += work->rows_rendered;
}

static void rows_turn_count(struct core_turn *turn, struct rows_turn_work work) {
    table_work_table_work_count(core_turn_table_work(turn), rows_turn_add_work, &work);
}

// `Cell::take` of a read count: a development build counts the reads, so this is 0 otherwise.
static uint64_t rows_turn_take(uint64_t *reads) {
    uint64_t taken = *reads;
    *reads = 0;
    return taken;
}

struct rows_turn_entry {
    struct template_keyed keyed;
    size_t index;
};
LIST(rows_turn_entry_list, struct rows_turn_entry);

struct rows_turn_pending {
    struct rows_turn_entry entry;
    bool nested_only;
};
LIST(rows_turn_pending_list, struct rows_turn_pending);

// The nested writes of each occurrence a change reaches, by identity.
MAP(rows_turn_inner, struct slice, struct slice_u32_plan_value_map_map, slice_order);
MAP(rows_turn_staying, struct slice, struct rows_turn_entry, slice_order);
MAP(rows_turn_reached, size_t, struct template_keyed, size_order);

struct rows_turn_sched {
    struct rows_turn_entry_list *render;
    struct rows_turn_staying *staying;
    struct rows_turn_inner inner;
};

// Keeps one occurrence to render, or, when it stays, one whose nested regions a change reaches.
static void rows_turn_schedule(struct rows_turn_sched *s, struct template_keyed keyed, size_t index,
                               bool render_row) {
    if (render_row)
        PUSH(s->render, ((struct rows_turn_entry){keyed, index}));
    else if (rows_turn_inner_has(s->inner, keyed.identity))
        rows_turn_staying_put(s->staying, keyed.identity, (struct rows_turn_entry){keyed, index});
}

static bool rows_turn_intersects(struct size_set a, struct size_set b) {
    EACH (cell, b)
        if (size_set_has(a, *cell))
            return true;
    return false;
}

// The identities of `dirty`, then the keys of `inner`: the order in which a turn visits them.
static struct slice_list rows_turn_dirty_then_inner(struct slice_set dirty, struct rows_turn_inner inner) {
    struct slice_list ids = {};
    EACH (id, dirty)
        PUSH(&ids, *id);
    EACH (entry, inner)
        PUSH(&ids, entry->key);
    return ids;
}

static struct slice_u32_plan_value_map_map *rows_turn_inner_or_default(struct rows_turn_inner *inner,
                                                                       struct slice id) {
    bool fresh;
    struct slice_u32_plan_value_map_map *value = rows_turn_inner_entry(inner, id, &fresh);
    if (fresh)
        *value = (struct slice_u32_plan_value_map_map){};
    return value;
}

static const struct plan_value *rows_turn_compared(struct recurring *kept, const struct rows_kept *old) {
    recurring_visit(kept);
    return &old->item;
}

static int rows_turn_by_index(const void *a, const void *b) {
    const struct rows_turn_entry *x = a;
    const struct rows_turn_entry *y = b;
    return (x->index > y->index) - (x->index < y->index);
}

static int rows_turn_pending_by_index(const void *a, const void *b) {
    const struct rows_turn_pending *x = a;
    const struct rows_turn_pending *y = b;
    return (x->entry.index > y->entry.index) - (x->entry.index < y->entry.index);
}

struct rows_turn_read {
    const struct rows_program *program;
    const struct plan *p;
    uint32_t region;
    struct recurring *kept;
};

static bool rows_turn_read_occurrences(void *context, struct core_eval_scope *scope, struct occurrences *out,
                                       struct trap *error) {
    const struct rows_turn_read *read = context;
    struct template_kept kept = recurring_as_template_kept(read->kept);
    return rows_program_occurrences(read->program, read->p, read->region, scope, &kept, out, error);
}

// The occurrence record built from a render: its key and item are the keyed occurrence's, its reads are
// shared with the previous record when equal.
static struct rows_kept rows_turn_record(struct slice identity, struct slot_id_list slots,
                                         const struct template_keyed *keyed, const struct rendered *r,
                                         struct nested_list nested, struct size_set **prev_reads) {
    return (struct rows_kept){
        .identity = identity,
        .key = keyed->key,
        .item = keyed->item,
        .reads = rows_share_reads(prev_reads, r->reads),
        .first_else = r->first_else,
        .key_bytes = keyed->bytes,
        .own = keyed->own,
        .bytes = r->bytes,
        .slots = slots,
        .nested = nested,
    };
}

// rows.rs:711-1184
bool core_plan_rows_rows_turn(const struct core_plan_rows_rows *self, const struct rows_program *program,
                              const struct plan *p, struct core_turn *turn, struct slot_id parent,
                              struct core_eval_scope *scope, struct size_set changed,
                              const struct instances_instances_plan_value *previous,
                              struct slice_u32_plan_value_map_map writes, struct rows_patch_option *out,
                              struct rows_failure *error) {
    *out = (struct rows_patch_option){};
    if (!self->width.some)
        return true;
    size_t width = self->width.value;
    bool subject_changed = rows_turn_intersects(self->subject, changed);
    struct slice_list_option selected = {};
    if (!self->duplicates && !subject_changed && !self->projection) {
        struct forest *forest = rows_program_forest(program);
        if (forest)
            selected = forest_selected_keys(forest, p, self->region, scope);
    }
    bool all_readers_dirty = false;
    if (!selected.some && self->kept.count > 0) {
        EACH (cell, changed)
            if (readers_readers_count(&self->readers, *cell) == self->kept.count)
                all_readers_dirty = true;
    }
    struct rows_patch patch = rows_patch_default();
    patch.bytes = self->bytes;
#if EXACT_POSITIONS
    if (self->column) {
        bool stationary = !subject_changed && writes.count == 0 && program->hook == nullptr;
        struct f32_x2_list_option next = {};
        if (stationary && all_readers_dirty)
            next = column_refresh(self->column, self, program, p, scope);
        if (next.some) {
            core_turn_stage_positions(turn, &self->column->base, next.value);
            *out = (struct rows_patch_option){true, patch};
        }
        return true;
    }
#endif

    struct rows_turn_inner inner = {};
    struct slice_set dirty = {};
    if (selected.some) {
        EACH (key, selected.value) {
            const struct rows_kept *row = core_plan_rows_rows_get(self, *key);
            if (!row)
                continue;
            if (rows_turn_intersects(*row->reads, changed))
                slice_set_add(&dirty, row->identity);
            else if (row->nested.count > 0)
                rows_turn_inner_or_default(&inner, row->identity);
        }
    } else {
        EACH (cell, changed) {
            if (!all_readers_dirty) {
                EACH (id, readers_readers_ids(&self->readers, *cell))
                    slice_set_add(&dirty, *id);
            }
            EACH (id, readers_readers_ids(&self->inner, *cell))
                rows_turn_inner_or_default(&inner, *id);
        }
    }
    // The nested writes under each occurrence; a write outside every nested region dirties its owner.
    EACH (write, writes) {
        struct slice_slice_pair_option owner = rows_owner(self->path, write->key);
        if (!owner.some)
            return true;
        struct slice id = owner.value.first;
        struct size_option index = core_ordered_ordered_slice_size_get_slice(&self->at, id);
        if (!index.some)
            return true;
        const struct rows_kept *kept = &self->kept.at[index.value];
        bool under = false;
        EACH (n, kept->nested) {
            struct slice rest;
            if (slice_strip_prefix(write->key, n->rows.path, &rest) && slice_starts(rest, TEXT(":"))) {
                under = true;
                break;
            }
        }
        if (under) {
            struct slice_u32_plan_value_map_map *at = rows_turn_inner_or_default(&inner, id);
            *slice_u32_plan_value_map_map_entry(at, write->key, nullptr) =
                u32_plan_value_map_clone(write->value);
        } else {
            slice_set_add(&dirty, id);
        }
    }

    bool stationary = !subject_changed && inner.count == 0 && writes.count == 0 && program->hook == nullptr;
    bool whole = stationary && all_readers_dirty;
    if (all_readers_dirty && !whole) {
        EACH (cell, changed) {
            EACH (id, readers_readers_ids(&self->readers, *cell))
                slice_set_add(&dirty, *id);
        }
    }
    struct size_plan_value_map_option changes = {};
    if (program->member_questions.some && subject_changed) {
        struct book *data = program->member_questions.value.first;
        changes = data->indexed_changes(data->self, p, self->region, program->member_questions.value.second);
    }

    struct rows_turn_entry_list render = {};
    struct rows_turn_staying staying = {};
    struct rows_turn_sched sched = {&render, &staying, inner};
    struct tree_placed_plan_value_list first = {};
    struct size_tree_placed_plan_value_pair_list order_edits = {};
    if (!subject_changed || changes.some) {
        struct size_plan_value_map items = changes.some ? changes.value : (struct size_plan_value_map){};
        // Stable membership lets one direct leaf keep its layout fields.
        // A host-only update can also skip the layout publisher.
        if (stationary && width == 1 && (all_readers_dirty || dirty.count > 0) && self->kept.count > 0) {
            struct forest *forest = nullptr;
            struct trap ignored;
            if (links_forest(program->program, &forest, &ignored)) {
                if (all_readers_dirty && program->enclosing.count == 0) {
                    struct leaves_update_option updates = {};
                    if (!core_plan_rows_rows_retained_styles(self, forest, p, turn, scope, previous, &updates,
                                                             error))
                        return false;
                    if (updates.some) {
                        if (updates.value.kind == LEAVES_UPDATE_OFFSETS) {
                            patch.staged.offsets =
                                (struct u32_i16_i16_triple_list_option){true, updates.value.offsets};
                        } else if (!core_plan_rows_rows_publish_styles(self, updates.value.fields, turn,
                                                                       previous, program, &patch, error)) {
                            return false;
                        }
                        *out = (struct rows_patch_option){true, patch};
                        return true;
                    }
                }
                if (whole && instances_instances_plan_value_len(previous) == 0
                    && program->enclosing.count == 0) {
                    struct rows_patch_option labels = {};
                    if (!core_plan_rows_rows_labels(self, program, forest, p, turn, parent, scope, previous,
                                                    &labels, error))
                        return false;
                    if (labels.some) {
                        *out = labels;
                        return true;
                    }
                }
                struct host_refresh_option host = {};
                if (!core_plan_rows_rows_retained_host_styles(self, forest, p, turn, scope, previous,
                                                              all_readers_dirty, dirty, &host, error))
                    return false;
                if (host.some) {
                    if (!core_plan_rows_rows_publish_host_styles(self, host.value, turn, previous, program,
                                                                 &patch, error))
                        return false;
                    *out = (struct rows_patch_option){true, patch};
                    return true;
                }
            }
        }
        if (!whole) {
            struct slice_set ids = {};
            EACH (id, dirty)
                slice_set_add(&ids, *id);
            EACH (entry, inner)
                slice_set_add(&ids, entry->key);
            EACH (entry, items) {
                if (entry->key >= self->kept.count) {
                    *error = rows_failure_from_core_fault((struct core_fault){.kind = CORE_FAULT_STALE_BASE});
                    return false;
                }
                slice_set_add(&ids, self->kept.at[entry->key].identity);
            }
            EACH (id, ids) {
                size_t index = core_plan_rows_rows_position(self, *id);
                const struct rows_kept *kept = &self->kept.at[index];
                const struct plan_value *item = size_plan_value_map_get(items, index);
                struct template_keyed keyed = rows_kept_with_item(kept, item);
                rows_turn_schedule(&sched, keyed, index, item || slice_set_has(dirty, *id));
            }
        }
    } else {
        struct recurring kept_read = {self, 0};
        struct rows_turn_read read_context = {program, p, self->region, &kept_read};
        struct occurrences_size_set_pair read = {};
        struct trap trap;
        if (!rows_reading_occurrences(scope, rows_turn_read_occurrences, &read_context, &read, &trap)) {
            *error = rows_failure_from_trap(trap);
            return false;
        }
        struct occurrences occ = read.first;
        patch.subject = (struct size_set_option){true, read.second};
        rows_turn_count(turn, (struct rows_turn_work){.keys_compared = occ.keyed.count,
                                                      .rows_visited = rows_turn_take(&kept_read.second)});
        struct slice_list ids = rows_turn_dirty_then_inner(dirty, inner);
        if (occ.runs.some) {
            struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_pair runs_out =
                core_plan_rows_rows_structure_runs(self, turn, occ.runs.value, occ.len, occ.keyed, &kept_read,
                                                   instances_instances_plan_value_len(previous) != 0, &patch);
            first = runs_out.first;
            order_edits = runs_out.second;
            if (!patch.runs.some)
                UNREACHABLE("runs patch");
            struct run_patch *run_patch = &patch.runs.value;
            EACH (id, ids) {
                bool listed = false;
                EACH (pair, occ.keyed)
                    if (slice_equal(pair->second.identity, *id))
                        listed = true;
                if (listed)
                    continue;
                size_t old_index = core_plan_rows_rows_position(self, *id);
                struct size_option new_index = run_patch_map_old(run_patch, old_index);
                if (!new_index.some)
                    continue;
                rows_turn_schedule(&sched, rows_kept_keyed(&self->kept.at[old_index]), new_index.value,
                                   slice_set_has(dirty, *id));
            }
            EACH (pair, occ.keyed) {
                struct template_keyed keyed = pair->second;
                const struct rows_kept *old = core_plan_rows_rows_get(self, keyed.identity);
                bool changed_row = slice_set_has(dirty, keyed.identity) || !old
                                   || !core_eval_equivalent(&old->item, &keyed.item);
                rows_turn_schedule(&sched, keyed, pair->first, changed_row);
            }
            SORT(&render, rows_turn_by_index);
            rows_turn_count(turn, (struct rows_turn_work){.rows_visited = rows_turn_take(&kept_read.second)});
        } else {
            bool same = occ.len == self->kept.count;
            EACH (pair, occ.keyed) {
                if (!same)
                    break;
                if (pair->first >= self->kept.count)
                    UNREACHABLE("kept index");
                same = slice_equal(self->kept.at[pair->first].identity, pair->second.identity);
            }
            if (same) {
                // An occurrence whose key stands is its kept item; it renders when a change it read,
                // or a write under it, reaches it.
                struct rows_turn_reached reached = {};
                EACH (id, ids) {
                    size_t index = core_plan_rows_rows_position(self, *id);
                    bool fresh;
                    struct template_keyed *slot = rows_turn_reached_entry(&reached, index, &fresh);
                    if (fresh)
                        *slot = rows_kept_keyed(&self->kept.at[index]);
                }
                EACH (pair, occ.keyed)
                    rows_turn_reached_put(&reached, pair->first, pair->second);
                EACH (entry, reached) {
                    bool changed_row =
                        slice_set_has(dirty, entry->value.identity)
                        || !core_eval_equivalent(&self->kept.at[entry->key].item, &entry->value.item);
                    rows_turn_schedule(&sched, entry->value, entry->key, changed_row);
                }
            } else if (width != 1) {
                return true;
            } else {
                // Each occurrence copied into the new order, and each whose item is compared, is read again.
                struct template_keyed_list every = core_plan_rows_rows_every(self, occ, &kept_read);
                struct
                    tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_size_option_list_triple
                        structured = core_plan_rows_rows_structure(
                            self, turn, every, instances_instances_plan_value_len(previous) != 0, &patch);
                first = structured.first;
                order_edits = structured.second;
                struct size_option_list survivors = structured.third;
                for (uint32_t i = 0; i < every.count && i < survivors.count; i++) {
                    struct template_keyed keyed = every.at[i];
                    struct size_option old_index = survivors.at[i];
                    bool changed_row =
                        !old_index.some || slice_set_has(dirty, keyed.identity)
                        || (self->positions && old_index.value != i)
                        || !core_eval_equivalent(
                            rows_turn_compared(&kept_read, &self->kept.at[old_index.value]), &keyed.item);
                    rows_turn_schedule(&sched, keyed, i, changed_row);
                }
                if (!patch.order.some)
                    UNREACHABLE("a new order");
                rows_turn_count(turn,
                                (struct rows_turn_work){.keys_compared = patch.order.value.count,
                                                        .rows_visited = rows_turn_take(&kept_read.second)});
            }
        }
    }

    // A window hook observes the releases and retirements of this turn before anything renders.
    if (program->hook) {
        if (patch.order.some || patch.runs.some) {
            struct core_plan_rows_placement *placement = program->hook->borrow(program->hook->self);
            if (placement->schedules(placement->self)) {
                *out = (struct rows_patch_option){};
                return true;
            }
        }
        struct slot_id_list under = {};
        EACH (entry, render) {
            const struct rows_kept *old =
                core_plan_rows_rows_get_at(self, entry->index, entry->keyed.identity);
            if (old) {
                EACH (id, old->slots)
                    rows_subtree(turn, *id, &under);
            }
        }
        struct core_plan_rows_placement *placement = program->hook->borrow(program->hook->self);
        placement->released(placement->self, under);
        placement->retiring(placement->self, patch.dropped);
        size_t bytes = 0;
        EACH (entry, render) {
            const struct rows_kept *old = core_plan_rows_rows_get(self, entry->keyed.identity);
            if (old)
                bytes += old->bytes;
        }
        EACH (pair, patch.kept) {
            const struct rows_kept *old = core_plan_rows_rows_get(self, pair->first);
            if (old)
                bytes += old->bytes;
        }
        placement->release_outer(placement->self, bytes);
    }

    // Without a window hook observing releases, the whole group is visited in place order directly.
    struct rows_turn_pending_list pending = {};
    EACH (entry, render)
        PUSH(&pending, ((struct rows_turn_pending){.entry = *entry, .nested_only = false}));
    EACH (entry, staying)
        PUSH(&pending, ((struct rows_turn_pending){.entry = entry->value, .nested_only = true}));
    SORT(&pending, rows_turn_pending_by_index);
    struct rows_turn_pending_list ordered = {};
    if (whole) {
        for (uint32_t i = 0; i < self->kept.count; i++) {
            struct rows_turn_entry entry = {rows_kept_keyed(&self->kept.at[i]), i};
            PUSH(&ordered, ((struct rows_turn_pending){.entry = entry, .nested_only = false}));
        }
    }
    EACH (entry, pending)
        PUSH(&ordered, *entry);
    struct empty_guard_option guard = {};
    if (whole && program->enclosing.count == 0) {
        struct forest *forest = nullptr;
        struct trap ignored;
        if (links_forest(program->program, &forest, &ignored))
            guard = forest_empty_guard(forest, self->region, p);
    }

    // Inserted occurrences are placed in index order among the order edits; changed ones are updated in
    // place by slot.
    struct tree_placed_plan_value_list edits = first;
    struct slice_rows_kept_pair_list inserted = {};
    struct tree_placed_plan_value_list updated = {};
    size_t moves_at = 0;
    struct size_set *prev_reads = nullptr;
    bool check_fields = stationary;
    EACH (item, ordered) {
        struct template_keyed keyed = item->entry.keyed;
        size_t index = item->entry.index;
        const struct rows_kept *old =
            patch.all_replaced ? nullptr : core_plan_rows_rows_get_at(self, index, keyed.identity);
        if (old && old->first_else && guard.some
            && empty_guard_unchanged(&guard.value, p, scope, &old->item, index, *old->reads))
            continue;
        if (item->nested_only) {
            struct slice_u32_plan_value_map_map *nested_writes = rows_turn_inner_get(inner, keyed.identity);
            if (!nested_writes)
                UNREACHABLE("nested writes");
            bool done = false;
            if (!core_plan_rows_rows_turn_nested(self, program, p, turn, scope, changed, previous,
                                                 *nested_writes, keyed.identity, &patch, &done, error))
                return false;
            if (done)
                continue;
            if (program->hook)
                return true;
        }
        if (program->hook && old && old->slots.count > 0) {
            struct core_plan_rows_placement *placement = program->hook->borrow(program->hook->self);
            struct trap trap;
            if (!placement->before_kept(placement->self, p, old->slots.at[0], (struct u32_option){}, scope,
                                        turn, &trap)) {
                *error = rows_failure_from_trap(trap);
                return false;
            }
        }
        struct rendered_nested_list_pair rendered = {};
        struct trap trap;
        if (!rows_program_render(program, p, self, scope, previous, writes, &patch.live, &keyed, index, 0,
                                 &rendered, &trap)) {
            *error = rows_failure_from_trap(trap);
            return false;
        }
        // rendered_fields counts nothing without debug assertions, so bindings_run is unchanged.
        rows_turn_count(turn, (struct rows_turn_work){.rows_rendered = rendered.first.nodes.count});
        if (rendered.first.nodes.count != width)
            return true;
        if (old && !rows_kept_same_keys(old, turn, parent, rendered.first.nodes))
            return true;
        // A replacement prefix removes old frames and input sites. Field entries retire by slot even when
        // the occurrence had neither.
        if ((!stationary || instances_instances_plan_value_len(previous) != 0) && !patch.all_replaced)
            PUSH(&patch.replaced, template_address(self->path, keyed.identity));
        // With a stationary item and key, a field change alone leaves the occurrence record intact. Its nodes
        // still publish below.
        bool retained = stationary && rendered.second.count == 0 && old && old->nested.count == 0
                        && old->bytes == rendered.first.bytes
                        && size_set_equal(*old->reads, rendered.first.reads)
                        && old->first_else == rendered.first.first_else;
        if (old) {
            size_t before = patch.dropped.count;
            uint32_t n =
                old->slots.count < rendered.first.nodes.count ? old->slots.count : rendered.first.nodes.count;
            for (uint32_t i = 0; i < n; i++) {
                struct slot_id id = old->slots.at[i];
                struct core_tree_node_plan_value node = rendered.first.nodes.at[i];
                if (check_fields && node.fields.count > 0 && node.children.count == 0
                    && !core_turn_collection(turn, id)) {
                    check_fields =
                        rows_same_fields(instances_instances_plan_value_fields(previous, id), node.fields);
                    if (check_fields) {
                        node.fields.count = 0;
                        PUSH(&updated, ((struct tree_placed_plan_value){.kind = TREE_PLACED_PLAN_VALUE_UPDATE,
                                                                        .update = {id, node}}));
                        continue;
                    }
                }
                rows_subtree(turn, id, &patch.dropped);
                PUSH(&updated, ((struct tree_placed_plan_value){.kind = TREE_PLACED_PLAN_VALUE_UPDATE,
                                                                .update = {id, node}}));
            }
            if (program->hook) {
                struct core_plan_rows_placement *placement = program->hook->borrow(program->hook->self);
                placement->retiring(placement->self, SUBLIST(patch.dropped, before, patch.dropped.count));
            }
            if (!retained) {
                struct rows_kept kept =
                    rows_turn_record(old->identity, slot_id_list_clone(old->slots), &keyed, &rendered.first,
                                     rendered.second, &prev_reads);
                PUSH(&patch.kept, ((struct slice_rows_kept_option_pair){old->identity, {true, kept}}));
            }
        } else {
            while (moves_at < order_edits.count && order_edits.at[moves_at].first < index)
                PUSH(&edits, order_edits.at[moves_at++].second);
            for (uint32_t i = 0; i < rendered.first.nodes.count; i++) {
                PUSH(&edits,
                     ((struct tree_placed_plan_value){.kind = TREE_PLACED_PLAN_VALUE_INSERT,
                                                      .insert = {.at = self->before + (uint32_t)index,
                                                                 .node = rendered.first.nodes.at[i]}}));
            }
            struct slice id = keyed.identity;
            if (patch.order.some && index < patch.order.value.count)
                id = patch.order.value.at[index];
            struct rows_kept kept = rows_turn_record(id, (struct slot_id_list){}, &keyed, &rendered.first,
                                                     rendered.second, &prev_reads);
            PUSH(&inserted, ((struct slice_rows_kept_pair){id, kept}));
        }
    }
    while (moves_at < order_edits.count)
        PUSH(&edits, order_edits.at[moves_at++].second);
    EACH (edit, updated)
        PUSH(&edits, *edit);
    if (!core_plan_rows_rows_charged(self, &patch, inserted, error))
        return false;
    if (edits.count == 0 && !patch.order.some && !patch.runs.some) {
        *out = (struct rows_patch_option){true, patch};
        return true;
    }
    struct instances_instances_plan_value live =
        REPLACE(&patch.live, instances_instances_plan_value_default());
    struct slot_id_list slots = {};
    struct core_fault fault;
    if (!rows_program_place(program, turn, parent, edits, previous, &live, patch.dropped, &slots, &fault)) {
        *error = rows_failure_from_core_fault(fault);
        return false;
    }
    patch.live = live;
    uint32_t placed = inserted.count < slots.count ? inserted.count : slots.count;
    for (uint32_t i = 0; i < placed; i++) {
        struct rows_kept kept = inserted.at[i].second;
        kept.slots = LIST_OF(struct slot_id_list, slots.at[i]);
        PUSH(&patch.kept, ((struct slice_rows_kept_option_pair){inserted.at[i].first, {true, kept}}));
    }
    EACH (pair, patch.kept) {
        if (pair->second.some)
            rows_nested_placed(turn, parent, pair->second.value.slots, &pair->second.value.nested);
    }
    *out = (struct rows_patch_option){true, patch};
    return true;
}
