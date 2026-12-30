// contract/types/src/match_arms.rs
#include "types.h"

static struct slice_ref_types_ty_triple_list match_arms_frame(struct slice_types_ty_pair_list bindings,
                                                              bool positional) {
    struct slice_ref_types_ty_triple_list names = {};
    for (uint32_t i = 0; i < bindings.count; i++) {
        struct ref local = {.kind = REF_LOCAL, .local = positional ? i : 0};
        PUSH(&names, {bindings.at[i].first, local, bindings.at[i].second});
    }
    return names;
}

static void match_arms_keep_attrs(struct ast_attr_list attrs, const struct types_scope *scope,
                                  const struct types_shapes *shapes, struct sink_sink *sink) {
    EACH (a, attrs) {
        struct type_error error = {};
        bool ok = checks_check_attr(a, scope, shapes, &error);
        sink_sink_keep_unit(sink, (struct unit_type_error_result){.ok = ok, .error = error});
    }
}

// match_arms.rs:428-474
struct slice_types_ty_pair_list match_arms_arm_bindings_lenient(const struct match_kind *kind,
                                                                const struct match_pattern *pattern,
                                                                const struct types_shapes *shapes) {
    struct slice_types_ty_pair_list out = {};
    if (pattern->kind != MATCH_PATTERN_VARIANT)
        return out;
    struct slice variant = pattern->variant.variant;
    struct slice_list bindings = pattern->variant.bindings;
    switch (kind->kind) {
    case MATCH_KIND_OUTCOME: {
        struct types_ty failure = {.kind = TYPES_TY_RECORD, .record = TEXT("Failure")};
        const struct types_ty *expected = nullptr;
        if (slice_is(variant, "Ok"))
            expected = &kind->outcome.ok_ty;
        else if (slice_is(variant, "Failed"))
            expected = &failure;
        if (expected && bindings.count && !slice_is(bindings.at[0], "_"))
            PUSH(&out, {bindings.at[0], types_ty_clone(expected)});
        return out;
    }
    case MATCH_KIND_TAGGED_ENUM: {
        struct slice_slice_types_ty_pair_list_pair_list *variants =
            slice_slice_slice_types_ty_pair_list_pair_list_map_get(shapes->tagged_enums, kind->tagged_enum);
        if (!variants)
            return out;
        struct slice_slice_types_ty_pair_list_pair *found = nullptr;
        EACH (v, *variants)
            if (slice_equal(v->first, variant)) {
                found = v;
                break;
            }
        if (!found)
            return out;
        struct slice_types_ty_pair_list fields = found->second;
        for (uint32_t i = 0; i < bindings.count && i < fields.count; i++)
            if (!slice_is(bindings.at[i], "_"))
                PUSH(&out, {bindings.at[i], types_ty_clone(&fields.at[i].second)});
        return out;
    }
    default:
        for (uint32_t i = 0; i < bindings.count; i++)
            if (!slice_is(bindings.at[i], "_"))
                PUSH(&out, {bindings.at[i], {.kind = TYPES_TY_UNKNOWN}});
        return out;
    }
}

// match_arms.rs:477-515
bool match_arms_infer_expr_match(const struct expr *e, const struct expr *subject,
                                 const struct outcome_subject *outcome, struct enum_match_arm_list arms,
                                 struct syntax_span span, const struct types_scope *scope,
                                 const struct types_shapes *shapes, struct types_ty *out,
                                 struct type_error *error) {
    struct match_kind kind = {};
    TRY(match_arms_classify(subject, outcome, scope, shapes, &kind, error));
    struct slice_set covered = {};
    bool has_wildcard = false;
    struct types_ty result = {.kind = TYPES_TY_UNKNOWN};
    EACH (arm, arms) {
        struct slice_types_ty_pair_list bindings = {};
        TRY(match_arms_check_arm_pattern(&kind, &arm->pattern, arm->span, shapes, &covered, &has_wildcard,
                                         &bindings, error));
        struct types_scope inner = types_scope_clone(scope);
        if (bindings.count)
            types_scope_push(&inner, match_arms_frame(bindings, false));
        struct types_ty arm_ty = {};
        TRY(inference_infer(&arm->body, &inner, shapes, &arm_ty, error));
        struct types_ty_option unified = types_ty_unify(&result, &arm_ty);
        if (!unified.some) {
            *error = inference_disagree(e, &result, &arm_ty);
            return false;
        }
        result = unified.value;
    }
    TRY(match_arms_check_exhaustive(&kind, covered, has_wildcard, span, shapes, error));
    *out = result;
    return true;
}

