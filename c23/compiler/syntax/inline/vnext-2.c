// contract/syntax/src/inline/vnext.rs
#include "../syntax.h"

bool vnext_mounts(struct ast_node_list nodes);
static struct expr vnext_arm_gate(const struct expr *subject, const struct outcome_subject *outcome,
                                  struct view_match_arm_list arms, size_t shown, struct syntax_span span);

struct vnext_arm_body {
    struct ast_node_list nodes;
    struct subst_expr *subst;
};

struct vnext_inject_sink {
    struct ast_attr_list *attrs;
    struct syntax_span span;
};

static bool vnext_has_attr(struct ast_attr_list attrs, struct slice name) {
    EACH (a, attrs)
        if (slice_equal(a->name, name))
            return true;
    return false;
}

static void vnext_push_inject(void *context, struct slice name, struct expr value) {
    const struct vnext_inject_sink *sink = context;
    PUSH(sink->attrs, {name, value, sink->span, false});
}

static struct expr vnext_subst_attr_value(void *context, const struct expr *e) {
    return subst_expr_expr(e, context);
}

static struct expr vnext_rename_attr_value(void *context, const struct expr *e) {
    return subst_renamed_locals(e, *(const struct slice_slice_map *)context);
}

static bool vnext_arm_body(void *context, struct ctx *ctx, struct ast_node_list *out,
                           struct syntax_error *error) {
    const struct vnext_arm_body *body = context;
    return inline_nodes(body->nodes, body->subst, ctx, out, error);
}

// vnext.rs:390-465
bool vnext_inline_compiled_use(struct slice name, struct ast_attr_list args, struct ast_node_list children,
                               struct syntax_span span, struct subst_expr *subst, struct ctx *ctx,
                               struct ast_node_list *out, struct syntax_error *error) {
    ctx->first_root = false;
    PUSH(&ctx->instances, {name, {true, ctx->instance}, span, {ctx->capture_callers, span}});
    struct ast_attr_list attrs = {};
    EACH (a, args)
        PUSH(&attrs, {a->name, subst_expr_expr(&a->value, subst), a->span, a->written});
    const size_t *index = slice_size_map_get(ctx->component_index, name);
    if (index) {
        const struct ast_component *c = &ctx->file->components.at[*index];
        EACH (p, c->props) {
            if (vnext_has_attr(attrs, p->name))
                continue;
            struct expr_option noop = use_node_omitted_noop(c, p, ctx->file, subst);
            if (noop.some)
                PUSH(&attrs, {p->name, noop.value, p->span, false});
        }
        struct vnext_inject_sink sink = {&attrs, span};
        use_node_bind_injects(c, span, ctx, true, vnext_push_inject, &sink);
    }
    // A body that draws no `children` needs no fill, as in the inlined form.
    struct ast_node_list fill = {};
    if (children.count && !slice_set_has(ctx->discarded_slots, name)) {
        size_t before = ctx_lifted_work(ctx);
        TRY(inline_nodes(children, subst, ctx, &fill, error));
        ctx_check_fill(ctx, name, span, before);
    }
    if (ctx_shows(ctx, name, true)) {
        // The fill stands beside the copy, and `children` in it, as this call mounts the fill.
        struct ast_node copy = {.kind = AST_NODE_USE, .use = {name, ast_attr_list_clone(args), {}, span}};
        ctx->copied = true;
        struct ast_node_list shown = {};
        TRY(use_node_inline_use(&copy, subst, ctx, &shown, error));
        EXTEND(&fill, shown);
    }
    PUSH(out, ((struct ast_node){AST_NODE_USE, .use = {name, attrs, fill, span}}));
    return true;
}

// vnext.rs:469-492
bool vnext_inline_let(struct slice name, const struct expr *value, struct ast_node_list body,
                      struct syntax_span span, struct subst_expr *subst, struct ctx *ctx,
                      struct ast_node_list *out, struct syntax_error *error) {
    struct expr inlined = subst_expr_expr(value, subst);
    PUSH(&ctx->binders, name);
    PUSH(&ctx->lets, {name, inlined});
    struct ast_node_list inlined_body = {};
    bool ok = inline_nodes(body, subst, ctx, &inlined_body, error);
    POP(&ctx->binders);
    struct slice_expr_pair *bound = POP(&ctx->lets);
    struct expr bound_value = bound->second;
    if (!ok)
        return false;
    PUSH(out, ((struct ast_node){AST_NODE_LET, .let = {name, bound_value, inlined_body, span}}));
    return true;
}

