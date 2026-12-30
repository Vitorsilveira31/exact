// engine/core-engine/src/publish.rs
#include "delta.h"
#include "publisher.h"

#if !EXACT_NATIVE
static bool delta_install_updates(struct publication_state *view, struct helpers_staged staged,
                                  struct scene_revision_option *out, struct slice *error) {
    struct helpers_projection *last = &view->last.value;
    struct scene_sides rows = TAKE(&staged.rows);
    struct removal_list removals = TAKE(&staged.removals);
    struct publisher_change change = {
        .rows = scene_sides_clone(&rows),
        .removals = removal_list_clone(removals),
    };
    EACH (item, staged.items)
        PUSH(&change.items, &item->second);
    if (!publisher_change(&view->scene, last->tables.roots, change, out, error))
        return false;
    struct slot_id_stacking_inputs_pair_list stacking = TAKE(&staged.stacking_updates);
    helpers_staged_install(staged, last, rows, removals);
    publication_sites_update_stacking_inputs(&view->sites, last, (struct slot_id_list){}, stacking);
    return true;
}

// publish.rs:561-679
bool core_engine_core_engine_delta(struct core_engine_core_engine *self, bool allowed,
                                  struct scene_revision_option *out, struct slice *error) {
    if (!self->session.some)
        UNREACHABLE("a booted session");
    struct publication_state *view = &self->view;
    struct core_plan_paint_reader core = state_session_style_reader(&self->session.value);
    struct helpers_projection *last = view->last.some ? &view->last.value : nullptr;
    bool based = publication_state_delta_allowed(view, allowed) && publisher_based(&view->scene) && last;
    struct pending_projection pending =
        publication_state_pending_projection(view, &core, &view->numbers, based);
    if (pending.change.some && last && pending.structural && pending.stacking.some) {
        struct pending_change change = pending.change.value;
        struct slot_id_list removed = slot_id_list_clone(change.removed);
        struct structure_built_option built = {};
        if (!publication_sites_structure(&view->sites, &core, &view->numbers, last, change,
                                         view->entries.rows, &built, error))
            return false;
        if (built.some) {
            struct publisher_change parts = structure_built_change(&built.value);
            if (!publisher_change(&view->scene, last->tables.roots, parts, out, error))
                return false;
#if !EXACT_ANDROID
            core_engine_core_engine_attach_row_pairs(self, out->some ? &out->value : nullptr, &view->numbers);
#endif
            if (!structure_built_install(built.value, core_plan_paint_reader_deref(&core),
                                         &view->numbers, last, error))
                return false;
            publication_sites_update_stacking_inputs(&view->sites, last, removed, pending.stacking.value);
            return true;
        }
    } else if (pending.change.some && last && !pending.structural) {
        struct helpers_staged_option staged = {};
        if (!publication_sites_update_in_place(&view->sites, &core, &view->numbers, last,
                                               &pending.change.value.updated, true, &staged, error))
            return false;
        if (staged.some)
            return delta_install_updates(view, staged.value, out, error);
    }

    // Keep the host's node numbers intact if the publisher refuses the new projection.
    struct helpers_projection_node_numbers_pair projected = {};
    if (!publication_state_project(view, &core, &projected, error))
        return false;
    const struct scene_tables *held = last ? &last->tables : nullptr;
    if (!publisher_make(&view->scene, held, &projected.first.tables, out, error))
        return false;
#if !EXACT_ANDROID
    core_engine_core_engine_attach_row_pairs(self, out->some ? &out->value : nullptr, &projected.second);
#endif
    view->numbers = projected.second;
    view->last = (struct helpers_projection_option){true, projected.first};
    return true;
}
#endif
