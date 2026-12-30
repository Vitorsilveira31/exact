// contract/types/src/routes.rs
#include "types.h"

static const struct route_param_kind_ast TEXT_KIND = {ROUTE_PARAM_KIND_AST_TEXT};

// routes.rs:825-831
bool routes_value_call(struct slice name, struct expr_list args, const struct types_scope *scope,
                       const struct types_shapes *shapes) {
    if (!shapes->routes.some)
        return false;
    struct stdlib_option f = stdlib_from_name(name);
    if (!f.some)
        return false;
    struct slice_list params = stdlib_params(f.value);
    if (!params.count || !slice_is(params.at[0], "Router"))
        return false;
    struct types_ty ty = {};
    struct type_error ignored = {};
    return args.count && inference_infer(args.at, scope, shapes, &ty, &ignored) && ty.kind == TYPES_TY_RECORD
           && slice_is(ty.record, "Router");
}

// The first argument of a list operation, when it is a list.
static bool first_is_list(struct expr_list args, const struct types_scope *scope,
                          const struct types_shapes *shapes) {
    struct types_ty ty = {};
    struct type_error ignored = {};
    return args.count && inference_infer(args.at, scope, shapes, &ty, &ignored)
           && (ty.kind == TYPES_TY_LIST || ty.kind == TYPES_TY_BOUNDED_LIST);
}

// routes.rs:837-860
bool routes_not_the_router(enum stdlib f, struct expr_list args, const struct types_scope *scope,
                           const struct types_shapes *shapes, struct syntax_span span,
                           struct type_error *error) {
    struct slice why;
    if (f == STDLIB_PUSH && first_is_list(args, scope, shapes))
        why = idioms_refusal(TEXT("push")).value;
    else if (f == STDLIB_REPLACE && args.count == 3)
        why = TEXT("`replace(nav, location)` is the router's; for text, write `s.replaceAll(find, with)`, "
                   "the web's `String.prototype.replaceAll`");
    else
        return true;
    return sink_err(TEXT("type-refused-idiom"), why, span, error);
}

// routes.rs:864-871
bool routes_needs_routes(enum stdlib f) {
    struct slice_list params = stdlib_params(f);
    EACH (ty, params)
        if (slice_in(*ty, "Router", "Entry", "list<Entry>"))
            return true;
    return slice_in(stdlib_returns(f), "Router", "Entry", "list<Entry>") || f == STDLIB_ENCODE_ROUTE_SEGMENT;
}

// routes.rs:873-882
bool routes_require_table(enum stdlib f, const struct types_shapes *shapes, struct syntax_span span,
                          struct type_error *error) {
    if (routes_needs_routes(f) && !shapes->routes.some)
        return sink_err(TEXT("type-unknown-function"), format("declare `routes` to use `{}`", stdlib_name(f)),
                        span, error);
    return true;
}

// routes.rs:884-907
bool routes_check_route_location(const struct expr *arg, const struct types_scope *scope,
                                 const struct types_shapes *shapes, struct type_error *error) {
    if (!shapes->routes.some)
        return true;
    const struct route_table *table = &shapes->routes.value;
    if (arg->kind == EXPR_TEMPLATE) {
        struct slice call = {};
        struct slice_option path = routes_path_call(arg->template.parts, table, scope, shapes);
        if (path.some)
            call = slice_contains(path.value, TEXT("`")) ? format(": write `` {} ``", path.value)
                                                         : format(": write `{}`", path.value);
        return sink_err(TEXT("route-template"),
                        format("a computed location is `path(\"route\", …)`, which encodes each parameter "
                               "(a `/` or `%` in a template's would make another location){}",
                               call),
                        arg->template.span, error);
    }
    if (arg->kind == EXPR_STR && !route_table_matches_pattern(table, arg->str.text).some)
        return sink_err(TEXT("route-no-match"), format("no route matches `{}`", arg->str.text), arg->str.span,
                        error);
    return true;
}

