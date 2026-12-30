// engine/core-plan/src/state/rows/install.rs
#include "../../core-plan.h"

// `Vec::with_capacity(n)`: a list with room for `n` elements and none yet.
#define RESERVE(list, n) list_grow((void **)&(list).at, &(list).room, 0, (uint32_t)(n), sizeof *(list).at)

// The nested patches of one occurrence, by their place among its nested regions.
MAP(install_nested_by_at, size_t, struct rows_patch *, size_order);
// The nested patches of each occurrence, by its identity.
MAP(install_nested_edits, struct slice, struct install_nested_by_at, slice_order);

static bool rows_patch_has_live_edits(const struct rows_patch *self);
static struct instances_instances_plan_value rows_patch_staged_live(
    struct rows_patch *self, const struct instances_instances_plan_value *previous, bool alone);
static struct install_order_option core_plan_rows_rows_stage_order(const struct core_plan_rows_rows *self,
                                                                   const struct rows_patch *patch);

// install.rs:48-54
static bool rows_patch_has_live_edits(const struct rows_patch *self) {
    if (self->all_replaced || self->replaced.count || self->dropped.count
        || !instances_instances_plan_value_is_empty(&self->live))
        return true;
    EACH (nested, self->nested)
        if (rows_patch_has_live_edits(&nested->third))
            return true;
    return false;
}

// install.rs:56-58
const struct instances_instances_plan_value *rows_patch_staged_instances(const struct rows_patch *self) {
    return self->staged.live.some ? &self->staged.live.value : nullptr;
}

// install.rs:61-63
struct instances_instances_plan_value_option rows_patch_take_instances(struct rows_patch *self) {
    return TAKE(&self->staged.live);
}

// Applies a patch and then its nested patches, in order, to `live`.
static void rows_patch_apply_live(struct rows_patch *self, struct instances_instances_plan_value *live) {
    instances_instances_plan_value_patch(live, self->replaced, self->dropped, TAKE(&self->live));
    EACH (nested, self->nested)
        rows_patch_apply_live(&nested->third, live);
}

// install.rs:67-84
// The instances after this patch and its nested patches, staged from `previous`, which holds the
// rows' own where they are `alone` and those of other content otherwise.
static struct instances_instances_plan_value rows_patch_staged_live(
    struct rows_patch *self, const struct instances_instances_plan_value *previous, bool alone) {
    if (alone && self->all_replaced && !self->nested.count)
        return TAKE(&self->live);
    struct instances_instances_plan_value live = instances_instances_plan_value_clone(previous);
    rows_patch_apply_live(self, &live);
    return live;
}

// install.rs:89-115
void core_plan_rows_rows_prepare_install(const struct core_plan_rows_rows *self, struct rows_patch *patch,
                                         const struct instances_instances_plan_value *previous, bool alone) {
    if (!patch->kept.count && !patch->nested.count && !patch->order.some && !patch->runs.some
        && !patch->replaced.count && !patch->dropped.count
        && instances_instances_plan_value_is_empty(&patch->live))
        return;
    core_plan_rows_rows_prepare(self, patch);
    if (rows_patch_has_live_edits(patch))
        patch->staged.live = (struct instances_instances_plan_value_option){
            true, rows_patch_staged_live(patch, previous, alone)};
}