// match_arms.rs:519-571
void match_arms_check_view_match(const struct expr *subject, const struct outcome_subject *outcome,
                                 struct view_match_arm_list arms, struct syntax_span span,
                                 const struct types_scope *scope, const struct types_shapes *shapes,
                                 struct sink_sink *sink) {
    struct match_kind kind = {};
    struct type_error error = {};
    if (!match_arms_classify(subject, outcome, scope, shapes, &kind, &error)) {
        sink_sink_push(sink, error);
        return;
    }
    struct slice_set covered = {};
    bool has_wildcard = false;
    EACH (arm, arms) {
        struct slice_types_ty_pair_list bindings = {};
        if (!match_arms_check_arm_pattern(&kind, &arm->pattern, arm->span, shapes, &covered, &has_wildcard,
                                          &bindings, &error)) {
            sink_sink_push(sink, error);
            continue;
        }
        struct types_scope inner = types_scope_clone(scope);
        if (bindings.count)
            types_scope_push(&inner, match_arms_frame(bindings, true));
        checks_check_view(arm->body, &inner, shapes, sink);
    }
    bool exhaustive = match_arms_check_exhaustive(&kind, covered, has_wildcard, span, shapes, &error);
    sink_sink_keep_unit(sink, (struct unit_type_error_result){.ok = exhaustive, .error = error});
}

// match_arms.rs:575-614
void match_arms_check_view_let(struct slice name, const struct expr *value, struct ast_node_list body,
                               struct syntax_span span, const struct types_scope *scope,
                               const struct types_shapes *shapes, struct sink_sink *sink) {
    // Compiler-freshened names from inlined child components (`@` or `#viewN` with N > 0) skip
    // root-scope shadowing checks. Root's own view `let` carries `#view0` after expansion: check both
    // the renamed local and the authored base name against root members.
    struct slice display_name = name;
    struct ref_types_ty_ref_pair_option found = {};
    bool checked = false;
    struct slice base = {};
    if (slice_find(name, TEXT("@"), 0) == NONE && slice_find(name, TEXT("#"), 0) == NONE) {
        found = types_scope_lookup(scope, name);
        checked = true;
    } else if (slice_strip_suffix(name, TEXT("#view0"), &base)) {
        display_name = base;
        found = types_scope_lookup(scope, name);
        if (!found.some)
            found = types_scope_lookup(scope, base);
        checked = true;
    }
    if (checked && found.some) {
        const char *what = nullptr;
        switch (found.value.first.kind) {
        case REF_SLOT:
            what = "a state";
            break;
        case REF_DERIVE:
            what = "a derive";
            break;
        case REF_RESOURCE:
            what = "a resource";
            break;
        case REF_MUTATION:
            what = "a mutation";
            break;
        case REF_ACTION:
            what = "an action";
            break;
        case REF_PROP:
            what = "a prop";
            break;
        case REF_PARAM:
            what = "a parameter";
            break;
        case REF_ITEM:
        case REF_INDEX:
        case REF_BOUND:
        case REF_LOCAL:
            what = "a local";
            break;
        }
        sink_sink_push(sink, type_error_new(TEXT("type-let-shadow"),
                                            format("`{}` is already {} here: a `let` never shadows a name in "
                                                   "scope; give the local its own name",
                                                   display_name, what),
                                            span));
    }
    struct types_ty ty = {};
    struct type_error error = {};
    struct types_ty_type_error_result result = {};
    if (inference_infer(value, scope, shapes, &ty, &error))
        result = (struct types_ty_type_error_result){.ok = true, .value = ty};
    else
        result.error = error;
    ty = sink_sink_keep(sink, result);
    struct types_scope inner = types_scope_clone(scope);
    struct ref local = {.kind = REF_LOCAL, .local = 0};
    struct slice_ref_types_ty_triple_list names = {};
    PUSH(&names, {name, local, ty});
    types_scope_push(&inner, names);
    checks_check_view(body, &inner, shapes, sink);
}

// match_arms.rs:618-629
void match_arms_check_view_with_style(struct ast_attr_list attrs, struct ast_node_list body,
                                      const struct types_scope *scope, const struct types_shapes *shapes,
                                      struct sink_sink *sink) {
    match_arms_keep_attrs(attrs, scope, shapes, sink);
    checks_check_view(body, scope, shapes, sink);
}

