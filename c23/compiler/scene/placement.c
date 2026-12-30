// scene/src/placement.rs
#include "../core/core.h"

// The origins and placements of the nodes of one walk, by slot.
MAP(slot_id_f64_x2_map, struct slot_id, struct f64_x2, slot_id_order);
MAP(slot_id_placement_map, struct slot_id, struct scene_placement_placement, slot_id_order);

// placement.rs:8-49
struct slice_f64_x4_map_slice_f64_x4_map_pair scene_tables_action_frames(
    const struct scene_tables *self,
    struct slot_id_slot_id_option_slice_option_f64_x2_tuple_option (*read)(void *context,
                                                                           const struct scene_node *),
    void *context) {
    // Project layout and transformed frames in scene order. The engine supplies the
    // live slot, parent, authored name and scroll travel for each mounted node.
    struct slice_f64_x4_map layout = {};
    struct slice_f64_x4_map transformed = {};
    struct slot_id_f64_x2_map origins = {};
    struct slot_id_placement_map placements = {};
    EACH (item, self->items) {
        const struct scene_node *node = &item->node;
        struct slot_id_slot_id_option_slice_option_f64_x2_tuple_option row = read(context, node);
        if (!row.some)
            continue;
        struct slot_id key = row.value.first;
        struct slot_id_option parent = row.value.second;
        struct slice_option name = row.value.third;
        struct f64_x2 offset = row.value.fourth;
        if (name.some && !name.value.length)
            name = (struct slice_option){};
        // Only a named node has a frame, and only a parent places others.
        if (!name.some && !item->children.count)
            continue;
        struct f64_x2 parent_origin = {{0., 0.}};
        if (parent.some) {
            const struct f64_x2 *found = slot_id_f64_x2_map_get(origins, parent.value);
            if (found)
                parent_origin = *found;
        }
        double width = node->width, height = node->height;
        double x = parent_origin.at[0] + node->x, y = parent_origin.at[1] + node->y;
        struct scene_placement_placement_option ancestor = {};
        if (parent.some) {
            const struct scene_placement_placement *found =
                slot_id_placement_map_get(placements, parent.value);
            if (found)
                ancestor = (struct scene_placement_placement_option){true, *found};
        }
        struct scene_placement_placement_option placement =
            scene_sides_placement(&self->sides, ancestor, node, (struct f64_x2){{x, y}});
        if (name.some) {
            struct f64_x4 rect = {{x, y, width, height}};
            struct f64_x4 bounds = {};
            bool moved = false;
            if (placement.some) {
                bounds = scene_placement_placement_frame(&placement.value, width, height);
                moved = !f64_x4_equal(&bounds, &rect);
            }
            if (moved)
                slice_f64_x4_map_put(&transformed, name.value, bounds);
            else
                slice_f64_x4_map_remove(&transformed, name.value, nullptr);
            slice_f64_x4_map_put(&layout, name.value, rect);
        }
        // Only descendants travel with the document, in the port's own axes.
        slot_id_f64_x2_map_put(&origins, key, (struct f64_x2){{x - offset.at[0], y - offset.at[1]}});
        if (placement.some) {
            scene_placement_placement_shift(&placement.value, -offset.at[0], -offset.at[1]);
            slot_id_placement_map_put(&placements, key, placement.value);
        }
    }
    return (struct slice_f64_x4_map_slice_f64_x4_map_pair){layout, transformed};
}

// placement.rs:54-77
struct f64_x2_option snapshot_snapshot_press_offset(const struct snapshot_snapshot *self, uint32_t node,
                                                    struct f64_x2 arg2,
                                                    struct f64_x2 (*travel)(void *context, uint32_t),
                                                    void *context) {
    // Undo the displayed placement, including each ancestor's scroll in its own axes.
    struct u32_list path = {};
    struct u32_option at = {true, node};
    while (at.some) {
        PUSH(&path, at.value);
        at = snapshot_snapshot_parent(self, at.value);
    }
    struct scene_placement_placement map = scene_placement_placement_at(0., 0.);
    for (uint32_t i = path.count; i-- > 0;) {
        uint32_t id = path.at[i];
        const struct scene_item *item = snapshot_snapshot_item(self, id);
        if (!item)
            return (struct f64_x2_option){};
        struct scene_placement_placement_option next =
            scene_sides_placement(&self->sides, (struct scene_placement_placement_option){true, map},
                                  &item->node, (struct f64_x2){{0., 0.}});
        if (!next.some)
            return (struct f64_x2_option){};
        map = next.value;
        if (id != node && (item->node.flags & SCROLLS) != 0) {
            struct f64_x2 travel_by = travel(context, id);
            scene_placement_placement_shift(&map, -travel_by.at[0], -travel_by.at[1]);
        }
    }
    double a = map.axes.at[0], b = map.axes.at[1], c = map.axes.at[2], d = map.axes.at[3];
    double det = a * d - b * c;
    double u = arg2.at[0] - map.origin.at[0], v = arg2.at[1] - map.origin.at[1];
    struct f64_x2 edge = snapshot_snapshot_padding_edge(self, node);
    struct f64_x2 offset = {{(u * d - v * c) / det - edge.at[0], (v * a - u * b) / det - edge.at[1]}};
    if (!isfinite(offset.at[0]) || !isfinite(offset.at[1]))
        return (struct f64_x2_option){};
    return (struct f64_x2_option){true, offset};
}

