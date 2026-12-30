// engine/core-plan/src/tabs.rs
#include "core-plan.h"

// tabs.rs:621-626
struct
    core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_slice_slice_tabs_facts_triple_list_pair
    tabs_collecting_core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result(
        struct tabbed *tabbed,
        bool (*render)(void *context,
                       struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out,
                       struct trap *error),
        void *context) {
    tabbed->seen = (struct slice_slice_tabs_facts_triple_list_option){true, {}};
    struct core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result result = {};
    result.ok = render(context, &result.value, &result.error);
    struct slice_slice_tabs_facts_triple_list_option taken = TAKE(&tabbed->seen);
    if (!taken.some)
        UNREACHABLE("active selection");
    return (
        struct
        core_tree_node_plan_value_list_instances_instances_plan_value_pair_trap_result_slice_slice_tabs_facts_triple_list_pair){
        .first = result, .second = taken.value};
}
