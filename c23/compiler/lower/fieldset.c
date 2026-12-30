// contract/lower/src/fieldset.rs
#include "lower.h"

static bool fieldset_reads_group(struct slice tag, struct ast_attr_list attrs, bool native);
static bool fieldset_first_legend(struct ast_node_list children, struct size_option *out,
                                  struct lower_error *error);

// Whether some attribute of `attrs` is named `name`.
static bool fieldset_has_attr(struct ast_attr_list attrs, const char *name) {
    EACH (a, attrs)
        if (slice_is(a->name, name))
            return true;
    return false;
}

// fieldset.rs:10-12
bool fieldset_control(struct slice tag) {
    return slice_in(tag, "button", "input", "textarea", "select");
}

// fieldset.rs:14-16
struct expr_option fieldset_condition(const struct types_scope *scope, struct syntax_span span) {
    if (!types_scope_lookup(scope, GROUP).some)
        return (struct expr_option){};
    return (struct expr_option){true, {EXPR_IDENT, .ident = {GROUP, span}}};
}

// fieldset.rs:20-29
static bool fieldset_reads_group(struct slice tag, struct ast_attr_list attrs, bool native) {
    if (!fieldset_control(tag))
        return false;
    if (native || (slice_is(tag, "select") && !fieldset_has_attr(attrs, "value")))
        return true;
    EACH (a, attrs) {
        if (slice_is(a->name, "change"))
            return true;
        struct slice_slice_pair_option state = state_of(a->name);
        if (state.some && slice_is(state.value.first, "disabled"))
            return true;
    }
    return false;
}

// fieldset.rs:32-35
bool fieldset_may_read_group(const struct ast_node *node, bool native) {
    if (node->kind != AST_NODE_ELEMENT)
        return false;
    struct slice tag = node->element.tag;
    return fieldset_reads_group(tag, node->element.attrs, native)
           || (fieldset_control(tag) && fieldset_has_attr(node->element.attrs, "class"));
}

// fieldset.rs:37-70
struct ast_attr_list_option fieldset_inherit(bool native, struct slice tag, struct ast_attr_list attrs,
                                             const struct types_scope *scope, struct syntax_span span) {
    if (!slice_is(tag, "fieldset") && !fieldset_reads_group(tag, attrs, native))
        return (struct ast_attr_list_option){};
    struct expr_option group = fieldset_condition(scope, span);
    if (!group.some)
        return (struct ast_attr_list_option){};
    bool has_own = false;
    uint32_t own = 0;
    for (uint32_t i = attrs.count; i-- > 0;) {
        if (slice_is(attrs.at[i].name, "disabled")) {
            own = i;
            has_own = true;
            break;
        }
    }
    if (slice_is(tag, "fieldset") && !has_own)
        return (struct ast_attr_list_option){};
    struct ast_attr_list list = ast_attr_list_clone(attrs);
    if (has_own) {
        struct expr *local = &list.at[own].value;
        *local = (struct expr){
            EXPR_BINARY, .binary = {BIN_OP_OR, BOX(group.value), BOX(expr_clone(local)), expr_span(local)}};
    } else {
        PUSH(&list, ((struct ast_attr){TEXT("disabled"), group.value, span, false}));
    }
    return (struct ast_attr_list_option){true, list};
}

// fieldset.rs:78-116
bool lower_lowerer_group_scope(struct lower_lowerer *self, struct ast_node_list children,
                               const struct types_scope *scope, struct u32_option arm,
                               struct syntax_span span, struct bindings_row_list *bindings,
                               struct sites_origin_list_option *origins, struct group **out,
                               struct lower_error *error) {
    uint32_t i = 0;
    for (; i < bindings->count; i++)
        if (bindings->at[i].kind == BINDING_KIND_PROP && bindings->at[i].id == GENERATED_PROP_ID_DISABLED)
            break;
    if (i == bindings->count) {
        *out = nullptr;
        return true;
    }
    struct size_option first = {};
    TRY(fieldset_first_legend(children, &first, error));
    bool reads = false;
    EACH (n, ast_node_walk(children)) {
        if ((*n)->kind == AST_NODE_USE || fieldset_may_read_group(*n, false)) {
            reads = true;
            break;
        }
    }
    if (!self->cx.native_scene && !reads) {
        *out = nullptr;
        return true;
    }
    struct plan_code code = bindings->at[i].expr;
    if (self->cx.native_scene) {
        REMOVE(bindings, i, 1);
        if (origins && origins->some)
            REMOVE(&origins->value, i, 1);
    }
    // Capture at the declaration so a row or local named like the condition inside the group cannot change which
    // value it reads.
    struct u32_u32_pair derive = {};
    TRY(lower_lowerer_push_unsettled_derive(self, GROUP, &(struct types_ty){.kind = TYPES_TY_BOOL}, code, arm,
                                            span, &derive, error));
    struct types_scope inner = types_scope_clone(scope);
    struct slice_ref_types_ty_triple_list names = {};
    PUSH(&names,
         ((struct slice_ref_types_ty_triple){GROUP, (struct ref){.kind = REF_DERIVE, .derive = derive.first},
                                             (struct types_ty){.kind = TYPES_TY_BOOL}}));
    types_scope_push(&inner, names);
    *out = BOX(((struct group){inner, first}));
    return true;
}

