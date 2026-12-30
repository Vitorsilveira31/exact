// contract/lower/src/match_view.rs
#include "lower.h"

static const struct slice CONTAINER_INHERITED_1[] = {TEXT("color-scheme"), TEXT("direction")};
static const struct slice_list CONTAINER_INHERITED = {(void *)CONTAINER_INHERITED_1, 2, 0};
static const struct slice TEXT_CONTROL_INHERITED_1[] = {
    TEXT("color"),          TEXT("font-size"),  TEXT("font-weight"),
    TEXT("font-family"),    TEXT("font-style"), TEXT("line-height"),
    TEXT("letter-spacing"), TEXT("text-align"), TEXT("accent-color"),
};
static const struct slice_list TEXT_CONTROL_INHERITED = {(void *)TEXT_CONTROL_INHERITED_1, 9, 0};
static const struct slice TEXT_AND_CONTROL_TAGS_1[] = {
    TEXT("text"), TEXT("p"),     TEXT("strong"),   TEXT("em"),     TEXT("time"),     TEXT("button"),
    TEXT("link"), TEXT("input"), TEXT("textarea"), TEXT("select"), TEXT("progress"),
};
static const struct slice_list TEXT_AND_CONTROL_TAGS = {(void *)TEXT_AND_CONTROL_TAGS_1, 11, 0};
static const struct slice INLINE_TEXT_RUN_TAGS_1[] = {TEXT("text"), TEXT("strong"), TEXT("em"), TEXT("time")};
static const struct slice_list INLINE_TEXT_RUN_TAGS = {(void *)INLINE_TEXT_RUN_TAGS_1, 4, 0};
static const struct slice PARAGRAPH_PARENTS_1[] = {TEXT("text"), TEXT("p"), TEXT("strong"), TEXT("em"),
                                                   TEXT("time")};
static const struct slice_list PARAGRAPH_PARENTS = {(void *)PARAGRAPH_PARENTS_1, 5, 0};

static bool lower_lowerer_lower_match_arm_chain(struct lower_lowerer *self, uint32_t tag,
                                                struct syntax_span span, size_t idx,
                                                struct view_match_arm_list arms,
                                                const struct match_subject *kind, const struct expr *subject,
                                                struct u32_option shared_subj, struct u32_option parent,
                                                struct u32_option arm, uint32_t order,
                                                const struct types_scope *scope, uint16_t locals,
                                                struct slice_option parent_tag, struct lower_error *error);
static struct u32_list lower_lowerer_match_region(struct lower_lowerer *self, uint32_t tag,
                                                  struct syntax_span span, struct u32_option parent,
                                                  struct u32_option arm, uint32_t order,
                                                  struct plan_code cond);
static bool lower_lowerer_lower_match_arm_body(struct lower_lowerer *self, uint32_t tag, size_t arm_index,
                                               const struct view_match_arm *view_arm,
                                               const struct match_subject *kind, const struct expr *subject,
                                               struct u32_option shared_subj, uint32_t arm_id,
                                               const struct types_scope *outer_scope, uint16_t locals,
                                               struct slice_option parent_tag, struct lower_error *error);
static bool match_view_nodes_read_name(struct ast_node_list nodes, struct slice name);
static bool match_view_expr_reads_name(const struct expr *e, struct slice name);

// The subject of a match, loaded from its shared derive when it has one, else compiled in place.
struct arm_subject {
    const struct expr *subject;
    struct u32_option shared;
};

static bool arm_subject_load(void *context, struct lower_lowerer *l, struct asm_ *asm_,
                             const struct types_scope *scope, uint16_t *locals, struct lower_error *error) {
    const struct arm_subject *load = context;
    if (load->shared.some) {
        asm__load_derive(asm_, load->shared.value);
        return true;
    }
    struct types_ty ty = {};
    return expr_compile(l, asm_, load->subject, scope, locals, &ty, error);
}

// match_view.rs:474-487
bool lower_lowerer_push_view_derive(struct lower_lowerer *self, struct slice name, const struct types_ty *ty,
                                    struct plan_code body, struct syntax_span span, struct u32_u32_pair *out,
                                    struct lower_error *error) {
    uint32_t type_id = 0;
    TRY(lower_lowerer_ty_id(self, ty, &type_id, error));
    uint32_t row = plan_builder_derive(&self->b, name, type_id, body);
    uint32_t idx = self->derives.count;
    PUSH(&self->derives, row);
    lower_lowerer_derive_site(self, name, span, self->sharing.instance);
    *out = (struct u32_u32_pair){idx, row};
    return true;
}

