// contract/lower/src/match_view.rs
#include "lower.h"

static bool match_view_emit_and_then(struct asm_ *asm_,
                                     bool (*rhs)(void *context, struct asm_ *, struct lower_error *error),
                                     void *context, struct lower_error *error);
static bool match_view_emit_guarded_unwrap(struct lower_lowerer *l, struct asm_ *asm_,
                                           const struct types_ty *inner_ty, struct lower_error *error);

// The inference of `subject`, its refusal as a lowering error.
static bool match_view_infer(struct lower_lowerer *l, const struct expr *subject,
                             const struct types_scope *scope, struct types_ty *out,
                             struct lower_error *error) {
    struct type_error inference_error = {};
    if (inference_infer(subject, scope, &l->types->shapes, out, &inference_error))
        return true;
    *error = (struct lower_error){inference_error.id, inference_error.message, inference_error.span};
    return false;
}

// match_view.rs:55-115
bool match_view_classify_subject(struct lower_lowerer *l, const struct expr *subject,
                                 const struct outcome_subject *outcome, const struct types_scope *scope,
                                 struct syntax_span span, struct match_subject *out,
                                 struct lower_error *error) {
    if (outcome && outcome->is_mutation) {
        struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, outcome->name);
        if (!found.some || found.value.first.kind != REF_MUTATION)
            return error_err(TEXT("lower-match-subject"),
                             format("outcome subject `{}` is not a mutation in scope", outcome->name), span,
                             error);
        const struct types_ty *ty = found.value.second;
        struct types_ty ok_ty = {.kind = TYPES_TY_UNKNOWN};
        if (ty->kind == TYPES_TY_OPTION)
            ok_ty = types_ty_clone(ty->option);
        *out = (struct match_subject){.kind = MATCH_SUBJECT_MUTATION,
                                      .mutation = {found.value.first.mutation, ok_ty}};
        return true;
    }
    if (outcome) {
        struct ref_types_ty_ref_pair_option found = types_scope_lookup(scope, outcome->name);
        if (!found.some || found.value.first.kind != REF_RESOURCE)
            return error_err(TEXT("lower-match-subject"),
                             format("outcome subject `{}` is not a resource in scope", outcome->name), span,
                             error);
        struct types_ty ok_ty = {};
        if (!match_view_infer(l, subject, scope, &ok_ty, error))
            return false;
        struct expr_option gate = {};
        if (outcome->gate)
            gate = (struct expr_option){true, expr_clone(outcome->gate)};
        *out = (struct match_subject){.kind = MATCH_SUBJECT_RESOURCE,
                                      .resource = {found.value.first.resource, ok_ty, gate}};
        return true;
    }
    struct types_ty subj_ty = {};
    if (!match_view_infer(l, subject, scope, &subj_ty, error))
        return false;
    if (subj_ty.kind == TYPES_TY_TAGGED_ENUM) {
        *out =
            (struct match_subject){.kind = MATCH_SUBJECT_TAGGED_ENUM, .tagged_enum = {subj_ty.tagged_enum}};
        return true;
    }
    if (subj_ty.kind == TYPES_TY_ENUM || subj_ty.kind == TYPES_TY_STRING) {
        *out = (struct match_subject){.kind = MATCH_SUBJECT_STRING_ENUM};
        return true;
    }
    return error_err(
        TEXT("lower-match-subject"),
        format("exhaustive `match` needs a declared `enum`, string `enum<...>`, `string`, or outcome, "
               "given `{}`",
               types_ty_text(&subj_ty)),
        expr_span(subject), error);
}

// match_view.rs:119-131
bool match_view_subject_loader(const struct expr *subject, struct u16_option local,
                               struct lower_lowerer *arg2, struct asm_ *arg3, const struct types_scope *arg4,
                               uint16_t *arg5, struct lower_error *error) {
    if (local.some) {
        asm__load_local(arg3, local.value);
        return true;
    }
    struct types_ty ty = {};
    return expr_compile(arg2, arg3, subject, arg4, arg5, &ty, error);
}

