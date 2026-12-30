// engine/core-plan/src/state/rows/readers.rs
#include "../../core-plan.h"

// readers.rs:16-25
struct slice_list readers_readers_ids(const struct readers_readers *self, size_t cell) {
    const struct ordered_ordered_slice_unit *ids =
        ordered_ordered_size_ordered_ordered_slice_unit_get_size(&self->value, cell);
    return ids ? ordered_ordered_slice_unit_keys(ids) : (struct slice_list){};
}

// readers.rs:32-34
bool readers_readers_contains(const struct readers_readers *self, size_t cell) {
    return ordered_ordered_size_ordered_ordered_slice_unit_contains_key_size(&self->value, cell);
}

// readers.rs:36-38
size_t readers_readers_count(const struct readers_readers *self, size_t cell) {
    const struct ordered_ordered_slice_unit *ids =
        ordered_ordered_size_ordered_ordered_slice_unit_get_size(&self->value, cell);
    return ids ? ordered_ordered_slice_unit_len(ids) : 0;
}

// readers.rs:41-43
struct size_list readers_readers_cells(const struct readers_readers *self) {
    return ordered_ordered_size_ordered_ordered_slice_unit_keys(&self->value);
}

static void readers_edits_push(struct readers_edits *self, size_t cell, struct slice id, bool reads) {
    struct slice_bool_pair_list *ops = size_slice_bool_pair_list_map_entry(&self->value, cell, nullptr);
    PUSH(ops, {id, reads});
}

// readers.rs:56-67
void readers_edits_change(struct readers_edits *self, struct slice id, struct size_set before,
                          struct size_set after) {
    if (!before.count) {
        EACH (cell, after)
            readers_edits_push(self, *cell, id, true);
    } else if (!after.count) {
        EACH (cell, before)
            readers_edits_push(self, *cell, id, false);
    } else {
        // The cells in one of the two sets, in order, each with whether `after` reads it.
        uint32_t i = 0, j = 0;
        while (i < before.count && j < after.count) {
            if (before.at[i] < after.at[j])
                readers_edits_push(self, before.at[i++], id, false);
            else if (after.at[j] < before.at[i])
                readers_edits_push(self, after.at[j++], id, true);
            else {
                i++;
                j++;
            }
        }
        for (; i < before.count; i++)
            readers_edits_push(self, before.at[i], id, false);
        for (; j < after.count; j++)
            readers_edits_push(self, after.at[j], id, true);
    }
}

// readers.rs:69-79
struct readers_readers_option readers_edits_stage(struct readers_edits self,
                                                  const struct readers_readers *base, bool reset) {
    if (!reset && !self.value.count)
        return (struct readers_readers_option){};
    struct readers_readers next = reset ? readers_readers_default() : readers_readers_clone(base);
    readers_edits_apply(self, &next);
    return (struct readers_readers_option){true, next};
}

// readers.rs:81-99
void readers_edits_apply(struct readers_edits self, struct readers_readers *readers) {
    EACH (cell, self.value) {
        const struct ordered_ordered_slice_unit *existing =
            ordered_ordered_size_ordered_ordered_slice_unit_get_size(&readers->value, cell->key);
        bool existed = existing != nullptr;
        struct ordered_ordered_slice_unit ids =
            existed ? ordered_ordered_slice_unit_clone(existing) : ordered_ordered_slice_unit_default();
        EACH (op, cell->value) {
            if (op->second)
                ordered_ordered_slice_unit_insert(&ids, op->first);
            else
                ordered_ordered_slice_unit_remove_slice(&ids, op->first);
        }
        if (!ordered_ordered_slice_unit_is_empty(&ids))
            ordered_ordered_size_ordered_ordered_slice_unit_insert(&readers->value, cell->key, ids);
        else if (existed)
            ordered_ordered_size_ordered_ordered_slice_unit_remove_size(&readers->value, cell->key);
    }
}
