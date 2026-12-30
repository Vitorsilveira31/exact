// contract/lower/src/sharing.rs
#include "lower.h"

static bool sharing_always_has_content(const struct ast_node *node, const struct compiled *components);
static struct ast_node_ref_keyframes_limit_option_pair_list_option lower_lowerer_fold_svg(
    struct lower_lowerer *self, struct ast_node_list nodes);
static bool lower_lowerer_pass_bar(struct lower_lowerer *self, const struct ast_node *previous);
static void lower_lowerer_keep_error(struct lower_lowerer *self, struct unit_lower_error_result lowered);

// sharing.rs:21-23
struct fnv_hasher fnv_build_hasher_build_hasher(struct fnv_build_hasher self) {
    (void)self;
    return (struct fnv_hasher){0xcbf29ce484222325};
}

// sharing.rs:81-136
struct sharing sharing_new(const struct expanded *ex) {
    struct sharing s = {};
    const struct thunk_list thunks = ex->thunks;
    for (uint32_t i = 0; i < thunks.count; i++) {
        const struct thunk *thunk = &thunks.at[i];
        struct syntax_span span = expr_span(&thunk->expr);
        syntax_span_set_add(&s.thunk_spans, span);
        struct size_list *candidates = u32_syntax_span_pair_size_list_map_entry(
            &s.by_inst_span, (struct u32_syntax_span_pair){thunk->instance, span}, nullptr);
        // Equivalent declarations in one instance are one body. Registering
        // each alias would let an active body call an equivalent sibling.
        bool duplicate = false;
        EACH (j, *candidates) {
            const struct thunk *other = &thunks.at[*j];
            if (inline_owner_equal(other->owner, thunk->owner) && expr_equal(&other->expr, &thunk->expr)) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate)
            PUSH(candidates, i);
    }
    for (uint32_t i = 0; i < thunks.count; i++)
        PUSH(&s.rows, (struct u32_types_ty_size_triple_option){});
    s.thunks = thunks;
    s.instances = ex->instances;
    s.regions = u32_u32_map_clone(ex->region_instances);
    s.root_scope = types_scope_default();
    EACH (instance, ex->instances)
        PUSH(&s.parents, instance->parent);
    EACH (owner, ex->owners)
        if (owner->kind == INLINE_OWNER_ARM)
            u32_set_add(&s.svg_arm_owners, owner->arm.tag);
    EACH (thunk, thunks)
        if (thunk->owner.kind == INLINE_OWNER_ARM)
            u32_set_add(&s.svg_arm_owners, thunk->owner.arm.tag);
    return s;
}

// sharing.rs:139-142
struct slice sharing_component(const struct sharing *self) {
    if (self->instance >= self->instances.count)
        return (struct slice){};
    return format(" in `{}`", self->instances.at[self->instance].component);
}

static bool sharing_any_has_content(struct ast_node_list nodes, const struct compiled *components) {
    EACH (node, nodes)
        if (sharing_always_has_content(node, components))
            return true;
    return false;
}

// sharing.rs:155-168
static bool sharing_always_has_content(const struct ast_node *node, const struct compiled *components) {
    switch (node->kind) {
    case AST_NODE_ELEMENT:
        return !warnings_metadata(node);
    case AST_NODE_USE: {
        struct ast_node_list_option view = compiled_view(components, node->use.name);
        return !view.some || sharing_any_has_content(view.value, components);
    }
    case AST_NODE_WITH_STYLE:
        return sharing_any_has_content(node->with_style.body, components);
    case AST_NODE_LET:
        return sharing_any_has_content(node->let.body, components);
    case AST_NODE_WHEN:
        return sharing_any_has_content(node->when.then, components)
               && sharing_any_has_content(node->when.otherwise, components);
    case AST_NODE_MATCH:
        return sharing_any_has_content(node->match.some.second, components)
               && sharing_any_has_content(node->match.none, components);
    case AST_NODE_MATCH_ARMS:
        EACH (arm, node->match_arms.arms)
            if (!sharing_any_has_content(arm->body, components))
                return false;
        return true;
    default:
        return false;
    }
}

// sharing.rs:172-191
void lower_lowerer_nodes(struct lower_lowerer *self, struct ast_node_list nodes, struct u32_option parent,
                         struct u32_option arm, const struct types_scope *scope, uint16_t locals,
                         struct slice_option parent_tag) {
    size_t next_order = 0;
    lower_lowerer_nodes_ordered(self, nodes, parent, arm, &next_order, scope, locals, parent_tag);
}