// match_view.rs:493-557
bool lower_lowerer_lower_match_arms(struct lower_lowerer *self, uint32_t tag, const struct expr *subject,
                                    const struct outcome_subject *outcome, struct view_match_arm_list arms,
                                    struct syntax_span span, struct u32_option parent, struct u32_option arm,
                                    uint32_t order, const struct types_scope *scope, uint16_t locals,
                                    struct slice_option parent_tag, struct lower_error *error) {
    if (!arms.count)
        return true;
    struct match_subject kind = {};
    TRY(match_view_classify_subject(self, subject, outcome, scope, span, &kind, error));
    // Evaluate non-ident non-outcome subjects once via a shared derive (`P1`).
    struct u32_option shared_subj = {};
    if (!outcome && subject->kind != EXPR_IDENT) {
        struct plan_code_types_ty_pair typed = {};
        TRY(lower_lowerer_typed_code(self, subject, scope, locals, &typed, error));
        struct u32_u32_pair row = {};
        TRY(lower_lowerer_push_unsettled_derive(self, TEXT("__match_subj"), &typed.second, typed.first, arm,
                                                expr_span(subject), &row, error));
        shared_subj = (struct u32_option){true, row.second};
    }

    if (arms.count == 1) {
        // Single-arm match (e.g. 1-variant enum or single `_`): wrap in one `When(true)`
        // so `Owner::Arm { tag, arm: 0 }` still owns a real `ArmsId`.
        struct plan_code cond =
            plan_builder_constant(&self->b, &(struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = true});
        struct u32_list plan_arms = lower_lowerer_match_region(self, tag, span, parent, arm, order, cond);
        return lower_lowerer_lower_match_arm_body(self, tag, 0, &arms.at[0], &kind, subject, shared_subj,
                                                  plan_arms.at[0], scope, locals, parent_tag, error);
    }

    return lower_lowerer_lower_match_arm_chain(self, tag, span, 0, arms, &kind, subject, shared_subj, parent,
                                               arm, order, scope, locals, parent_tag, error);
}

// match_view.rs:560-644
static bool lower_lowerer_lower_match_arm_chain(struct lower_lowerer *self, uint32_t tag,
                                                struct syntax_span span, size_t idx,
                                                struct view_match_arm_list arms,
                                                const struct match_subject *kind, const struct expr *subject,
                                                struct u32_option shared_subj, struct u32_option parent,
                                                struct u32_option arm, uint32_t order,
                                                const struct types_scope *scope, uint16_t locals,
                                                struct slice_option parent_tag, struct lower_error *error) {
    const struct view_match_arm *current = &arms.at[idx];
    struct asm_ asm_ = asm__new();
    uint16_t lcl = locals;
    struct arm_subject load = {subject, shared_subj};
    TRY(match_view_emit_pattern_cond(self, &asm_, kind, &current->pattern, scope, &lcl, arm_subject_load,
                                     &load, error));
    struct plan_code cond_code = plan_builder_code(&self->b, asm_);
    struct u32_list plan_arms = lower_lowerer_match_region(self, tag, span, parent, arm, order, cond_code);

    TRY(lower_lowerer_lower_match_arm_body(self, tag, idx, current, kind, subject, shared_subj,
                                           plan_arms.at[0], scope, locals, parent_tag, error));

    if (idx + 2 == arms.count) {
        // Exhaustive final arm lowers directly in `plan_arms[1]`.
        return lower_lowerer_lower_match_arm_body(self, tag, idx + 1, &arms.at[idx + 1], kind, subject,
                                                  shared_subj, plan_arms.at[1], scope, locals, parent_tag,
                                                  error);
    }
    struct types_scope else_scope = types_scope_clone(scope);
    types_scope_push_none(&else_scope);
    return lower_lowerer_lower_match_arm_chain(
        self, tag, span, idx + 1, arms, kind, subject, shared_subj, (struct u32_option){},
        (struct u32_option){true, plan_arms.at[1]}, 0, &else_scope, locals, parent_tag, error);
}

