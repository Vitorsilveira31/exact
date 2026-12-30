// contract/types/src/routes_params.rs
#include "types.h"

static bool params_holds_text(const struct types_ty *ty);
static struct type_error params_missing_child(struct slice key, struct syntax_span span);

// The number of a component's props that are typed: `props()` zips them with their types.
static uint32_t params_prop_count(const struct ast_file *file, const struct types *types,
                                  const size_t *target) {
    if (!target)
        return 0;
    uint32_t props = file->components.at[*target].props.count;
    uint32_t typed = types->components.at[*target].props.count;
    return props < typed ? props : typed;
}

// Whether a prop of the component named `name` holds text.
static bool params_text_prop(const struct ast_file *file, const struct types *types, const size_t *target,
                             struct slice name) {
    uint32_t props = params_prop_count(file, types, target);
    for (uint32_t j = 0; j < props; j++)
        if (slice_equal(file->components.at[*target].props.at[j].name, name)
            && params_holds_text(&types->components.at[*target].props.at[j]))
            return true;
    return false;
}

// Adds a refusal of a span. A second one at the same span joins the first with ". ".
static void params_refuse(struct syntax_span_slice_pair_list *refused, struct syntax_span span,
                          struct slice message) {
    EACH (r, *refused) {
        if (syntax_span_equal(r->first, span)) {
            r->second = format("{}. {}", r->second, message);
            return;
        }
    }
    PUSH(refused, ((struct syntax_span_slice_pair){span, message}));
}

// routes_params.rs:10-71
void params_check_params(const struct ast_file *file, const struct types *types, struct slice_size_map index,
                         struct sink_sink *sink) {
    if (!file->routes.some)
        return;
    EACH (row, file->routes.value.rows) {
        // The sink keeps one diagnostic per span. Path parameters share a
        // span, as do a query parameter and its default.
        size_t *target = row->component.some ? slice_size_map_get(index, row->component.value) : nullptr;
        uint32_t props = params_prop_count(file, types, target);
        struct syntax_span_slice_pair_list refused = {};
        for (uint32_t j = 0; j < props; j++) {
            const struct syntax_ast_param *prop = &file->components.at[*target].props.at[j];
            const struct types_ty *ty = &types->components.at[*target].props.at[j];
            struct route_param_option param = route_decl_param(row, prop->name);
            if (param.some) {
                if (!params_receives(param.value.kind, ty))
                    params_refuse(&refused, param.value.span,
                                  params_mismatch(row, param.value, prop->name, ty));
            } else {
                struct slice_option message = params_supplied(row, prop->name, ty);
                if (message.some)
                    params_refuse(&refused, row->span, message.value);
            }
        }
        EACH (query, row->query_params) {
            if (!query->default_value.some)
                continue;
            struct slice def = query->default_value.value;
            // A same-named path capture can supply the prop instead.
            struct route_param_option same = route_decl_param(row, query->name);
            if (!def.length && params_text_prop(file, types, target, query->name) && same.some
                && same.value.is_query && syntax_span_equal(same.value.span, query->span))
                continue;
            struct slice why = {};
            if (!pages_validate_typed_param(def, &query->kind, file, &why))
                params_refuse(&refused, query->span,
                              format("`{}` on route `{}` cannot default to {:?}: {}", query->name, row->name,
                                     def, why));
        }
        EACH (r, refused)
            sink_sink_push(sink, type_error_new(MISTYPED, r->second, r->first));
    }
}

// Whether a refusal of the error list is at `at`.
static bool params_refused(struct type_error_list errors, struct syntax_span at) {
    EACH (e, errors) {
        if (slice_equal(e->id, MISTYPED) && syntax_span_equal(e->span, at))
            return true;
    }
    return false;
}

// The outlet decodes even a query parameter at the row's span. A type
// error there can follow from a mismatch reported at the query's span.
// routes_params.rs:75-81
struct syntax_span_list params_mistyped_rows(const struct ast_file *file, struct type_error_list errors) {
    struct syntax_span_list rows = {};
    if (!file->routes.some)
        return rows;
    EACH (row, file->routes.value.rows) {
        bool refused = params_refused(errors, row->span);
        EACH (query, row->query_params)
            refused = refused || params_refused(errors, query->span);
        if (refused)
            PUSH(&rows, row->span);
    }
    return rows;
}

