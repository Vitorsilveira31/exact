// contract/cli/src/assert_scenarios/wrapper.rs
#include "../driver.h"

static void wrapper_strip_children_nodes(struct ast_node_list *nodes);
static struct expr wrapper_input(struct ast_component *host, struct slice_slice_pair_expr_map *defaults,
                                 struct slice name, struct type_expr_option ty, const struct expr *value);
static struct expr *wrapper_subst_boxed(const struct expr *e, struct slice_expr_ref_map map);
static struct expr_list wrapper_subst_list(const struct expr_list *list, struct slice_expr_ref_map map);

// wrapper.rs:9-203
struct ast_file_size_size_map_pair wrapper_build_wrapper_file(const struct types_checked *checked,
                                                              size_t target_idx,
                                                              const struct assert_scenario_decl *sc) {
    struct ast_file wrapper = ast_file_clone(checked->file);
    wrapper.routes = (struct routes_decl_option){};
    wrapper.sources.count = 0;
    if (wrapper.names.vnext) {
        struct v_next_syntax *vn = name_spans_vnext_mut(&wrapper.names);
        vn->asserts.count = 0;
        vn->assert_scenarios.count = 0;
        vn->previews.count = 0;
        vn->app = (struct app_decl_option){};
        vn->chrome.count = 0;
        vn->api_aliases.count = 0;
        vn->source_shapes.count = 0;
        vn->holes.count = 0;
        vn->refinements.count = 0;
        // The scenario decides for itself whether its calls need a second compile.
        vn->keep_keyed_calls = false;
        vn->share_all_calls = false;
    }

    struct size_size_map req_counts = {};
    const struct ast_component *target_ref = &checked->file->components.at[target_idx];
    const struct component_types *target_ct = &checked->types.components.at[target_idx];

    // Clone the target component into the root harness component:
    // - Non-action props become read-only root `state` bindings initialized to the scenario args
    //   (so target `state` initializers, `derive`s, `action`s, `requires`, and `expect`s all read them).
    // - Omitted `action(...)` props become empty `noop` actions on the root harness.
    // - Target's own states, derives, actions, and synthetic `__assert_*` derives stay at root level
    //   so `contract_lower` emits every one into `Plan` and `Runner` evaluates them on every turn.
    struct ast_component host = ast_component_clone(&wrapper.components.at[target_idx]);
    host.name = format("__AssertHost_{}", target_ref->name);
    struct syntax_ast_param_list orig_props = TAKE(&host.props);
    host.binding = nullptr;
    host.slot = false;
    host.unnamed_slot = false;
    host.persist.count = 0;
    host.requires.count = 0;
    host.properties.count = 0;

    // A root inject reads its default in file scope, so the component's names cannot
    // capture a scenario argument.
    struct slice_slice_pair_expr_map *defaults = &name_spans_vnext_mut(&wrapper.names)->prop_defaults;

    struct ast_binding_list prop_states = {};
    for (uint32_t pi = 0; pi < orig_props.count; pi++) {
        const struct syntax_ast_param *p = &orig_props.at[pi];
        const struct types_ty *prop_ty = pi < target_ct->props.count ? &target_ct->props.at[pi] : nullptr;
        if (prop_ty && prop_ty->kind == TYPES_TY_ACTION) {
            struct syntax_ast_param_list params = {};
            if (p->ty.some && p->ty.value.kind == TYPE_EXPR_ACTION && p->ty.value.action.params.some) {
                const struct type_expr_list *param_tys = &p->ty.value.action.params.value;
                for (uint32_t i = 0; i < param_tys->count; i++)
                    PUSH(&params, {format("__p{}", i), {true, type_expr_clone(&param_tys->at[i])}, sc->span});
            } else if (prop_ty->action.some) {
                const struct types_ty_list *tys = &prop_ty->action.value;
                for (uint32_t i = 0; i < tys->count; i++)
                    PUSH(&params, {format("__p{}", i),
                                   {true, wrapper_ty_to_type_expr(&tys->at[i], sc->span)},
                                   sc->span});
            }
            PUSH(&host.actions, {p->name, params, {}, {}, sc->span});
            continue;
        }
        const struct ast_attr *arg = nullptr;
        for (uint32_t i = 0; i < sc->args.count && !arg; i++)
            if (slice_equal(sc->args.at[i].name, p->name))
                arg = &sc->args.at[i];
        struct expr value;
        if (arg) {
            value = wrapper_input(&host, defaults, format("__assert_prop_{}", p->name),
                                  type_expr_option_clone(p->ty), &arg->value);
        } else {
            struct expr_option filled = ast_file_filled_default(checked->file, target_ref->name, p->name);
            if (!filled.some)
                UNREACHABLE("checked scenario supplies all required props");
            value = filled.value;
        }
        if (p->ty.some)
            value = (struct expr){EXPR_TYPED, .typed = {BOX(value), type_expr_clone(&p->ty.value), p->span}};
        PUSH(&prop_states, {p->name, value, p->span});
    }
    // Prepend prop states before target's own states so state initializers can read props.
    EXTEND(&prop_states, host.states);
    host.states = prop_states;

    // Attach synthetic `do` arg states, pre-step `Action.requires` derives, and `expect` derives.
    for (uint32_t step_idx = 0; step_idx < sc->steps.count; step_idx++) {
        const struct assert_step *step = &sc->steps.at[step_idx];
        if (step->kind == ASSERT_STEP_DO) {
            uint32_t declared = 0;
            while (declared < target_ref->actions.count && declared < target_ct->actions.count
                   && !slice_equal(target_ref->actions.at[declared].name, step->do_.action))
                declared++;
            if (declared == target_ref->actions.count || declared == target_ct->actions.count)
                continue;
            const struct ast_action *act = &target_ref->actions.at[declared];
            const struct types_ty_list *types = &target_ct->actions.at[declared];
            // A state holds each argument, so it is evaluated once.
            struct expr_list args = {};
            uint32_t count = step->do_.args.count;
            if (act->params.count < count)
                count = act->params.count;
            if (types->count < count)
                count = types->count;
            for (uint32_t arg_idx = 0; arg_idx < count; arg_idx++) {
                const struct expr *arg = &step->do_.args.at[arg_idx];
                const struct syntax_ast_param *param = &act->params.at[arg_idx];
                const struct types_ty *inferred = &types->at[arg_idx];
                struct slice name = format("__assert_arg_{}_{}", step_idx, arg_idx);
                struct type_expr_option ty = {true, param->ty.some
                                                        ? type_expr_clone(&param->ty.value)
                                                        : wrapper_ty_to_type_expr(inferred, expr_span(arg))};
                struct expr read = wrapper_input(&host, defaults, format("{}_input", name), ty, arg);
                PUSH(&host.states, {name, read, expr_span(arg)});
                PUSH(&args, ((struct expr){EXPR_IDENT, .ident = {name, expr_span(arg)}}));
            }
            if (act->requires.count) {
                size_size_map_put(&req_counts, step_idx, act->requires.count);
                struct slice_expr_ref_map subst = {};
                for (uint32_t i = 0; i < act->params.count && i < args.count; i++)
                    slice_expr_ref_map_put(&subst, act->params.at[i].name, &args.at[i]);
                for (uint32_t req_idx = 0; req_idx < act->requires.count; req_idx++) {
                    const struct requires_clause *req = &act->requires.at[req_idx];
                    PUSH(&host.derives, {format("__assert_req_{}_{}", step_idx, req_idx),
                                         wrapper_subst_expr(&req->expr, subst), req->span});
                }
            }
        } else {
            PUSH(&host.derives, {format("__assert_expect_{}_lhs", step_idx), expr_clone(&step->expect.lhs),
                                 step->expect.span});
            if (step->expect.rhs.some)
                PUSH(&host.derives, {format("__assert_expect_{}_rhs", step_idx),
                                     expr_clone(&step->expect.rhs.value), step->expect.span});
        }
    }

    // Strip `Action.requires` on the executable copy (we check them explicitly pre-step)
    // and replace any `Node::Children` in `host.view` with `Node::Empty` wrapped in a `column`.
    EACH (act, host.actions)
        act->requires.count = 0;
    wrapper_strip_children_nodes(&host.view);
    struct ast_node column = {.kind = AST_NODE_ELEMENT,
                              .element = {.tag = TEXT("column"), .children = host.view, .span = sc->span}};
    host.view = LIST_OF(struct ast_node_list, column);

    INSERT(&wrapper.components, 0, host);
    return (struct ast_file_size_size_map_pair){wrapper, req_counts};
}

