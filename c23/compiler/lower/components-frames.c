// contract/lower/src/components_frames.rs
#include "lower.h"

static const struct slice FRAMED_BODY_TAGS_1[] = {
    TEXT("view"),     TEXT("column"), TEXT("row"),  TEXT("text"),  TEXT("image"),    TEXT("hr"),
    TEXT("progress"), TEXT("button"), TEXT("link"), TEXT("input"), TEXT("svg"),      TEXT("g"),
    TEXT("path"),     TEXT("circle"), TEXT("rect"), TEXT("line"),  TEXT("polyline"), TEXT("polygon"),
};
const struct slice_list FRAMED_BODY_TAGS = {(void *)FRAMED_BODY_TAGS_1, 18, 0};
static const struct slice FRAMED_ROOTS_1[] = {
    TEXT("view"), TEXT("column"),   TEXT("row"),    TEXT("text"),
    TEXT("svg"),  TEXT("progress"), TEXT("button"), TEXT("link"),
};
static const struct slice_list FRAMED_ROOTS = {(void *)FRAMED_ROOTS_1, 8, 0};
static const struct slice SVG_INNER_TAGS_1[] = {
    TEXT("g"), TEXT("path"), TEXT("circle"), TEXT("rect"), TEXT("line"), TEXT("polyline"), TEXT("polygon"),
};
const struct slice_list SVG_INNER_TAGS = {(void *)SVG_INNER_TAGS_1, 7, 0};
static const struct slice FRAMED_PLACED_ATTRS_1[] = {
    TEXT("aria-actions"),
    TEXT("aria-details"),
    TEXT("-exact-menu-indicator"),
    TEXT("-exact-menu-keys"),
    TEXT("-exact-menu-remove"),
    TEXT("contextTarget"),
    TEXT("delete"),
    TEXT("historyswipe"),
    TEXT("listStyle"),
    TEXT("navigate"),
    TEXT("popover"),
    TEXT("requires"),
    TEXT("surface"),
    TEXT("swipeLeading"),
    TEXT("swipeTrailing"),
    TEXT("wheel"),
    TEXT("wrap-flow"),
};
static const struct slice_list FRAMED_PLACED_ATTRS = {(void *)FRAMED_PLACED_ATTRS_1, 17, 0};
static const struct slice FRAMED_ROLES_1[] = {
    TEXT("img"),         TEXT("log"),    TEXT("none"),      TEXT("presentation"),
    TEXT("progressbar"), TEXT("region"), TEXT("separator"),
};
static const struct slice_list FRAMED_ROLES = {(void *)FRAMED_ROLES_1, 7, 0};

static bool components_frames_framed_placed(const struct ast_attr *a);
static bool components_frames_framed_element(struct slice tag, struct ast_attr_list attrs,
                                             struct bool_slice_set_option_bool_triple arg2,
                                             struct slice *error);
static struct slice_types_ty_list_map_option components_frames_bare_signatures(
    const struct ast_component *c, const struct component_types *ct, const struct types *types);
static bool components_frames_framed_statements(struct stmt_list stmts, struct slice_size_map action_props);

// Whether `a` is a literal `role` other than `tabpanel`, which the element's copy drops (`copyable`).
static bool frames_copy_role(const struct ast_attr *a) {
    return slice_is(a->name, "role") && a->value.kind == EXPR_STR && !slice_is(a->value.str.text, "tabpanel");
}

// Whether the value of `a` reads the resource that the component's own `@exact_rm` names.
static bool frames_reads_rm_resource(const struct ast_attr *a) {
    EACH (e, expr_walk(&a->value))
        if ((*e)->kind == EXPR_IDENT && slice_equal((*e)->ident.name, EXACT_RM_RESOURCE))
            return true;
    return false;
}

// Whether an attribute gives a button the native look, through a class that the caller shares.
static bool frames_native_attr(const struct ast_attr *a, struct slice_set_option classes) {
    if (components_frames_native_look(a))
        return true;
    if (!slice_is(a->name, "class"))
        return false;
    EACH (e, expr_walk(&a->value))
        if ((*e)->kind == EXPR_IDENT && classes.some && slice_set_has(classes.value, (*e)->ident.name))
            return true;
    return false;
}

