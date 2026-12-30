// contract/lower/src/asserts.rs
#include "lower.h"

struct pure_route {
    const struct route_decl *row;
    const struct ast_attr *field;
};
LIST(pure_route_list, struct pure_route);

static bool asserts_is_fn(void *context, struct slice name) {
    const struct ast_file *file = context;
    EACH (f, file->fns)
        if (slice_equal(f->name, name))
            return true;
    return false;
}

static const struct ast_attr *asserts_pages_field(const struct route_decl *row) {
    EACH (f, row->fields)
        if (slice_is(f->name, "pages"))
            return f;
    return nullptr;
}

// The lowerer both plans compile in, with the file's functions in place (asserts.rs:39-94, 230-238).
static struct lower_lowerer asserts_lowerer(const struct types_checked *checked) {
    const struct ast_file *file = checked->file;
    const struct expanded *ex = &checked->expanded;
    const struct ast_component *root = &ex->root;
    struct expr_list shared = {};
    for (uint32_t i = 0; i < file->fns.count; i++)
        PUSH(&shared, share_calls(&file->fns.at[i].body, asserts_is_fn, (void *)file));
    struct slice_fn_decl_ref_expr_ref_pair_map fns = {};
    for (uint32_t i = 0; i < file->fns.count; i++)
        slice_fn_decl_ref_expr_ref_pair_map_put(
            &fns, file->fns.at[i].name, (struct fn_decl_ref_expr_ref_pair){&file->fns.at[i], &shared.at[i]});
    struct slice_list action_names = {};
    EACH (a, root->actions)
        PUSH(&action_names, a->name);
    struct slice_list mutation_names = {};
    EACH (m, root->mutations)
        PUSH(&mutation_names, m->name);
    const struct v_next_syntax *vnext = name_spans_vnext(&file->names);
    return (struct lower_lowerer){
        .file = file,
        .authored_choices = {},
        .b = plan_builder_new(SCHEMA_DIGEST, identity_compiler_identity()),
        .window_margin_themes = {},
        .margin_values = file->names.margin_values,
        .field_defaults = {vnext != nullptr,
                           vnext ? vnext->field_defaults : (struct slice_slice_pair_field_default_map){}},
        .theme = {},
        .inherited_dials = {},
        .sites = nullptr,
        .text_styles = nullptr,
        .origin = nullptr,
        .types = &checked->types,
        .sharing = sharing_new(ex),
        .root = root,
        .reveal_view = root->view,
        .visible_readers = {},
        .canvas_targets = {},
        .ty_ids = {},
        .slots = {},
        .derives = {},
        .static_data_derives = {},
        .in_early_root_slot_init = false,
        .resources = {},
        .mutations = {},
        .mutation_slots = {},
        .slot_names = root_names_slots(root),
        .action_names = root_names_first(action_names),
        .mutation_names = root_names_first(mutation_names),
        .source_params = {},
        .source_secrets = {},
        .actions = {},
        .styles = {},
        .omitted_styles = {},
        .decorations = {},
        .decoration_scopes = {},
        .atoms = {},
        .atom_scopes = {},
        .keyframes = {},
        .transform_keyframes = {},
        .fns = fns,
        .arm_scopes = {},
        .declaration_arms = {},
        .carried_rows = {},
        .font_stacks = {},
        .declared_fonts = {},
        .font_files = {},
        .fn_budget = {},
        .fixed = {},
        .errors = {},
        .locale = {},
        .sets_locale = false,
        .format = {},
        .format_fields = {},
        .texts_used = {},
        .profile = PROFILE_WEB,
        .control_parts = {},
        .library_buttons = {},
        .part_names = {},
        .library_nodes = {},
        .svg_depth = 0,
        .in_dl_group = false,
        .in_header = false,
        .in_bottom_toolbar = false,
        .element_children = false,
        .row_depth = 0,
        .list_actions = {},
        .list_anchors = {},
        .parent_positioned = true,
        .site_parent = {},
        .site_slot_hosts = {},
        .parents = PARENTS_ROOT,
        .parent_horizontal_flex = {true, false},
        .button_context = {},
        .sizing_titles = {},
        .menu_parent = {},
        .nav_place = {},
        .declared_routes = declared_routes_meta_from_file(file),
        .naming = {},
        .fills = {},
        .route_entry_var = {},
        .route_arm_name = {},
        .anchors = {},
        .hint_ids = {},
        .host_transforms = {},
        .inherited_styles = {},
        .components = {},
        .cx = {},
    };
}