// An expression to emit in a scope, as a callback of `match_view_emit_and_then`.
struct expr_emit {
    struct lower_lowerer *l;
    const struct expr *e;
    const struct types_scope *scope;
    uint16_t *locals;
};

static bool match_view_emit_expr(void *context, struct asm_ *asm_, struct lower_error *error) {
    struct expr_emit *emit = context;
    struct types_ty ty = {};
    return expr_compile(emit->l, asm_, emit->e, emit->scope, emit->locals, &ty, error);
}

// A resource's `Ok` state after its pending check: not failed, and its gate holds.
struct resource_ok {
    uint32_t res_id;
    // Null when the resource has no gate.
    struct expr_emit *gate;
};

static bool match_view_resource_ok_rest(void *context, struct asm_ *asm_, struct lower_error *error) {
    struct resource_ok *ok = context;
    asm__failed_resource(asm_, ok->res_id);
    asm__simple(asm_, OPCODE_NOT);
    if (ok->gate)
        return match_view_emit_and_then(asm_, match_view_emit_expr, ok->gate, error);
    return true;
}

// A mutation's state read from its slot, which `Idle` negates.
struct mutation_slot {
    struct lower_lowerer *l;
    uint32_t mut_id;
    uint32_t slot_id;
    bool negate;
};

static bool match_view_mutation_slot_rest(void *context, struct asm_ *asm_, struct lower_error *) {
    struct mutation_slot *slot = context;
    match_view_emit_slot_is_some(asm_, slot->slot_id);
    if (slot->negate)
        asm__simple(asm_, OPCODE_NOT);
    return true;
}

static bool match_view_mutation_failed_rest(void *context, struct asm_ *asm_, struct lower_error *error) {
    struct mutation_slot *slot = context;
    lower_lowerer_mutation_read(slot->l, asm_, slot->mut_id, OPCODE_FAILED_MUTATION);
    asm__simple(asm_, OPCODE_NOT);
    return match_view_emit_and_then(asm_, match_view_mutation_slot_rest, slot, error);
}

// The condition of a resource's state.
static bool match_view_emit_resource_cond(struct lower_lowerer *l, struct asm_ *asm_,
                                          const struct match_subject *kind, struct slice variant,
                                          const struct types_scope *scope, uint16_t *locals,
                                          struct lower_error *error) {
    uint32_t res_id = l->resources.at[kind->resource.index];
    const struct expr_option *gate = &kind->resource.gate;
    struct expr_emit gate_emit = {l, &gate->value, scope, locals};
    if (slice_is(variant, "Pending")) {
        asm__pending_resource(asm_, res_id);
    } else if (slice_is(variant, "Failed")) {
        asm__failed_resource(asm_, res_id);
    } else if (slice_is(variant, "Idle")) {
        if (!gate->some) {
            asm__bool(asm_, false);
        } else {
            if (!match_view_emit_expr(&gate_emit, asm_, error))
                return false;
            asm__simple(asm_, OPCODE_NOT);
        }
    } else if (slice_is(variant, "Ok")) {
        struct resource_ok ok = {res_id, gate->some ? &gate_emit : nullptr};
        asm__pending_resource(asm_, res_id);
        asm__simple(asm_, OPCODE_NOT);
        return match_view_emit_and_then(asm_, match_view_resource_ok_rest, &ok, error);
    } else {
        asm__bool(asm_, false);
    }
    return true;
}

