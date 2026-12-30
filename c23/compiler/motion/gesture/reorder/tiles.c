// motion/src/gesture/reorder/tiles.rs
#include "../../motion.h"

#define ROUNDING 1.0

static bool reorder_list_desc_tiles_differ(const struct reorder_list_desc *self, size_t pos);

// The slot at `i`, which panics as Rust's indexing does when there is none.
static const struct reorder_slot *slot_at(const struct reorder_list_desc *self, size_t i) {
    if (i >= self->slots.count)
        panic(format("index out of bounds: the len is {} but the index is {}", self->slots.count, i));
    return &self->slots.at[i];
}

// The index of the slot with `key`, when it is mounted.
static bool slot_index(const struct reorder_list_desc *self, struct slice key, size_t *index) {
    for (size_t i = 0; i < self->slots.count; i++)
        if (slice_equal(self->slots.at[i].key, key)) {
            *index = i;
            return true;
        }
    return false;
}

// The width of the tile at `pos` and the height of its slot.
static struct f64_x2_option tile_size(const struct reorder_list_desc *self, size_t pos) {
    struct f64_x2_option tile = reorder_list_desc_tile(self, pos);
    if (!tile.some)
        return (struct f64_x2_option){};
    return (struct f64_x2_option){true, {{tile.value.at[1], slot_at(self, pos)->height}}};
}

// The top left of the tile at `i` in document coordinates.
static bool nearest_corner(const struct reorder_list_desc *self, size_t i, struct f64_x2 *corner) {
    struct f64_x2_option tile = reorder_list_desc_tile(self, i);
    if (!tile.some)
        return false;
    *corner = (struct f64_x2){{tile.value.at[0], slot_at(self, i)->y}};
    return true;
}

// The slot whose corner is nearest to `point` along `axis`, among the slots of `row` when `on_row`.
static bool nearest_slot(const struct reorder_list_desc *self, size_t current, struct f64_x2 size,
                         struct f64_x2 point, size_t axis, bool on_row, double row, size_t *found) {
    struct f64_x2 corner;
    if (!nearest_corner(self, current, &corner))
        return false;
    double held = corner.at[axis];
    double band = fmin(size.at[axis] * 0.12, 5.0);
    size_t best = current;
    double best_distance = INFINITY;
    for (size_t i = 0; i < self->slots.count; i++) {
        if (!nearest_corner(self, i, &corner))
            return false;
        if (on_row && fabs(corner.at[1] - row) >= ROUNDING)
            continue;
        // The place it has keeps the tile through the band on either side of a midpoint.
        bool stays = fabs(corner.at[axis] - held) < ROUNDING;
        double distance = fabs(corner.at[axis] - point.at[axis]) - (stays ? 2.0 * band : 0.0);
        if (distance < best_distance) {
            best = i;
            best_distance = distance;
        }
    }
    *found = best;
    return true;
}

// tiles.rs:19-27
struct shift shift_new(double x, double y) {
#if !(MOTION_TILES && (!EXACT_CORE_PRODUCT || EXACT_TILE_REORDER))
    (void)x;
#endif
    return (struct shift){
#if MOTION_TILES && (!EXACT_CORE_PRODUCT || EXACT_TILE_REORDER)
        .x = x,
#endif
        .y = y};
}

// tiles.rs:29-34
double shift_x(struct shift self) {
#if MOTION_TILES && (!EXACT_CORE_PRODUCT || EXACT_TILE_REORDER)
    return self.x;
#else
    (void)self;
    return 0.0;
#endif
}

// tiles.rs:38-45
// The list `node` when it is a grid. A build without tiles does not look.
const struct reorder_list_desc *tiles_grid(struct u64_reorder_list_desc_map lists, uint64_t node) {
#if MOTION_TILES && (!EXACT_CORE_PRODUCT || EXACT_TILE_REORDER)
    const struct reorder_list_desc *list = u64_reorder_list_desc_map_get(lists, node);
    return list && reorder_list_desc_is_grid(list) ? list : nullptr;
#else
    (void)lists;
    (void)node;
    return nullptr;
#endif
}

// tiles.rs:48-53
struct f64_x2_list reorder_list_desc_tiles(const struct reorder_list_desc *self) {
#if MOTION_TILES && (!EXACT_CORE_PRODUCT || EXACT_TILE_REORDER)
    return self->tiles;
#else
    (void)self;
    return (struct f64_x2_list){};
#endif
}

