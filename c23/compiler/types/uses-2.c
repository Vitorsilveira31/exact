// contract/types/src/uses.rs
#include "types.h"

static bool uses_in_child(const struct ast_file *file, struct syntax_span span);
static struct slice uses_remedy(const struct ast_attr *arg, const struct ast_component *target_c, size_t i);
static bool uses_span_listed(struct syntax_span_list list, struct syntax_span span);

// uses.rs:312-403
bool uses_walk_use_node(struct slice name, struct ast_attr_list args, struct ast_node_list children,
                        struct syntax_span span, const struct types_scope *scope, const struct types *types,
                        const struct ast_file *file, struct slice_size_map index, bool actions,
                        struct sink_sink *sink, struct type_error *error) {
    uses_walk_uses(children, scope, types, file, index, actions, sink);
    size_t *found = slice_size_map_get(index, name);
    if (!found)
        return sink_err(TEXT("type-unknown-component"), ast_file_unknown_component_message(file, name), span,
                        error);
    const struct ast_component *target_c = &file->components.at[*found];
    const struct component_types *target_t = &types->components.at[*found];
    for (size_t i = 0; i < target_c->props.count; i++) {
        const struct syntax_ast_param *p = &target_c->props.at[i];
        const struct ast_attr *arg = nullptr;
        EACH (a, args)
            if (slice_equal(a->name, p->name)) {
                arg = a;
                break;
            }
        if (!arg) {
            // A prop with a vNext default value may be omitted at the call site.
            if (ast_file_prop_default(file, target_c->name, p->name))
                continue;
            // At a use the root expands, a missing prop is expansion's refusal.
            if (!actions)
                continue;
            return sink_err(TEXT("type-missing-prop"), ast_component_missing_props_message(target_c, args),
                            span, error);
        }
        if (target_t->props.at[i].kind == TYPES_TY_ACTION) {
            if (!actions)
                continue;
            TRY(uses_check_action_binding(p->name, &arg->value, arg->span,
                                          uses_computed_action(&arg->value, scope, types, file), false,
                                          error));
        }
        struct types_ty t;
        if (!inference_infer(&arg->value, scope, &types->shapes, &t, error)) {
            error->message = format("{}{}", error->message, uses_remedy(arg, target_c, i));
            return false;
        }
        if (!enums_accepts_expr(&target_t->props.at[i], &arg->value, &t, scope, &types->shapes)) {
            struct slice property = {};
            if (slice_strip_prefix(p->name, COMPUTED_SIZE, &property))
                return sink_err_for_type(
                    &t, TEXT("type-prop"),
                    format(
                        "a computed `{}` in a call's style is a number, given `{}`; write a percentage or a "
                        "keyword as a literal, or choose between literals: `cond ? \"100%\" : \"50%\"`",
                        property, types_ty_text(&t)),
                    arg->span, error);
            return sink_err_for_type(&t, TEXT("type-prop"),
                                     format("`{}` expects `{}`, given `{}`{}{}", p->name,
                                            types_ty_text(&target_t->props.at[i]), types_ty_text(&t),
                                            enums_rejection(&target_t->props.at[i], &arg->value),
                                            uses_remedy(arg, target_c, i)),
                                     arg->span, error);
        }
    }
    EACH (a, args) {
        bool known = false;
        EACH (p, target_c->props)
            if (slice_equal(p->name, a->name)) {
                known = true;
                break;
            }
        if (!known) {
            *error = uses_unknown_props(file, target_c, args, a->span);
            return false;
        }
    }
    return true;
}

// uses.rs:407-432
bool uses_walk_uses_each(struct slice var, struct slice_option each_idx, const struct expr *list,
                         struct ast_node_list body, const struct types_scope *scope,
                         const struct types *types, const struct ast_file *file, struct slice_size_map index,
                         bool actions, struct sink_sink *sink, struct type_error *error) {
    struct types_ty lt;
    TRY(inference_infer(list, scope, &types->shapes, &lt, error));
    if (lt.kind != TYPES_TY_LIST && lt.kind != TYPES_TY_BOUNDED_LIST)
        return sink_err_for_type(&lt, TEXT("type-each-list"),
                                 format("`for` needs a list, given `{}`", types_ty_text(&lt)),
                                 expr_span(list), error);
    const struct types_ty *item = lt.kind == TYPES_TY_LIST ? lt.list : lt.bounded_list.item;
    struct types_scope inner = types_scope_clone(scope);
    types_scope_push_each(&inner, var, each_idx, *item);
    uses_walk_uses(body, &inner, types, file, index, actions, sink);
    return true;
}