// The condition of a mutation's state: `Ok` and `Idle` read the slot after the pending and failed checks.
static bool match_view_emit_mutation_cond(struct lower_lowerer *l, struct asm_ *asm_,
                                          const struct match_subject *kind, struct slice variant,
                                          struct lower_error *error) {
    uint32_t mut_id = l->mutations.at[kind->mutation.index];
    struct mutation_slot slot = {l, mut_id, l->mutation_slots.at[kind->mutation.index], false};
    if (slice_is(variant, "Pending")) {
        lower_lowerer_mutation_read(l, asm_, mut_id, OPCODE_PENDING_MUTATION);
    } else if (slice_is(variant, "Failed")) {
        lower_lowerer_mutation_read(l, asm_, mut_id, OPCODE_FAILED_MUTATION);
    } else if (slice_is(variant, "Ok") || slice_is(variant, "Idle")) {
        slot.negate = slice_is(variant, "Idle");
        lower_lowerer_mutation_read(l, asm_, mut_id, OPCODE_PENDING_MUTATION);
        asm__simple(asm_, OPCODE_NOT);
        return match_view_emit_and_then(asm_, match_view_mutation_failed_rest, &slot, error);
    } else {
        asm__bool(asm_, false);
    }
    return true;
}

// The condition of a `Variant` pattern: the tag of a tagged enum, or the state of a resource or mutation.
static bool match_view_emit_variant_cond(struct lower_lowerer *l, struct asm_ *asm_,
                                         const struct match_subject *kind, struct slice variant,
                                         const struct types_scope *scope, uint16_t *locals,
                                         bool (*load_subject)(void *context, struct lower_lowerer *,
                                                              struct asm_ *, const struct types_scope *,
                                                              uint16_t *, struct lower_error *error),
                                         void *context, struct lower_error *error) {
    switch (kind->kind) {
    case MATCH_SUBJECT_TAGGED_ENUM:
        if (!load_subject(context, l, asm_, scope, locals, error))
            return false;
        asm__field(asm_, 0);
        asm__str(asm_, plan_builder_str(&l->b, variant));
        asm__simple(asm_, OPCODE_EQ);
        return true;
    case MATCH_SUBJECT_RESOURCE:
        return match_view_emit_resource_cond(l, asm_, kind, variant, scope, locals, error);
    case MATCH_SUBJECT_MUTATION:
        return match_view_emit_mutation_cond(l, asm_, kind, variant, error);
    case MATCH_SUBJECT_STRING_ENUM:
        asm__bool(asm_, false);
        return true;
    }
    UNREACHABLE("match subject kind");
}

// match_view.rs:135-271
bool match_view_emit_pattern_cond(struct lower_lowerer *l, struct asm_ *asm_,
                                  const struct match_subject *kind, const struct match_pattern *pattern,
                                  const struct types_scope *scope, uint16_t *locals,
                                  bool (*load_subject)(void *context, struct lower_lowerer *, struct asm_ *,
                                                       const struct types_scope *, uint16_t *,
                                                       struct lower_error *error),
                                  void *context, struct lower_error *error) {
    switch (pattern->kind) {
    case MATCH_PATTERN_WILDCARD:
        asm__bool(asm_, true);
        return true;
    case MATCH_PATTERN_STR_LITS: {
        const struct slice_list lits = pattern->str_lits;
        if (!lits.count) {
            asm__bool(asm_, false);
            return true;
        }
        // Joined cases nest like `a || b`. The web cannot print branches that cross.
        struct label done = asm__label(asm_);
        for (uint32_t i = 0; i < lits.count; i++) {
            if (!load_subject(context, l, asm_, scope, locals, error))
                return false;
            asm__str(asm_, plan_builder_str(&l->b, lits.at[i]));
            asm__simple(asm_, OPCODE_EQ);
            if (i + 1 < lits.count) {
                struct label next = asm__label(asm_);
                asm__jump_if_false(asm_, next);
                asm__bool(asm_, true);
                asm__jump(asm_, done);
                asm__place(asm_, next);
            }
        }
        asm__place(asm_, done);
        return true;
    }
    case MATCH_PATTERN_VARIANT:
        return match_view_emit_variant_cond(l, asm_, kind, pattern->variant.variant, scope, locals,
                                            load_subject, context, error);
    }
    UNREACHABLE("match pattern kind");
}