// placement.rs:89-91
struct scene_placement_placement scene_placement_placement_at(double x, double y) {
    return (struct scene_placement_placement){.origin = {{x, y}}, .axes = {{1., 0., 0., 1.}}};
}

// placement.rs:93-96
struct f64_x2 scene_placement_placement_vector(const struct scene_placement_placement *self, double x,
                                               double y) {
    double a = self->axes.at[0], b = self->axes.at[1], c = self->axes.at[2], d = self->axes.at[3];
    return (struct f64_x2){{a * x + c * y, b * x + d * y}};
}

// placement.rs:98-102
void scene_placement_placement_shift(struct scene_placement_placement *self, double x, double y) {
    struct f64_x2 delta = scene_placement_placement_vector(self, x, y);
    self->origin.at[0] += delta.at[0];
    self->origin.at[1] += delta.at[1];
}

#if EXACT_NATIVE
// placement.rs:105-131
void scene_placement_placement_transform(struct scene_placement_placement *self, const struct transform *row,
                                         double width, double height) {
    double tx = row->tx + row->tx_pct * 0.01 * width;
    double ty = row->ty + row->ty_pct * 0.01 * height;
    scene_placement_placement_shift(self, tx, ty);
    if (row->angle == 0. && row->scale == 1. && row->scale_y == 1.)
        return;
    // The published translation already includes any noncentral scale pivot.
    struct f64_x2 half = scene_placement_placement_vector(self, width / 2., height / 2.);
    if (row->angle != 0.) {
        // Project the axis rotation onto the layer plane.
        double axis[3] = {row->axis_x, row->axis_y, row->axis_z};
        double length = sqrt(axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
        double ux = axis[0] / length, uy = axis[1] / length, uz = axis[2] / length;
        double radians = fmod(row->angle, 360.) * (3.14159265358979323846 / 180.);
        double sin_a = sin(radians), cos_a = cos(radians);
        double k = 1. - cos_a;
        struct f64_x2 ab =
            scene_placement_placement_vector(self, cos_a + k * ux * ux, k * ux * uy + sin_a * uz);
        struct f64_x2 cd =
            scene_placement_placement_vector(self, k * ux * uy - sin_a * uz, cos_a + k * uy * uy);
        self->axes = (struct f64_x4){{ab.at[0], ab.at[1], cd.at[0], cd.at[1]}};
    }
    double a = self->axes.at[0], b = self->axes.at[1], c = self->axes.at[2], d = self->axes.at[3];
    double sx = row->scale, sy = row->scale_y;
    self->axes = (struct f64_x4){{sx * a, sx * b, sy * c, sy * d}};
    struct f64_x2 next = scene_placement_placement_vector(self, width / 2., height / 2.);
    self->origin.at[0] += half.at[0] - next.at[0];
    self->origin.at[1] += half.at[1] - next.at[1];
}
#endif

// placement.rs:133-143
struct f64_x4 scene_placement_placement_frame(const struct scene_placement_placement *self, double width,
                                              double height) {
    double a = self->axes.at[0], b = self->axes.at[1], c = self->axes.at[2], d = self->axes.at[3];
    double ax = a * width, ay = b * width;
    double bx = c * height, by = d * height;
    return (struct f64_x4){{
        self->origin.at[0] + fmin(ax, 0.) + fmin(bx, 0.),
        self->origin.at[1] + fmin(ay, 0.) + fmin(by, 0.),
        fabs(ax) + fabs(bx),
        fabs(ay) + fabs(by),
    }};
}

// placement.rs:149-177
struct scene_placement_placement_option scene_sides_placement(
    const struct scene_sides *self, struct scene_placement_placement_option placement,
    const struct scene_node *node, struct f64_x2 arg3) {
    // Compose a mounted node with its parent's transformed axes. The caller
    // supplies the layout origin, including scroll travel up to this node.
#if EXACT_NATIVE
    double x = arg3.at[0], y = arg3.at[1];
#else
    (void)self;
    (void)arg3;
#endif
    double dx = node->x, dy = node->y;
#if EXACT_NATIVE
    double width = node->width, height = node->height;
#endif
    if (placement.some)
        scene_placement_placement_shift(&placement.value, dx, dy);
#if EXACT_NATIVE
    const struct transform_slice_pair *found = u64_transform_slice_pair_map_get(self->transforms, node->node);
    // A row can carry just the transition policy.
    if (found) {
        const struct transform *row = &found->first;
        bool scaled = row->scale == 1. && row->scale_y == 1.;
        bool moved = row->tx == 0. && row->ty == 0. && row->tx_pct == 0. && row->ty_pct == 0.;
        if (!scaled || row->angle != 0. || !moved) {
            if (!placement.some)
                placement =
                    (struct scene_placement_placement_option){true, scene_placement_placement_at(x, y)};
            scene_placement_placement_transform(&placement.value, row, width, height);
        }
    }
#endif
    return placement;
}