// tiles.rs:55-57
bool reorder_list_desc_is_grid(const struct reorder_list_desc *self) {
#if MOTION_TILES && (!EXACT_CORE_PRODUCT || EXACT_TILE_REORDER)
    return self->tiles.count != 0;
#else
    (void)self;
    return false;
#endif
}

// tiles.rs:60-62
// The left edge and width of the tile at `pos`.
struct f64_x2_option reorder_list_desc_tile(const struct reorder_list_desc *self, size_t pos) {
#if MOTION_TILES && (!EXACT_CORE_PRODUCT || EXACT_TILE_REORDER)
    if (pos >= self->tiles.count)
        return (struct f64_x2_option){};
    return (struct f64_x2_option){true, self->tiles.at[pos]};
#else
    (void)self;
    (void)pos;
    return (struct f64_x2_option){};
#endif
}

// tiles.rs:65-71
// The place of the tile `held`, and the one it takes in front of `before`.
struct size_size_pair_option reorder_list_desc_place(const struct reorder_list_desc *self, struct slice held,
                                                     struct slice_option before) {
    size_t from;
    if (!slot_index(self, held, &from))
        return (struct size_size_pair_option){};
    // The neighbour can leave during the drag. The tile then goes back to its own place.
    size_t to = self->slots.count;
    if (before.some && !slot_index(self, before.value, &to))
        to = from;
    return (struct size_size_pair_option){true, {from, to > from ? to - 1 : to}};
}

// tiles.rs:75-111
// The gap at the box nearest to a tile with its top left at `point`, in document
// coordinates. A grid with a tile that is not mounted has no answer.
struct slice_option_option reorder_list_desc_nearest_gap(const struct reorder_list_desc *self,
                                                         struct slice held, struct slice_option before,
                                                         struct f64_x2 point) {
    struct size_size_pair_option placed = reorder_list_desc_place(self, held, before);
    if (!placed.some)
        return (struct slice_option_option){};
    size_t from = placed.value.first, current = placed.value.second;
    if (self->slots.count != self->total_count || reorder_list_desc_tiles_differ(self, from))
        return (struct slice_option_option){};
    // Choose the row first. A short last row owns the space past its last tile.
    struct f64_x2_option from_tile = tile_size(self, from);
    if (!from_tile.some)
        return (struct slice_option_option){};
    size_t row_slot, to;
    if (!nearest_slot(self, current, from_tile.value, point, 1, false, 0.0, &row_slot))
        return (struct slice_option_option){};
    struct f64_x2 corner;
    if (!nearest_corner(self, row_slot, &corner))
        return (struct slice_option_option){};
    if (!nearest_slot(self, current, from_tile.value, point, 0, true, corner.at[1], &to))
        return (struct slice_option_option){};
    size_t next = to < from ? to : to + 1;
    if (next < self->slots.count)
        return (struct slice_option_option){true, {true, slot_at(self, next)->key}};
    return (struct slice_option_option){true, {}};
}

// tiles.rs:114-123
// Whether a tile has another size than the one at `pos`, so that boxes cannot be exchanged.
static bool reorder_list_desc_tiles_differ(const struct reorder_list_desc *self, size_t pos) {
    struct f64_x2_option own = tile_size(self, pos);
    for (size_t i = 0; i < self->slots.count; i++) {
        struct f64_x2_option other = tile_size(self, i);
        if (!own.some || !other.some)
            return true;
        if (fabs(own.value.at[0] - other.value.at[0]) >= ROUNDING
            || fabs(own.value.at[1] - other.value.at[1]) >= ROUNDING)
            return true;
    }
    return false;
}

// tiles.rs:126-143
// How far each other tile moves when `held` goes in front of `before`.
struct u64_shift_map reorder_list_desc_make_room(const struct reorder_list_desc *self, struct slice held,
                                                 struct slice_option before) {
    struct u64_shift_map out = {};
    struct size_size_pair_option placed = reorder_list_desc_place(self, held, before);
    if (!placed.some)
        return out;
    size_t from = placed.value.first, to = placed.value.second;
    for (size_t i = 0; i < self->slots.count; i++) {
        size_t next;
        if (i > from && i <= to)
            next = i - 1;
        else if (i < from && i >= to)
            next = i + 1;
        else
            continue;
        struct f64_x4 here = reorder_list_desc_slot_rect(self, i);
        struct f64_x4 there = reorder_list_desc_slot_rect(self, next);
        struct shift shift = shift_new(there.at[0] - here.at[0], there.at[1] - here.at[1]);
        u64_shift_map_put(&out, slot_at(self, i)->row_node, shift);
    }
    return out;
}