// routes_params.rs:83-90
bool params_receives(const struct route_param_kind_ast *kind, const struct types_ty *ty) {
    if (params_holds_text(ty))
        return true;
    if (params_is_number(ty))
        return params_numeric(kind);
    if (ty->kind == TYPES_TY_BOOL)
        return kind->kind == ROUTE_PARAM_KIND_AST_BOOL;
    return false;
}

// routes_params.rs:92-94
static bool params_holds_text(const struct types_ty *ty) {
    return ty->kind == TYPES_TY_STRING || (ty->kind == TYPES_TY_ID && ty->id.carrier == ID_CARRIER_STRING)
           || ty->kind == TYPES_TY_UNKNOWN;
}

// routes_params.rs:96-98
bool params_is_number(const struct types_ty *ty) {
    return ty->kind == TYPES_TY_NUMBER || (ty->kind == TYPES_TY_ID && ty->id.carrier == ID_CARRIER_NUMBER);
}

// routes_params.rs:101-117
struct slice_option params_supplied(const struct route_decl *row, struct slice prop,
                                    const struct types_ty *ty) {
    bool fits = false;
    struct slice passed = {};
    if (slice_in(prop, "url", "visitId")) {
        passed = TEXT("string");
        fits = params_holds_text(ty);
    } else if (slice_is(prop, "entry")) {
        bool entry = ty->kind == TYPES_TY_RECORD && slice_is(ty->record, "Entry");
        passed = TEXT("Entry");
        fits = entry || ty->kind == TYPES_TY_UNKNOWN;
    } else {
        return (struct slice_option){};
    }
    if (fits)
        return (struct slice_option){};
    return (struct slice_option){
        true, format("`{}` takes `{}: {}`, but route `{}` passes `{}` as `{}`: declare `{}: {}`",
                     row->component.some ? row->component.value : (struct slice){}, prop, types_ty_text(ty),
                     row->name, prop, passed, prop, passed)};
}

// routes_params.rs:119-124
bool params_numeric(const struct route_param_kind_ast *kind) {
    return kind->kind == ROUTE_PARAM_KIND_AST_SAFE_UINT || kind->kind == ROUTE_PARAM_KIND_AST_SAFE_INT;
}

// routes_params.rs:126-172
struct slice params_mismatch(const struct route_decl *row, struct route_param param, struct slice prop,
                             const struct types_ty *ty) {
    struct slice kind = {};
    struct slice value = {};
    switch (param.kind->kind) {
    case ROUTE_PARAM_KIND_AST_TEXT:
        kind = TEXT("string");
        value = TEXT("string");
        break;
    case ROUTE_PARAM_KIND_AST_SAFE_UINT:
        kind = TEXT("uint");
        value = TEXT("number");
        break;
    case ROUTE_PARAM_KIND_AST_SAFE_INT:
        kind = TEXT("int");
        value = TEXT("number");
        break;
    case ROUTE_PARAM_KIND_AST_BOOL:
        kind = TEXT("bool");
        value = TEXT("bool");
        break;
    case ROUTE_PARAM_KIND_AST_ENUM:
        kind = param.kind->enum_;
        value = TEXT("string");
        break;
    }
    struct slice name = format("{}{}", param.is_query ? "" : ":", prop);
    bool optional = ty->kind == TYPES_TY_OPTION;
    const struct types_ty *held = optional ? ty->option : ty;
    struct slice_option wanted = {};
    if (params_is_number(held) && !params_numeric(param.kind))
        wanted = (struct slice_option){true, TEXT("uint")};
    else if (held->kind == TYPES_TY_BOOL && param.kind->kind != ROUTE_PARAM_KIND_AST_BOOL)
        wanted = (struct slice_option){true, TEXT("bool")};

    struct slice fix = {};
    bool id = held->kind == TYPES_TY_ID;
    if (wanted.some && id && optional)
        fix = format("write `{}: {}` and declare `{}: {}`, or declare `{}: Id<{}>`", name, wanted.value, prop,
                     types_ty_text(held), prop, held->id.entity);
    else if (wanted.some && id)
        fix = format("write `{}: {}`, or declare `{}: Id<{}>`", name, wanted.value, prop, held->id.entity);
    else if (wanted.some && optional)
        fix = format("write `{}: {}`, and declare `{}: {}`", name, wanted.value, prop, types_ty_text(held));
    else if (wanted.some)
        fix = format("write `{}: {}`, or declare `{}: {}`", name, wanted.value, prop, value);
    else if (id && held->id.carrier == ID_CARRIER_STRING)
        fix = format("declare `{}: Id<{}>`", prop, held->id.entity);
    else if (params_receives(param.kind, held))
        fix = format("declare `{}: {}`", prop, types_ty_text(held));
    else
        fix = format("declare `{}: {}`", prop, value);

    struct slice why = {};
    if (optional)
        why = TEXT("a route always passes a value; ");
    else if (param.kind->kind == ROUTE_PARAM_KIND_AST_ENUM && !wanted.some)
        why = TEXT("a route passes an enum parameter as text; ");
    return format("`{}` takes `{}: {}`, but `{}` on route `{}` is a `{}`: {}{}",
                  row->component.some ? row->component.value : (struct slice){}, prop, types_ty_text(ty),
                  name, row->name, kind, why, fix);
}

