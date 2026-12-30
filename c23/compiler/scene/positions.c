// scene/src/positions.rs
#include "scene.h"

enum : uint64_t { POSITIONS_TRANSFORM = 137438953472ull };

void scene_sides_move_views(struct scene_sides *self, struct scene_position_list positions);

#if EXACT_NATIVE
// positions.rs:44-70
bool snapshot_snapshot_apply_positions(struct snapshot_snapshot *self, const struct scene_revision *r,
                                       struct slice *error) {
    if (r->header.whole != 0 || r->header.tables != POSITIONS_TRANSFORM
        || r->header.roots != self->roots.count || !u32_list_equal(r->children, self->roots)
        || scene_revision_size(r)
               != sizeof(struct scene_header) + r->children.count * sizeof *r->children.at
                      + r->positions.count * sizeof *r->positions.at) {
        *error = TEXT("send positions alone against the held roots");
        return false;
    }
    uint32_t previous = 0;
    EACH (p, r->positions) {
        if (p->node <= previous || !isfinite(p->tx) || !isfinite(p->ty)
            || !snapshot_snapshot_item(self, p->node)) {
            *error = TEXT("send finite translations in increasing mounted node order");
            return false;
        }
        previous = p->node;
    }
    scene_sides_move_views(&self->sides, r->positions);
    self->header = r->header;
    return true;
}

// positions.rs:74-80
void scene_position_install(struct scene_position self, struct u64_transform_slice_pair_map *rows) {
    if (self.tx == 0. && self.ty == 0.)
        u64_transform_slice_pair_map_remove(rows, self.node, nullptr);
    else
        u64_transform_slice_pair_map_put(
            rows, self.node, (struct transform_slice_pair){scene_position_transform(self), TEXT("")});
}

// positions.rs:81-91
struct transform scene_position_transform(struct scene_position self) {
    return (struct transform){
        .node = self.node, .tx = self.tx, .ty = self.ty, .scale = 1., .scale_y = 1., .axis_z = 1.};
}

// positions.rs:95-122
void scene_sides_move_views(struct scene_sides *self, struct scene_position_list positions) {
    struct u64_transform_slice_pair_map *rows = &self->transforms;
    struct scene_position_list membership = {};
    if ((size_t)positions.count * 4 < rows->count) {
        EACH (p, positions)
            scene_position_install(*p, rows);
        return;
    }
    // Change the key set only after the cursor is gone. Identity is absent.
    uint32_t cursor = 0;
    EACH (p, positions) {
        uint64_t key = p->node;
        while (cursor < rows->count && rows->at[cursor].key < key)
            cursor++;
        if (p->tx != 0. || p->ty != 0.) {
            if (cursor < rows->count && rows->at[cursor].key == key) {
                rows->at[cursor].value.first = scene_position_transform(*p);
                cursor++;
                continue;
            }
        }
        PUSH(&membership, *p);
    }
    EACH (p, membership)
        scene_position_install(*p, rows);
}
#endif