// wrapper.rs:205-234
static void wrapper_strip_children_nodes(struct ast_node_list *nodes) {
    EACH (n, *nodes) {
        switch (n->kind) {
        case AST_NODE_CHILDREN: {
            struct syntax_span span = n->children.span;
            n->kind = AST_NODE_EMPTY;
            n->empty = span;
            break;
        }
        case AST_NODE_ELEMENT:
            wrapper_strip_children_nodes(&n->element.children);
            break;
        case AST_NODE_USE:
            wrapper_strip_children_nodes(&n->use.children);
            break;
        case AST_NODE_WHEN:
            wrapper_strip_children_nodes(&n->when.then);
            wrapper_strip_children_nodes(&n->when.otherwise);
            break;
        case AST_NODE_EACH:
            wrapper_strip_children_nodes(&n->each.body);
            break;
        case AST_NODE_LET:
            wrapper_strip_children_nodes(&n->let.body);
            break;
        case AST_NODE_WITH_STYLE:
            wrapper_strip_children_nodes(&n->with_style.body);
            break;
        case AST_NODE_SECTION:
            wrapper_strip_children_nodes(&n->section.body);
            break;
        case AST_NODE_MATCH:
            wrapper_strip_children_nodes(&n->match.some.second);
            wrapper_strip_children_nodes(&n->match.none);
            break;
        case AST_NODE_MATCH_ARMS:
            EACH (arm, n->match_arms.arms)
                wrapper_strip_children_nodes(&arm->body);
            break;
        case AST_NODE_EMPTY:
        case AST_NODE_SLOT:
        case AST_NODE_HOLE:
            break;
        }
    }
}