// Check a screen even when no outlet instantiates it. The parent supplies
// the leading captures. Each visit supplies their values during inlining.
// routes_params.rs:176-210
bool params_check_path(struct expr_list args, struct syntax_span span, const struct types_scope *scope,
                       const struct types_shapes *shapes, struct type_error *error) {
    struct slice_option key = routes_relative_path(args);
    const struct size_list *mounts =
        slice_size_list_map_get(shapes->route_mounts, types_scope_component(scope));
    if (key.some && mounts && shapes->routes.some) {
        const struct route_table *table = &shapes->routes.value;
        EACH (mount, *mounts) {
            const struct route_route *parent = &table->routes.at[*mount];
            struct slice name = format("{}.{}", parent->name, slice_from(key.value, 2));
            bool has_child = false;
            EACH (candidate, table->routes)
                has_child = has_child
                            || (candidate->parent.some && candidate->parent.value == *mount
                                && slice_equal(candidate->name, name));
            if (!has_child) {
                *error = params_missing_child(key.value, span);
                return false;
            }
            struct path_part_list parts = {};
            TRY(routes_path_parts(args, span, scope, shapes, table, name, route_route_captures(parent).count,
                                  &parts, error));
        }
        return true;
    }
    struct path_part_list parts = {};
    return params_expand_absolute_path(args, span, scope, shapes, &parts, error);
}

// routes_params.rs:212-214
static struct type_error params_missing_child(struct slice key, struct syntax_span span) {
    return type_error_new(
        TEXT("route-unknown"),
        format("`{}` requires an `outlet` and a matching child at every mount of this screen. "
               "Otherwise use an absolute named route with its path arguments.",
               key),
        span);
}

// Lowering takes an absolute name and all captures after visit substitution.
// routes_params.rs:217-237
bool params_expand_absolute_path(struct expr_list args, struct syntax_span span,
                                 const struct types_scope *scope, const struct types_shapes *shapes,
                                 struct path_part_list *out, struct type_error *error) {
    struct slice_option key = routes_relative_path(args);
    if (key.some) {
        *error = params_missing_child(key.value, span);
        return false;
    }
    if (!shapes->routes.some)
        return sink_err(TEXT("route-unknown"), TEXT("declare `routes` to use `path()`"), span, error);
    if (!args.count || args.at[0].kind != EXPR_STR)
        return sink_err(TEXT("route-unknown"),
                        TEXT("`path()` needs a string-literal route name as its first argument"), span,
                        error);
    return routes_path_parts(args, span, scope, shapes, &shapes->routes.value, args.at[0].str.text, 0, out,
                             error);
}
