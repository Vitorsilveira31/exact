// contract/lower/src/sharing.rs
#include "lower.h"

static bool sharing_same_reads(const struct expr *e, const struct types_scope *reader,
                               const struct types_scope *owner, uint32_t cut, struct slice_list *bound);

// sharing.rs:412-447
bool lower_lowerer_prepare_match(struct lower_lowerer *self, uint32_t tag, const struct expr *subject,
                                 struct slice var, struct syntax_span span, struct u32_option parent,
                                 struct u32_option arm, uint32_t order, const struct types_scope *scope,
                                 uint16_t locals, struct u32_u32_types_scope_types_scope_tuple *out,
                                 struct lower_error *error) {
    struct plan_code_types_ty_pair typed;
    if (!lower_lowerer_typed_code(self, subject, scope, locals, &typed, error))
        return false;
    struct plan_value unit = {.kind = PLAN_VALUE_UNIT};
    struct plan_code unit_code = plan_builder_constant(&self->b, &unit);
    struct u32_u32_list_pair region =
        plan_builder_region(&self->b, REGION_KIND_MATCH, parent, arm, order, typed.first, unit_code, 2);
    const uint32_t *arms = region.second.at;
    if (self->sites)
        sites_region(self->sites, tag, span, self->components.active_instance);
    struct types_scope some_scope = types_scope_clone(scope);
    types_scope_push_some_of(&some_scope, var, typed.second);
    u32_u8_pair_u32_types_scope_pair_map_put(
        &self->arm_scopes, (struct u32_u8_pair){tag, 0},
        (struct u32_types_scope_pair){arms[0], types_scope_clone(&some_scope)});
    struct types_scope none_scope = types_scope_clone(scope);
    types_scope_push_none(&none_scope);
    u32_u8_pair_u32_types_scope_pair_map_put(
        &self->arm_scopes, (struct u32_u8_pair){tag, 1},
        (struct u32_types_scope_pair){arms[1], types_scope_clone(&none_scope)});
    *out = (struct u32_u32_types_scope_types_scope_tuple){arms[0], arms[1], some_scope, none_scope};
    return true;
}

// sharing.rs:449-461
struct plan_code lower_lowerer_when_key(struct lower_lowerer *self, struct keyframes_limit_option limit,
                                        const struct expr *cond) {
    // When has no runtime key. Carry a lowering diagnostic in that slot
    // only for a retained SVG condition that spent its fold budget.
    struct plan_value value = {.kind = PLAN_VALUE_UNIT};
    if (limit.some)
        value = plan_value_str(keyframes_limit_diagnostic(limit.value, expr_span(cond)));
    return plan_builder_constant(&self->b, &value);
}

// The frame a shared thunk's owner names, and the scope in force there. False when an arm has no scope.
static bool sharing_owner_frame(struct lower_lowerer *self, struct inline_owner owner,
                                struct u32_option *frame, struct types_scope *scope) {
    if (owner.kind == INLINE_OWNER_ARM) {
        const struct u32_types_scope_pair *arm = u32_u8_pair_u32_types_scope_pair_map_get(
            self->arm_scopes, (struct u32_u8_pair){owner.arm.tag, owner.arm.arm});
        if (!arm)
            return false;
        *frame = (struct u32_option){true, arm->first};
        *scope = types_scope_clone(&arm->second);
        return true;
    }
    *frame = (struct u32_option){};
    *scope = types_scope_clone(&self->sharing.root_scope);
    return true;
}

// Looks for a thunk of `e` in the bucket of frame `inst` that reads what `e` reads at `scope`.
static bool sharing_probe(struct lower_lowerer *self, const struct expr *e, const struct types_scope *scope,
                          struct syntax_span span, uint32_t inst, size_t *found, struct u32_option *frame,
                          struct types_scope *own_scope) {
    const struct size_list *bucket = u32_syntax_span_pair_size_list_map_get(
        self->sharing.by_inst_span, (struct u32_syntax_span_pair){inst, span});
    if (!bucket)
        return false;
    EACH (index, *bucket) {
        size_t i = *index;
        if (size_set_has(self->sharing.active, i) || !expr_equal(&self->sharing.thunks.at[i].expr, e))
            continue;
        struct u32_option owner_frame;
        struct types_scope own;
        if (!sharing_owner_frame(self, self->sharing.thunks.at[i].owner, &owner_frame, &own))
            continue;
        if (!plan_frame_cut(plan_builder_plan(&self->b), self->sharing.arm, owner_frame).some)
            continue;
        // A callback or expression-local binder can shadow a prop's
        // argument name. Share only where every free name resolves as
        // it does in the instance frame.
        uint32_t scope_depth = types_scope_region_depth(scope), own_depth = types_scope_region_depth(&own);
        if (scope_depth < own_depth)
            continue;
        struct slice_list bound = {};
        if (!sharing_same_reads(e, scope, &own, scope_depth - own_depth, &bound))
            continue;
        *found = i;
        *frame = owner_frame;
        *own_scope = own;
        return true;
    }
    return false;
}

