// engine/core-layout/src/table.rs
#include "core-layout.h"

// table.rs:109-112
void table_register_inline_grid_and_table(struct solver_registry *reg) {
    layout_grid_register_grid(reg);
    reg->table = reg->grid;
}
