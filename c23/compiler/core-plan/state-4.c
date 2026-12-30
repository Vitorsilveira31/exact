// engine/core-plan/src/state.rs
#include "core-plan.h"

// The placement a window hook lends, as the `Sole` it extends: the same methods over the same self.
static struct sole placement_as_sole(const struct core_plan_rows_placement *placement) {
    return (struct sole){
        .self = placement->self,
        .keeps = placement->keeps,
        .beside = placement->beside,
        .roots = placement->roots,
        .tracks_owned = placement->tracks_owned,
        .row_style = placement->row_style,
        .entered_fill = placement->entered_fill,
        .keeps_window = placement->keeps_window,
        .begin = placement->begin,
        .charge_outer = placement->charge_outer,
        .release_outer = placement->release_outer,
        .outer_bytes = placement->outer_bytes,
        .retain = placement->retain,
        .panel_facts = placement->panel_facts,
        .collects_panel_facts = placement->collects_panel_facts,
        .window_facts = placement->window_facts,
        .selects_panels = placement->selects_panels,
        .render = placement->render,
    };
}

// state.rs:622-655
bool mounted_region_whole_false(
    const struct plan *p,
    bool (*render)(struct any, const struct plan *, struct core_eval_scope *,
                   const struct instances_instances_plan_value *, struct slice_u32_plan_value_map_map,
                   struct sole *,
                   struct core_tree_node_plan_value_list_instances_instances_plan_value_pair *out,
                   struct trap *error),
    struct any source, const struct rows_program *program, struct u32_option keyed, struct image *image,
    const struct instances_instances_plan_value *previous, struct slice_u32_plan_value_map_map locals,
    struct core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple
        *out,
    struct trap *error) {
    if (program && keyed.some) {
        struct core_eval_scope scope = image_as_core_eval_scope(0, image);
        struct instances_instances_plan_value live = {};
        struct core_tree_node_plan_value_list_any_pair whole = {};
        if (!program->links.fns->whole(program, p, keyed.value, &scope, previous, locals, &live, &whole,
                                       error))
            return false;
        *out =
            (struct
             core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple){
                .first = whole.first,
                .second = live,
                .third = {true, {program->links, whole.second}},
            };
        return true;
    }
    struct core_plan_rows_placement *borrowed = nullptr;
    if (program && program->hook)
        borrowed = program->hook->borrow(program->hook->self);
    struct sole hook_sole = {};
    struct sole *hook = nullptr;
    if (borrowed) {
        hook_sole = placement_as_sole(borrowed);
        hook = &hook_sole;
    }
    struct core_eval_scope scope = image_as_core_eval_scope(0, image);
    struct core_tree_node_plan_value_list_instances_instances_plan_value_pair rendered = {};
    struct trap trap = {};
    bool ok = render(source, p, &scope, previous, locals, hook, &rendered, &trap);
    if (!ok && !hook && state_restarts(&scope))
        ok = render(source, p, &scope, previous, locals, hook, &rendered, &trap);
    if (!ok) {
        *error = trap;
        return false;
    }
    *out = (struct
            core_tree_node_plan_value_list_instances_instances_plan_value_kept_links_any_pair_option_triple){
        .first = rendered.first,
        .second = rendered.second,
    };
    return true;
}
