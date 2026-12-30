// layout/grid/src/lib.rs
#include "layout-grid.h"

// lib.rs:41-43
static bool grid_factory([[maybe_unused]] struct node_key node, const struct question_kind *kind,
                         struct solver_frame **out, [[maybe_unused]] struct layout_refusal *error) {
    *out = BOX(grid_frame_as_solver_frame(BOX(grid_frame_new(kind))));
    return true;
}

// lib.rs:41-43
void layout_grid_register_grid(struct solver_registry *registry) {
    registry->grid = grid_factory;
}

// lib.rs:212-214
struct grid_frame grid_frame_new(const struct question_kind *kind) {
    return grid_frame_with_children(kind, box_children_new);
}