// match_view.rs:648-665
// One `When` region of a view `match` and its site. A match of N arms is N - 1 such regions, each
// declared by the `match` (`Sites::regions`).
static struct u32_list lower_lowerer_match_region(struct lower_lowerer *self, uint32_t tag,
                                                  struct syntax_span span, struct u32_option parent,
                                                  struct u32_option arm, uint32_t order,
                                                  struct plan_code cond) {
    struct plan_code unit = plan_builder_constant(&self->b, &(struct plan_value){.kind = PLAN_VALUE_UNIT});
    struct u32_u32_list_pair region =
        plan_builder_region(&self->b, REGION_KIND_WHEN, parent, arm, order, cond, unit, 2);
    if (self->sites)
        sites_region(self->sites, tag, span, self->components.active_instance);
    return region.second;
}

// match_view.rs:668-728
static bool lower_lowerer_lower_match_arm_body(struct lower_lowerer *self, uint32_t tag, size_t arm_index,
                                               const struct view_match_arm *view_arm,
                                               const struct match_subject *kind, const struct expr *subject,
                                               struct u32_option shared_subj, uint32_t arm_id,
                                               const struct types_scope *outer_scope, uint16_t locals,
                                               struct slice_option parent_tag, struct lower_error *error) {
    struct types_scope inner = types_scope_clone(outer_scope);
    types_scope_push_none(&inner);
    struct slice_types_ty_arm_binding_source_triple_list bindings = {};
    TRY(match_view_resolve_arm_bindings(self, kind, &view_arm->pattern, view_arm->span, &bindings, error));
    if (bindings.count) {
        struct slice_ref_types_ty_triple_list entries = {};
        EACH (binding, bindings) {
            struct arm_subject load = {subject, shared_subj};
            struct asm_ asm_ = asm__new();
            uint16_t lcl = locals;
            TRY(match_view_emit_arm_binding_value(self, &asm_, &binding->third, &binding->second, &inner,
                                                  &lcl, arm_subject_load, &load, error));
            struct plan_code code = plan_builder_code(&self->b, asm_);
            struct u32_u32_pair row = {};
            TRY(lower_lowerer_push_unsettled_derive(self, format("__arm_{}", binding->first),
                                                    &binding->second, code, (struct u32_option){true, arm_id},
                                                    view_arm->span, &row, error));
            PUSH(&entries, {binding->first, {REF_DERIVE, .derive = row.first}, binding->second});
        }
        types_scope_push(&inner, entries);
    }
    u32_u8_pair_u32_types_scope_pair_map_put(
        &self->arm_scopes, (struct u32_u8_pair){tag, (uint8_t)arm_index},
        (struct u32_types_scope_pair){arm_id, types_scope_clone(&inner)});
    lower_lowerer_nodes(self, view_arm->body, (struct u32_option){}, (struct u32_option){true, arm_id},
                        &inner, locals, parent_tag);
    return true;
}

// match_view.rs:735-761
bool lower_lowerer_lower_let_node(struct lower_lowerer *self, struct slice name, const struct expr *value,
                                  struct ast_node_list body, struct syntax_span span,
                                  struct u32_option parent, struct u32_option arm, size_t *next_order,
                                  const struct types_scope *scope, uint16_t locals,
                                  struct slice_option parent_tag, struct lower_error *error) {
    struct types_scope inner = types_scope_clone(scope);
    if (!match_view_nodes_read_name(body, name)) {
        // Still compile once to preserve any lowering-time expression validation,
        // without adding a dead derive row to the plan (`P9`).
        struct plan_code_types_ty_pair unused = {};
        TRY(lower_lowerer_typed_code(self, value, scope, locals, &unused, error));
    } else {
        struct plan_code_types_ty_pair typed = {};
        TRY(lower_lowerer_typed_code(self, value, scope, locals, &typed, error));
        struct u32_u32_pair row = {};
        TRY(lower_lowerer_push_unsettled_derive(self, format("__let_{}", name), &typed.second, typed.first,
                                                arm, span, &row, error));
        struct slice_ref_types_ty_triple_list entries = {};
        PUSH(&entries, {name, {REF_DERIVE, .derive = row.first}, typed.second});
        types_scope_push(&inner, entries);
    }
    lower_lowerer_nodes_ordered(self, body, parent, arm, next_order, &inner, locals, parent_tag);
    return true;
}

// match_view.rs:767-782
bool lower_lowerer_lower_with_style_node(struct lower_lowerer *self, struct ast_attr_list attrs,
                                         struct ast_node_list body, struct u32_option parent,
                                         struct u32_option arm, size_t *next_order,
                                         const struct types_scope *scope, uint16_t locals,
                                         struct slice_option parent_tag, struct lower_error *error) {
    (void)error;
    PUSH(&self->inherited_styles, ast_attr_list_clone(attrs));
    lower_lowerer_nodes_ordered(self, body, parent, arm, next_order, scope, locals, parent_tag);
    POP(&self->inherited_styles);
    return true;
}