// Whether `nodes` hold a `children` node, through their own nodes.
static bool frames_has_children(struct ast_node_list nodes) {
    EACH (n, ast_node_walk(nodes))
        if ((*n)->kind == AST_NODE_CHILDREN)
            return true;
    return false;
}

// Whether `nodes` hold a `children` or a `slot` node, through their own nodes.
static bool frames_has_children_or_slot(struct ast_node_list nodes) {
    EACH (n, ast_node_walk(nodes))
        if ((*n)->kind == AST_NODE_CHILDREN || (*n)->kind == AST_NODE_SLOT)
            return true;
    return false;
}

// Whether every type of `list` is complete.
static bool frames_all_complete(struct types_ty_list list) {
    EACH (ty, list)
        if (!types_ty_is_complete(ty))
            return false;
    return true;
}

// Whether `name` is the name of a state of `c`.
static bool frames_names_state(const struct ast_component *c, struct slice name) {
    EACH (s, c->states)
        if (slice_equal(s->name, name))
            return true;
    return false;
}

// Whether a `when` arm can hold a shared body's root: empty, or one root that is not an `svg`.
static bool frames_arm_fits(struct ast_node_list arm) {
    if (!arm.count)
        return true;
    struct slice_option root = components_frames_root_element_tag(arm);
    return root.some && !slice_is(root.value, "svg");
}

// components_frames.rs:66-71
static bool components_frames_framed_placed(const struct ast_attr *a) {
    if (slice_is(a->name, "role"))
        return !(a->value.kind == EXPR_STR && slice_list_has(FRAMED_ROLES, a->value.str.text));
    return slice_list_has(FRAMED_PLACED_ATTRS, a->name) || slice_starts(a->name, TEXT("navigation"));
}

// components_frames.rs:73-78
bool components_frames_native_look(const struct ast_attr *a) {
    return slice_is(a->name, "-exact-return-presses") || slice_equal(a->name, BUTTON_ROLE)
           || (slice_is(a->name, "appearance") && a->value.kind == EXPR_STR
               && slice_is(a->value.str.text, "auto"));
}

// components_frames.rs:83-116
// Refuse an element whose lowering reads what surrounds the component. `classes` names the
// classes that give a button the native look, or is `None` when no class can be shared. `keyed`
// admits the tags of modules.
static bool components_frames_framed_element(struct slice tag, struct ast_attr_list attrs,
                                             struct bool_slice_set_option_bool_triple arg2,
                                             struct slice *error) {
    bool in_svg = arg2.first;
    struct slice_set_option classes = arg2.second;
    bool keyed = arg2.third;
    // Native buttons need the caller's header, popover or dialog context.
    if (slice_is(tag, "button")) {
        EACH (a, attrs)
            if (frames_native_attr(a, classes)) {
                *error = TEXT("native-button");
                return false;
            }
    }
    if (!(slice_list_has(FRAMED_BODY_TAGS, tag) || (keyed && native_is_module_tag(tag)))
        || (!in_svg && slice_list_has(SVG_INNER_TAGS, tag))
        || (in_svg && !slice_is(tag, "svg") && !slice_list_has(SVG_INNER_TAGS, tag))) {
        *error = TEXT("disallowed-body-tag");
        return false;
    }
    EACH (a, attrs)
        if (components_frames_framed_placed(a) || (!classes.some && slice_is(a->name, "class"))
            || frames_reads_rm_resource(a)) {
            *error = TEXT("placed-or-ambient-attr");
            return false;
        }
    return true;
}

