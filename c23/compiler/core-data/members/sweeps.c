// engine/core-data/src/members/sweeps.rs
#include "../core-data.h"

LIST(size_sweeps_row_pair_list, struct size_sweeps_row_pair);
MAP(size_sweeps_row_map, size_t, struct sweeps_row, size_order);

// The index that a row carries: the derive's or the resource's, zero for a member.
static size_t row_index(struct sweeps_row row) {
    if (row.kind == SWEEPS_ROW_DERIVE)
        return row.derive;
    return row.kind == SWEEPS_ROW_RESOURCE ? row.resource : 0;
}

// The order of `Row`: by kind, then by the index that the kind carries.
static int row_compare(struct sweeps_row a, struct sweeps_row b) {
    if (a.kind != b.kind)
        return a.kind < b.kind ? -1 : 1;
    size_t x = row_index(a), y = row_index(b);
    return x < y ? -1 : x > y;
}

// The reads of a root binding.
static struct root_reads order_reads(struct root_reads_option (*roots)(void *context, size_t), void *context,
                                     size_t binding) {
    struct root_reads_option reads = roots(context, binding);
    if (!reads.some)
        UNREACHABLE("root binding");
    return reads.value;
}

// The sweep after which every input in `inputs` has settled, for a read at the row `at`.
static size_t order_earliest(struct data *data, const struct plan *plan,
                             struct root_reads_option (*roots)(void *context, size_t), void *context,
                             struct size_size_map settled, struct size_set inputs, struct sweeps_row at) {
    size_t latest = 0;
    EACH (cell, inputs) {
        struct size_sweeps_row_pair_option producer = data_producer(data, plan, *cell, roots, context);
        if (!producer.some)
            continue;
        size_t *done = size_size_map_get(settled, producer.value.first);
        if (!done)
            UNREACHABLE("settled input");
        size_t sweep = *done + (row_compare(producer.value.second, at) >= 0);
        if (sweep > latest)
            latest = sweep;
    }
    return latest;
}

// Whether the members of `live` append: there are more members than ordinals.
static bool order_appends(const struct members_live *live) {
    return live->by_id.count > live->ordinals->count;
}

// Whether a join of `live` reads a cell that a producer gives.
static bool order_joins_produce(struct data *data, const struct plan *plan,
                                struct root_reads_option (*roots)(void *context, size_t), void *context,
                                const struct members_live *live) {
    EACH (cell, *live->join_reads) {
        if (data_producer(data, plan, *cell, roots, context).some)
            return true;
    }
    return false;
}

static size_t order_join_of(struct size_size_map joins, size_t index) {
    size_t *join = size_size_map_get(joins, index);
    return join ? *join : 0;
}

// Sorts the edits by their join, then by their index.
static int order_by_join(void *context, const void *a, const void *b) {
    struct size_size_map joins = *(const struct size_size_map *)context;
    const struct size_members_edit_box_pair *x = a, *y = b;
    size_t join_x = order_join_of(joins, x->first), join_y = order_join_of(joins, y->first);
    if (join_x != join_y)
        return join_x < join_y ? -1 : 1;
    return x->first < y->first ? -1 : x->first > y->first;
}

// sweeps.rs:22-59
struct size_sweeps_row_pair_option data_producer(struct data *self, const struct plan *plan, size_t cell,
                                                 struct root_reads_option (*roots)(void *context, size_t),
                                                 void *context) {
    if (cell < self->local_slots)
        return (struct size_sweeps_row_pair_option){};
    size_t offset = cell - self->local_slots;
    size_t scalar_end = self->resources.count * 4;
    size_t pages_end = scalar_end + plan->resource_pages.count * PAGE_CELLS;
    size_t index;
    if (offset < scalar_end) {
        index = offset / 4;
    } else if (offset < pages_end) {
        index = plan->resource_pages.at[(offset - scalar_end) / PAGE_CELLS].resource;
    } else if (offset - pages_end < self->failure_readers.count) {
        index = self->failure_readers.at[offset - pages_end];
    } else {
        size_t start = pages_end + self->failure_readers.count + plan->mutations.count * 2;
        // From here on a cell is a derive's or one that no root binding reads, such as a
        // landing's: the map below names the derives.
        if (offset < start)
            return (struct size_sweeps_row_pair_option){};
        if (!self->derive_cells.some) {
            struct size_size_size_pair_map derives = {};
            for (size_t binding = 0;; binding++) {
                struct root_reads_option root = roots(context, binding);
                if (!root.some)
                    break;
                if (root.value.derive.some)
                    size_size_size_pair_map_put(
                        &derives, root.value.derive.value.first,
                        (struct size_size_pair){root.value.derive.value.second, binding});
            }
            self->derive_cells = (struct size_size_size_pair_map_option){true, derives};
        }
        struct size_size_pair *found = size_size_size_pair_map_get(self->derive_cells.value, cell);
        if (!found)
            return (struct size_sweeps_row_pair_option){};
        return (struct size_sweeps_row_pair_option){
            true, {found->second, {.kind = SWEEPS_ROW_DERIVE, .derive = found->first}}};
    }
    return (struct size_sweeps_row_pair_option){
        true, {self->resources.at[index].binding, {.kind = SWEEPS_ROW_RESOURCE, .resource = index}}};
}

