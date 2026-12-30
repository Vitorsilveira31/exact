// scene/src/stacking.rs
#include "../core/core.h"

// stacking.rs:14-16
bool stacking_inputs_has_effect(struct stacking_inputs self) {
    return !paint_order_own_equal(self.first, (struct paint_order_own){});
}

// stacking.rs:18-20
bool stacking_inputs_own_eq(struct stacking_inputs self, struct stacking_inputs other) {
    return paint_order_own_equal(self.first, other.first);
}

// stacking.rs:24-26
struct stacking stacking_with_capacity(size_t cap) {
    (void)cap;
    return (struct stacking){};
}

// stacking.rs:28-30
void stacking_visit(struct stacking *self, struct stacking_inputs inputs) {
    PUSH(&self->value, {inputs.first, {}});
}

// stacking.rs:34-72
uint64_t stacking_publish(struct stacking self, struct scene_tables *tables) {
    uint64_t comparisons = 0;
    struct u64_scene_paint_order_slice_pair_map *rows = scene_paint_order_of_mut(&tables->sides);
    rows->count = 0;
    // In reverse preorder, each finished subtree leaves one record at the
    // front of the processed suffix. The next parent's children are contiguous
    // in sibling order, even when their host numbers are sparse or reused.
    uint32_t first = self.value.count;
    for (uint32_t index = tables->items.count; index-- > 0;) {
        const struct scene_item *item = &tables->items.at[index];
        if (!item->children.count) {
            first--;
            self.value.at[first] = self.value.at[index];
            continue;
        }
        uint32_t end = first + item->children.count;
        struct paint_order_own_potentials_pair_list children = {self.value.at + first, end - first, 0};
        bool ordered = false;
        for (uint32_t k = 0; k < children.count; k++)
            ordered |= children.at[k].first.order != 0;
        struct potentials pot = {.ordered = ordered};
        struct paint_order_placed_list placed =
            ordered ? paint_order_place_by_order(children) : paint_order_place(children);
        for (uint32_t k = 0; k < item->children.count; k++) {
            uint32_t node = item->children.at[k];
            struct paint_order_own_potentials_pair entry = children.at[k];
            struct paint_order_placed placement = placed.at[k];
            bool holds = placement.isolated || (entry.second.ordered && !entry.first.outside);
            if (placement.rank != 0 || holds || entry.first.policy) {
                struct scene_paint_order row = scene_paint_order_new(node, placement.rank, (uint32_t)holds,
                                                                     (uint32_t)entry.first.policy);
                u64_scene_paint_order_slice_pair_map_put(rows, scene_paint_order_key(row),
                                                         (struct scene_paint_order_slice_pair){row, {}});
            }
            struct child record = {
                .own = entry.first,
                .isolated = placement.isolated,
                .potentials = entry.second,
            };
            struct potentials exports = paint_order_contribution(record);
            pot.z |= exports.z;
            pot.level0 |= exports.level0;
        }
        first = end - 1;
        self.value.at[first] = (struct paint_order_own_potentials_pair){self.value.at[index].first, pot};
        comparisons += 2 * (uint64_t)item->children.count;
    }
    return comparisons;
}

// stacking.rs:90-92
struct scene_stacking_retained_slot_id scene_stacking_retained_slot_id_new(uint64_t *written) {
    return (struct scene_stacking_retained_slot_id){.written = written};
}

// stacking.rs:94-97
void scene_stacking_retained_slot_id_insert(struct scene_stacking_retained_slot_id *self, struct slot_id id,
                                            struct stacking_inputs inputs) {
    slot_id_stacking_inputs_map_put(&self->inputs, id, inputs);
}

// stacking.rs:99-101
void scene_stacking_retained_slot_id_remove(struct scene_stacking_retained_slot_id *self, struct slot_id id) {
    slot_id_stacking_inputs_map_remove(&self->inputs, id, nullptr);
}

// stacking.rs:103-105
struct stacking_inputs_option scene_stacking_retained_slot_id_get(
    const struct scene_stacking_retained_slot_id *self, struct slot_id id) {
    struct stacking_inputs *found = slot_id_stacking_inputs_map_get(self->inputs, id);
    if (!found)
        return (struct stacking_inputs_option){};
    return (struct stacking_inputs_option){true, *found};
}

// stacking.rs:111-113
bool scene_stacking_retained_slot_id_is_empty(const struct scene_stacking_retained_slot_id *self) {
    return self->inputs.count == 0;
}

// stacking.rs:116-119
// Counts the written entries in development builds only.
void scene_stacking_retained_slot_id_count(const struct scene_stacking_retained_slot_id *self,
                                           uint64_t entries) {
    (void)self;
    (void)entries;
}

// stacking.rs:123-126
struct scene_stacking_retained_slot_id scene_stacking_retained_slot_id_clone(
    const struct scene_stacking_retained_slot_id *self) {
    return (struct scene_stacking_retained_slot_id){slot_id_stacking_inputs_map_clone(self->inputs),
                                                    self->written};
}
