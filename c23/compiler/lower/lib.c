// contract/lower/src/lib.rs
#include "lower.h"

// lib.rs:251-259
struct bindings_row lower_style_row(enum generated_style_id id, struct plan_code expr, bool written) {
    return (struct bindings_row){BINDING_KIND_STYLE, (uint16_t)id, expr, written};
}

// lib.rs:262-270
struct bindings_row lower_prop_row(enum generated_prop_id id, struct plan_code expr, bool written) {
    return (struct bindings_row){BINDING_KIND_PROP, (uint16_t)id, expr, written};
}

// lib.rs:467-469
struct lower_error_list lower_error_list_from_lower_error(struct lower_error e) {
    return LIST_OF(struct lower_error_list, e);
}

// lib.rs:473-475
bool lower_native_scene(enum profile profile, struct capture_sites capture) {
    return profile != PROFILE_TERMINAL && capture.kind != CAPTURE_SITES_PUBLICATION;
}

// The text that Rust's derived `Debug` writes for a plan's refusal.
void plan_error_debug(struct builder *b, const struct plan_error *x);

static bool lower_is_fn(void *context, struct slice name) {
    const struct ast_file *file = context;
    EACH (f, file->fns)
        if (slice_equal(f->name, name))
            return true;
    return false;
}

// lib.rs:479-660
bool lower_with_sites(
    const struct ast_file *file, const struct types *types, const struct expanded *full_ex,
    struct ast_attr_list carried_rows, struct slice_option_icons_target_list_pair arg4,
    struct capture_sites capture, enum profile profile,
    struct syntax_span_u32_slice_triple_lower_text_styles_text_style_option_map *text_styles,
    struct origin_origin *origin, const struct components_admit_prepared *selective, struct lower_cx *cx,
    struct plan_sites_option_pair *out, struct lower_error_list *error) {
    const struct expanded *ex = selective ? &selective->expanded : full_ex;
    if (ex->task_frames.count) {
        struct lower_error_list refused = {};
        EACH (c, file->components) {
            const struct syntax_span *span = slice_syntax_span_map_get(ex->task_frames, c->name);
            if (span)
                PUSH(&refused, ((struct lower_error){
                                   TEXT("syntax-child-request-place"),
                                   format("`{}` owns task `{}`. This use cannot keep a component frame. Move the task "
                                          "to the parent and pass the value as a prop.",
                                          ast_component_declared_name(c), c->tasks.at[0].name),
                                   *span,
                               }));
        }
        *error = refused;
        return false;
    }
    const struct ast_component *root = &ex->root;
    if (selective && selective->types.some)
        types = &selective->types.value;
    struct expr_list shared = {};
    EACH (f, file->fns)
        PUSH(&shared, share_calls(&f->body, lower_is_fn, (void *)file));
    cx->native_scene = lower_native_scene(profile, capture);
    const struct v_next_syntax *vnext = ast_file_vnext(file);
    struct lower_lowerer *l = NEW(struct lower_lowerer);
    *l = (struct lower_lowerer){
        .file = file,
        .b = plan_builder_new(SCHEMA_DIGEST, identity_compiler_identity()),
        .margin_values = file->names.margin_values,
        .sites = capture_sites_is_mapped(capture) ? BOX(sites_declared(file, ex, capture)) : nullptr,
        .text_styles = text_styles,
        .origin = origin ? &origin->state : nullptr,
        .types = types,
        .sharing = sharing_new(ex),
        .root = root,
        .reveal_view = full_ex->root.view,
        .slot_names = root_names_slots(root),
        .decoration_scopes = u32_slice_slice_pair_list_map_clone(file->decoration_scopes),
        .atom_scopes = u32_slice_slice_pair_list_map_clone(file->atom_scopes),
        .fn_budget = fn_budget_new(file, root, selective, &types->shapes),
        .parent_positioned = true,
        .parents = PARENTS_ROOT,
        .parent_horizontal_flex = {true, false},
        .declared_routes = declared_routes_meta_from_file(file),
        .declaration_arms = grouped_declaration_arms(ex),
        .carried_rows = carried_rows,
        .profile = profile,
    };
    if (capture.kind == CAPTURE_SITES_SELECTION)
        l->authored_choices = (struct authored_option){true, authored_new(file)};
    if (vnext)
        l->field_defaults = (struct slice_slice_pair_field_default_map_option){true, vnext->field_defaults};
    EACH (c, file->components)
        EACH (target, stmts_canvas_targets(c->view))
            slice_set_add(&l->canvas_targets, *target);
    struct slice_list names = {};
    EACH (a, root->actions)
        PUSH(&names, a->name);
    l->action_names = root_names_first(names);
    names = (struct slice_list){};
    EACH (m, root->mutations)
        PUSH(&names, m->name);
    l->mutation_names = root_names_first(names);
    for (uint32_t i = 0; i < file->fns.count; i++)
        slice_fn_decl_ref_expr_ref_pair_map_put(
            &l->fns, file->fns.at[i].name,
            (struct fn_decl_ref_expr_ref_pair){&file->fns.at[i], &shared.at[i]});
    l->cx = TAKE(cx);
    // A refusal that stops lowering is said after those collected before it
    // (a refused token, then a statement no plan can hold), never in their
    // place.
    struct lower_error_list fatal = {};
    bool lowered = lower_body(l, (struct ast_file_ref_types_ref_expanded_ref_triple){file, types, full_ex}, ex,
                              selective, arg4, &fatal);
    *cx = TAKE(&l->cx);
    if (!lowered) {
        *error = error_merge_refusals(TAKE(&l->errors), fatal);
        return false;
    }
    if (l->sites)
        l->sites->expansions = TAKE(&l->b.expansions);
    struct lower_error refused;
    struct plan plan;
    struct plan_error invalid;
    if (!anchors_check(&l->anchors, &refused)) {
        *error = lower_error_list_from_lower_error(refused);
        return false;
    }
    if (!plan_builder_finish(TAKE(&l->b), &plan, &invalid)) {
        struct builder text = {};
        plan_error_debug(&text, &invalid);
        *error = LIST_OF(struct lower_error_list, {TEXT("lower-invalid-plan"), built(&text), root->span});
        return false;
    }
    module_sources_mark_compiled_effects(&plan, types->components.at[0].sources);
    // LLP 1101.003 D9: the plan says which medium it was written for.
    plan.surface = profile == PROFILE_TERMINAL ? TEXT("terminal") : TEXT("gui");
    if (!lower_lowerer_selection_program(l, &plan, file, &refused)
        || (l->sites && !sites_check_regions(l->sites, plan.regions.count, root->span, &refused))) {
        *error = lower_error_list_from_lower_error(refused);
        return false;
    }
    out->first = plan;
    out->second = l->sites ? (struct sites_option){true, *l->sites} : (struct sites_option){};
    return true;
}