// install.rs:118-157
void core_plan_rows_rows_prepare(const struct core_plan_rows_rows *self, struct rows_patch *patch) {
    struct readers_edits readers = {};
    struct readers_edits inner = {};
    struct size_set empty = {};
    EACH (pair, patch->kept) {
        const struct rows_kept *old =
            patch->all_replaced ? nullptr : core_plan_rows_rows_get(self, pair->first);
        const struct rows_kept *fresh = pair->second.some ? &pair->second.value : nullptr;
        const struct size_set *before = old ? old->reads : &empty;
        const struct size_set *after = fresh ? fresh->reads : &empty;
        if (before != after)
            readers_edits_change(&readers, pair->first, *before, *after);
        struct nested_list old_nested = old ? old->nested : (struct nested_list){};
        struct nested_list new_nested = fresh ? fresh->nested : (struct nested_list){};
        if (old_nested.count || new_nested.count)
            readers_edits_change(&inner, pair->first, rows_nested_cells(old_nested),
                                 rows_nested_cells(new_nested));
    }
    struct install_nested_edits nested_edits = {};
    for (uint32_t i = 0; i < patch->nested.count; i++) {
        struct slice_size_rows_patch_triple *nested = &patch->nested.at[i];
        const struct rows_kept *kept = core_plan_rows_rows_get(self, nested->first);
        if (!kept)
            UNREACHABLE("kept occurrence");
        core_plan_rows_rows_prepare(&kept->nested.at[nested->second].rows, &nested->third);
        struct install_nested_by_at *edits =
            install_nested_edits_entry(&nested_edits, nested->first, nullptr);
        install_nested_by_at_put(edits, nested->second, &nested->third);
    }
    EACH (edit, nested_edits) {
        struct size_set before = {}, after = {};
        const struct rows_kept *kept = core_plan_rows_rows_get(self, edit->key);
        if (!kept)
            UNREACHABLE("kept occurrence");
        for (uint32_t at = 0; at < kept->nested.count; at++) {
            const struct nested *n = &kept->nested.at[at];
            core_plan_rows_rows_cells(&n->rows, nullptr, &before);
            struct rows_patch **edited = install_nested_by_at_get(edit->value, at);
            core_plan_rows_rows_cells(&n->rows, edited ? *edited : nullptr, &after);
        }
        readers_edits_change(&inner, kept->identity, before, after);
    }
    patch->staged.readers = readers_edits_stage(readers, &self->readers, patch->all_replaced);
    patch->staged.inner = readers_edits_stage(inner, &self->inner, patch->all_replaced);
    patch->staged.order = core_plan_rows_rows_stage_order(self, patch);
}

// Sorts the entries of the patch by identity.
static int install_entry_by_id(const void *a, const void *b) {
    return slice_order(&((const struct slice_size_pair *)a)->first,
                       &((const struct slice_size_pair *)b)->first);
}

// The index in the patch of the occurrence `id`, when the patch holds it.
static struct size_option install_find(struct slice_size_pair_list entries, struct slice id) {
    uint32_t i = sorted_find(entries.at, entries.count, sizeof *entries.at, &id, slice_order);
    return i == NONE ? (struct size_option){} : (struct size_option){true, entries.at[i].second};
}

// The index in the patch of an occurrence that the turn inserts.
static size_t install_inserted(struct slice_size_pair_list entries, struct slice id) {
    struct size_option found = install_find(entries, id);
    if (!found.some)
        UNREACHABLE("an inserted occurrence");
    return found.value;
}

// The source of an occurrence of the new order: the patch's entry, else its place among the kept rows.
static struct install_source install_source_of(const struct core_plan_rows_rows *self,
                                               struct slice_size_pair_list entries, struct slice id) {
    struct size_option found = install_find(entries, id);
    if (found.some)
        return (struct install_source){INSTALL_SOURCE_PATCH, .patch = found.value};
    return (struct install_source){INSTALL_SOURCE_KEPT, .kept = core_plan_rows_rows_position(self, id)};
}

// Whether `runs` is the single run that keeps the first `len` rows where they stand.
static bool runs_keep_prefix(struct size_size_size_triple_list runs, size_t len) {
    return runs.count == 1 && runs.at[0].first == 0 && runs.at[0].second == 0 && runs.at[0].third == len;
}

// Moves that take each row from `sources`, with the room that the install needs.
static struct moves install_moves_moved(const struct core_plan_rows_rows *self,
                                        struct install_source_list sources) {
    bool reuse = false;
    EACH (source, sources)
        reuse |= source->kind == INSTALL_SOURCE_KEPT;
    struct moves moves = {.kind = MOVES_MOVED};
    if (reuse)
        RESERVE(moves.moved.before, self->kept.count);
    RESERVE(moves.moved.after, sources.count);
    moves.moved.sources = sources;
    return moves;
}

