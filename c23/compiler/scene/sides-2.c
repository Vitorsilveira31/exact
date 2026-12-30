// scene/src/sides.rs
#include "scene.h"

static bool sides_every_frame(const struct side *side);

// sides.rs:544-619
// One walk over both tables in key order. The chunked tables send the same rows: they only skip the
// blocks that both hold, whose rows are equal.
void diff_encode_side(const struct side *side, struct diff_encode *self) {
    if (!self->result.ok)
        return;
    const struct side_map *old = side_of(side, self->old), *new = side_of(side, self->new);
    struct u32_u32_pair_list wiped = side->by_node ? self->wiped_runs : (struct u32_u32_pair_list){};
    struct scene_revision *revision = self->revision;
    uint64_t bit = scene_header_table_bit(side->table);
    size_t run = 0;
    uint32_t o = 0, n = 0;
    while (o < old->count || n < new->count) {
        uint64_t was = o < old->count ? side_entry_key(side, old, o) : 0;
        uint64_t key = n < new->count ? side_entry_key(side, new, n) : 0;
        if (n == new->count || (o < old->count && was < key)) {
            if (!sides_in_runs_cursor(wiped, &run, was)) {
                PUSH(&revision->removals, ((struct removal){.key = was, .table = side->table}));
                revision->header.tables |= bit;
            }
            o++;
            continue;
        }
        const void *row = side_entry_row(side, new, n);
        struct slice text = *side_entry_text(side, new, n);
        n++;
        if (o < old->count && was == key) {
            bool same = !sides_in_runs_cursor(wiped, &run, key)
                        && side->equal(side_entry_row(side, old, o), row)
                        && slice_equal(*side_entry_text(side, old, o), text);
            o++;
            if (same)
                continue;
        }
        struct slice error;
        if (!sides_push_side_row(side, revision, row, text, bit, &error)) {
            self->result = (struct unit_slice_result){.ok = false, .error = error};
            return;
        }
    }
}

// sides.rs:647-662
void sides_pass_side(const struct side *side, struct sides_pass *self) {
    if (sides_accepts_side(side->table) && (self->active_mask & scene_header_table_bit(side->table)) != 0)
        sides_pass_table(side, self, self->commit);
}

// sides.rs:667-674
struct slice sides_refusal(enum scene_table table, uint64_t key, bool removal) {
    struct slice name = scene_table_name(table);
    if (removal)
        return format("removes {} {}, not held; republish whole", name, key);
    return format("{} row of {} has no node; publish it", name, key);
}

// sides.rs:678-684
// Moving views replace these tables on every frame. The others omit the whole-block paths, which
// would add code to every app.
static bool sides_every_frame(const struct side *side) {
#if EXACT_NATIVE
    if (side->table == SCENE_TABLE_TRANSFORM)
        return true;
#endif
    return side->table == SCENE_TABLE_PAINT;
}

// sides.rs:688-701
// A node removal retires all its side rows. A side removal touches just its table.
void scene_sides_remove(struct scene_sides *self, struct removal removal) {
    EACH_SIDE(side) {
        if ((removal.table == side->table || (removal.table == SCENE_TABLE_NODE && side->by_node))
            && !side_unused(side, self))
            side_remove(side, side_of_mut(side, self), removal.key);
    }
}

// sides.rs:705-726
// Take over staged storage that fills an empty table or replaces every key of one that
// changes on every frame.
void scene_sides_merge(struct scene_sides *self, struct scene_sides src) {
    EACH_SIDE(side) {
        if (!side_of(side, &src)->count)
            continue;
        struct side_map *rows = side_of_mut(side, &src);
        struct side_map *held = side_of_mut(side, self);
        bool same_keys = held->count == rows->count;
        for (uint32_t i = 0; same_keys && i < held->count; i++)
            same_keys = side_entry_key(side, held, i) == side_entry_key(side, rows, i);
        if (!held->count || (sides_every_frame(side) && same_keys)) {
            *held = *rows;
            continue;
        }
        for (uint32_t i = 0; i < rows->count; i++)
            side_insert(side, held, side_entry_key(side, rows, i), side_entry_row(side, rows, i),
                        *side_entry_text(side, rows, i));
    }
}

// sides.rs:731-741
// Diff a single rebuilt node's side rows (`now`) against the held tables, recording upserts in `rows`
// and removals in `removals`. Drain the scratch rows used by an in-place edit. Structural
// changes keep their rebuilt rows to install after validation. Count the tables compared.
uint64_t scene_sides_diff_node(const struct scene_sides *self, uint64_t key, bool keep_order,
                               struct scene_sides *now, bool drain, struct scene_sides *rows,
                               struct removal_list *removals) {
    return scene_sides_diff_nodes(self, LIST_OF(struct u64_list, key), keep_order, now, drain, rows,
                                  removals);
}

