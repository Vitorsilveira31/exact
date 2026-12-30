// contract/cli/src/lowered/selected.rs
#include "../driver.h"

// Compiles `file` for the target. Its warnings go to `own` when `keep` says so.
static bool selected_compile_own(
    struct compile_cx *cx, struct slice path, struct slice app_root, struct ast_file file,
    struct sources_sources sources,
    struct capture_sites_bool_profile_bool_component_tier_slice_option_tuple target, bool keep,
    struct compile_error_list *own, struct lowered_plan_source_map_option_pair *out,
    struct compile_error_list *error) {
    struct refused_refused refused = {};
    return lowered_compile_loaded_once(cx, path, app_root, file, sources, target, keep ? own : nullptr,
                                       nullptr, &refused, out, error);
}

// Whether `list` holds an error equal to `item`.
static bool selected_listed(const struct compile_error_list *list, const struct compile_error *item) {
    for (uint32_t i = 0; i < list->count; i++) {
        if (compile_error_equal(item, &list->at[i]))
            return true;
    }
    return false;
}

// selected.rs:22-116
bool selected_compile_loaded_lowered_with_holes(
    struct compile_cx *cx, struct slice path, struct slice app_root, struct ast_file file,
    struct sources_sources sources,
    struct capture_sites_bool_profile_bool_component_tier_slice_option_tuple target,
    struct compile_error_list *warned, struct u32_u32_u32_u32_tuple_hole_info_map *holes_out,
    struct refused_refused *refused, struct lowered_plan_source_map_option_pair *out,
    struct compile_error_list *error) {
    struct checked_selection_option checked = TAKE(&cx->checked);
    bool admitting = checked.some;
    cx->selected = TAKE(&sources.selected);
    if (!cx->selected)
        return lowered_compile_loaded_once(cx, path, app_root, file, sources, target, warned, holes_out,
                                           refused, out, error);
    bool checking = holes_out != nullptr;
    bool known = checked.some && !checking && slice_option_equal(checked.value.target, cx->page_target)
                 && u8_list_equal(checked.value.manifest, sources.manifest_bytes)
                 && ast_file_equal(&checked.value.whole, &file);
    struct ast_file *selected = nullptr;
    if (known) {
        cx->selected = nullptr;
        selected = checked.value.file;
    } else {
        // The whole program is compiled with its target's last option left out.
        struct capture_sites_bool_profile_bool_component_tier_slice_option_tuple whole_target = target;
        whole_target.sixth = (struct slice_option){};
        struct session_cache *cache = TAKE(&cx->cache);
        struct retention_state_option retention = TAKE(&cx->retention);
        struct ast_file whole_file = ast_file_clone(&file);
        struct sources_sources whole_sources = sources_sources_clone(&sources);
        bool whole = lowered_compile_loaded_once(cx, path, app_root, whole_file, whole_sources, whole_target,
                                                 warned, holes_out, refused, out, error);
        cx->cache = cache;
        cx->retention = retention;
        // The compile for the target gives this advice, or not when the target refuses `delete=`.
        if (warned && cx->page_target.some)
            RETAIN(warning, warned, !slice_equal(warning->id, TEXT("lower-row-delete-button")));
        selected = TAKE(&cx->selected);
        if (checking) {
            if (whole && refused->data_words.count == 0)
                cx->checked = (struct checked_selection_option){
                    true, {cx->page_target, sources.manifest_bytes, file, selected}};
            return whole;
        }
        if (!whole)
            return false;
    }
    struct compile_error_list own = {};
    bool keep = warned || admitting;
    struct lowered_plan_source_map_option_pair plan = {};
    struct compile_error_list errors = {};
    bool done = selected_compile_own(cx, path, app_root, *selected, sources_sources_clone(&sources), target,
                                     keep, &own, &plan, &errors);
    if (!done) {
        // The first error stands when the whole program fails too.
        own.count = 0;
        struct sources_sources layered = sources;
        sources_sources_select_map_layers(&layered, &file);
        struct lowered_plan_source_map_option_pair second_plan = {};
        struct compile_error_list second_errors = {};
        if (selected_compile_own(cx, path, app_root, file, layered, target, keep, &own, &second_plan,
                                 &second_errors)) {
            done = true;
            plan = second_plan;
        }
    }
    // Leaving out an arm adds no list steps. The compile of the whole program names their limits,
    // and a check groups them by input.
    RETAIN(warning, &own, !slice_equal(warning->id, TEXT("lower-termination-bound")));
    if (warned) {
        RETAIN(warning, &own, !selected_listed(warned, warning));
        EXTEND(warned, own);
    } else {
        cx->target_warnings = own;
    }
    if (!done) {
        *error = errors;
        return false;
    }
    *out = plan;
    return true;
}

// The type of a declaration that is written in the checked program, when the checker's type is complete.
static struct type_expr_option selected_written(const struct types_ty *ty, struct syntax_span span) {
    if (!types_ty_is_complete(ty))
        return (struct type_expr_option){};
    return previews_ty_to_type_expr(ty, span);
}

// selected.rs:120-150
void selected_declare_inferred_types(struct ast_file *selected, const struct types_checked *checked) {
    // The types of the root follow its expansion, which has the router before its states.
    uint32_t total = checked->file->components.count > 1 ? checked->file->components.count : 1;
    for (uint32_t i = 0; i < total && i < checked->types.components.count; i++) {
        const struct ast_component *component =
            i == 0 ? &checked->expanded.root : &checked->file->components.at[i];
        const struct component_types *types = &checked->types.components.at[i];
        struct ast_component *owner = nullptr;
        for (uint32_t c = 0; c < selected->components.count && !owner; c++) {
            if (slice_equal(selected->components.at[c].name, component->name))
                owner = &selected->components.at[c];
        }
        if (!owner)
            continue;
        for (uint32_t a = 0; a < component->actions.count && a < types->actions.count; a++) {
            const struct ast_action *action = &component->actions.at[a];
            const struct types_ty_list *params = &types->actions.at[a];
            struct ast_action *own = nullptr;
            for (uint32_t k = 0; k < owner->actions.count && !own; k++) {
                if (slice_equal(owner->actions.at[k].name, action->name))
                    own = &owner->actions.at[k];
            }
            if (!own)
                continue;
            for (uint32_t p = 0; p < own->params.count && p < params->count; p++) {
                struct syntax_ast_param *param = &own->params.at[p];
                if (!param->ty.some)
                    param->ty = selected_written(&params->at[p], param->span);
            }
        }
        for (uint32_t s = 0; s < component->states.count && s < types->slots.count; s++) {
            const struct ast_binding *state = &component->states.at[s];
            bool empty = state->expr.kind == EXPR_NONE
                         || (state->expr.kind == EXPR_LIST && state->expr.list.items.count == 0);
            struct ast_binding *own = nullptr;
            for (uint32_t k = 0; k < owner->states.count && !own; k++) {
                if (slice_equal(owner->states.at[k].name, state->name))
                    own = &owner->states.at[k];
            }
            struct type_expr_option written = selected_written(&types->slots.at[s], state->span);
            if (own && empty && written.some) {
                struct expr *value = BOX(expr_clone(&state->expr));
                own->expr = (struct expr){EXPR_TYPED, .typed = {value, written.value, state->span}};
            }
        }
    }
}