static bool has_attr_named(struct ast_attr_list attrs, struct slice name) {
    EACH (attr, attrs)
        if (slice_equal(attr->name, name))
            return true;
    return false;
}

// match_view.rs:786-826
struct ast_attr_list lower_lowerer_with_style_defaults(struct lower_lowerer *self, struct slice tag,
                                                       struct slice_option parent_tag,
                                                       struct ast_attr_list existing) {
    struct ast_attr_list chosen = {};
    if (!self->inherited_styles.count)
        return chosen;
    bool inline_text_run = slice_list_has(INLINE_TEXT_RUN_TAGS, tag) && parent_tag.some
                           && slice_list_has(PARAGRAPH_PARENTS, parent_tag.value);
    bool is_text_or_control = slice_list_has(TEXT_AND_CONTROL_TAGS, tag);
    // Iterate innermost-to-outermost so inner `with style(...)` overrides outer frames.
    EACH_BACK (frame, self->inherited_styles)
        EACH_BACK (attr, *frame) {
            if (has_attr_named(existing, attr->name) || has_attr_named(chosen, attr->name))
                continue;
            bool applicable = false;
            if (slice_list_has(CONTAINER_INHERITED, attr->name))
                applicable = !(slice_is(attr->name, "color-scheme") && inline_text_run);
            else if (slice_is(attr->name, "color") && slice_is(tag, "svg"))
                // Inline `<svg>` draws `stroke="currentColor"` / `fill="currentColor"` from
                // its own `color` style (`LLP 1223.001` D2).
                applicable = true;
            else if (slice_list_has(TEXT_CONTROL_INHERITED, attr->name))
                applicable = is_text_or_control;
            if (applicable) {
                struct ast_attr inherited = ast_attr_clone(attr);
                inherited.written = false;
                PUSH(&chosen, inherited);
            }
        }
    return chosen;
}

// match_view.rs:830-837
// Does the body read the binding outside a scope that shadows it?
static bool match_view_nodes_read_name(struct ast_node_list nodes, struct slice name) {
    EACH (node, nodes) {
        EACH (e, ast_node_exprs(node))
            if (match_view_expr_reads_name(*e, name))
                return true;
        EACH (child, ast_node_scoped_child_lists(node))
            if (!binds_contains(child->second, name) && match_view_nodes_read_name(child->first, name))
                return true;
    }
    return false;
}

// match_view.rs:839-843
static bool match_view_expr_reads_name(const struct expr *e, struct slice name) {
    if (e->kind == EXPR_IDENT && slice_equal(e->ident.name, name))
        return true;
    EACH (operand, expr_scoped_operands(e))
        if (!binds_contains(operand->second, name) && match_view_expr_reads_name(operand->first, name))
            return true;
    return false;
}

// match_view.rs:846-874
struct asm_ *lower_lowerer_mutation_read(struct lower_lowerer *self, struct asm_ *asm_, uint32_t id,
                                         enum opcode op) {
    struct u32_x2_option status = plan_mutation_status(&self->b.plan, id);
    if (op == OPCODE_PENDING_MUTATION && status.some) {
        uint32_t slot = status.value.at[0];
        asm__load_slot(asm_, slot);
        const struct slots_row *slot_row = plan_slot(&self->b.plan, slot);
        if (plan_type(&self->b.plan, slot_row->ty)->kind == TYPE_KIND_LIST) {
            asm__call(asm_, STDLIB_LENGTH);
            asm__number(asm_, 0.);
            asm__simple(asm_, OPCODE_NE);
        }
        return asm_;
    }
    if (op == OPCODE_FAILURE_MUTATION && status.some) {
        uint32_t slot = status.value.at[1];
        plan_builder_read_failure_payload(&self->b, id, slot);
        return asm__load_slot(asm_, slot);
    }
    if (op == OPCODE_FAILED_MUTATION && status.some) {
        match_view_emit_slot_is_some(asm_, status.value.at[1]);
        return asm_;
    }
    if (op == OPCODE_PENDING_MUTATION)
        return asm__pending_mutation(asm_, id);
    if (op == OPCODE_FAILURE_MUTATION)
        return asm__failure_mutation(asm_, id);
    if (op == OPCODE_FAILED_MUTATION)
        return asm__failed_mutation(asm_, id);
    UNREACHABLE("mutation read opcode");
}