// sides.rs:744-813
uint64_t scene_sides_diff_nodes(const struct scene_sides *self, struct u64_list keys, bool keep_order,
                                struct scene_sides *now, bool drain, struct scene_sides *rows,
                                struct removal_list *removals) {
    uint64_t compared = 0;
    EACH_SIDE(side) {
        if (!side->by_node || (side_unused(side, self) && side_unused(side, now)))
            continue;
        const struct side_map *held_map = side_of(side, self);
        struct side_map *now_map = side_of_mut(side, now);
        if (!held_map->count && !now_map->count)
            continue;
        if (keep_order && side->table == SCENE_TABLE_PAINT_ORDER) {
            if (drain)
                for (uint32_t k = 0; k < keys.count; k++)
                    side_remove(side, now_map, keys.at[k]);
            continue;
        }
        compared += keys.count;
#if EXACT_CHUNKED_ROWS
        // A block of now-rows that holds exactly these keys, in this order, is taken whole.
        if (sides_every_frame(side) && drain && keys.count > 1 && now_map->count == keys.count) {
            bool same = true;
            for (uint32_t k = 0; same && k < keys.count; k++)
                same = side_entry_key(side, now_map, k) == keys.at[k];
            if (same) {
                for (uint32_t k = 0; k < keys.count; k++) {
                    uint32_t held = side_find(side, held_map, keys.at[k]);
                    if (held == NONE || !side_entries_equal(side, held_map, held, now_map, k))
                        side_insert(side, side_of_mut(side, rows), keys.at[k],
                                    side_entry_row(side, now_map, k), *side_entry_text(side, now_map, k));
                }
                now_map->count = 0;
                continue;
            }
        }
#endif
        for (uint32_t k = 0; k < keys.count; k++) {
            uint64_t key = keys.at[k];
            uint32_t held = side_find(side, held_map, key);
            uint32_t incoming = side_find(side, now_map, key);
            if (incoming != NONE) {
                if (held == NONE || !side_entries_equal(side, held_map, held, now_map, incoming))
                    side_insert(side, side_of_mut(side, rows), key, side_entry_row(side, now_map, incoming),
                                *side_entry_text(side, now_map, incoming));
                if (drain)
                    side_remove_at(side, now_map, incoming);
            } else if (held != NONE) {
                PUSH(removals, removal_new(key, side->table));
            }
        }
    }
    return compared;
}

// sides.rs:817-823
// Remove the rows of departing nodes before installing their replacements.
// Returns the number of candidate keys examined across node tables.
size_t scene_sides_remove_nodes(struct scene_sides *self, struct u32_set gone) {
    if (!gone.count)
        return 0;
    struct u32_list sorted = {};
    EACH (node, gone)
        PUSH(&sorted, *node);
    struct gone_set set = gone_set_from_sorted(sorted);
    return scene_sides_remove_gone(self, &set);
}

// sides.rs:825-861
size_t scene_sides_remove_gone(struct scene_sides *self, const struct gone_set *gone) {
    if (gone_set_is_empty(gone))
        return 0;
    size_t reads = 0;
    EACH_SIDE(side) {
        if (!side->by_node || side_unused(side, self))
            continue;
        struct side_map *held = side_of_mut(side, self);
        if (!held->count)
            continue;
        size_t held_len = held->count, gone_len = gone_set_len(gone);
        reads += held_len < gone_len ? held_len : gone_len;
#if !EXACT_CHUNKED_ROWS
        if (held_len >= gone_len) {
            EACH (node, gone_set_iter(gone))
                side_remove(side, held, *node);
            continue;
        }
#endif
        // Keep the rows whose node stays; the rows of the removed nodes are dropped in one pass.
        uint32_t kept = 0;
        for (uint32_t i = 0; i < held->count; i++) {
            uint64_t key = side_entry_key(side, held, i);
#if EXACT_CHUNKED_ROWS
            // A key above `u32` is no node: the runs hold only `u32` nodes, and the key is not truncated.
            if (key <= UINT32_MAX && gone_set_contains(gone, (uint32_t)key))
#else
            // The retain of the held rows compares the key truncated to `u32`.
            if (gone_set_contains(gone, (uint32_t)key))
#endif
                continue;
            if (kept != i)
                memcpy((char *)held->at + (size_t)kept * side->entry,
                       (char *)held->at + (size_t)i * side->entry, side->entry);
            kept++;
        }
        held->count = kept;
    }
    return reads;
}

// sides.rs:866-909
void sides_pass_table(const struct side *side, struct sides_pass *self, bool commit) {
    struct side_rows *incoming = side_rows(side, self->revision);
    if (self->removal_mask & scene_header_table_bit(side->table)) {
        EACH (r, self->removals) {
            if (r->table != side->table)
                continue;
#if EXACT_CANVAS_MEASURE
            *self->touched += 1;
#endif
            if (commit) {
                side_remove(side, side_of_mut(side, self->held), r->key);
            } else if (side_find(side, side_of(side, self->held), r->key) == NONE
                       || (side->by_node && gone_set_contains(self->gone, (uint32_t)r->key))) {
                self->result = (struct unit_slice_result){.ok = false,
                                                          .error = sides_refusal(side->table, r->key, true)};
                return;
            }
        }
    }
    if (commit) {
        if (!incoming->count)
            return;
#if EXACT_CANVAS_MEASURE
        *self->touched += incoming->count;
#endif
        sides_texts_put(side, (struct sides_texts){self->revision->utf8, self->utf8_str},
                        side_of_mut(side, self->held), incoming);
    } else if (side->by_node && incoming->count) {
        bool missing = false;
        uint64_t first = 0;
        EACH_ROW(row, side, *incoming) {
#if EXACT_CANVAS_MEASURE
            *self->touched += 1;
#endif
            uint64_t k = side_key(side, row);
            if (!self->after(self->after_context, (uint32_t)k)) {
                if (!missing || k < first)
                    first = k;
                missing = true;
            }
        }
        if (missing) {
            self->result =
                (struct unit_slice_result){.ok = false, .error = sides_refusal(side->table, first, false)};
            return;
        }
    }
}
