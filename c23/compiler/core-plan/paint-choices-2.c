// engine/core-plan/src/paint_choices.rs
#include "core-plan.h"

// The image bit does not affect which alternatives a guard admits.
struct choice_choices_core_plan_paint_op_list_pair_option choice_keys_add_1275102720(
    struct choice_keys *self, const struct plan *p, struct bindings_row b,
    typeof(((struct paint_rows *)0)->parse) parse, bool index_literals, uint32_t ops_start) {
    return choice_keys_add(self, p, b, parse, index_literals, ops_start);
}
