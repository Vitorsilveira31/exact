// engine/core-plan/src/state/rows/runs.rs
#include "../../core-plan.h"

static struct bool_list runs_steady_runs(struct size_size_size_triple_list runs);
static struct bool_list runs_mark_subsequence(struct size_list back, struct size_option at);

// runs.rs:14-19
struct size_option run_patch_map_old(const struct run_patch *self, size_t old_idx) {
    for (uint32_t i = 0; i < self->runs.count; i++) {
        const struct size_size_size_triple *run = &self->runs.at[i];
        if (old_idx >= run->first && old_idx < run->first + run->third)
            return (struct size_option){true, run->second + (old_idx - run->first)};
    }
    return (struct size_option){};
}

// runs.rs:22-28
struct size_option run_patch_index_of(const struct run_patch *self, struct slice id,
                                      const struct ordered_ordered_slice_size *old_at) {
    EACH (pair, self->inserted) {
        if (slice_equal(pair->second, id))
            return (struct size_option){true, pair->first};
    }
    struct size_option old = core_ordered_ordered_slice_size_get_slice(old_at, id);
    if (!old.some)
        return (struct size_option){};
    return run_patch_map_old(self, old.value);
}

// runs.rs:31-42
struct slice_list run_patch_identities(const struct run_patch *self, struct rows_kept_list kept) {
    struct slice_list out = {};
    for (size_t i = 0; i < self->len; i++)
        PUSH(&out, (struct slice){});
    for (uint32_t i = 0; i < self->runs.count; i++) {
        const struct size_size_size_triple *run = &self->runs.at[i];
        for (size_t k = 0; k < run->third; k++)
            out.at[run->second + k] = kept.at[run->first + k].identity;
    }
    EACH (pair, self->inserted) {
        out.at[pair->first] = pair->second;
    }
    return out;
}

// runs.rs:47-66
// Weighted longest strictly increasing subsequence of runs (ordered by `new_start`), maximizing
// the number of surviving rows that stay in place without moving.
static struct bool_list runs_steady_runs(struct size_size_size_triple_list runs) {
    size_t m = runs.count;
    struct size_list weight = {}, prev = {};
    for (size_t i = 0; i < m; i++) {
        PUSH(&weight, 0);
        PUSH(&prev, SIZE_MAX);
    }
    struct size_option best = {};
    for (size_t i = 0; i < m; i++) {
        size_t oi = runs.at[i].first, li = runs.at[i].third;
        weight.at[i] = li;
        for (size_t j = 0; j < i; j++) {
            if (runs.at[j].first < oi && weight.at[j] + li > weight.at[i]) {
                weight.at[i] = weight.at[j] + li;
                prev.at[i] = j;
            }
        }
        if (!best.some || weight.at[i] > weight.at[best.value])
            best = (struct size_option){true, i};
    }
    return runs_mark_subsequence(prev, best);
}

static int runs_order_by_new(const void *a, const void *b) {
    const struct size_size_size_triple *x = a, *y = b;
    return (x->second > y->second) - (x->second < y->second);
}

static int runs_order_by_old(const void *a, const void *b) {
    const struct size_size_size_triple *x = a, *y = b;
    return (x->first > y->first) - (x->first < y->first);
}

static struct tree_placed_plan_value runs_placed_delete(struct slot_id id) {
    return (struct tree_placed_plan_value){.kind = TREE_PLACED_PLAN_VALUE_DELETE, .delete = id};
}

static struct tree_placed_plan_value runs_placed_move(struct slot_id id, uint32_t to) {
    return (struct tree_placed_plan_value){.kind = TREE_PLACED_PLAN_VALUE_MOVE, .move = {id, to}};
}

// The state the `remove_old` closure of `structure_runs` captures.
struct runs_removal {
    const struct core_plan_rows_rows *self;
    const struct core_turn *turn;
    struct recurring *kept_tracker;
    bool has_live;
    struct rows_patch *patch;
    struct tree_placed_plan_value_list *edits;
    size_t len;
};

// Remove the surviving occurrence `j` of the kept order.
static void runs_remove_old(struct runs_removal *r, size_t j) {
    recurring_visit(r->kept_tracker);
    const struct rows_kept *k = &r->self->kept.at[j];
    EACH (slot, k->slots) {
        rows_subtree(r->turn, *slot, &r->patch->dropped);
        PUSH(r->edits, runs_placed_delete(*slot));
    }
    r->len--;
    if (r->has_live)
        PUSH(&r->patch->replaced, template_address(r->self->path, k->identity));
    PUSH(&r->patch->kept, ((struct slice_rows_kept_option_pair){k->identity, {}}));
}