// match_view.rs:274-287
// Short-circuit `AND` assuming LHS bool is on top of the stack.
static bool match_view_emit_and_then(struct asm_ *asm_,
                                     bool (*rhs)(void *context, struct asm_ *, struct lower_error *error),
                                     void *context, struct lower_error *error) {
    struct label f = asm__label(asm_);
    struct label end = asm__label(asm_);
    asm__jump_if_false(asm_, f);
    if (!rhs(context, asm_, error))
        return false;
    asm__jump(asm_, end);
    asm__place(asm_, f);
    asm__bool(asm_, false);
    asm__place(asm_, end);
    return true;
}

// match_view.rs:290-302
void match_view_emit_slot_is_some(struct asm_ *asm_, uint32_t slot_id) {
    asm__load_slot(asm_, slot_id);
    struct label is_none = asm__label(asm_);
    struct label done = asm__label(asm_);
    asm__jump_if_none(asm_, is_none);
    asm__simple(asm_, OPCODE_POP);
    asm__bool(asm_, true);
    asm__jump(asm_, done);
    asm__place(asm_, is_none);
    asm__simple(asm_, OPCODE_POP);
    asm__bool(asm_, false);
    asm__place(asm_, done);
}

// match_view.rs:305-320
// Guarded `Opcode::Unwrap` of an `Option<ty>` on top of the stack with a zero fallback (`LLP
// 1223.001` D6).
static bool match_view_emit_guarded_unwrap(struct lower_lowerer *l, struct asm_ *asm_,
                                           const struct types_ty *inner_ty, struct lower_error *error) {
    struct label is_none = asm__label(asm_);
    struct label done = asm__label(asm_);
    asm__jump_if_none(asm_, is_none);
    asm__simple(asm_, OPCODE_UNWRAP);
    asm__jump(asm_, done);
    asm__place(asm_, is_none);
    asm__simple(asm_, OPCODE_POP);
    if (!tagged_enums_emit_zero(l, asm_, inner_ty, error))
        return false;
    asm__place(asm_, done);
    return true;
}

// match_view.rs:337-418
bool match_view_resolve_arm_bindings(struct lower_lowerer *l, const struct match_subject *kind,
                                     const struct match_pattern *pattern, struct syntax_span span,
                                     struct slice_types_ty_arm_binding_source_triple_list *out,
                                     struct lower_error *error) {
    *out = (struct slice_types_ty_arm_binding_source_triple_list){};
    if (pattern->kind != MATCH_PATTERN_VARIANT)
        return true;
    struct slice variant = pattern->variant.variant;
    struct slice_list bindings = pattern->variant.bindings;
    // The first payload name, when the arm binds one: `_` binds nothing.
    bool named = bindings.count && !slice_is(bindings.at[0], "_");
    switch (kind->kind) {
    case MATCH_SUBJECT_RESOURCE:
        if (named && slice_is(variant, "Ok"))
            PUSH(out, {bindings.at[0],
                       types_ty_clone(&kind->resource.ok_ty),
                       {.kind = ARM_BINDING_SOURCE_SUBJECT}});
        else if (named && slice_is(variant, "Failed"))
            PUSH(out,
                 {bindings.at[0],
                  {.kind = TYPES_TY_RECORD, .record = TEXT("Failure")},
                  {.kind = ARM_BINDING_SOURCE_RESOURCE_FAILURE, .resource_failure = kind->resource.index}});
        break;
    case MATCH_SUBJECT_MUTATION:
        if (named && slice_is(variant, "Ok"))
            PUSH(out, {bindings.at[0],
                       types_ty_clone(&kind->mutation.ok_ty),
                       {.kind = ARM_BINDING_SOURCE_MUTATION_OK, .mutation_ok = kind->mutation.index}});
        else if (named && slice_is(variant, "Failed"))
            PUSH(out,
                 {bindings.at[0],
                  {.kind = TYPES_TY_RECORD, .record = TEXT("Failure")},
                  {.kind = ARM_BINDING_SOURCE_MUTATION_FAILURE, .mutation_failure = kind->mutation.index}});
        break;
    case MATCH_SUBJECT_TAGGED_ENUM: {
        struct slice_slice_types_ty_pair_list_pair_list *variants =
            slice_slice_slice_types_ty_pair_list_pair_list_map_get(l->types->shapes.tagged_enums,
                                                                   kind->tagged_enum.name);
        if (!variants)
            return true;
        struct size_option offset_option =
            types_shapes_enum_variant_offset(&l->types->shapes, kind->tagged_enum.name, variant);
        size_t offset = offset_option.some ? offset_option.value : 1;
        struct slice_types_ty_pair_list fields = {};
        EACH (variant_fields, *variants) {
            if (slice_equal(variant_fields->first, variant)) {
                fields = variant_fields->second;
                break;
            }
        }
        for (uint32_t k = 0; k < bindings.count && k < fields.count; k++) {
            struct slice name = bindings.at[k];
            if (slice_is(name, "_"))
                continue;
            uint16_t field_idx = 0;
            if (!records_field_operand(offset + k, name, span, &field_idx, error))
                return false;
            PUSH(out, {name,
                       types_ty_clone(&fields.at[k].second),
                       {.kind = ARM_BINDING_SOURCE_ENUM_FIELD, .enum_field = field_idx}});
        }
        break;
    }
    case MATCH_SUBJECT_STRING_ENUM:
        break;
    }
    return true;
}