// sweeps.rs:62-137
void sweeps_order(struct data *data, const struct plan *plan, struct size_members_edit_box_pair_list *edits,
                  struct root_reads_option (*roots)(void *context, size_t), void *context) {
    uint32_t appending = 0;
    EACH (edit, *edits)
        appending += order_appends(&edit->second->live);
    if (appending < 2)
        return;
    bool producing = false;
    EACH (edit, *edits) {
        if (order_appends(&edit->second->live)
            && order_joins_produce(data, plan, roots, context, &edit->second->live)) {
            producing = true;
            break;
        }
    }
    if (!producing)
        return;
    struct size_sweeps_row_pair_list needed = {};
    EACH (edit, *edits) {
        if (order_appends(&edit->second->live))
            PUSH(&needed,
                 ((struct size_sweeps_row_pair){data->resources.at[edit->first].binding,
                                                {.kind = SWEEPS_ROW_RESOURCE, .resource = edit->first}}));
    }
    struct size_members_live_ref_pair_list live_pairs = {};
    EACH (edit, *edits)
        PUSH(&live_pairs, ((struct size_members_live_ref_pair){edit->first, &edit->second->live}));
    struct size_members_live_ref_map candidates = ordered_small_map_size_members_live_ref(live_pairs);
    struct size_sweeps_row_map bindings = {};
    for (;;) {
        struct size_sweeps_row_pair *top = POP(&needed);
        if (!top)
            break;
        struct size_sweeps_row_pair item = *top;
        bool fresh = false;
        *size_sweeps_row_map_entry(&bindings, item.first, &fresh) = item.second;
        if (!fresh)
            continue;
        struct root_reads reads = order_reads(roots, context, item.first);
        EACH (cell, reads.cells) {
            struct size_sweeps_row_pair_option producer = data_producer(data, plan, *cell, roots, context);
            if (producer.some)
                PUSH(&needed, producer.value);
        }
    }
    // Binding order is topological even when declaration order is not.
    struct size_size_map settled = {};
    struct size_size_map joins = {};
    EACH (entry, bindings) {
        size_t binding = entry->key;
        struct sweeps_row row = entry->value;
        struct root_reads all = order_reads(roots, context, binding);
        struct family *family =
            row.kind == SWEEPS_ROW_RESOURCE ? resource_family(&data->resources.at[row.resource]) : nullptr;
        size_t sweep;
        if (family) {
            size_t index = row.resource;
            struct members_live **found = size_members_live_ref_map_get(candidates, index);
            const struct members_live *live = found ? *found : &family->live;
            size_t join = order_earliest(data, plan, roots, context, settled, *live->join_reads, row);
            size_size_map_put(&joins, index, join);
            // An appended row first runs next sweep. The aggregate first runs
            // after every listed member, including when the list is empty.
            size_t member = order_earliest(data, plan, roots, context, settled, all.cells,
                                           (struct sweeps_row){.kind = SWEEPS_ROW_MEMBER});
            size_t after = join + order_appends(live);
            sweep = (after > member ? after : member) + 1;
        } else {
            sweep = order_earliest(data, plan, roots, context, settled, all.cells, row);
            if (all.after_alias && sweep < 1)
                sweep = 1;
        }
        size_size_map_put(&settled, binding, sweep);
    }
    SORT_WITH(edits, order_by_join, &joins);
}
