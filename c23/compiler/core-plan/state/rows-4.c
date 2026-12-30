// engine/core-plan/src/state/rows.rs
#include "../core-plan.h"

// rows.rs:252-277
static bool rows_fns_whole(const struct rows_program *program, const struct plan *p, uint32_t region,
                           struct core_eval_scope *scope,
                           const struct instances_instances_plan_value *previous,
                           struct slice_u32_plan_value_map_map writes,
                           struct instances_instances_plan_value *live,
                           struct core_tree_node_plan_value_list_any_pair *out, struct trap *error) {
    struct u32_slice_instances_context_plan_value_u16_size_tuple at = {region, TEXT("/0"), {}, 0, 0};
    struct core_tree_node_plan_value_list_core_plan_rows_rows_pair whole = {};
    if (!rows_program_whole(program, p, at, scope, previous, writes, live, &whole, error))
        return false;
    *out = (struct core_tree_node_plan_value_list_any_pair){whole.first,
                                                            {BOX(whole.second), ANY_CORE_PLAN_ROWS_ROWS}};
    return true;
}

static void rows_fns_placed(struct any kept, const struct core_turn *turn, struct slot_id parent) {
    core_plan_rows_rows_placed(rows_mut(kept), turn, parent);
}

static bool rows_fns_turn(struct any kept, const struct rows_program *program, const struct plan *p,
                          struct core_turn *turn, struct slot_id parent, struct core_eval_scope *scope,
                          struct size_set changed, const struct instances_instances_plan_value *previous,
                          struct slice_u32_plan_value_map_map writes, struct any *out,
                          struct rows_failure *error) {
    struct rows_patch_option patch = {};
    if (!core_plan_rows_rows_turn(rows(kept), program, p, turn, parent, scope, changed, previous, writes,
                                  &patch, error))
        return false;
    *out = (struct any){};
    if (patch.some) {
        core_plan_rows_rows_prepare_install(rows(kept), &patch.value, previous, true);
        *out = (struct any){BOX(patch.value), ANY_ROWS_PATCH};
    }
    return true;
}

static void rows_fns_install(struct any kept, struct any patch, struct instances_instances_plan_value *live,
                             struct siblings_subscriptions_plan_value *reads) {
    (void)reads;
    core_plan_rows_rows_install(rows_mut(kept), *(struct rows_patch *)patch.at, live);
}

static const struct instances_instances_plan_value *rows_fns_staged(struct any patch) {
    if (patch.kind != ANY_ROWS_PATCH)
        return nullptr;
    return rows_patch_staged_instances(patch.at);
}

static bool rows_fns_reads_any(struct any kept, struct size_set changed) {
    struct size_list cells = {.at = changed.at, .count = changed.count};
    return core_plan_rows_rows_reads_any(rows(kept), cells);
}

const struct fns ROWS_FNS = {
    .around = false,
    .whole = rows_fns_whole,
    .placed = rows_fns_placed,
    .turn = rows_fns_turn,
    .install = rows_fns_install,
    .staged = rows_fns_staged,
    .reads_any = rows_fns_reads_any,
};