// uses.rs:436-463
bool uses_walk_uses_match(const struct expr *subject, const struct slice_ast_node_list_pair *some,
                          struct ast_node_list none, const struct types_scope *scope,
                          const struct types *types, const struct ast_file *file, struct slice_size_map index,
                          bool actions, struct sink_sink *sink, struct type_error *error) {
    struct types_ty st;
    TRY(inference_infer(subject, scope, &types->shapes, &st, error));
    if (st.kind != TYPES_TY_OPTION)
        return sink_err_for_type(&st, TEXT("type-match-subject"),
                                 format("`match` needs an option, given `{}`", types_ty_text(&st)),
                                 expr_span(subject), error);
    struct types_scope inner = types_scope_clone(scope);
    types_scope_push_region(&inner, (struct slice_ref_types_ty_triple_option){
                                        true, {some->first, {REF_BOUND, .bound = 0}, *st.option}});
    uses_walk_uses(some->second, &inner, types, file, index, actions, sink);
    struct types_scope none_scope = types_scope_clone(scope);
    types_scope_push_region(&none_scope, (struct slice_ref_types_ty_triple_option){});
    uses_walk_uses(none, &none_scope, types, file, index, actions, sink);
    return true;
}

// uses.rs:467-495
bool uses_walk_uses_match_arms(const struct expr *subject, const struct outcome_subject *outcome,
                               struct view_match_arm_list arms, const struct types_scope *scope,
                               const struct types *types, const struct ast_file *file,
                               struct slice_size_map index, bool actions, struct sink_sink *sink,
                               struct type_error *error) {
    struct match_kind kind;
    TRY(match_arms_classify(subject, outcome, scope, &types->shapes, &kind, error));
    EACH (arm, arms) {
        struct types_scope inner = types_scope_clone(scope);
        types_scope_push_region(&inner, (struct slice_ref_types_ty_triple_option){});
        struct slice_types_ty_pair_list binds =
            match_arms_arm_bindings_lenient(&kind, &arm->pattern, &types->shapes);
        if (binds.count) {
            struct slice_ref_types_ty_triple_list locals = {};
            for (uint32_t i = 0; i < binds.count; i++)
                PUSH(&locals, {binds.at[i].first, {REF_LOCAL, .local = i}, binds.at[i].second});
            types_scope_push(&inner, locals);
        }
        uses_walk_uses(arm->body, &inner, types, file, index, actions, sink);
    }
    return true;
}

// uses.rs:499-514
void uses_walk_uses_let(struct slice name, const struct expr *value, struct ast_node_list body,
                        const struct types_scope *scope, const struct types *types,
                        const struct ast_file *file, struct slice_size_map index, bool actions,
                        struct sink_sink *sink) {
    struct types_ty ty;
    struct type_error ignored;
    if (!inference_infer(value, scope, &types->shapes, &ty, &ignored))
        ty = (struct types_ty){.kind = TYPES_TY_UNKNOWN};
    struct types_scope inner = types_scope_clone(scope);
    struct slice_ref_types_ty_triple_list names = {};
    PUSH(&names, {name, {REF_LOCAL, .local = 0}, ty});
    types_scope_push(&inner, names);
    uses_walk_uses(body, &inner, types, file, index, actions, sink);
}

// uses.rs:517-547
// Props and injects substitute the supplied expression into a handler.
bool uses_check_action_binding(struct slice name, const struct expr *value, struct syntax_span span,
                               bool computed, bool provided, struct type_error *error) {
    while (value->kind == EXPR_TYPED)
        value = value->typed.value;
    if (!computed && (value->kind == EXPR_IDENT || value->kind == EXPR_CALL))
        return true;
    struct slice id = provided ? TEXT("type-action-provide-shape") : TEXT("type-action-prop-shape");
    struct slice kind = provided ? TEXT("inject") : TEXT("prop");
    struct slice remedy = computed || value->kind == EXPR_TERNARY
                              ? TEXT("; write one action that chooses, and pass its name")
                              : TEXT("");
    return sink_err(
        id, format("`{}` is an `action` {} and needs an action name or `action(args)`{}", name, kind, remedy),
        span, error);
}