// wrapper.rs:236-250
struct type_expr wrapper_ty_to_type_expr(const struct types_ty *ty, struct syntax_span span) {
    switch (ty->kind) {
    case TYPES_TY_NUMBER:
        return (struct type_expr){TYPE_EXPR_NAMED, .named = {TEXT("number"), span}};
    case TYPES_TY_STRING:
        return (struct type_expr){TYPE_EXPR_NAMED, .named = {TEXT("string"), span}};
    case TYPES_TY_BOOL:
        return (struct type_expr){TYPE_EXPR_NAMED, .named = {TEXT("bool"), span}};
    case TYPES_TY_RECORD:
        return (struct type_expr){TYPE_EXPR_NAMED, .named = {ty->record, span}};
    case TYPES_TY_TAGGED_ENUM:
        return (struct type_expr){TYPE_EXPR_NAMED, .named = {ty->tagged_enum, span}};
    case TYPES_TY_OPTION:
        return (struct type_expr){TYPE_EXPR_OPTION,
                                  .option = {BOX(wrapper_ty_to_type_expr(ty->option, span)), span}};
    case TYPES_TY_LIST:
        return (struct type_expr){TYPE_EXPR_LIST,
                                  .list = {BOX(wrapper_ty_to_type_expr(ty->list, span)), span}};
    case TYPES_TY_BOUNDED_LIST:
        return (struct type_expr){TYPE_EXPR_LIST,
                                  .list = {BOX(wrapper_ty_to_type_expr(ty->bounded_list.item, span)), span}};
    case TYPES_TY_ENUM:
        return (struct type_expr){TYPE_EXPR_ENUM, .enum_ = {slice_list_clone(ty->enum_), span}};
    case TYPES_TY_ID:
        return (struct type_expr){TYPE_EXPR_ID, .id = {ty->id.entity, ty->id.carrier, span}};
    default:
        return (struct type_expr){TYPE_EXPR_NAMED, .named = {TEXT("string"), span}};
    }
}