// install.rs:160-265
// The order and positions `patch` leaves, or none where it leaves the order as it is.
static struct install_order_option core_plan_rows_rows_stage_order(const struct core_plan_rows_rows *self,
                                                                   const struct rows_patch *patch) {
    if (!patch->order.some && !patch->runs.some)
        return (struct install_order_option){};
    const struct run_patch *runs = patch->runs.some ? &patch->runs.value : nullptr;
    size_t old = self->kept.count;
    bool need_entries =
        patch->order.some
        || (runs
            && (runs->inserted.count || !runs_keep_prefix(runs->runs, old < runs->len ? old : runs->len)));
    struct slice_size_pair_list entries = {};
    if (need_entries) {
        for (uint32_t j = 0; j < patch->kept.count; j++)
            if (patch->kept.at[j].second.some)
                PUSH(&entries, {patch->kept.at[j].first, j});
        SORT(&entries, install_entry_by_id);
    }
    if (patch->order.some) {
        struct ordered_ordered_slice_size at = ordered_ordered_slice_size_default();
        struct install_source_list sources = {};
        const struct slice_list *order = &patch->order.value;
        bool duplicates = false;
        for (uint32_t i = 0; i < order->count; i++) {
            ordered_ordered_slice_size_insert(&at, order->at[i], i);
            PUSH(&sources, install_source_of(self, entries, order->at[i]));
            duplicates |= order->at[i].length && order->at[i].at[0] == 'd';
        }
        return (struct install_order_option){true, {at, duplicates, install_moves_moved(self, sources)}};
    }
    if (!runs)
        return (struct install_order_option){};
    size_t new = runs->len;
    struct ordered_ordered_slice_size at = ordered_ordered_slice_size_default();
    if (!patch->all_replaced && runs->runs.count) {
        at = ordered_ordered_slice_size_clone(&self->at);
        EACH (pair, patch->kept)
            if (!pair->second.some)
                ordered_ordered_slice_size_remove_slice(&at, pair->first);
    }
    EACH (inserted, runs->inserted)
        ordered_ordered_slice_size_insert(&at, inserted->second, inserted->first);
    size_t len = old < new ? old : new;
    struct moves moves = {};
    if (runs_keep_prefix(runs->runs, len)) {
        struct size_list appended = {};
        RESERVE(appended, new - len);
        appended.count = (uint32_t)(new - len);
        for (uint32_t i = 0; i < appended.count; i++)
            appended.at[i] = 0;
        EACH (inserted, runs->inserted)
            appended.at[inserted->first - len] = install_inserted(entries, inserted->second);
        // Double capacity on growth so repeated appends stay amortized constant time.
        size_t capacity = self->kept.room;
        struct rows_kept_list_option buffer = {};
        if (new > capacity) {
            buffer.some = true;
            RESERVE(buffer.value, new > 2 * old ? new : 2 * old);
        } else if (new < old && state_compact_after_trim(capacity, new)) {
            buffer.some = true;
            RESERVE(buffer.value, new);
        }
        moves = (struct moves){.kind = MOVES_PREFIX, .prefix = {len, appended, buffer}};
    } else {
        struct install_source_list sources = {};
        RESERVE(sources, new);
        sources.count = (uint32_t)new;
        for (uint32_t i = 0; i < sources.count; i++)
            sources.at[i] = (struct install_source){INSTALL_SOURCE_KEPT, .kept = 0};
        for (uint32_t r = 0; r < runs->runs.count; r++) {
            size_t o = runs->runs.at[r].first, n = runs->runs.at[r].second;
            for (size_t k = 0; k < runs->runs.at[r].third; k++) {
                struct slice id = self->kept.at[o + k].identity;
                struct size_option found = install_find(entries, id);
                sources.at[n + k] = found.some
                                        ? (struct install_source){INSTALL_SOURCE_PATCH, .patch = found.value}
                                        : (struct install_source){INSTALL_SOURCE_KEPT, .kept = o + k};
                if (o != n)
                    ordered_ordered_slice_size_insert(&at, id, n + k);
            }
        }
        EACH (inserted, runs->inserted)
            sources.at[inserted->first] = (struct install_source){
                INSTALL_SOURCE_PATCH, .patch = install_inserted(entries, inserted->second)};
        moves = install_moves_moved(self, sources);
    }
    return (struct install_order_option){true, {at, self->duplicates, moves}};
}