// fieldset.rs:118-140
bool lower_lowerer_has_form_controls(struct lower_lowerer *self, struct ast_node_list children) {
    LIST(pending_list, struct ast_node_list);
    struct pending_list pending = {};
    struct slice_set seen = {};
    PUSH(&pending, children);
    while (pending.count) {
        struct ast_node_list nodes = *POP(&pending);
        EACH (node, ast_node_walk(nodes)) {
            if ((*node)->kind == AST_NODE_ELEMENT && fieldset_control((*node)->element.tag))
                return true;
            if ((*node)->kind != AST_NODE_USE || !slice_set_add(&seen, (*node)->use.name))
                continue;
            EACH (e, self->components.defs)
                if (slice_equal(e->value.component->name, (*node)->use.name)) {
                    PUSH(&pending, e->value.component->view);
                    break;
                }
        }
    }
    return false;
}

// fieldset.rs:143-149
bool fieldset_legend(const struct ast_node *node) {
    switch (node->kind) {
    case AST_NODE_ELEMENT:
        return slice_is(node->element.tag, "legend");
    case AST_NODE_USE:
        return false;
    default:
        EACH (kid, ast_node_children(node))
            if (fieldset_legend(*kid))
                return true;
        return false;
    }
}

// fieldset.rs:151-161
struct ast_node_ref_bool_pair_list fieldset_grouped(struct ast_node_list children, bool disabled) {
    struct size_option first = {};
    if (disabled)
        for (uint32_t i = 0; i < children.count && !first.some; i++)
            if (fieldset_legend(&children.at[i]))
                first = (struct size_option){true, i};
    struct ast_node_ref_bool_pair_list out = {};
    for (uint32_t i = 0; i < children.count; i++)
        PUSH(&out, ((struct ast_node_ref_bool_pair){&children.at[i],
                                                    disabled && !(first.some && first.value == i)}));
    return out;
}

// fieldset.rs:163-182
static bool fieldset_first_legend(struct ast_node_list children, struct size_option *out,
                                  struct lower_error *error) {
    uint32_t i = 0;
    while (i < children.count && !fieldset_legend(&children.at[i]))
        i++;
    if (i == children.count) {
        *out = (struct size_option){};
        return true;
    }
    const struct ast_node *child = &children.at[i];
    if (child->kind != AST_NODE_ELEMENT) {
        struct slice wrapper = TEXT("the condition or loop");
        if (child->kind == AST_NODE_LET)
            wrapper = TEXT("`let`");
        else if (child->kind == AST_NODE_WITH_STYLE)
            wrapper = TEXT("`with style`");
        return error_err(
            TEXT("lower-attr-tag"),
            format("Put the first `legend` directly under `fieldset`. Move {} inside `legend`.", wrapper),
            ast_node_span(child), error);
    }
    *out = (struct size_option){true, i};
    return true;
}

// fieldset.rs:186-204
struct ast_node_list_types_scope_ref_pair_list fieldset_parts(struct ast_node_list children,
                                                              const struct types_scope *outer,
                                                              const struct group *group) {
    const struct types_scope *inner = group ? &group->scope : outer;
    struct ast_node_list_types_scope_ref_pair_list out = {};
    if (group && group->first.some) {
        uint32_t i = (uint32_t)group->first.value;
        PUSH(&out, ((struct ast_node_list_types_scope_ref_pair){SUBLIST(children, 0, i), inner}));
        PUSH(&out, ((struct ast_node_list_types_scope_ref_pair){SUBLIST(children, i, i + 1), outer}));
        PUSH(&out,
             ((struct ast_node_list_types_scope_ref_pair){SUBLIST(children, i + 1, children.count), inner}));
    } else {
        PUSH(&out, ((struct ast_node_list_types_scope_ref_pair){children, inner}));
    }
    return out;
}