// components_frames.rs:121-142
// Whether a shared body can hold a copy of `c`: each element could be in a shared body of
// its own, apart from a literal role other than `tabpanel`, whose element waits for its tab.
// A `strong` or `em` run reads only its parent's tag, which the body holds.
bool components_frames_copyable(const struct ast_component *c, struct slice_set_option classes) {
    struct slice_option root = components_frames_root_element_tag(c->view);
    bool in_svg = root.some && slice_is(root.value, "svg");
    EACH (n, ast_node_walk(c->view)) {
        const struct ast_node *node = *n;
        switch (node->kind) {
        case AST_NODE_ELEMENT: {
            struct ast_attr_list attrs = {};
            EACH (a, node->element.attrs)
                if (!frames_copy_role(a))
                    PUSH(&attrs, *a);
            struct slice tag = node->element.tag;
            if (slice_in(tag, "strong", "em"))
                tag = TEXT("text");
            struct slice ignored = {};
            if (!components_frames_framed_element(
                    tag, attrs, (struct bool_slice_set_option_bool_triple){in_svg, classes, false}, &ignored))
                return false;
            break;
        }
        case AST_NODE_MATCH_ARMS:
        case AST_NODE_EMPTY:
        case AST_NODE_SECTION:
        case AST_NODE_SLOT:
        case AST_NODE_HOLE:
            return false;
        default:
            break;
        }
    }
    return true;
}

// components_frames.rs:149-250
// Return whether the body needs a frame, and what each retained use must bind its bare
// `action` props to.
bool components_frames_framed_candidate(const struct ast_component *c, const struct component_types *ct,
                                        const struct types *types, struct slice_set_option classes,
                                        struct bool_bool_pair arg4,
                                        struct bool_slice_types_ty_list_map_pair *out, struct slice *error) {
    bool keyed = arg4.first;
    bool strict = arg4.second;
    EACH (params, ct->actions)
        if (types_ty_list_action(*params)) {
            *error = TEXT("needs-list-row");
            return false;
        }
    EACH (ty, ct->props) {
        struct types_ty_list_option params = components_frames_action_prop_params(ty);
        if (params.some && types_ty_list_action(params.value)) {
            *error = TEXT("needs-list-row");
            return false;
        }
    }
    struct slice_types_ty_list_map_option bare = components_frames_bare_signatures(c, ct, types);
    if (!bare.some) {
        *error = TEXT("incomplete-types-or-impure-action");
        return false;
    }
    struct slice_types_ty_list_map untyped = bare.value;
    // A statement names no types, so it can call a bare action only without arguments.
    struct slice_size_map action_props = {};
    struct syntax_ast_param_ref_list inputs = components_component_inputs(c);
    for (uint32_t i = 0; i < inputs.count && i < ct->props.count; i++) {
        struct types_ty_list *typed = slice_types_ty_list_map_get(untyped, inputs.at[i]->name);
        if (typed && typed->count)
            continue;
        struct types_ty_list_option params = components_frames_action_prop_params(&ct->props.at[i]);
        if (params.some)
            slice_size_map_put(&action_props, inputs.at[i]->name, params.value.count);
    }
    bool props_ok = frames_all_complete(ct->props);
    bool states_ok = frames_all_complete(ct->slots);
    for (uint32_t i = 0; i < c->states.count; i++)
        if (ast_component_persists(c, c->states.at[i].name))
            states_ok = false;
    bool derives_ok = frames_all_complete(ct->derives);
    bool actions_ok = true;
    EACH (params, ct->actions)
        if (!frames_all_complete(*params))
            actions_ok = false;
    EACH (a, c->actions) {
        EACH (e, ast_action_effects(a))
            if (!frames_names_state(c, e->target))
                actions_ok = false;
        if (!components_frames_framed_statements(a->body, action_props))
            actions_ok = false;
    }
    if (!(props_ok && states_ok && derives_ok && actions_ok)) {
        *error = TEXT("incomplete-types-or-impure-action");
        return false;
    }
    // One root: an element or an `if`, which a `Node::WithStyle` can wrap.
    struct slice_option root = components_frames_root_element_tag(c->view);
    if (!root.some) {
        *error = TEXT("disallowed-view-root");
        return false;
    }
    bool in_svg = slice_is(root.value, "svg");
    bool icon = components_drawings_drawings(c).some;
    bool saw_framed_feature =
        c->states.count > 0 || c->actions.count > 0 || action_props.count > 0 || untyped.count > 0;

    EACH (n, ast_node_walk(c->view)) {
        const struct ast_node *node = *n;
        switch (node->kind) {
        case AST_NODE_WHEN:
        case AST_NODE_MATCH:
        case AST_NODE_EACH:
            if (in_svg && !icon) {
                *error = TEXT("conditional-svg");
                return false;
            }
            break;
        case AST_NODE_ELEMENT: {
            struct slice tag = node->element.tag;
            struct ast_attr_list attrs = node->element.attrs;
            bool holds = frames_has_children(node->element.children);
            // The merged label includes text that only the caller has.
            bool merged = false;
            EACH (a, attrs)
                if (slice_is(a->name, "a11y-merge") && !(a->value.kind == EXPR_BOOL && !a->value.bool_.value))
                    merged = true;
            if (merged && holds) {
                *error = TEXT("merged-children");
                return false;
            }
            // A `scroll` among the children needs the values that the caller gives the box.
            if (strict && scroll_bounds_sized_by_call(c, attrs) && holds) {
                *error = TEXT("sized-children");
                return false;
            }
            saw_framed_feature |= slice_in(tag, "button", "link", "input");
            TRY(components_frames_framed_element(
                tag, attrs, (struct bool_slice_set_option_bool_triple){in_svg, classes, keyed}, error));
            break;
        }
        // The caller lowers `children` without the body's `with style`.
        case AST_NODE_WITH_STYLE:
            if (strict && frames_has_children_or_slot(node->with_style.body)) {
                *error = TEXT("styled-children");
                return false;
            }
            saw_framed_feature = true;
            break;
        case AST_NODE_USE:
            if (ast_node_has_local_id_calls(node->use.children)) {
                *error = TEXT("slot-local-id");
                return false;
            }
            saw_framed_feature = true;
            break;
        case AST_NODE_CHILDREN:
            saw_framed_feature = true;
            break;
        case AST_NODE_MATCH_ARMS:
        case AST_NODE_EMPTY:
        case AST_NODE_SECTION:
        case AST_NODE_SLOT:
        case AST_NODE_HOLE:
            *error = TEXT("disallowed-body-node");
            return false;
        default:
            break;
        }
    }
    out->first = saw_framed_feature;
    out->second = untyped;
    return true;
}