// Makes a root inject for a scenario value, with its file-scope default, and reads the inject in the host.
static struct expr wrapper_input(struct ast_component *host, struct slice_slice_pair_expr_map *defaults,
                                 struct slice name, struct type_expr_option ty, const struct expr *value) {
    PUSH(&host->injects, {name, ty, expr_span(value)});
    slice_slice_pair_expr_map_put(defaults, (struct slice_slice_pair){host->name, name}, expr_clone(value));
    return (struct expr){EXPR_IDENT, .ident = {name, expr_span(value)}};
}

static struct expr *wrapper_subst_boxed(const struct expr *e, struct slice_expr_ref_map map) {
    return BOX(wrapper_subst_expr(e, map));
}

static struct expr_list wrapper_subst_list(const struct expr_list *list, struct slice_expr_ref_map map) {
    struct expr_list out = {};
    EACH (e, *list)
        PUSH(&out, wrapper_subst_expr(e, map));
    return out;
}

// wrapper.rs:252-400
struct expr wrapper_subst_expr(const struct expr *expr, struct slice_expr_ref_map map) {
    if (!map.count)
        return expr_clone(expr);
    switch (expr->kind) {
    case EXPR_IDENT: {
        const struct expr **found = slice_expr_ref_map_get(map, expr->ident.name);
        return found ? expr_clone(*found) : expr_clone(expr);
    }
    case EXPR_TYPED:
        return (struct expr){EXPR_TYPED, .typed = {wrapper_subst_boxed(expr->typed.value, map),
                                                   type_expr_clone(&expr->typed.type), expr->typed.span}};
    case EXPR_PARSE_ID:
        return (struct expr){EXPR_PARSE_ID, .parse_id = {expr->parse_id.entity, expr->parse_id.carrier,
                                                         wrapper_subst_boxed(expr->parse_id.expr, map),
                                                         expr->parse_id.span}};
    case EXPR_SOME:
        return (struct expr){EXPR_SOME,
                             .some = {wrapper_subst_boxed(expr->some.value, map), expr->some.span}};
    case EXPR_UNARY:
        return (struct expr){
            EXPR_UNARY,
            .unary = {expr->unary.op, wrapper_subst_boxed(expr->unary.operand, map), expr->unary.span}};
    case EXPR_BINARY:
        return (struct expr){EXPR_BINARY,
                             .binary = {expr->binary.op, wrapper_subst_boxed(expr->binary.left, map),
                                        wrapper_subst_boxed(expr->binary.right, map), expr->binary.span}};
    case EXPR_TERNARY:
        return (struct expr){EXPR_TERNARY,
                             .ternary = {wrapper_subst_boxed(expr->ternary.condition, map),
                                         wrapper_subst_boxed(expr->ternary.yes, map),
                                         wrapper_subst_boxed(expr->ternary.no, map), expr->ternary.span}};
    case EXPR_MEMBER:
        return (struct expr){EXPR_MEMBER, .member = {wrapper_subst_boxed(expr->member.base, map),
                                                     expr->member.field, expr->member.span}};
    case EXPR_CALL:
        return (struct expr){
            EXPR_CALL, .call = {expr->call.name, wrapper_subst_list(&expr->call.args, map), expr->call.span}};
    case EXPR_RECORD_UPDATE:
        return (struct expr){EXPR_RECORD_UPDATE,
                             .record_update = {wrapper_subst_boxed(expr->record_update.base, map),
                                               wrapper_subst_list(&expr->record_update.fields, map),
                                               expr->record_update.span}};
    case EXPR_NAMED_ARG:
        return (struct expr){EXPR_NAMED_ARG, .named_arg = {expr->named_arg.name,
                                                           wrapper_subst_boxed(expr->named_arg.value, map),
                                                           expr->named_arg.span}};
    case EXPR_LIST:
        return (struct expr){EXPR_LIST,
                             .list = {wrapper_subst_list(&expr->list.items, map), expr->list.span}};
    case EXPR_TEMPLATE: {
        struct template_part_list parts = {};
        EACH (part, expr->template.parts) {
            if (part->kind == TEMPLATE_PART_TEXT)
                PUSH(&parts, ((struct template_part){TEMPLATE_PART_TEXT, .text = part->text}));
            else
                PUSH(&parts, ((struct template_part){TEMPLATE_PART_EXPR,
                                                     .expr = wrapper_subst_expr(&part->expr, map)}));
        }
        return (struct expr){EXPR_TEMPLATE, .template = {parts, expr->template.span}};
    }
    case EXPR_LET: {
        struct slice_expr_ref_map inner = slice_expr_ref_map_clone(map);
        slice_expr_ref_map_remove(&inner, expr->let.name, nullptr);
        return (struct expr){EXPR_LET, .let = {expr->let.name, wrapper_subst_boxed(expr->let.value, map),
                                               wrapper_subst_boxed(expr->let.body, inner), expr->let.span}};
    }
    case EXPR_MATCH: {
        struct slice_expr_ref_map inner = slice_expr_ref_map_clone(map);
        slice_expr_ref_map_remove(&inner, expr->match.var, nullptr);
        return (struct expr){EXPR_MATCH,
                             .match = {wrapper_subst_boxed(expr->match.subject, map), expr->match.var,
                                       wrapper_subst_boxed(expr->match.some, inner),
                                       wrapper_subst_boxed(expr->match.none, map), expr->match.span}};
    }
    case EXPR_ARROW: {
        struct slice_expr_ref_map inner = slice_expr_ref_map_clone(map);
        EACH (p, expr->arrow.params)
            slice_expr_ref_map_remove(&inner, *p, nullptr);
        return (struct expr){EXPR_ARROW,
                             .arrow = {slice_list_clone(expr->arrow.params),
                                       wrapper_subst_boxed(expr->arrow.body, inner), expr->arrow.span}};
    }
    case EXPR_ENUM_VARIANT:
        return (struct expr){EXPR_ENUM_VARIANT,
                             .enum_variant = {expr->enum_variant.enum_name, expr->enum_variant.variant,
                                              wrapper_subst_list(&expr->enum_variant.args, map),
                                              expr->enum_variant.span}};
    case EXPR_ENUM_MATCH: {
        struct enum_match_arm_list arms = {};
        EACH (a, expr->enum_match.arms) {
            struct slice_expr_ref_map inner = slice_expr_ref_map_clone(map);
            struct slice_list bindings = match_pattern_bindings(&a->pattern);
            EACH (b, bindings)
                slice_expr_ref_map_remove(&inner, *b, nullptr);
            PUSH(&arms, ((struct enum_match_arm){match_pattern_clone(&a->pattern),
                                                 wrapper_subst_expr(&a->body, inner), a->span}));
        }
        struct outcome_subject *outcome = nullptr;
        if (expr->enum_match.outcome)
            outcome = BOX(outcome_subject_clone(expr->enum_match.outcome));
        return (struct expr){EXPR_ENUM_MATCH,
                             .enum_match = {wrapper_subst_boxed(expr->enum_match.subject, map), outcome, arms,
                                            expr->enum_match.span}};
    }
    case EXPR_OUTCOME_IS:
        return (struct expr){EXPR_OUTCOME_IS,
                             .outcome_is = {wrapper_subst_boxed(expr->outcome_is.subject, map),
                                            expr->outcome_is.variant, expr->outcome_is.span}};
    case EXPR_NUMBER:
    case EXPR_STR:
    case EXPR_BOOL:
    case EXPR_NONE:
    case EXPR_HOLE:
        return expr_clone(expr);
    }
    UNREACHABLE("wrapper_subst_expr: unknown expression");
}