// vnext.rs:495-515
bool vnext_inline_with_style(struct ast_attr_list attrs, struct ast_node_list body, struct syntax_span span,
                             struct subst_expr *subst, struct ctx *ctx, struct ast_node_list *out,
                             struct syntax_error *error) {
    struct ast_attr_list inlined_attrs = {};
    EACH (a, attrs)
        PUSH(&inlined_attrs,
             {a->name, rename_map_attr_value(a, vnext_subst_attr_value, subst), a->span, a->written});
    struct ast_node_list inlined_body = {};
    TRY(inline_nodes(body, subst, ctx, &inlined_body, error));
    PUSH(out, ((struct ast_node){AST_NODE_WITH_STYLE, .with_style = {inlined_attrs, inlined_body, span}}));
    return true;
}

// vnext.rs:519-552
bool vnext_inline_section(struct slice name, struct ast_attr_list attrs, const struct expr *when,
                          struct ast_node_list body, struct syntax_span span, struct subst_expr *subst,
                          struct ctx *ctx, struct ast_node_list *out, struct syntax_error *error) {
    struct ast_attr_list inlined_attrs = {};
    EACH (a, attrs)
        PUSH(&inlined_attrs, {a->name, subst_expr_expr(&a->value, subst), a->span, a->written});
    struct expr_option inlined_when = {};
    if (when)
        inlined_when = (struct expr_option){true, subst_expr_expr(when, subst)};
    bool blocked = ctx->row_blocked;
    ctx->row_blocked = ctx->row_blocked || inlined_when.some;
    struct ast_node_list inlined_body = {};
    bool ok = inline_nodes(body, subst, ctx, &inlined_body, error);
    ctx->row_blocked = blocked;
    if (!ok)
        return false;
    PUSH(out, ((struct ast_node){AST_NODE_SECTION,
                                 .section = {name, inlined_attrs, inlined_when, inlined_body, span}}));
    return true;
}

// vnext.rs:562-609
bool vnext_inline_match_arms(const struct expr *subject, const struct outcome_subject *outcome,
                             struct view_match_arm_list arms, struct syntax_span span,
                             struct subst_expr *subst, struct ctx *ctx, struct ast_node_list *out,
                             struct syntax_error *error) {
    uint32_t tag = ctx_tag(ctx);
    struct expr inlined_subject = subst_expr_expr(subject, subst);
    struct outcome_subject *inlined_outcome = outcome ? subst_outcome_subject_expr(outcome, subst) : nullptr;
    struct view_match_arm_list inlined_arms = {};
    for (uint32_t i = 0; i < arms.count; i++) {
        const struct view_match_arm *arm = &arms.at[i];
        // Only an arm that can mount an instance has its gate read, so
        // only its gate, a `match` of every arm, is built.
        struct gate gate = {GATE_LOCAL};
        if (vnext_mounts(arm->body))
            gate = (struct gate){GATE_SHOWN,
                                 .shown = vnext_arm_gate(&inlined_subject, inlined_outcome, arms, i, span)};
        // What an arm binds has no value at the root, where a lifted
        // resource's arguments and gate are read.
        uint32_t depth = ctx->binders.count;
        EACH (b, match_pattern_bindings(&arm->pattern))
            if (!slice_is(*b, "_"))
                PUSH(&ctx->binders, *b);
        struct vnext_arm_body arm_body = {arm->body, subst};
        struct ast_node_list body = {};
        bool ok = ctx_in_arm(ctx, tag, (uint8_t)i, gate, vnext_arm_body, &arm_body, &body, error);
        ctx->binders.count = depth;
        if (!ok)
            return false;
        PUSH(&inlined_arms, ((struct view_match_arm){match_pattern_clone(&arm->pattern), body, arm->span}));
    }
    PUSH(out, ((struct ast_node){AST_NODE_MATCH_ARMS,
                                 .match_arms = {tag, inlined_subject, inlined_outcome, inlined_arms, span}}));
    return true;
}

// vnext.rs:614-621
bool vnext_mounts(struct ast_node_list nodes) {
    EACH (node, nodes) {
        if (node->kind == AST_NODE_USE || node->kind == AST_NODE_CHILDREN || node->kind == AST_NODE_SLOT)
            return true;
        EACH (list, ast_node_child_lists(node))
            if (vnext_mounts(*list))
                return true;
    }
    return false;
}

// vnext.rs:627-660
// What shows arm `shown` of a view `match`, read in the root's scope: the same arms in the same
// order, binding nothing, true for that arm alone. The first arm that matches shows, so an
// earlier arm's subject reads false, and exhaustiveness is the view's own.
static struct expr vnext_arm_gate(const struct expr *subject, const struct outcome_subject *outcome,
                                  struct view_match_arm_list arms, size_t shown, struct syntax_span span) {
    struct enum_match_arm_list gate_arms = {};
    for (uint32_t i = 0; i < arms.count; i++) {
        const struct view_match_arm *arm = &arms.at[i];
        struct match_pattern pattern = match_pattern_clone(&arm->pattern);
        if (pattern.kind == MATCH_PATTERN_VARIANT) {
            struct slice_list bindings = {};
            for (uint32_t j = 0; j < pattern.variant.bindings.count; j++)
                PUSH(&bindings, TEXT("_"));
            pattern.variant.bindings = bindings;
        }
        PUSH(&gate_arms,
             ((struct enum_match_arm){pattern, {EXPR_BOOL, .bool_ = {i == shown, arm->span}}, arm->span}));
    }
    return (struct expr){EXPR_ENUM_MATCH,
                         .enum_match = {BOX(expr_clone(subject)),
                                        outcome ? BOX(outcome_subject_clone(outcome)) : nullptr, gate_arms,
                                        span}};
}