// match_arms.rs:633-656
void match_arms_check_view_section(struct ast_attr_list attrs, const struct expr *when,
                                   struct ast_node_list body, const struct types_scope *scope,
                                   const struct types_shapes *shapes, struct sink_sink *sink) {
    match_arms_keep_attrs(attrs, scope, shapes, sink);
    if (when) {
        struct types_ty ty = {};
        struct type_error error = {};
        if (!inference_infer(when, scope, shapes, &ty, &error))
            sink_sink_push(sink, error);
        else if (ty.kind != TYPES_TY_BOOL && ty.kind != TYPES_TY_UNKNOWN)
            sink_sink_push(
                sink, type_error_new(TEXT("type-condition"), TEXT("`when` needs a bool"), expr_span(when)));
    }
    checks_check_view(body, scope, shapes, sink);
}

// match_arms.rs:660-691
bool match_arms_collect_owner_match_arms(
    uint32_t tag, const struct expr *subject, const struct outcome_subject *outcome,
    struct view_match_arm_list arms, const struct types_scope *scope, const struct types_shapes *shapes,
    struct u32_u8_pair_types_scope_map *scopes,
    bool (*recurse)(void *context, struct ast_node_list, const struct types_scope *,
                    const struct types_shapes *, struct u32_u8_pair_types_scope_map *),
    void *context) {
    struct match_kind kind = {};
    struct type_error error = {};
    if (!match_arms_classify(subject, outcome, scope, shapes, &kind, &error))
        return false;
    bool complete = kind.kind != MATCH_KIND_UNKNOWN;
    for (uint32_t i = 0; i < arms.count; i++) {
        struct view_match_arm *arm = &arms.at[i];
        struct types_scope inner = types_scope_clone(scope);
        struct slice_types_ty_pair_list bindings =
            match_arms_arm_bindings_lenient(&kind, &arm->pattern, shapes);
        types_scope_push_region(&inner, (struct slice_ref_types_ty_triple_option){});
        if (bindings.count)
            types_scope_push(&inner, match_arms_frame(bindings, true));
        u32_u8_pair_types_scope_map_put(scopes, (struct u32_u8_pair){tag, (uint8_t)i},
                                        types_scope_clone(&inner));
        bool arm_complete = recurse(context, arm->body, &inner, shapes, scopes);
        complete = complete && arm_complete;
    }
    return complete;
}

// match_arms.rs:696-714
bool match_arms_collect_owner_each(uint32_t tag, struct slice var, struct slice_option index,
                                   const struct expr *list, struct ast_node_list body,
                                   const struct types_scope *scope, const struct types_shapes *shapes,
                                   struct u32_u8_pair_types_scope_map *scopes,
                                   bool (*recurse)(void *context, struct ast_node_list,
                                                   const struct types_scope *, const struct types_shapes *,
                                                   struct u32_u8_pair_types_scope_map *),
                                   void *context) {
    struct types_ty list_ty = {};
    struct type_error error = {};
    if (!inference_infer(list, scope, shapes, &list_ty, &error))
        return false;
    if (list_ty.kind != TYPES_TY_LIST && list_ty.kind != TYPES_TY_BOUNDED_LIST)
        return false;
    struct types_ty item = list_ty.kind == TYPES_TY_LIST ? *list_ty.list : *list_ty.bounded_list.item;
    struct types_scope inner = types_scope_clone(scope);
    types_scope_push_each(&inner, var, index, item);
    u32_u8_pair_types_scope_map_put(scopes, (struct u32_u8_pair){tag, 0}, types_scope_clone(&inner));
    return recurse(context, body, &inner, shapes, scopes);
}

// match_arms.rs:719-737
struct types_scope_types_scope_pair_option match_arms_prepare_owner_match(
    uint32_t tag, const struct expr *subject, struct slice var, const struct types_scope *scope,
    const struct types_shapes *shapes, struct u32_u8_pair_types_scope_map *scopes) {
    struct types_ty subject_ty = {};
    struct type_error error = {};
    if (!inference_infer(subject, scope, shapes, &subject_ty, &error) || subject_ty.kind != TYPES_TY_OPTION)
        return (struct types_scope_types_scope_pair_option){};
    struct types_scope inner = types_scope_clone(scope);
    struct ref bound = {.kind = REF_BOUND, .bound = 0};
    struct slice_ref_types_ty_triple binding = {var, bound, *subject_ty.option};
    types_scope_push_region(&inner, (struct slice_ref_types_ty_triple_option){true, binding});
    u32_u8_pair_types_scope_map_put(scopes, (struct u32_u8_pair){tag, 0}, types_scope_clone(&inner));
    struct types_scope none_scope = types_scope_clone(scope);
    types_scope_push_region(&none_scope, (struct slice_ref_types_ty_triple_option){});
    u32_u8_pair_types_scope_map_put(scopes, (struct u32_u8_pair){tag, 1}, types_scope_clone(&none_scope));
    return (struct types_scope_types_scope_pair_option){true, {inner, none_scope}};
}