// uses.rs:551-590
// Child derives substitute their resolved expressions; root derives remain
// values that lowering cannot bind as action targets.
bool uses_computed_action(const struct expr *value, const struct types_scope *scope,
                          const struct types *types, const struct ast_file *file) {
    while (value->kind == EXPR_TYPED)
        value = value->typed.value;
    if (value->kind == EXPR_IDENT) {
        struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, value->ident.name);
        if (found.some && found.value.first.kind == REF_DERIVE
            && found.value.second->kind == TYPES_TY_ACTION) {
            const struct ast_component *c = nullptr;
            size_t component = 0;
            for (size_t i = 1; i < file->components.count && !c; i++)
                if (slice_equal(file->components.at[i].name, types_scope_component(scope))) {
                    c = &file->components.at[i];
                    component = i;
                }
            if (!c)
                return true;
            struct ast_binding_ref_expr_pair_list derives = {};
            struct syntax_error ignored;
            if (!derives_resolved_derives(c, &derives, &ignored))
                return true;
            const struct ast_binding_ref_expr_pair *resolved = nullptr;
            EACH (d, derives)
                if (slice_equal(d->first->name, value->ident.name)) {
                    resolved = d;
                    break;
                }
            if (!resolved)
                return true;
            struct types_scope declared = types_component_scope(types, c, &types->components.at[component]);
            struct type_error refusal;
            return !uses_check_action_binding(value->ident.name, &resolved->second, expr_span(value),
                                              uses_computed_action(&resolved->second, &declared, types, file),
                                              false, &refusal);
        }
    }
    if (value->kind != EXPR_IDENT && value->kind != EXPR_CALL)
        return false;
    struct slice target = value->kind == EXPR_IDENT ? value->ident.name : value->call.name;
    struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, target);
    return found.some && found.value.second->kind == TYPES_TY_ACTION && found.value.first.kind != REF_ACTION
           && found.value.first.kind != REF_PROP;
}

// uses.rs:598-653
// Prefer refusals at bindings over consequences in the expanded view.
// Misspelled props precede missing-prop errors; invalid action and data
// bindings precede errors inside callees. Action-binding errors affect ordering
// only; the data-argument and prop-name checks may suppress expanded child
// errors. Standalone child checks, their uses and expansion errors stay.
// Only refused builds pay for this walk.
struct type_error_list uses_prefer_call_sites(struct type_error_list errors, size_t independent,
                                              const struct ast_file *file, const struct types *types,
                                              const struct expanded *expanded) {
    struct sink_sink sites = {};
    struct slice_size_map index = uses_component_index(file);
    struct syntax_span_list explained = uses_check_prop_names(file, index, &sites);
    struct types_scope scope = uses_provisional_scope(&expanded->root, types, file->routes.some);
    const struct ast_component *root = &file->components.at[0];
    struct sink_sink found = {};
    uses_walk_uses(root->view, &scope, types, file, index, false, &found);
    // Leave refusals caused by unknown types for the full check.
    EACH (e, found.errors)
        if (!e->dependent)
            sink_sink_push(&sites, *e);
    // What a route passes is a call site too. Substituting a mistyped value also
    // refuses the reads of it, at the child's lines or at the route's own.
    struct syntax_span_list routed = params_mistyped_rows(file, errors);
    EACH (e, errors)
        if (slice_equal(e->id, MISTYPED))
            sink_sink_push(&sites, *e);
    bool call_site_fault = sites.errors.count > 0;
    struct slice_list ids =
        TEXTS(TEXT("syntax-call-target"), TEXT("type-action-signature"), TEXT("type-action-prop-shape"),
              TEXT("type-action-provide-shape"), TEXT("syntax-slot-name-taken"), TEXT("type-provide"));
    EACH (id, ids)
        EACH (e, errors)
            if (slice_equal(e->id, *id))
                sink_sink_push(&sites, *e);
    if (!sites.errors.count)
        return errors;
    for (uint32_t i = 0; i < errors.count; i++) {
        struct type_error e = errors.at[i];
        if (i < independent || !call_site_fault
            || (!uses_span_listed(routed, e.span) && !uses_in_child(file, e.span)))
            sink_sink_push(&sites, e);
    }
    RETAIN(e, &sites.errors,
           !(slice_in(e->id, "syntax-missing-prop", "type-missing-prop")
             && uses_span_listed(explained, e->span)));
    return sites.errors;
}

// uses.rs:657-664
// Whether `span` lies in a child component's own lines: each component runs from its header to
// the next component's header in the same file.
static bool uses_in_child(const struct ast_file *file, struct syntax_span span) {
    const struct ast_component *last = nullptr;
    size_t last_index = 0;
    for (size_t i = 0; i < file->components.count; i++) {
        const struct ast_component *c = &file->components.at[i];
        if (c->span.source_id == span.source_id && c->span.line <= span.line
            && (!last || c->span.line >= last->span.line)) {
            last = c;
            last_index = i;
        }
    }
    return last && last_index > 0;
}

// The text that a refusal of a use's argument ends with, when the argument is the binding's value.
static struct slice uses_remedy(const struct ast_attr *arg, const struct ast_component *target_c, size_t i) {
    if (!arg->written && target_c->binding && target_c->binding->value == i)
        return TEXT(". Replace `bind=` with the value and an explicit setter");
    return TEXT("");
}

static bool uses_span_listed(struct syntax_span_list list, struct syntax_span span) {
    EACH (s, list)
        if (syntax_span_equal(*s, span))
            return true;
    return false;
}
