// engine/core-link/src/paint_values.rs
#include "core-link.h"

// paint_values.rs:128-130
bool paint_values_literal_none(const struct plan *p, struct bindings_row b) {
    struct u8_list code = plan_code_at(p, b.expr);
    return code.count == 2 && code.at[0] == OPCODE_NONE && code.at[1] == OPCODE_RETURN;
}