// install.rs:268-359
void core_plan_rows_rows_install(struct core_plan_rows_rows *self, struct rows_patch patch,
                                 struct instances_instances_plan_value *live) {
    struct install_staged staged = TAKE(&patch.staged);
    // A full publication replaces every projected position in one commit.
    if (self->projection) {
        if (staged.offsets.some) {
            if (!u32_i16_i16_triple_list_equal(self->projection->offsets, staged.offsets.value)) {
                self->projection->revision++;
                self->projection->offsets = staged.offsets.value;
            }
        } else {
            self->projection = nullptr;
        }
    }
    if (staged.live.some)
        *live = staged.live.value;
    if (staged.readers.some)
        self->readers = staged.readers.value;
    if (staged.inner.some)
        self->inner = staged.inner.value;
    struct slice_rows_kept_option_pair_list fresh = patch.kept;
    if (staged.order.some) {
        struct install_order order = staged.order.value;
        switch (order.moves.kind) {
        case MOVES_PREFIX: {
            size_t len = order.moves.prefix.len;
            if (self->kept.count > len)
                self->kept.count = (uint32_t)len;
            core_plan_rows_rows_replace(self, &fresh, len);
            if (order.moves.prefix.buffer.some) {
                struct rows_kept_list rows = order.moves.prefix.buffer.value;
                EXTEND(&rows, self->kept);
                self->kept = rows;
            }
            EACH (j, order.moves.prefix.entries) {
                struct rows_kept_option taken = TAKE(&fresh.at[*j].second);
                if (!taken.some)
                    UNREACHABLE("an inserted occurrence");
                PUSH(&self->kept, taken.value);
            }
            break;
        }
        case MOVES_MOVED: {
            struct rows_kept_option_list before = order.moves.moved.before;
            struct rows_kept_list after = order.moves.moved.after;
            if (before.room > 0) {
                EACH (kept, self->kept)
                    PUSH(&before, ((struct rows_kept_option){true, *kept}));
                self->kept.count = 0;
            }
            EACH (source, order.moves.moved.sources) {
                struct rows_kept_option *slot = source->kind == INSTALL_SOURCE_KEPT
                                                    ? &before.at[source->kept]
                                                    : &fresh.at[source->patch].second;
                struct rows_kept_option taken = TAKE(slot);
                if (!taken.some)
                    UNREACHABLE("a kept occurrence");
                PUSH(&after, taken.value);
            }
            self->kept = after;
            break;
        }
        }
        self->at = order.at;
        self->duplicates = order.duplicates;
        if (!self->kept.count)
            self->width = (struct size_option){};
    } else {
        core_plan_rows_rows_replace(self, &fresh, SIZE_MAX);
    }
    if (patch.subject.some)
        self->subject = patch.subject.value;
    EACH (row, staged.row_bytes)
        self->kept.at[row->first].bytes = row->second;
    self->bytes = patch.bytes;
    EACH (nested, patch.nested) {
        size_t i = core_plan_rows_rows_position(self, nested->first);
        struct rows_kept *kept = &self->kept.at[i];
        size_t before = kept->nested.at[nested->second].rows.bytes;
        core_plan_rows_rows_install(&kept->nested.at[nested->second].rows, nested->third, live);
        kept->bytes = kept->bytes - before + kept->nested.at[nested->second].rows.bytes;
    }
}

// install.rs:362-370
// Put each rendered occurrence the patch holds where it stands, below `len`.
void core_plan_rows_rows_replace(struct core_plan_rows_rows *self,
                                 struct slice_rows_kept_option_pair_list *fresh, size_t len) {
    EACH (pair, *fresh) {
        struct size_option i = core_ordered_ordered_slice_size_get_slice(&self->at, pair->first);
        if (i.some && i.value < len) {
            struct rows_kept_option kept = TAKE(&pair->second);
            if (kept.some)
                self->kept.at[i.value] = kept.value;
        }
    }
}