static bool runs_present_sorted(struct size_option_list values) {
    bool have = false;
    size_t previous = 0;
    EACH (v, values) {
        if (!v->some)
            continue;
        if (have && v->value < previous)
            return false;
        have = true;
        previous = v->value;
    }
    return true;
}

// Emit order edits from surviving runs without visiting unchanged survivors.
struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_pair
core_plan_rows_rows_structure_runs(const struct core_plan_rows_rows *self, const struct core_turn *turn,
                                   struct size_size_size_triple_list runs, size_t new_len,
                                   struct size_template_keyed_pair_list keyed, struct recurring *kept_tracker,
                                   bool has_live, struct rows_patch *patch) {
    // Combine unchanged surviving runs with any updated rows whose identity already stands in `self.at`,
    // coalescing adjacent runs so tail edits stay O(1).
    struct size_size_size_triple_list all_runs = {};
    EXTEND(&all_runs, runs);
    struct size_slice_pair_list inserted = {};
    EACH (pair, keyed) {
        size_t idx = pair->first;
        const struct template_keyed *k = &pair->second;
        struct size_option old = core_ordered_ordered_slice_size_get_slice(&self->at, k->identity);
        if (old.some) {
            recurring_visit(kept_tracker);
            PUSH(&all_runs, ((struct size_size_size_triple){old.value, idx, 1}));
        } else {
            PUSH(&inserted, ((struct size_slice_pair){idx, k->identity}));
        }
    }
    SORT(&all_runs, runs_order_by_new);
    uint32_t merged = 0;
    for (uint32_t i = 1; i < all_runs.count; i++) {
        struct size_size_size_triple *prev = &all_runs.at[merged];
        const struct size_size_size_triple *next = &all_runs.at[i];
        if (prev->first + prev->third == next->first && prev->second + prev->third == next->second)
            prev->third += next->third;
        else
            all_runs.at[++merged] = *next;
    }
    if (all_runs.count)
        all_runs.count = merged + 1;

    bool ordered = true;
    for (uint32_t i = 1; i < all_runs.count; i++) {
        if (all_runs.at[i - 1].first >= all_runs.at[i].first)
            ordered = false;
    }
    struct size_size_size_triple_list by_old = all_runs;
    if (!ordered) {
        by_old = COPY(all_runs);
        SORT(&by_old, runs_order_by_old);
    }
    struct tree_placed_plan_value_list edits = {};
    struct size_tree_placed_plan_value_pair_list placed = {};
    struct runs_removal removal = {self, turn, kept_tracker, has_live, patch, &edits, self->kept.count};
    size_t cursor = 0;
    for (uint32_t i = 0; i < by_old.count; i++) {
        size_t o = by_old.at[i].first, l = by_old.at[i].third;
        for (size_t j = cursor; j < o; j++)
            runs_remove_old(&removal, j);
        cursor = o + l;
    }
    for (size_t j = cursor; j < self->kept.count; j++)
        runs_remove_old(&removal, j);
    patch->all_replaced = all_runs.count == 0 && self->kept.count != 0;
    if (!ordered) {
        struct bool_list steady = runs_steady_runs(all_runs);
        for (uint32_t i = 0; i < all_runs.count; i++) {
            if (steady.at[i])
                continue;
            size_t o = all_runs.at[i].first, n = all_runs.at[i].second, l = all_runs.at[i].third;
            for (size_t k = 0; k < l; k++) {
                recurring_visit(kept_tracker);
                struct slot_id id = self->kept.at[o + k].slots.at[0];
                size_t to = n + k;
                PUSH(&edits, runs_placed_move(id, self->before + (uint32_t)removal.len - 1));
                uint32_t at = self->before + (uint32_t)to;
                PUSH(&placed, ((struct size_tree_placed_plan_value_pair){to, runs_placed_move(id, at)}));
            }
        }
    }
    patch->runs = (struct run_patch_option){true, {all_runs, new_len, inserted}};
    return (struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_pair){edits, placed};
}