// vnext.rs:664-669
struct slice vnext_view_binder(struct slice name, struct slice_slice_map map, uint32_t n) {
    const struct slice *outer = slice_slice_map_get(map, name);
    if (outer)
        return format("{}'", *outer);
    return format("{}#view{}", name, n);
}

// vnext.rs:673-730
struct ast_node vnext_rename_match_arms(uint32_t tag, const struct expr *subject,
                                        const struct outcome_subject *outcome,
                                        struct view_match_arm_list arms, struct syntax_span span,
                                        struct slice_slice_map map, uint32_t n,
                                        struct slice_set discarded_slots) {
    struct expr renamed_subject = subst_renamed_locals(subject, map);
    struct outcome_subject *renamed_outcome = nullptr;
    if (outcome) {
        struct expr *gate = nullptr;
        if (outcome->gate) {
            struct expr renamed_gate = subst_renamed_locals(outcome->gate, map);
            gate = BOX(renamed_gate);
        }
        struct outcome_subject renamed = {outcome->name, outcome->is_mutation, gate};
        renamed_outcome = BOX(renamed);
    }
    struct view_match_arm_list renamed_arms = {};
    EACH (arm, arms) {
        struct slice_slice_map inner = slice_slice_map_clone(map);
        struct match_pattern pattern = match_pattern_clone(&arm->pattern);
        if (pattern.kind == MATCH_PATTERN_VARIANT) {
            struct slice_list bindings = {};
            EACH (b, pattern.variant.bindings) {
                if (slice_is(*b, "_")) {
                    PUSH(&bindings, *b);
                } else {
                    struct slice fresh = vnext_view_binder(*b, map, n);
                    slice_slice_map_put(&inner, *b, fresh);
                    PUSH(&bindings, fresh);
                }
            }
            pattern.variant.bindings = bindings;
        }
        struct ast_node_list renamed_body = rename_nodes(arm->body, inner, n, discarded_slots);
        PUSH(&renamed_arms, ((struct view_match_arm){pattern, renamed_body, arm->span}));
    }
    return (struct ast_node){AST_NODE_MATCH_ARMS,
                             .match_arms = {tag, renamed_subject, renamed_outcome, renamed_arms, span}};
}

// vnext.rs:734-752
struct ast_node vnext_rename_let(struct slice name, const struct expr *value, struct ast_node_list body,
                                 struct syntax_span span, struct slice_slice_map map, uint32_t n,
                                 struct slice_set discarded_slots) {
    struct slice_slice_map inner = slice_slice_map_clone(map);
    struct slice fresh = format("{}#view{}", name, n);
    slice_slice_map_put(&inner, name, fresh);
    struct expr renamed_value = subst_renamed_locals(value, map);
    struct ast_node_list renamed_body = rename_nodes(body, inner, n, discarded_slots);
    return (struct ast_node){AST_NODE_LET, .let = {fresh, renamed_value, renamed_body, span}};
}

// vnext.rs:755-776
struct ast_node vnext_rename_with_style(struct ast_attr_list attrs, struct ast_node_list body,
                                        struct syntax_span span, struct slice_slice_map map, uint32_t n,
                                        struct slice_set discarded_slots) {
    struct ast_attr_list renamed_attrs = {};
    EACH (a, attrs)
        PUSH(&renamed_attrs,
             {a->name, rename_map_attr_value(a, vnext_rename_attr_value, &map), a->span, a->written});
    return (struct ast_node){
        AST_NODE_WITH_STYLE,
        .with_style = {renamed_attrs, rename_nodes(body, map, n, discarded_slots), span}};
}

// vnext.rs:780-805
struct ast_node vnext_rename_section(struct slice name, struct ast_attr_list attrs, const struct expr *when,
                                     struct ast_node_list body, struct syntax_span span,
                                     struct slice_slice_map map, uint32_t n,
                                     struct slice_set discarded_slots) {
    struct ast_attr_list renamed_attrs = {};
    EACH (a, attrs)
        PUSH(&renamed_attrs, {a->name, subst_renamed_locals(&a->value, map), a->span, a->written});
    struct expr_option renamed_when = {};
    if (when)
        renamed_when = (struct expr_option){true, subst_renamed_locals(when, map)};
    return (struct ast_node){
        AST_NODE_SECTION,
        .section = {name, renamed_attrs, renamed_when, rename_nodes(body, map, n, discarded_slots), span}};
}