// sharing.rs:463-615
bool lower_lowerer_shared_expression(struct lower_lowerer *self, const struct expr *e,
                                     const struct types_scope *scope, struct u32_types_ty_pair_option *out,
                                     struct lower_error *error) {
    *out = (struct u32_types_ty_pair_option){};
    if (self->sharing.active.count >= MAX_SHARED_DEPTH || !self->sharing.by_inst_span.count)
        return true;
    struct syntax_span span = expr_span(e);
    if (!syntax_span_set_has(self->sharing.thunk_spans, span))
        return true;
    // Walk from the current instance outward to the root, probing only
    // `(ancestor, span)` buckets in nearest-ancestor, insertion order
    // (matching the prior stable sort by chain position without O(U log U) work).
    struct u32_option cur = {true, self->sharing.instance};
    size_t found = 0;
    bool has_found = false;
    struct u32_option frame = {};
    struct types_scope own_scope = {};
    while (!has_found && cur.some) {
        has_found = sharing_probe(self, e, scope, span, cur.value, &found, &frame, &own_scope);
        if (!has_found)
            cur = cur.value < self->sharing.parents.count ? self->sharing.parents.at[cur.value]
                                                          : (struct u32_option){};
    }
    if (!has_found)
        return true;
    if (self->sharing.rows.at[found].some) {
        // Previously emitted dependencies can be deeper than the budget
        // left at this call site. Inline their source in that case too.
        struct u32_types_ty_size_triple *row = &self->sharing.rows.at[found].value;
        if (self->sharing.active.count + row->third > MAX_SHARED_DEPTH)
            return true;
        if (self->sharing.body_depths.count) {
            size_t *parent = LAST(self->sharing.body_depths);
            *parent = *parent > row->third ? *parent : row->third;
        }
        *out = (struct u32_types_ty_pair_option){true, {row->first, types_ty_clone(&row->second)}};
        return true;
    }
    struct thunk thunk = self->sharing.thunks.at[found];
    struct u32_option arm = self->sharing.arm;
    uint32_t instance = self->sharing.instance;
    size_set_add(&self->sharing.active, found);
    PUSH(&self->sharing.body_depths, 0);
    self->sharing.arm = frame;
    self->sharing.instance = thunk.instance;
    struct asm_ asm_ = asm__new();
    struct types_ty ty;
    uint16_t locals = 0;
    bool compiled = expr_compile(self, &asm_, &thunk.expr, &own_scope, &locals, &ty, error);
    size_t depth = *POP(&self->sharing.body_depths) + 1;
    size_set_remove(&self->sharing.active, found);
    self->sharing.arm = arm;
    self->sharing.instance = instance;
    if (!compiled)
        return false;
    uint32_t type_id;
    if (!lower_lowerer_ty_id(self, &ty, &type_id, error))
        return false;
    struct plan_code body = plan_builder_code(&self->b, asm_);
    uint32_t row = plan_builder_derive(&self->b, thunk.name, type_id, body);
    plan_builder_set_derive_unsettled(&self->b, row, frame);
    if (self->sites)
        PUSH(&self->sites->derives,
             ((struct sites_declared){.name = thunk.name, .span = thunk.span, .instance = thunk.instance}));
    self->sharing.rows.at[found] =
        (struct u32_types_ty_size_triple_option){true, {row, types_ty_clone(&ty), depth}};
    if (self->sharing.body_depths.count) {
        size_t *parent = LAST(self->sharing.body_depths);
        *parent = *parent > depth ? *parent : depth;
    }
    *out = (struct u32_types_ty_pair_option){true, {row, ty}};
    return true;
}