// match_view.rs:421-457
bool match_view_emit_arm_binding_value(struct lower_lowerer *l, struct asm_ *asm_,
                                       const struct arm_binding_source *source, const struct types_ty *ty,
                                       const struct types_scope *scope, uint16_t *locals,
                                       bool (*load_subject)(void *context, struct lower_lowerer *,
                                                            struct asm_ *, const struct types_scope *,
                                                            uint16_t *, struct lower_error *error),
                                       void *context, struct lower_error *error) {
    switch (source->kind) {
    case ARM_BINDING_SOURCE_SUBJECT:
        return load_subject(context, l, asm_, scope, locals, error);
    case ARM_BINDING_SOURCE_MUTATION_OK:
        asm__load_slot(asm_, l->mutation_slots.at[source->mutation_ok]);
        return match_view_emit_guarded_unwrap(l, asm_, ty, error);
    case ARM_BINDING_SOURCE_RESOURCE_FAILURE:
        asm__failure_resource(asm_, l->resources.at[source->resource_failure]);
        return match_view_emit_guarded_unwrap(l, asm_, ty, error);
    case ARM_BINDING_SOURCE_MUTATION_FAILURE:
        lower_lowerer_mutation_read(l, asm_, l->mutations.at[source->mutation_failure],
                                    OPCODE_FAILURE_MUTATION);
        return match_view_emit_guarded_unwrap(l, asm_, ty, error);
    case ARM_BINDING_SOURCE_ENUM_FIELD:
        if (!load_subject(context, l, asm_, scope, locals, error))
            return false;
        asm__field(asm_, source->enum_field);
        return true;
    }
    UNREACHABLE("arm binding source");
}

// match_view.rs:461-472
bool lower_lowerer_push_unsettled_derive(struct lower_lowerer *self, struct slice name,
                                         const struct types_ty *ty, struct plan_code body,
                                         struct u32_option owner, struct syntax_span span,
                                         struct u32_u32_pair *out, struct lower_error *error) {
    struct u32_u32_pair row = {};
    if (!lower_lowerer_push_view_derive(self, name, ty, body, span, &row, error))
        return false;
    plan_builder_set_derive_unsettled(&self->b, row.second, owner);
    *out = row;
    return true;
}
