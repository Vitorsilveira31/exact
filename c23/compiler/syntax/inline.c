// contract/syntax/src/inline.rs
#include "syntax.h"

static const struct slice DEVICE_FACTS_1[] = {TEXT("exactViewport"), TEXT("exactPage")};
static const struct slice_list DEVICE_FACTS = {(void *)DEVICE_FACTS_1, 2, 0};

static void inline_drop_undrawn_fills(struct ast_node_list *nodes, struct slice_set discarded);
static struct expanded_syntax_error_list_pair inline_expand_with_sites(const struct ast_file *file,
                                                                       struct bool_arms_expansion_pair flags,
                                                                       struct slice_set_option compiled);

// inline.rs:51-61
bool inline_err(struct slice id, struct slice message, struct syntax_span span, struct syntax_error *error) {
    *error = (struct syntax_error){id, message, span};
    return false;
}

// inline.rs:65-67
struct slice inline_lifted(struct slice name, uint32_t n) {
    return format("{}#{}", name, n);
}

// inline.rs:74-85
bool inline_device_fact(const struct resource_decl *r) {
    // A literal element id names the same mounted box in every use.
    const struct expr *args = r->args.at;
    bool shared = slice_list_has(DEVICE_FACTS, r->source) && !r->args.count;
    if (r->args.count == 1 && args[0].kind == EXPR_STR)
        shared |= slice_in(r->source, "exactGeometry", "exactNativeChain");
    if (r->args.count == 2 && args[0].kind == EXPR_STR && args[1].kind == EXPR_NAMED_ARG)
        shared |= slice_is(r->source, "exactGeometry") && args[1].named_arg.value->kind == EXPR_NUMBER;
    return shared && !r->placeholder.some && !r->each.some && !r->pages.some;
}

// inline.rs:89-91
bool inline_reads_device(const struct resource_decl *r) {
    return inline_device_fact(r) && !r->gate.some;
}

// inline.rs:96-98
struct slice inline_hoisted(struct slice component, struct slice name) {
    return format("{}@{}", name, component);
}

// inline.rs:244-250
struct instance_ref_slice_pair_list expanded_component_actions(const struct expanded *self) {
    struct instance_ref_slice_pair_list out = {};
    for (uint32_t i = 0; i < self->root.actions.count && i < self->action_instances.count; i++)
        PUSH(&out, {&self->instances.at[self->action_instances.at[i]], self->root.actions.at[i].name});
    return out;
}

// inline.rs:255-257
bool inline_expand(const struct ast_file *file, struct expanded *out, struct syntax_error *error) {
    return inline_first(inline_expand_all(file, false), out, error);
}

// inline.rs:260-262
bool inline_expand_mapped(const struct ast_file *file, struct expanded *out, struct syntax_error *error) {
    return inline_first(inline_expand_all(file, true), out, error);
}

// inline.rs:264-270
bool inline_first(struct expanded_syntax_error_list_pair arg0, struct expanded *out,
                  struct syntax_error *error) {
    if (arg0.second.count) {
        *error = arg0.second.at[0];
        return false;
    }
    *out = arg0.first;
    return true;
}

// inline.rs:283-285
struct expanded_syntax_error_list_pair inline_expand_all(const struct ast_file *file, bool _mapped) {
    (void)_mapped;
    return inline_expand_hygienic(file, (struct bool_arms_expansion_pair){true, {ARMS_EXPANSION_FULL}});
}

// inline.rs:287-291
struct expanded_syntax_error_list_pair inline_expand_hygienic(const struct ast_file *file,
                                                              struct bool_arms_expansion_pair flags) {
    struct expanded_syntax_error_list_pair result =
        inline_expand_with_sites(file, flags, (struct slice_set_option){});
    inline_hygiene(&result.first, file);
    return result;
}

// inline.rs:295-297
struct expanded_syntax_error_list_pair inline_expand_checked(const struct ast_file *file, bool _mapped) {
    (void)_mapped;
    struct bool_arms_expansion_pair flags = {true, {ARMS_EXPANSION_FULL}};
    return inline_expand_with_sites(file, flags, (struct slice_set_option){});
}

// inline.rs:302-317
struct expanded_syntax_error_list_pair inline_expand_checked_selective(const struct ast_file *file,
                                                                       bool capture_callers,
                                                                       struct slice_set unexpanded) {
    struct slice_set_option compiled = {unexpanded.count > 0, unexpanded};
    struct bool_arms_expansion_pair flags = {capture_callers, {ARMS_EXPANSION_CHECKED}};
    struct expanded_syntax_error_list_pair result = inline_expand_with_sites(file, flags, compiled);
    // The shown bodies can pass a limit that the page itself keeps.
    bool limited = false;
    EACH (e, result.second)
        limited |= slice_starts(e->id, TEXT("syntax-inline-"));
    if (compiled.some && limited) {
        flags.second.kind = ARMS_EXPANSION_FULL;
        result = inline_expand_with_sites(file, flags, compiled);
    }
    result.first.unexpanded = slice_set_clone(unexpanded);
    return result;
}