// components_frames.rs:255-261
// The calls that a shared body needs, where `nested` tells that another shared body calls it.
// An `if` at the root adds a region to the body, and an app that shares nothing else links the
// engine's component code for it, so a few small calls do not repay it.
size_t components_frames_min_uses(const struct ast_component *c, bool nested) {
    struct slice_option root = components_frames_root_element_tag(c->view);
    if (root.some && slice_is(root.value, "if"))
        return 4;
    return nested ? 1 : 2;
}

// components_frames.rs:263-285
struct slice_option components_frames_root_element_tag(struct ast_node_list view) {
    if (view.count != 1)
        return (struct slice_option){};
    const struct ast_node *node = &view.at[0];
    switch (node->kind) {
    case AST_NODE_ELEMENT:
        if (slice_list_has(FRAMED_ROOTS, node->element.tag) || native_is_module_tag(node->element.tag))
            return (struct slice_option){true, node->element.tag};
        return (struct slice_option){};
    case AST_NODE_WITH_STYLE:
        return components_frames_root_element_tag(node->with_style.body);
    case AST_NODE_WHEN:
        // Each arm mounts one root or none, in the region that takes the place of the root.
        if (frames_arm_fits(node->when.then) && frames_arm_fits(node->when.otherwise))
            return (struct slice_option){true, TEXT("if")};
        return (struct slice_option){};
    default:
        return (struct slice_option){};
    }
}

// components_frames.rs:289-295
// The parameters of an action prop. A bare `action` that takes any has them written into the
// types that lowering reads (`Prepared::types`).
struct types_ty_list_option components_frames_action_prop_params(const struct types_ty *ty) {
    if (ty->kind != TYPES_TY_ACTION)
        return (struct types_ty_list_option){};
    if (!ty->action.some)
        return (struct types_ty_list_option){true, {}};
    return ty->action;
}