// sharing.rs:194-232
void lower_lowerer_nodes_ordered(struct lower_lowerer *self, struct ast_node_list nodes,
                                 struct u32_option parent, struct u32_option arm, size_t *next_order,
                                 const struct types_scope *scope, uint16_t locals,
                                 struct slice_option parent_tag) {
    struct u32_option outer_arm = self->sharing.arm;
    uint32_t outer_instance = self->sharing.instance;
    self->sharing.arm = arm;
    struct ast_node_ref_keyframes_limit_option_pair_list_option folded = lower_lowerer_fold_svg(self, nodes);
    uint32_t count = folded.some ? folded.value.count : nodes.count;
    bool passed_bar = false;
    for (uint32_t i = 0; i < count; i++) {
        const struct ast_node *n = folded.some ? folded.value.at[i].first : &nodes.at[i];
        struct keyframes_limit_option svg_limit =
            folded.some ? folded.value.at[i].second : (struct keyframes_limit_option){};
        passed_bar |=
            i > 0
            && lower_lowerer_pass_bar(self, folded.some ? folded.value.at[i - 1].first : &nodes.at[i - 1]);
        struct sharing_placed placed =
            lower_lowerer_place(self, n, outer_instance, parent, arm, next_order, scope, locals, parent_tag);
        if (placed.kind == SHARING_PLACED_STOP)
            break;
        if (placed.kind == SHARING_PLACED_AT) {
            struct lower_error error = {};
            bool ok = lower_lowerer_node(self, n, parent, arm, placed.at, scope, locals, parent_tag,
                                         svg_limit, &error);
            lower_lowerer_keep_error(self, (struct unit_lower_error_result){.ok = ok, .error = error});
        }
    }
    if (self->nav_place.kind == NAV_PLACE_IN_ROUTE)
        self->nav_place.in_route.bar_child |= passed_bar;
    self->sharing.arm = outer_arm;
    self->sharing.instance = outer_instance;
}

// sharing.rs:237-246
// Expansion has substituted each instance's arguments. Flatten only the SVG conditions that the
// compiler can decide, before assigning sibling order.
static struct ast_node_ref_keyframes_limit_option_pair_list_option lower_lowerer_fold_svg(
    struct lower_lowerer *self, struct ast_node_list nodes) {
    struct ast_node_ref_keyframes_limit_option_pair_list_option folded = {};
    if (self->svg_depth > 0)
        folded = (struct ast_node_ref_keyframes_limit_option_pair_list_option){
            true, svg_fold_children(&self->sharing.svg_fold, nodes, self->fns, self->sharing.svg_arm_owners)};
    return folded;
}

// sharing.rs:250-260
// Whether the content of `previous` ends the place where a header can be the bar.
static bool lower_lowerer_pass_bar(struct lower_lowerer *self, const struct ast_node *previous) {
    if (self->nav_place.kind == NAV_PLACE_IN_ROUTE && self->nav_place.in_route.bar_child
        && sharing_always_has_content(previous, &self->components)) {
        self->nav_place.in_route.bar_child = false;
        return true;
    }
    return false;
}

// sharing.rs:263-265
static void lower_lowerer_keep_error(struct lower_lowerer *self, struct unit_lower_error_result lowered) {
    if (!lowered.ok)
        PUSH(&self->errors, lowered.error);
}

// The instance of a region's tag, or the instance of the node that holds it when none is declared.
static uint32_t lower_lowerer_region_instance(struct lower_lowerer *self, uint32_t tag, uint32_t instance) {
    const uint32_t *declared = u32_u32_map_get(self->sharing.regions, tag);
    return declared ? *declared : instance;
}

// sharing.rs:271-321
struct sharing_placed lower_lowerer_place(struct lower_lowerer *self, const struct ast_node *n,
                                          uint32_t instance, struct u32_option parent, struct u32_option arm,
                                          size_t *next_order, const struct types_scope *scope,
                                          uint16_t locals, struct slice_option parent_tag) {
    if (lower_cx_stops_at_refusal(&self->cx) && self->errors.count)
        return (struct sharing_placed){SHARING_PLACED_STOP};
    if (n->kind == AST_NODE_LET) {
        struct lower_error error = {};
        bool ok = lower_lowerer_lower_let_node(self, n->let.name, &n->let.value, n->let.body, n->let.span,
                                               parent, arm, next_order, scope, locals, parent_tag, &error);
        lower_lowerer_keep_error(self, (struct unit_lower_error_result){.ok = ok, .error = error});
        return (struct sharing_placed){SHARING_PLACED_DONE};
    }
    if (n->kind == AST_NODE_WITH_STYLE) {
        struct lower_error error = {};
        bool ok = lower_lowerer_lower_with_style_node(self, n->with_style.attrs, n->with_style.body, parent,
                                                      arm, next_order, scope, locals, parent_tag, &error);
        lower_lowerer_keep_error(self, (struct unit_lower_error_result){.ok = ok, .error = error});
        return (struct sharing_placed){SHARING_PLACED_DONE};
    }
    switch (n->kind) {
    case AST_NODE_ELEMENT:
        self->sharing.instance = n->element.instance;
        break;
    case AST_NODE_WHEN:
        self->sharing.instance = lower_lowerer_region_instance(self, n->when.tag, instance);
        break;
    case AST_NODE_EACH:
        self->sharing.instance = lower_lowerer_region_instance(self, n->each.tag, instance);
        break;
    case AST_NODE_MATCH:
        self->sharing.instance = lower_lowerer_region_instance(self, n->match.tag, instance);
        break;
    case AST_NODE_MATCH_ARMS:
        self->sharing.instance = lower_lowerer_region_instance(self, n->match_arms.tag, instance);
        break;
    default:
        self->sharing.instance = instance;
        break;
    }
    size_t index = *next_order;
    (*next_order)++;
    uint32_t order = 0;
    struct lower_error error = {};
    if (expr_members(index, ast_node_span(n), &order, &error))
        return (struct sharing_placed){SHARING_PLACED_AT, .at = order};
    PUSH(&self->errors, error);
    return (struct sharing_placed){SHARING_PLACED_STOP};
}

