// contract/types/src/routes_results.rs
#include "types.h"

static struct slice_types_ty_pair *result_receiver(struct slice_types_ty_pair_list receivers,
                                                   struct slice screen) {
    EACH (r, receivers) {
        if (slice_equal(r->first, screen))
            return r;
    }
    return nullptr;
}

static bool result_writes_local(const struct ast_component *c, const struct stmt *s) {
    if (s->kind != STMT_ASSIGN)
        return false;
    EACH (st, c->states) {
        if (slice_equal(st->name, s->assign.target))
            return true;
    }
    return false;
}

static bool result_body_writes_local(const struct ast_component *c, struct stmt_list body) {
    for (uint32_t i = 0; i < body.count; i++) {
        if (!result_writes_local(c, &body.at[i]))
            return false;
    }
    return true;
}

// routes_results.rs:4-80
bool results_declare(const struct ast_file *file, const struct routes_decl *routes,
                     struct types_shapes *shapes, struct type_error *error) {
    struct slice_types_ty_pair_list receivers = {};
    EACH (c, file->components) {
        EACH (a, c->actions) {
            struct stmt_expr_ref_expr_ref_triple_option call = routes_result_call(a->body, routes->slot);
            if (!call.some)
                continue;
            const struct expr *value = call.value.second;
            const struct expr *path = call.value.third;
            struct syntax_span at = expr_span(value);
            if (!slice_set_has(shapes->route_components, c->name))
                return sink_err(TEXT("route-result"),
                                TEXT("Use `result` in a route component or open a visit-local `dialog`."), at,
                                error);
            if (!path)
                continue;
            struct slice_list_option screens = {};
            if (path->kind == EXPR_CALL && slice_is(path->call.name, "path") && path->call.args.count
                && path->call.args.at[0].kind == EXPR_STR)
                screens = results_screens(routes, c->name, path->call.args.at[0].str.text);
            if (!screens.some)
                return sink_err(TEXT("route-result"),
                                TEXT("Push a named destination with a route component, as in `push(nav, "
                                     "path(\"pick\"), result=choose)`."),
                                expr_span(path), error);
            const struct ast_action *receiver = nullptr;
            EACH (r, c->actions) {
                if (value->kind == EXPR_IDENT && slice_equal(value->ident.name, r->name)) {
                    receiver = r;
                    break;
                }
            }
            if (!receiver || receiver->params.count != 1 || !receiver->body.count
                || !result_body_writes_local(c, receiver->body))
                return sink_err(TEXT("route-result"),
                                TEXT("Name an action of this visit with one typed parameter that writes "
                                     "local state, such as `result=choose`."),
                                at, error);
            const struct syntax_ast_param *param = &receiver->params.at[0];
            if (!param->ty.some)
                return sink_err(
                    TEXT("route-result"),
                    TEXT("Declare the result parameter type, as in `action choose(value: string)`."), at,
                    error);
            struct types_ty ty;
            if (!types_shapes_resolve(shapes, &param->ty.value, &ty, error))
                return false;
            for (uint32_t i = 0; i < screens.value.count; i++) {
                struct slice screen = screens.value.at[i];
                struct slice_types_ty_pair *known = result_receiver(receivers, screen);
                if (known) {
                    if (!types_ty_equal(&known->second, &ty))
                        return sink_err(TEXT("route-result"),
                                        format("Use the same result type for every push of `{}`.", screen),
                                        at, error);
                    continue;
                }
                PUSH(&receivers, {screen, types_ty_clone(&ty)});
            }
        }
    }
    EACH (c, file->components) {
        EACH (a, c->actions) {
            struct stmt_expr_ref_expr_ref_triple_option call = routes_result_call(a->body, routes->slot);
            if (!call.some || call.value.third)
                continue;
            struct slice_types_ty_pair *ty = result_receiver(receivers, c->name);
            if (!ty)
                return sink_err(TEXT("route-result"),
                                format("No push supplies a result action for `{}`. Add `result=choose` on "
                                       "push or use plain Back.",
                                       c->name),
                                expr_span(call.value.second), error);
            syntax_span_types_ty_map_put(&shapes->route_returns, a->span, types_ty_clone(&ty->second));
        }
    }
    return true;
}

// The component bound to the first row named `name`, if that row has one.
static bool results_screen(const struct routes_decl *routes, struct slice name, struct slice *out) {
    EACH (r, routes->rows) {
        if (!slice_equal(r->name, name))
            continue;
        *out = r->component.value;
        return r->component.some;
    }
    return false;
}

// routes_results.rs:83-97
struct slice_list_option results_screens(const struct routes_decl *routes, struct slice caller,
                                         struct slice name) {
    struct slice child;
    if (!slice_strip_prefix(name, TEXT("./"), &child)) {
        struct slice screen;
        if (!results_screen(routes, name, &screen))
            return (struct slice_list_option){};
        return (struct slice_list_option){true, LIST_OF(struct slice_list, screen)};
    }
    struct slice_list screens = {};
    EACH (r, routes->rows) {
        if (!r->component.some || !slice_equal(r->component.value, caller))
            continue;
        struct slice screen;
        if (!results_screen(routes, format("{}.{}", r->name, child), &screen))
            return (struct slice_list_option){};
        PUSH(&screens, screen);
    }
    return (struct slice_list_option){true, screens};
}