// The order edits that take the kept order to `items`' (one row per occurrence): the removals and
// the moved rows taken to the end, which apply first, then each moved row with the index it is
// placed at. Rows on a longest increasing run of old positions stay where they are.
struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_size_option_list_triple
core_plan_rows_rows_structure(const struct core_plan_rows_rows *self, const struct core_turn *turn,
                              struct template_keyed_list items, bool has_live, struct rows_patch *patch) {
    struct size_option_list survivors = {};
    EACH (k, items) {
        PUSH(&survivors, core_ordered_ordered_slice_size_get_slice(&self->at, k->identity));
    }
    struct bool_list kept_old = {};
    for (uint32_t i = 0; i < self->kept.count; i++)
        PUSH(&kept_old, false);
    EACH (s, survivors) {
        if (s->some)
            kept_old.at[s->value] = true;
    }
    struct tree_placed_plan_value_list edits = {};
    struct size_tree_placed_plan_value_pair_list placed = {};
    size_t len = self->kept.count;
    for (uint32_t j = 0; j < self->kept.count; j++) {
        if (kept_old.at[j])
            continue;
        const struct rows_kept *kept = &self->kept.at[j];
        EACH (slot, kept->slots) {
            rows_subtree(turn, *slot, &patch->dropped);
            PUSH(&edits, runs_placed_delete(*slot));
        }
        len--;
        if (has_live)
            PUSH(&patch->replaced, template_address(self->path, kept->identity));
        PUSH(&patch->kept, ((struct slice_rows_kept_option_pair){kept->identity, {}}));
    }
    patch->all_replaced = len == 0 && self->kept.count != 0;
    if (!runs_present_sorted(survivors)) {
        struct bool_list steady = runs_increasing(survivors);
        for (uint32_t i = 0; i < survivors.count; i++) {
            struct size_option s = survivors.at[i];
            if (s.some && !steady.at[i]) {
                struct slot_id id = self->kept.at[s.value].slots.at[0];
                PUSH(&edits, runs_placed_move(id, self->before + (uint32_t)len - 1));
                uint32_t at = self->before + i;
                PUSH(&placed, ((struct size_tree_placed_plan_value_pair){i, runs_placed_move(id, at)}));
            }
        }
    }
    struct slice_list order = {};
    for (uint32_t i = 0; i < items.count; i++) {
        struct size_option old = survivors.at[i];
        PUSH(&order, old.some ? self->kept.at[old.value].identity : items.at[i].identity);
    }
    patch->order = (struct slice_list_option){true, order};
    return (struct tree_placed_plan_value_list_size_tree_placed_plan_value_pair_list_size_option_list_triple){
        edits, placed, survivors};
}

// For each entry, whether it lies on one longest strictly increasing run of the present values,
// found by patience sorting.
struct bool_list runs_increasing(struct size_option_list values) {
    struct size_list tails = {}, back = {};
    for (uint32_t i = 0; i < values.count; i++)
        PUSH(&back, SIZE_MAX);
    for (uint32_t i = 0; i < values.count; i++) {
        if (!values.at[i].some)
            continue;
        size_t v = values.at[i].value;
        uint32_t low = 0, high = tails.count;
        while (low < high) {
            uint32_t mid = low + (high - low) / 2;
            if (values.at[tails.at[mid]].value < v)
                low = mid + 1;
            else
                high = mid;
        }
        if (low > 0)
            back.at[i] = tails.at[low - 1];
        if (low == tails.count)
            PUSH(&tails, i);
        else
            tails.at[low] = i;
    }
    struct size_option last = {};
    if (tails.count)
        last = (struct size_option){true, tails.at[tails.count - 1]};
    return runs_mark_subsequence(back, last);
}

static struct bool_list runs_mark_subsequence(struct size_list back, struct size_option at) {
    struct bool_list on = {};
    for (uint32_t i = 0; i < back.count; i++)
        PUSH(&on, false);
    while (at.some) {
        size_t i = at.value;
        on.at[i] = true;
        at = back.at[i] != SIZE_MAX ? (struct size_option){true, back.at[i]} : (struct size_option){};
    }
    return on;
}

// runs.rs:257-260
struct slice_option recurring_identity(struct recurring *self, size_t index, const struct plan_value *key) {
    if (index >= self->first->kept.count)
        return (struct slice_option){};
    const struct rows_kept *k = &self->first->kept.at[index];
    if (!core_eval_equivalent(&k->key, key))
        return (struct slice_option){};
    return (struct slice_option){true, k->identity};
}

// runs.rs:261-265
struct size_option recurring_stands(struct recurring *self, size_t index, const struct plan_value *item) {
    if (index >= self->first->kept.count)
        return (struct size_option){};
    const struct rows_kept *k = &self->first->kept.at[index];
    recurring_visit(self);
    if (k->own && core_eval_same(&k->item, item))
        return (struct size_option){true, k->key_bytes};
    return (struct size_option){};
}

// runs.rs:266-269
struct slice recurring_at(struct recurring *self, size_t index) {
    recurring_visit(self);
    return self->first->kept.at[index].identity;
}

// runs.rs:270-273
struct size_option recurring_unique_len(struct recurring *self, bool appending) {
    const struct core_plan_rows_rows *rows = self->first;
    bool unique =
        !rows->duplicates && rows->width.some && rows->width.value == 1 && (appending || !rows->positions);
    return unique ? (struct size_option){true, rows->kept.count} : (struct size_option){};
}

// runs.rs:274-276
struct size_option recurring_identity_index(struct recurring *self, struct slice id) {
    return core_ordered_ordered_slice_size_get_slice(&self->first->at, id);
}