// routes.rs:909-929
bool routes_location(enum stdlib f, struct expr_list args, const struct types_scope *scope,
                     const struct types_shapes *shapes, struct type_error *error) {
    if (f == STDLIB_SEARCH_PARAM) {
        if (args.count < 2)
            UNREACHABLE("`searchParam` without its name argument");
        if (args.at[1].kind != EXPR_STR)
            return sink_err(
                TEXT("type-argument"),
                TEXT("`searchParam` declares a query parameter: use a string literal for its name"),
                expr_span(&args.at[1]), error);
    }
    if (f != STDLIB_OPEN && f != STDLIB_PUSH && f != STDLIB_REPLACE && f != STDLIB_GO && f != STDLIB_RESET)
        return true;
    if (args.count < 2)
        UNREACHABLE("a location function without its location argument");
    return routes_check_route_location(&args.at[1], scope, shapes, error);
}

// routes.rs:932-1002
bool routes_check_open_window(struct expr_list args, const struct types_scope *scope,
                              const struct types_shapes *shapes, struct syntax_span span,
                              struct type_error *error) {
    if (!shapes->routes.some)
        return sink_err(TEXT("type-open-window"), TEXT("declare `routes` to use `openWindow(...)`"), span,
                        error);
    const struct expr *positional = nullptr;
    bool saw_reuse = false;
    EACH (arg, args) {
        if (arg->kind == EXPR_NAMED_ARG && slice_is(arg->named_arg.name, "reuse")) {
            if (saw_reuse)
                return sink_err(TEXT("type-open-window"),
                                TEXT("duplicate `reuse=` argument in `openWindow(...)`"), arg->named_arg.span,
                                error);
            saw_reuse = true;
            struct types_ty ty = {};
            if (!inference_infer(arg->named_arg.value, scope, shapes, &ty, error))
                return false;
            if (ty.kind != TYPES_TY_BOOL)
                return sink_err(TEXT("type-open-window"),
                                TEXT("`reuse=` in `openWindow(...)` must be a `bool`"), arg->named_arg.span,
                                error);
        } else if (arg->kind == EXPR_NAMED_ARG) {
            return sink_err(TEXT("type-open-window"),
                            format("unknown argument `{}=` in `openWindow(...)`; only `reuse=` is supported",
                                   arg->named_arg.name),
                            arg->named_arg.span, error);
        } else {
            if (positional)
                return sink_err(
                    TEXT("type-open-window"),
                    TEXT("`openWindow(location[, reuse=bool])` takes one positional location argument"),
                    expr_span(arg), error);
            positional = arg;
        }
    }
    if (!positional)
        return sink_err(TEXT("type-open-window"),
                        TEXT("`openWindow(location[, reuse=bool])` requires a location argument"), span,
                        error);
    struct types_ty ty = {};
    if (!inference_infer(positional, scope, shapes, &ty, error))
        return false;
    if (ty.kind != TYPES_TY_STRING)
        return sink_err(TEXT("type-open-window"),
                        TEXT("`openWindow` location argument must be a `string` (use `path(...)`)"),
                        expr_span(positional), error);
    return routes_check_route_location(positional, scope, shapes, error);
}

// routes.rs:1004-1009
const struct route_param_kind_ast *routes_path_kind(const struct types_shapes *shapes, struct slice route,
                                                    struct slice param) {
    struct route_param_kind_ast *kind = slice_slice_pair_route_param_kind_ast_map_get(
        shapes->route_param_kinds, (struct slice_slice_pair){route, param});
    return kind ? kind : &TEXT_KIND;
}

// routes.rs:1011-1021
bool routes_accepts_route_value(const struct route_param_kind_ast *kind, const struct types_ty *ty) {
    switch (kind->kind) {
    case ROUTE_PARAM_KIND_AST_TEXT:
        return types_ty_is_string(ty) || ty->kind == TYPES_TY_NUMBER || ty->kind == TYPES_TY_ID;
    case ROUTE_PARAM_KIND_AST_SAFE_UINT:
    case ROUTE_PARAM_KIND_AST_SAFE_INT:
        return ty->kind == TYPES_TY_NUMBER
               || (ty->kind == TYPES_TY_ID && ty->id.carrier == ID_CARRIER_NUMBER);
    case ROUTE_PARAM_KIND_AST_BOOL:
        return ty->kind == TYPES_TY_BOOL;
    case ROUTE_PARAM_KIND_AST_ENUM:
        return types_ty_is_string(ty);
    }
    UNREACHABLE("a route parameter kind is one of five");
}