// inline.rs:320-322
struct expanded_syntax_error_list_pair inline_expand_checked_for_verification(const struct ast_file *file) {
    struct bool_arms_expansion_pair flags = {false, {ARMS_EXPANSION_FULL}};
    return inline_expand_with_sites(file, flags, (struct slice_set_option){});
}

// inline.rs:336-353
struct expanded_syntax_error_list_pair inline_expand_pruned(const struct ast_file *file, bool capture_callers,
                                                            const struct expanded *checked) {
    struct slice_set kept = checked->unexpanded;
    struct bool_arms_expansion_pair flags = {capture_callers,
                                             {ARMS_EXPANSION_PRUNED, .pruned = {.owning = false}}};
    if (kept.count)
        flags.second = (struct arms_expansion){ARMS_EXPANSION_FOLDED};
    struct expanded_syntax_error_list_pair result =
        inline_expand_with_sites(file, flags, (struct slice_set_option){kept.count > 0, kept});
    inline_hygiene(&result.first, file);
    if (kept.count) {
        result.first.unexpanded = slice_set_clone(kept);
        result.first.decided_arms |= checked->decided_arms;
    }
    return result;
}

// inline.rs:363-408
struct expanded_ast_component_list_syntax_error_list_triple inline_expand_selective_sites(
    const struct ast_file *file, struct slice_set compiled,
    bool (*sites)(void *context, struct slice, struct syntax_span, bool), void *context, bool capture_callers,
    const struct expanded *checked) {
    struct ast_file_syntax_error_list_pair expansion = calls_expand_file(file);
    struct ast_file called = ast_file_clone(&expansion.first);
    struct syntax_error_list errors = expansion.second;
    if (checked->too_large)
        name_spans_vnext_mut(&called.names)->share_all_calls = true;
    struct arms_expansion mode = {ARMS_EXPANSION_PRUNED, .pruned = {.owning = checked->owning_arms}};
    if (checked->decided_arms)
        mode = (struct arms_expansion){checked->owning_arms ? ARMS_EXPANSION_FULL : ARMS_EXPANSION_FOLDED};
    struct bool_arms_expansion_pair flags = {capture_callers, mode};
    // Inlining a prepared body would substitute caller actions into nested defaults.
    struct expanded_syntax_error_list_pair root = owned_expand_prepared(
        &called, flags, (struct slice_set_option){true, compiled}, sites, context, true);
    struct expanded expanded = root.first;
    struct slice_instance_list_map_syntax_error_list_pair bodies =
        vnext_inline_non_compiled_body_uses(&called, compiled, sites, context, flags);
    struct slice_set records = inline_record_constructors(&called);
    struct slice_ast_component_ref_map declarations = {};
    for (uint32_t i = 1; i < file->components.count; i++) {
        const struct ast_component *c = &file->components.at[i];
        if (slice_set_has(compiled, c->name))
            slice_ast_component_ref_map_put(&declarations, c->name, c);
    }
    struct slice_set discarded = use_node_discarded_slots(file);
    for (uint32_t i = 1; i < called.components.count; i++) {
        struct ast_component *c = &called.components.at[i];
        if (!slice_set_has(compiled, c->name))
            continue;
        calls_hygiene(&c->actions, records);
        inline_drop_undrawn_fills(&c->view, discarded);
        inline_ascribe_use_args(&c->view, file, declarations);
    }
    expanded.body_instances = bodies.first;
    inline_ascribe_use_args(&expanded.root.view, file, declarations);
    calls_hygiene(&expanded.root.actions, records);
    EXTEND(&errors, bodies.second);
    EXTEND(&errors, root.second);
    return (struct expanded_ast_component_list_syntax_error_list_triple){expanded, called.components, errors};
}

// inline.rs:412-420
// A kept body can stay as written. A call in it to a component that draws no `children` needs no
// fill, as in the expanded root: no host would mount the fill's nodes or its handlers.
static void inline_drop_undrawn_fills(struct ast_node_list *nodes, struct slice_set discarded) {
    LIST(stack, struct ast_node *);
    struct stack stack = {};
    EACH (node, *nodes)
        PUSH(&stack, node);
    while (stack.count) {
        struct ast_node *node = *POP(&stack);
        if (node->kind == AST_NODE_USE && slice_set_has(discarded, node->use.name)) {
            node->use.children.count = 0;
            continue;
        }
        EACH (kids, ast_node_child_lists_mut(node))
            EACH (kid, **kids)
                PUSH(&stack, kid);
    }
}

