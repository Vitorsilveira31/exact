// contract/types/src/prop_defaults.rs
#include "types.h"

static bool prop_defaults_check_default(const struct types *types, const struct ast_component *c,
                                        struct slice prop, const struct types_ty *want,
                                        const struct expr *default_, bool inject, struct type_error *error);
static struct slice_option prop_defaults_unknown_name(const struct expr *default_,
                                                      const struct type_error *e);

// prop_defaults.rs:11-49
void prop_defaults_check(struct ast_file *file, struct types *types, struct sink_sink *sink) {
    const struct v_next_syntax *vn = ast_file_vnext(file);
    if (!vn || !vn->prop_defaults.count)
        return;
    struct slice_slice_pair_expr_map refused = {};
    for (uint32_t ci = 0; ci < file->components.count && ci < types->components.count; ci++) {
        const struct ast_component *c = &file->components.at[ci];
        const struct component_types *ct = &types->components.at[ci];
        uint32_t props = c->props.count;
        for (uint32_t i = 0; i < props + c->injects.count && i < ct->props.count; i++) {
            bool inject = i >= props;
            const struct syntax_ast_param *p = inject ? &c->injects.at[i - props] : &c->props.at[i];
            const struct types_ty *want = &ct->props.at[i];
            // Root props are refused as a group.
            if (ci == 0 && !inject)
                continue;
            const struct expr *default_ = ast_file_prop_default(file, c->name, p->name);
            if (!default_)
                continue;
            struct type_error e = {};
            if (!prop_defaults_check_default(types, c, p->name, want, default_, inject, &e)) {
                sink_sink_push(sink, e);
                struct expr unknown = {EXPR_IDENT, .ident = {TEXT("?"), expr_span(default_)}};
                slice_slice_pair_expr_map_put(&refused, (struct slice_slice_pair){c->name, p->name}, unknown);
                continue;
            }
            if (p->ty.some)
                syntax_span_types_ty_map_put(&types->shapes.defaulted_inputs, type_expr_span(&p->ty.value),
                                             types_ty_clone(want));
            EACH (x, expr_walk(default_))
                if ((*x)->kind == EXPR_CALL)
                    syntax_span_set_add(&types->shapes.unbound_calls, (*x)->call.span);
        }
    }
    if (refused.count) {
        struct v_next_syntax *vnext = name_spans_vnext_mut(&file->names);
        EACH (e, refused)
            slice_slice_pair_expr_map_put(&vnext->prop_defaults, e->key, e->value);
    }
}

// prop_defaults.rs:53-73
bool prop_defaults_check_fields(const struct ast_file *file, const struct types_shapes *shapes,
                                struct type_error *error) {
    const struct v_next_syntax *vn = ast_file_vnext(file);
    if (!vn)
        return true;
    struct types_scope scope = types_scope_default();
    EACH (e, vn->field_defaults) {
        struct size_types_ty_ref_pair_option field = types_shapes_field(shapes, e->key.first, e->key.second);
        if (!field.some)
            continue;
        const struct types_ty *want = field.value.second;
        struct expr default_ = field_default_expression(&e->value);
        struct types_ty have;
        if (!inference_infer(&default_, &scope, shapes, &have, error))
            return false;
        if (!enums_accepts_expr(want, &default_, &have, &scope, shapes)) {
            struct slice message =
                format("field `{}` of `{}` is `{}`, but its default is `{}`{}", e->key.second, e->key.first,
                       types_ty_text(want), types_ty_text(&have), enums_rejection(want, &default_));
            return sink_err_for_type(&have, TEXT("type-argument"), message, e->value.span, error);
        }
    }
    return true;
}

// prop_defaults.rs:75-129
static bool prop_defaults_check_default(const struct types *types, const struct ast_component *c,
                                        struct slice prop, const struct types_ty *want,
                                        const struct expr *default_, bool inject, struct type_error *error) {
    struct slice component = ast_component_declared_name(c);
    struct slice id = inject ? TEXT("type-provide") : TEXT("type-prop");
    // Only a component declares actions, so no file-level value is one.
    if (want->kind == TYPES_TY_ACTION && default_->kind != EXPR_HOLE) {
        // Normalization has named the action behind a prop's `noop`.
        if (default_->kind == EXPR_IDENT && slice_starts(default_->ident.name, NOOP))
            return true;
        struct slice message =
            inject ? format("injected action `{}` takes no default. Provide it in an ancestor of `{}`", prop,
                            component)
                   : format("`{}` is an `action` prop, whose only default is `noop`: only a component "
                            "declares actions, "
                            "and a default is read outside every component. Write `= noop` so that a use can "
                            "omit it, "
                            "or pass an action where `{}` is used",
                            prop, component);
        *error = type_error_new(id, message, expr_span(default_));
        return false;
    }
    struct types_scope scope = types_scope_default();
    struct types_ty have;
    struct type_error e = {};
    if (!inference_infer(default_, &scope, &types->shapes, &have, &e)) {
        struct slice_option name = prop_defaults_unknown_name(default_, &e);
        if (name.some) {
            struct slice rule =
                TEXT("a prop's default reads only file-level names (`data`, `fn` and enum cases)");
            bool declared = false;
            EACH (m, members_declared(c))
                declared |= slice_equal(m->first, name.value);
            if (inject)
                e.message = format(
                    "the default of `{}` cannot read `{}`. Use a file-level name or provide `{}` in an "
                    "ancestor of `{}`",
                    prop, name.value, prop, component);
            else if (declared)
                e.message =
                    format("{}, and `{}` is declared in `{}`. Read `{}` in the body of `{}`, or pass `{}` "
                           "where `{}` is used",
                           rule, name.value, component, name.value, component, prop, component);
            else
                e.message =
                    format("unknown name `{}`: {}. Pass `{}` where `{}` is used to give it any other value",
                           name.value, rule, prop, component);
        }
        *error = e;
        return false;
    }
    if (enums_accepts_expr(want, default_, &have, &scope, &types->shapes))
        return true;
    struct slice kind = inject ? TEXT("inject") : TEXT("prop");
    return sink_err_for_type(&have, id,
                             format("the default of `{}` is `{}`, where the {} is declared `{}`{}", prop,
                                    types_ty_text(&have), kind, types_ty_text(want),
                                    enums_rejection(want, default_)),
                             expr_span(default_), error);
}

// prop_defaults.rs:132-139
// The name in `default` that `e` could not resolve.
static struct slice_option prop_defaults_unknown_name(const struct expr *default_,
                                                      const struct type_error *e) {
    EACH (n, expr_walk(default_))
        if ((*n)->kind == EXPR_IDENT && slice_is(e->id, "type-unknown-name")
            && syntax_span_equal((*n)->ident.span, e->span))
            return (struct slice_option){true, (*n)->ident.name};
    return (struct slice_option){};
}

// prop_defaults.rs:143-151
struct ref_types_ty_ref_pair_option types_scope_call_binding(const struct types_scope *self,
                                                             struct slice name, struct syntax_span span,
                                                             const struct types_shapes *shapes) {
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(self, name);
    if (!found.some || syntax_span_set_has(shapes->unbound_calls, span))
        return (struct ref_types_ty_ref_pair_option){};
    return found;
}

// prop_defaults.rs:156-158
const struct types_ty_u8_list_pair *types_shapes_data(const struct types_shapes *self, struct slice name) {
    return slice_types_ty_u8_list_pair_map_get(self->static_data, vnext_data_name(name));
}