// components_frames.rs:299-317
// Give each bare `action` prop the parameters that its body supplies, as if the declaration
// had written them.
struct types_option components_frames_with_signatures(const struct ast_file *file, const struct types *types,
                                                      struct types_option projected,
                                                      struct slice_slice_types_ty_list_map_map untyped) {
    for (uint32_t ci = 0; ci < file->components.count; ci++) {
        const struct ast_component *c = &file->components.at[ci];
        struct slice_types_ty_list_map *signatures = slice_slice_types_ty_list_map_map_get(untyped, c->name);
        if (!signatures)
            continue;
        struct syntax_ast_param_ref_list inputs = components_component_inputs(c);
        for (uint32_t pi = 0; pi < inputs.count; pi++) {
            struct types_ty_list *params = slice_types_ty_list_map_get(*signatures, inputs.at[pi]->name);
            if (!params || !params->count)
                continue;
            if (!projected.some)
                projected = (struct types_option){true, types_clone(types)};
            projected.value.components.at[ci].props.at[pi] =
                (struct types_ty){.kind = TYPES_TY_ACTION, .action = {true, types_ty_list_clone(*params)}};
        }
    }
    return projected;
}

// The state of one `bare_signatures` walk: what the closure there reads and fills.
struct bare_walk {
    const struct types *types;
    struct slice_set bare;
    struct slice_set reads;
    struct slice_types_ty_list_map found;
    bool agree;
};

// Visit one node of a view: its own expressions are read, and each action handler that calls a
// bare `action` prop contributes the types it supplies.
static void bare_walk_visit(void *context, const struct ast_node *node, const struct types_scope *scope) {
    struct bare_walk *walk = context;
    if (node->kind != AST_NODE_ELEMENT) {
        EACH (e, ast_node_exprs(node))
            components_frames_collect_expr_idents(*e, &walk->reads);
        return;
    }
    EACH (p, node->element.positional)
        components_frames_collect_expr_idents(p, &walk->reads);
    EACH (a, node->element.attrs) {
        struct expr_ref_handler_switch_option_pair handler = syntax_switched_handler(a->name, &a->value);
        struct slice_expr_list_pair_option called = components_frames_split_action_arg(handler.first);
        if (called.some
            && !(slice_set_has(walk->bare, called.value.first) && payload_is_handler(a->name, &a->value)))
            called.some = false;
        if (!called.some) {
            components_frames_collect_expr_idents(&a->value, &walk->reads);
            continue;
        }
        EACH (value, called.value.second)
            components_frames_collect_expr_idents(value, &walk->reads);
        if (handler.second.some)
            components_frames_collect_expr_idents(handler.second.value.condition, &walk->reads);
        struct slice_option control = controls_payload_control(node->element.tag, node->element.attrs);
        struct types_ty_list_option params =
            components_frames_supplied(a->name, control, called.value.second, scope, walk->types);
        bool same = false;
        if (params.some) {
            bool fresh = false;
            struct types_ty_list *found =
                slice_types_ty_list_map_entry(&walk->found, called.value.first, &fresh);
            if (fresh)
                *found = types_ty_list_clone(params.value);
            same = types_ty_list_equal(*found, params.value);
        }
        walk->agree &= same;
    }
}

