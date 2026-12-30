// scene/src/pixel_grid.rs
#include "scene.h"

static struct f64_x2 pixel_grid_snap_origin(double scale, bool integer, struct f64_x2 parent, float x,
                                            float y);
static void pixel_grid_trim_changed(struct pixel_grid *self);

// pixel_grid.rs:17-26
double pixel_grid_trunc(double value) {
    return trunc(value);
}

// pixel_grid.rs:30-40
double pixel_grid_nearest(double value) {
    // Half a pixel belongs to the next pixel even to the left of the window.
    double t = pixel_grid_trunc(value);
    double fraction = value - t;
    if (fraction >= 0.5)
        return t + 1.;
    if (fraction < -0.5)
        return t - 1.;
    return t + 0.;
}

// The snapping of one coordinate in snap_origin.
static double pixel_grid_snap(double scale, bool integer, double p) {
    if (scale == 2.)
        return p - pixel_grid_nearest(2. * p) * 0.5;
    if (integer)
        return p - pixel_grid_nearest(p);
    return p;
}

// pixel_grid.rs:43-55
static struct f64_x2 pixel_grid_snap_origin(double scale, bool integer, struct f64_x2 parent, float x,
                                            float y) {
    // Discard only translations exact on both the 1/64-point layout grid
    // and the display grid. At 2x, even a half point carries the whole subtree.
    return (struct f64_x2){{pixel_grid_snap(scale, integer, parent.at[0] + x),
                            pixel_grid_snap(scale, integer, parent.at[1] + y)}};
}

// pixel_grid.rs:59-66
struct f64_x2_option pixel_grid_origin(const struct pixel_grid *self, const struct snapshot_snapshot *s,
                                       uint32_t id) {
    struct f64_x2 parent = {{0., 0.}};
    struct u32_option up = snapshot_snapshot_parent(s, id);
    if (up.some) {
        const struct f64_x2 *origin = compact_map_f64_x2_get(&self->origins, up.value);
        if (!origin)
            return (struct f64_x2_option){};
        parent = *origin;
    }
    const struct scene_item *item = snapshot_snapshot_item(s, id);
    if (!item)
        return (struct f64_x2_option){};
    bool integer = self->scale == pixel_grid_trunc(self->scale);
    return (struct f64_x2_option){
        true, pixel_grid_snap_origin(self->scale, integer, parent, item->node.x, item->node.y)};
}

// The origin of a node that is not placed yet, with the origins of the ancestors it lacks.
static void pixel_grid_resolve(struct pixel_grid *self, const struct snapshot_snapshot *s, uint32_t id) {
    if (compact_map_f64_x2_contains_key(&self->origins, id) || !snapshot_snapshot_item(s, id))
        return;
    struct u32_option at = {true, id};
    while (at.some) {
        if (compact_map_f64_x2_contains_key(&self->origins, at.value))
            break;
        PUSH(&self->stack, at.value);
        at = snapshot_snapshot_parent(s, at.value);
    }
    uint32_t *top;
    while ((top = POP(&self->stack))) {
        uint32_t i = *top;
        compact_map_f64_x2_insert(&self->origins, i, pixel_grid_origin(self, s, i).value);
    }
}

// pixel_grid.rs:70-150
struct u32_list pixel_grid_update(struct pixel_grid *self, const struct snapshot_snapshot *s, bool whole,
                                  double scale, struct u32_list dirty, struct u32_list removed) {
    self->changed.count = 0;
    scale = isfinite(scale) && scale > 0. ? scale : 1.;
    if (whole || scale != self->scale) {
        self->scale = scale;
        bool integer = scale == pixel_grid_trunc(scale);
        struct u32_list ids = {};
        EACH (item, s->items.dense)
            PUSH(&ids, item->node.node);
        compact_map_f64_x2_reset_for_whole(&self->origins, item_store_len(&s->items), ids);
        EXTEND(&self->stack, snapshot_snapshot_roots(s));
        uint32_t *top;
        while ((top = POP(&self->stack))) {
            uint32_t id = *top;
            struct f64_x2 parent = {{0., 0.}};
            struct u32_option up = snapshot_snapshot_parent(s, id);
            if (up.some)
                parent = *compact_map_f64_x2_get(&self->origins, up.value);
            const struct scene_item *item = snapshot_snapshot_item(s, id);
            struct f64_x2 xy = pixel_grid_snap_origin(scale, integer, parent, item->node.x, item->node.y);
            compact_map_f64_x2_insert(&self->origins, id, xy);
            if (!whole)
                PUSH(&self->changed, id);
            EXTEND(&self->stack, item->children);
        }
        pixel_grid_trim_changed(self);
        return self->changed;
    }
    EACH (id, removed)
        compact_map_f64_x2_remove(&self->origins, *id);
    // Invalidate before resolving anything. A changed descendant can precede
    // its parent in a delta. Removing an origin also marks the node visited.
    EACH (id, dirty) {
        const struct f64_x2 *origin = compact_map_f64_x2_get(&self->origins, *id);
        struct f64_x2_option before =
            origin ? (struct f64_x2_option){true, *origin} : (struct f64_x2_option){};
        if (!f64_x2_option_equal(before, pixel_grid_origin(self, s, *id)))
            PUSH(&self->stack, *id);
    }
    uint32_t *top;
    while ((top = POP(&self->stack))) {
        uint32_t id = *top;
        if (compact_map_f64_x2_remove(&self->origins, id).some) {
            const struct scene_item *item = snapshot_snapshot_item(s, id);
            if (item) {
                PUSH(&self->changed, id);
                EXTEND(&self->stack, item->children);
            }
        }
    }
    EACH (id, dirty)
        pixel_grid_resolve(self, s, *id);
    EACH (id, self->changed)
        pixel_grid_resolve(self, s, *id);
    pixel_grid_trim_changed(self);
    return self->changed;
}

// pixel_grid.rs:152-156
static void pixel_grid_trim_changed(struct pixel_grid *self) {
    // Only the capacity of the list shrinks.
    (void)self;
}

// The position of a pixel edge, snapped to the display grid.
static double pixel_grid_pixel(double scale, double p) {
    return pixel_grid_nearest(pixel_grid_nearest(p * 64.) * scale / 64.);
}

// pixel_grid.rs:160-175
struct f64_x4 pixel_grid_frame(const struct pixel_grid *self, struct u32_option parent, struct f64_x4 rect) {
    // The rectangle is relative to the actual mount parent, which may skip
    // viewless nodes. Snap both absolute edges before taking their difference.
    double scale = self->scale;
    if (scale == 0.)
        return rect;
    struct f64_x2 origin = {{0., 0.}};
    if (parent.some) {
        const struct f64_x2 *found = compact_map_f64_x2_get(&self->origins, parent.value);
        if (found)
            origin = *found;
    }
    double px = origin.at[0], py = origin.at[1];
    double x = rect.at[0], y = rect.at[1], w = rect.at[2], h = rect.at[3];
    double l = pixel_grid_pixel(scale, px + x), t = pixel_grid_pixel(scale, py + y);
    return (struct f64_x4){{
        (l - pixel_grid_pixel(scale, px)) / scale,
        (t - pixel_grid_pixel(scale, py)) / scale,
        (pixel_grid_pixel(scale, px + x + w) - l) / scale,
        (pixel_grid_pixel(scale, py + y + h) - t) / scale,
    }};
}