// The reference a name denotes in a reader's frame, counted from the owner's frame. False when it has none there.
static bool sharing_rebase(struct ref r, uint32_t cut, struct ref *out) {
    *out = r;
    switch (r.kind) {
    case REF_ITEM:
        if (r.item < cut)
            return false;
        out->item = r.item - cut;
        return true;
    case REF_INDEX:
        if (r.index < cut)
            return false;
        out->index = r.index - cut;
        return true;
    case REF_BOUND:
        if (r.bound < cut)
            return false;
        out->bound = r.bound - cut;
        return true;
    case REF_LOCAL:
        return false;
    default:
        return true;
    }
}

// sharing.rs:618-680
static bool sharing_same_reads(const struct expr *e, const struct types_scope *reader,
                               const struct types_scope *owner, uint32_t cut, struct slice_list *bound) {
    if (e->kind == EXPR_IDENT) {
        if (slice_list_has(*bound, e->ident.name))
            return true;
        struct ref_types_ty_ref_pair_option read = types_scope_lookup(reader, e->ident.name);
        struct ref_types_ty_ref_pair_option own = types_scope_lookup(owner, e->ident.name);
        struct ref read_ref = {}, own_ref = {};
        bool read_some = read.some && sharing_rebase(read.value.first, cut, &read_ref);
        bool own_some = own.some;
        if (own_some)
            own_ref = own.value.first;
        if (read_some != own_some)
            return false;
        return !read_some || ref_equal(read_ref, own_ref);
    }
    switch (e->kind) {
    case EXPR_LET: {
        if (!sharing_same_reads(e->let.value, reader, owner, cut, bound))
            return false;
        PUSH(bound, e->let.name);
        bool yes = sharing_same_reads(e->let.body, reader, owner, cut, bound);
        POP(bound);
        return yes;
    }
    case EXPR_ARROW: {
        uint32_t n = bound->count;
        EXTEND(bound, e->arrow.params);
        bool yes = sharing_same_reads(e->arrow.body, reader, owner, cut, bound);
        bound->count = n;
        return yes;
    }
    case EXPR_MATCH: {
        if (!sharing_same_reads(e->match.subject, reader, owner, cut, bound)
            || !sharing_same_reads(e->match.none, reader, owner, cut, bound))
            return false;
        PUSH(bound, e->match.var);
        bool yes = sharing_same_reads(e->match.some, reader, owner, cut, bound);
        POP(bound);
        return yes;
    }
    default: {
        struct expr_ref_list operands = expr_operands(e);
        EACH (operand, operands) {
            if (!sharing_same_reads(*operand, reader, owner, cut, bound))
                return false;
        }
        return true;
    }
    }
}

// The function of a name, for the keyframes condition evaluator; the context is the file's `fn` map.
static struct fn_decl_ref_expr_ref_pair_option svg_fold_function(void *context, struct slice name) {
    const struct slice_fn_decl_ref_expr_ref_pair_map *fns = context;
    const struct fn_decl_ref_expr_ref_pair *found = slice_fn_decl_ref_expr_ref_pair_map_get(*fns, name);
    return found ? (struct fn_decl_ref_expr_ref_pair_option){true, *found}
                 : (struct fn_decl_ref_expr_ref_pair_option){};
}

static bool svg_fold_decide(void *context, const struct expr *cond, struct bool_option *out,
                            enum keyframes_limit *error) {
    return keyframes_condition(cond, svg_fold_function, context, out, error);
}

// sharing.rs:693-711
struct ast_node_option svg_fold_hoist_svg(struct svg_fold *self, const struct ast_node *node,
                                          struct slice_fn_decl_ref_expr_ref_pair_map fns,
                                          struct u32_set owners) {
    (void)self;
    return hoist_conditional_svg(node, svg_fold_decide, &fns, owners);
}

// sharing.rs:713-742
struct ast_node_ref_keyframes_limit_option_pair_list svg_fold_children(
    struct svg_fold *self, struct ast_node_list nodes, struct slice_fn_decl_ref_expr_ref_pair_map fns,
    struct u32_set owners) {
    (void)self;
    return svg_constant_children(nodes, svg_fold_decide, &fns, owners);
}