// components_frames.rs:322-388
// What the handlers of `c` supply to each bare `action` prop: their arguments, then the event's
// payload. `None` when two handlers differ, a type is not known, or the prop is read anywhere
// else.
static struct slice_types_ty_list_map_option components_frames_bare_signatures(
    const struct ast_component *c, const struct component_types *ct, const struct types *types) {
    struct bare_walk walk = {.types = types};
    struct syntax_ast_param_ref_list inputs = components_component_inputs(c);
    for (uint32_t i = 0; i < inputs.count && i < ct->props.count; i++)
        if (ct->props.at[i].kind == TYPES_TY_ACTION && !ct->props.at[i].action.some)
            slice_set_add(&walk.bare, inputs.at[i]->name);
    if (!walk.bare.count)
        return (struct slice_types_ty_list_map_option){true, walk.found};
    EACH (s, c->states)
        components_frames_collect_expr_idents(&s->expr, &walk.reads);
    EACH (d, c->derives)
        components_frames_collect_expr_idents(&d->expr, &walk.reads);
    EACH (a, c->actions)
        components_frames_collect_stmt_idents(a->body, &walk.reads);
    struct types_scope scope = types_component_scope(types, c, ct);
    walk.agree = true;
    vnext_visit_scoped(c->view, &scope, &types->shapes, bare_walk_visit, &walk);
    EACH (name, walk.bare)
        slice_types_ty_list_map_entry(&walk.found, *name, nullptr);
    // A statement checks its own arity (`framed_statements`), so `reads` holds only values.
    bool disjoint = true;
    EACH (name, walk.bare)
        if (slice_set_has(walk.reads, *name))
            disjoint = false;
    if (!(walk.agree && disjoint))
        return (struct slice_types_ty_list_map_option){};
    return (struct slice_types_ty_list_map_option){true, walk.found};
}

// components_frames.rs:392-414
// The types of the values that a handler for `event` calls its action with, without the
// event's optional record.
struct types_ty_list_option components_frames_supplied(struct slice event, struct slice_option control,
                                                       struct expr_list args, const struct types_scope *scope,
                                                       const struct types *types) {
    struct types_ty_list params = {};
    EACH (arg, args) {
        struct types_ty ty = {};
        struct type_error ignored = {};
        if (!inference_infer(arg, scope, &types->shapes, &ty, &ignored))
            return (struct types_ty_list_option){};
        if (!types_ty_is_complete(&ty))
            return (struct types_ty_list_option){};
        PUSH(&params, ty);
    }
    EACH (pair, payload_handler_parameters(event, control)) {
        enum types_ty_kind kind;
        if (slice_is(pair->second, "bool"))
            kind = TYPES_TY_BOOL;
        else if (slice_is(pair->second, "number"))
            kind = TYPES_TY_NUMBER;
        else if (slice_is(pair->second, "string"))
            kind = TYPES_TY_STRING;
        else
            return (struct types_ty_list_option){};
        PUSH(&params, ((struct types_ty){.kind = kind}));
    }
    struct slice typed = syntax_typed_event(event, control);
    if (!payload_handler_accepts(typed, args.count, params))
        return (struct types_ty_list_option){};
    return (struct types_ty_list_option){true, params};
}

// components_frames.rs:416-438
static bool components_frames_framed_statements(struct stmt_list stmts, struct slice_size_map action_props) {
    EACH (s, stmts) {
        switch (s->kind) {
        case STMT_LET:
        case STMT_ASSIGN:
            break;
        case STMT_COMMAND: {
            // Bare focus() brings a window forward and blur() acts on the active field.
            struct slice name = s->command.name;
            struct expr_list args = s->command.args;
            if (slice_in(name, "blur", "focus", "selectText")) {
                if (args.count != 1)
                    return false;
            } else if (slice_is(name, "setSelectionRange")) {
                if (!((args.count == 3 || args.count == 4) && !expr_command_then(args).some))
                    return false;
            } else {
                size_t *arity = slice_size_map_get(action_props, name);
                if (slice_list_has(HOST_COMMANDS, name) || !arity || *arity != args.count)
                    return false;
            }
            break;
        }
        case STMT_IF:
            if (!components_frames_framed_statements(s->if_.then, action_props)
                || !components_frames_framed_statements(s->if_.otherwise, action_props))
                return false;
            break;
        case STMT_MATCH:
            if (!components_frames_framed_statements(s->match.some.second, action_props)
                || !components_frames_framed_statements(s->match.none, action_props))
                return false;
            break;
        case STMT_MATCH_ARMS:
            EACH (arm, s->match_arms.arms)
                if (!components_frames_framed_statements(arm->body, action_props))
                    return false;
            break;
        default:
            return false;
        }
    }
    return true;
}