// sharing.rs:325-361
bool lower_lowerer_prepare_when(struct lower_lowerer *self, uint32_t tag, const struct expr *cond,
                                struct syntax_span span, struct u32_option parent, struct u32_option arm,
                                uint32_t order, const struct types_scope *scope, uint16_t locals,
                                struct keyframes_limit_option svg_limit,
                                struct u32_u32_types_scope_slice_option_option_tuple *out,
                                struct lower_error *error) {
    struct plan_code subject = {};
    TRY(lower_lowerer_expr_code(self, cond, scope, locals, &subject, error));
    struct plan_code key = lower_lowerer_when_key(self, svg_limit, cond);
    struct u32_u32_list_pair region =
        plan_builder_region(&self->b, REGION_KIND_WHEN, parent, arm, order, subject, key, 2);
    struct u32_list arms = region.second;
    if (self->sites)
        sites_region(self->sites, tag, span, self->components.active_instance);
    struct types_scope inner = types_scope_clone(scope);
    types_scope_push_none(&inner);
    u32_u8_pair_u32_types_scope_pair_map_put(
        &self->arm_scopes, (struct u32_u8_pair){tag, 0},
        (struct u32_types_scope_pair){arms.at[0], types_scope_clone(&inner)});
    u32_u8_pair_u32_types_scope_pair_map_put(
        &self->arm_scopes, (struct u32_u8_pair){tag, 1},
        (struct u32_types_scope_pair){arms.at[1], types_scope_clone(&inner)});
    struct slice_option_option prev_arm = {};
    if (self->route_entry_var.some) {
        struct slice_option matched = lower_routes_route_arm_match(cond);
        if (matched.some) {
            prev_arm.some = true;
            prev_arm.value = REPLACE(&self->route_arm_name, matched);
        }
    }
    out->first = arms.at[0];
    out->second = arms.at[1];
    out->third = inner;
    out->fourth = prev_arm;
    return true;
}

// sharing.rs:365-408
bool lower_lowerer_prepare_each(struct lower_lowerer *self, uint32_t tag, struct slice var,
                                struct slice_option index, const struct expr *list, const struct expr *key,
                                struct syntax_span span, struct u32_option parent, struct u32_option arm,
                                uint32_t order, const struct types_scope *scope, uint16_t locals,
                                struct u32_types_scope_slice_option_option_triple *out,
                                struct lower_error *error) {
    struct plan_code_types_ty_pair origin = {};
    TRY(lower_lowerer_origin_subject(self, list, scope, locals, &origin, error));
    struct types_ty list_ty = origin.second;
    struct types_scope inner = types_scope_clone(scope);
    // A record of the app can have a field called `stack` too.
    bool entries = list_ty.kind == TYPES_TY_LIST && list_ty.list->kind == TYPES_TY_RECORD
                   && slice_is(list_ty.list->record, "Entry");
    types_scope_push_each_of(&inner, var, index, list_ty);
    struct plan_code key_code = {};
    TRY(lower_lowerer_expr_code(self, key, &inner, locals, &key_code, error));
    struct u32_u32_list_pair region =
        plan_builder_region(&self->b, REGION_KIND_EACH, parent, arm, order, origin.first, key_code, 1);
    if (self->origin)
        origin_state_set_region(self->origin, list, region.first);
    if (self->sites)
        sites_region(self->sites, tag, span, self->components.active_instance);
    u32_u8_pair_u32_types_scope_pair_map_put(
        &self->arm_scopes, (struct u32_u8_pair){tag, 0},
        (struct u32_types_scope_pair){region.second.at[0], types_scope_clone(&inner)});
    bool is_stack = false;
    if (self->declared_routes.some)
        is_stack = entries && routes_is_stack_list(list, self->declared_routes.value.slot);
    struct slice_option_option prev_entry = {};
    if (is_stack) {
        prev_entry.some = true;
        prev_entry.value = REPLACE(&self->route_entry_var, ((struct slice_option){true, var}));
    }
    out->first = region.second.at[0];
    out->second = inner;
    out->third = prev_entry;
    return true;
}