// asserts.rs:31-190
bool asserts_compile_assert_plan(const struct types_checked *checked,
                                 struct plan_assert_item_list_pair_option *out,
                                 struct lower_error_list *error) {
    struct assert_decl_list asserts = ast_file_asserts(checked->file);
    if (!asserts.count) {
        *out = (struct plan_assert_item_list_pair_option){};
        return true;
    }

    struct lower_lowerer l = asserts_lowerer(checked);
    struct lower_error e;
    if (!lower_lowerer_declare_shapes(&l, checked->file, &e)) {
        *error = LIST_OF(struct lower_error_list, e);
        return false;
    }

    struct types_scope scope = types_scope_default();
    struct assert_item_list items = {};
    struct lower_error_list errors = {};
    EACH (a, asserts) {
        struct plan_code lhs;
        if (!lower_lowerer_expr_code(&l, &a->lhs, &scope, 0, &lhs, &e)) {
            PUSH(&errors, e);
            continue;
        }
        struct plan_code_option rhs = {};
        if (a->rhs.some) {
            struct plan_code code;
            if (!lower_lowerer_expr_code(&l, &a->rhs.value, &scope, 0, &code, &e)) {
                PUSH(&errors, e);
                continue;
            }
            rhs = (struct plan_code_option){true, code};
        }
        PUSH(&items, {a->span, lhs, rhs});
    }

    if (errors.count) {
        *error = errors;
        return false;
    }

    if (l.locale.some || l.format.some) {
        if (!lower_lowerer_bake_texts(&l, &e)) {
            *error = LIST_OF(struct lower_error_list, e);
            return false;
        }
    }

    struct plan plan;
    struct plan_error plan_failure;
    if (!plan_builder_finish(l.b, &plan, &plan_failure)) {
        struct lower_error failure = {TEXT("lower-invalid-plan"), plan_error_text(&plan_failure),
                                      asserts.at[0].span};
        *error = LIST_OF(struct lower_error_list, failure);
        return false;
    }
    *out = (struct plan_assert_item_list_pair_option){true, {plan, items}};
    return true;
}

// asserts.rs:208-369
bool asserts_compile_route_pages_plan(const struct types_checked *checked,
                                      struct plan_route_pages_item_list_pair_option *out,
                                      struct lower_error_list *error) {
    if (!checked->file->routes.some) {
        *out = (struct plan_route_pages_item_list_pair_option){};
        return true;
    }
    const struct routes_decl *routes_decl = &checked->file->routes.value;
    struct pure_route_list pure_rows = {};
    EACH (row, routes_decl->rows) {
        const struct ast_attr *field = asserts_pages_field(row);
        if (field && !pages_is_external_pages_call(&field->value, &checked->types.shapes))
            PUSH(&pure_rows, {row, field});
    }
    if (!pure_rows.count) {
        *out = (struct plan_route_pages_item_list_pair_option){};
        return true;
    }

    struct lower_lowerer l = asserts_lowerer(checked);
    struct lower_error e;
    if (!lower_lowerer_declare_shapes(&l, checked->file, &e)) {
        *error = LIST_OF(struct lower_error_list, e);
        return false;
    }

    struct types_scope scope = types_scope_default();
    struct route_pages_item_list items = {};
    struct lower_error_list errors = {};
    EACH (pure, pure_rows) {
        struct plan_code code;
        if (lower_lowerer_expr_code(&l, &pure->field->value, &scope, 0, &code, &e))
            PUSH(&items, {pure->row->name, pure->row->pattern, pure->field->span, code});
        else
            PUSH(&errors, e);
    }
    if (errors.count) {
        *error = errors;
        return false;
    }

    if (l.locale.some || l.format.some) {
        if (!lower_lowerer_bake_texts(&l, &e)) {
            *error = LIST_OF(struct lower_error_list, e);
            return false;
        }
    }

    struct plan plan;
    struct plan_error plan_failure;
    if (!plan_builder_finish(l.b, &plan, &plan_failure)) {
        struct lower_error failure = {TEXT("lower-invalid-plan"), plan_error_text(&plan_failure),
                                      pure_rows.at[0].field->span};
        *error = LIST_OF(struct lower_error_list, failure);
        return false;
    }
    *out = (struct plan_route_pages_item_list_pair_option){true, {plan, items}};
    return true;
}