// match_arms.rs:742-781
void match_arms_check_view_each(struct slice var, struct slice_option index, const struct expr *list,
                                const struct expr *key, struct ast_node_list body,
                                const struct types_scope *scope, const struct types_shapes *shapes,
                                struct sink_sink *sink) {
    struct types_ty list_ty = {};
    struct type_error error = {};
    if (!inference_infer(list, scope, shapes, &list_ty, &error)) {
        sink_sink_push(sink, error);
        return;
    }
    if (list_ty.kind != TYPES_TY_LIST && list_ty.kind != TYPES_TY_BOUNDED_LIST) {
        sink_sink_push(sink, type_error_dependent_if(type_error_new(TEXT("type-each-list"),
                                                                    format("`for` needs a list, given `{}`",
                                                                           types_ty_text(&list_ty)),
                                                                    expr_span(list)),
                                                     list_ty.kind == TYPES_TY_UNKNOWN));
        return;
    }
    struct types_ty item = list_ty.kind == TYPES_TY_LIST ? *list_ty.list : *list_ty.bounded_list.item;
    if (!types_ty_is_complete(&item)) {
        sink_sink_push(
            sink,
            type_error_new(
                TEXT("type-cannot-infer"),
                format("cannot infer what `{}` holds: `for` needs a typed list, and `[]` shows nothing", var),
                expr_span(list)));
        return;
    }
    struct types_scope inner = types_scope_clone(scope);
    types_scope_push_each(&inner, var, index, item);
    match_arms_check_each_key(key, &inner, shapes, sink);
    checks_check_view(body, &inner, shapes, sink);
}

// match_arms.rs:783-796
void match_arms_check_each_key(const struct expr *key, const struct types_scope *inner,
                               const struct types_shapes *shapes, struct sink_sink *sink) {
    struct types_ty kt = {};
    struct type_error error = {};
    if (!inference_infer(key, inner, shapes, &kt, &error)) {
        sink_sink_push(sink, error);
        return;
    }
    bool allowed = kt.kind == TYPES_TY_STRING || kt.kind == TYPES_TY_ENUM || kt.kind == TYPES_TY_ID
                   || kt.kind == TYPES_TY_NUMBER || kt.kind == TYPES_TY_BOOL;
    if (!allowed)
        sink_sink_push(sink, type_error_dependent_if(
                                 type_error_new(TEXT("type-each-key"),
                                                format("a key must be a string, number, or bool, not `{}`",
                                                       types_ty_text(&kt)),
                                                expr_span(key)),
                                 kt.kind == TYPES_TY_UNKNOWN));
}

// match_arms.rs:800-833
struct types_scope_option_types_scope_pair match_arms_prepare_view_option_match(
    const struct expr *subject, struct slice var, const struct types_scope *scope,
    const struct types_shapes *shapes, struct sink_sink *sink) {
    struct types_ty subject_ty = {};
    struct type_error error = {};
    struct types_scope_option some_scope = {};
    if (!inference_infer(subject, scope, shapes, &subject_ty, &error)) {
        sink_sink_push(sink, error);
    } else if (subject_ty.kind == TYPES_TY_OPTION) {
        struct types_scope inner = types_scope_clone(scope);
        struct ref bound = {.kind = REF_BOUND, .bound = 0};
        struct slice_ref_types_ty_triple binding = {var, bound, *subject_ty.option};
        types_scope_push_region(&inner, (struct slice_ref_types_ty_triple_option){true, binding});
        some_scope = (struct types_scope_option){true, inner};
    } else {
        sink_sink_push(sink,
                       type_error_dependent_if(type_error_new(TEXT("type-match-subject"),
                                                              format("`match` needs an option, given `{}`",
                                                                     types_ty_text(&subject_ty)),
                                                              expr_span(subject)),
                                               subject_ty.kind == TYPES_TY_UNKNOWN));
    }
    struct types_scope none_scope = types_scope_clone(scope);
    types_scope_push_region(&none_scope, (struct slice_ref_types_ty_triple_option){});
    return (struct types_scope_option_types_scope_pair){some_scope, none_scope};
}