// inline.rs:422-449
void inline_ascribe_use_args(struct ast_node_list *nodes, const struct ast_file *file,
                             struct slice_ast_component_ref_map declarations) {
    LIST(stack, struct ast_node *);
    struct stack stack = {};
    EACH (node, *nodes)
        PUSH(&stack, node);
    while (stack.count) {
        struct ast_node *node = *POP(&stack);
        const struct ast_component **found =
            node->kind == AST_NODE_USE ? slice_ast_component_ref_map_get(declarations, node->use.name)
                                       : nullptr;
        if (found) {
            const struct ast_component *c = *found;
            use_node_fill_prop_defaults(file, c, &node->use.args);
            EACH (arg, node->use.args) {
                const struct type_expr *ty = nullptr;
                EACH (prop, c->props)
                    if (slice_equal(prop->name, arg->name)) {
                        ty = prop->ty.some ? &prop->ty.value : nullptr;
                        break;
                    }
                if (!ty)
                    continue;
                bool defaulted = ast_file_prop_default(file, node->use.name, arg->name) != nullptr;
                if (!inline_is_action(ty) && arg->value.kind != EXPR_TYPED
                    && (defaulted || inline_untyped_leaf(&arg->value) || type_expr_contains_enum(ty)))
                    arg->value = inline_ascribe_input(arg->value, ty, defaulted);
            }
        }
        EACH (kids, ast_node_child_lists_mut(node))
            EACH (kid, **kids)
                PUSH(&stack, kid);
    }
}

// inline.rs:452-458
static bool is_literal(void *context, const struct expr *e) {
    return expr_is_literal_of(e, context);
}

struct expr inline_ascribe_input(struct expr value, const struct type_expr *ty, bool defaulted) {
    if (defaulted && expr_all_results(&value, is_literal, (void *)ty))
        return value;
    return (struct expr){EXPR_TYPED, .typed = {BOX(value), type_expr_clone(ty), expr_span(&value)}};
}

// inline.rs:462-464
void inline_hygiene(struct expanded *expanded, const struct ast_file *file) {
    calls_hygiene(&expanded->root.actions, inline_record_constructors(file));
}

// inline.rs:467-474
struct slice_set inline_record_constructors(const struct ast_file *file) {
    struct slice_set out = {};
    EACH (shape, file->shapes) {
        bool function = false;
        EACH (f, file->fns)
            function |= slice_equal(f->name, shape->name);
        if (!function)
            slice_set_add(&out, shape->name);
    }
    return out;
}

// inline.rs:478-485
bool inline_untyped_leaf(const struct expr *e) {
    switch (e->kind) {
    case EXPR_NONE:
        return true;
    case EXPR_LIST:
        if (!e->list.items.count)
            return true;
        break;
    case EXPR_TYPED:
    case EXPR_ARROW:
        return false;
    default:
        break;
    }
    EACH (operand, expr_operands(e))
        if (inline_untyped_leaf(*operand))
            return true;
    return false;
}

// inline.rs:488-490
bool inline_is_action(const struct type_expr *ty) {
    return ty->kind == TYPE_EXPR_ACTION
           || (ty->kind == TYPE_EXPR_NAMED && slice_is(ty->named.name, "action"));
}

// inline.rs:493-496
bool inline_is_callback(const struct type_expr *ty, struct ast_shape_decl_list shapes) {
    if (ty->kind == TYPE_EXPR_ACTION && ty->action.params.some)
        return true;
    EACH (s, shapes)
        if (slice_is(s->name, "action"))
            return false;
    return inline_is_action(ty);
}

// inline.rs:499-501
struct expr inline_absent(struct syntax_span span) {
    return (struct expr){EXPR_IDENT, .ident = {TEXT("?"), span}};
}

// inline.rs:503-514
static struct expanded_syntax_error_list_pair inline_expand_with_sites(const struct ast_file *file,
                                                                       struct bool_arms_expansion_pair flags,
                                                                       struct slice_set_option compiled) {
    // Same-component calls first, each in its own component's scope (LLP
    // 1089 D7): lifting then substitutes caller and callee alike.
    struct ast_file_syntax_error_list_pair called = calls_expand_file(file);
    struct expanded_syntax_error_list_pair result =
        owned_expand_prepared(&called.first, flags, compiled, nullptr, nullptr, true);
    EXTEND(&called.second, result.second);
    result.second = called.second;
    return result;
}
