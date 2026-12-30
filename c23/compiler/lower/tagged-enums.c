// contract/lower/src/tagged_enums.rs
#include "lower.h"

// The fields of a declared payload `enum`, in its flattened record layout; empty when it is unknown.
static struct slice_types_ty_pair_list enum_fields(const struct types_shapes *shapes, struct slice name) {
    struct slice_types_ty_pair_list_option fields = types_shapes_enum_record_fields(shapes, name);
    return fields.some ? fields.value : (struct slice_types_ty_pair_list){};
}

// The fields of a shape, in order; empty when it is unknown.
static struct slice_types_ty_pair_list shape_fields(const struct types_shapes *shapes, struct slice name) {
    const struct slice_types_ty_pair_list *fields = slice_slice_types_ty_pair_list_map_get(shapes->map, name);
    return fields ? *fields : (struct slice_types_ty_pair_list){};
}

// The subject of a `match` and the locals it holds, for the arm code that loads it.
struct tagged_enums_subject {
    const struct expr *subject;
    struct u16_option local;
};

// tagged_enums.rs:19-25
void tagged_enums_coerce_id(struct asm_ *asm_, const struct types_ty *have, const struct types_ty *want) {
    if (have->kind == TYPES_TY_ID && have->id.carrier == ID_CARRIER_NUMBER && want->kind == TYPES_TY_ID
        && want->id.carrier == ID_CARRIER_STRING && slice_equal(have->id.entity, want->id.entity))
        asm__call(asm_, STDLIB_TO_STRING);
}

// tagged_enums.rs:29-45
bool tagged_enums_compile_format_id(struct lower_lowerer *l, struct asm_ *asm_, struct expr_list args,
                                    struct syntax_span span, const struct types_scope *scope,
                                    uint16_t *locals, struct types_ty *out, struct lower_error *error) {
    if (args.count != 1)
        return error_err(TEXT("lower-format-id"), TEXT("`formatId` takes one `Id<T>`"), span, error);
    struct types_ty have = {};
    if (!expr_compile(l, asm_, &args.at[0], scope, locals, &have, error))
        return false;
    if (have.kind == TYPES_TY_ID && have.id.carrier == ID_CARRIER_NUMBER)
        asm__call(asm_, STDLIB_TO_STRING);
    *out = (struct types_ty){TYPES_TY_STRING};
    return true;
}

// tagged_enums.rs:48-61
bool tagged_enums_enum_ty_id(struct lower_lowerer *l, struct slice name, uint32_t *out,
                             struct lower_error *error) {
    const uint32_t *known = slice_u32_map_get(l->ty_ids, name);
    if (known) {
        *out = *known;
        return true;
    }
    struct slice_types_ty_pair_list fields = enum_fields(&l->types->shapes, name);
    struct slice_u32_pair_list resolved = {};
    EACH (field, fields) {
        uint32_t ty = 0;
        if (!lower_lowerer_ty_id(l, &field->second, &ty, error))
            return false;
        PUSH(&resolved, ((struct slice_u32_pair){field->first, ty}));
    }
    uint32_t id = plan_builder_record(&l->b, name, resolved);
    slice_u32_map_put(&l->ty_ids, name, id);
    *out = id;
    return true;
}

// tagged_enums.rs:64-111
bool tagged_enums_emit_zero(struct lower_lowerer *l, struct asm_ *asm_, const struct types_ty *ty,
                            struct lower_error *error) {
    switch (ty->kind) {
    case TYPES_TY_NUMBER:
        asm__number(asm_, 0.0);
        break;
    case TYPES_TY_ID:
        if (ty->id.carrier == ID_CARRIER_NUMBER)
            asm__number(asm_, 0.0);
        else
            asm__str(asm_, plan_builder_str(&l->b, TEXT("")));
        break;
    case TYPES_TY_STRING:
        asm__str(asm_, plan_builder_str(&l->b, TEXT("")));
        break;
    case TYPES_TY_ENUM: {
        struct slice first = ty->enum_.count ? ty->enum_.at[0] : TEXT("");
        asm__str(asm_, plan_builder_str(&l->b, first));
        break;
    }
    case TYPES_TY_BOOL:
        asm__bool(asm_, false);
        break;
    case TYPES_TY_UNIT:
        asm__simple(asm_, OPCODE_UNIT);
        break;
    case TYPES_TY_OPTION:
        asm__simple(asm_, OPCODE_NONE);
        break;
    case TYPES_TY_LIST:
    case TYPES_TY_BOUNDED_LIST:
        asm__list(asm_, 0);
        break;
    case TYPES_TY_RECORD: {
        struct slice_types_ty_pair_list fields = shape_fields(&l->types->shapes, ty->record);
        EACH (field, fields)
            if (!tagged_enums_emit_zero(l, asm_, &field->second, error))
                return false;
        uint32_t id = 0;
        if (!lower_lowerer_ty_id(l, ty, &id, error))
            return false;
        asm__record(asm_, id);
        break;
    }
    case TYPES_TY_TAGGED_ENUM: {
        struct slice_types_ty_pair_list fields = enum_fields(&l->types->shapes, ty->tagged_enum);
        EACH (field, fields)
            if (!tagged_enums_emit_zero(l, asm_, &field->second, error))
                return false;
        uint32_t id = 0;
        if (!tagged_enums_enum_ty_id(l, ty->tagged_enum, &id, error))
            return false;
        asm__record(asm_, id);
        break;
    }
    case TYPES_TY_ACTION:
    case TYPES_TY_UNKNOWN:
        asm__simple(asm_, OPCODE_UNIT);
        break;
    }
    return true;
}

// tagged_enums.rs:114-147
bool tagged_enums_compile_variant(struct lower_lowerer *l, struct asm_ *asm_, struct slice enum_name,
                                  struct slice variant, struct expr_list args, struct syntax_span span,
                                  struct local_scope arg6, struct types_ty *out, struct lower_error *error) {
    const struct slice_slice_types_ty_pair_list_pair_list *known =
        slice_slice_slice_types_ty_pair_list_pair_list_map_get(l->types->shapes.tagged_enums, enum_name);
    if (!known)
        return error_err(TEXT("lower-unknown-enum"), format("unknown enum `{}`", enum_name), span, error);
    struct slice_slice_types_ty_pair_list_pair_list variants = *known;
    struct str_id tag = plan_builder_str(&l->b, variant);
    asm__str(asm_, tag);
    EACH (candidate, variants) {
        if (slice_equal(candidate->first, variant)) {
            for (uint32_t i = 0; i < args.count && i < candidate->second.count; i++) {
                struct types_ty have = {};
                if (!expr_compile(l, asm_, &args.at[i], arg6.scope, arg6.locals, &have, error))
                    return false;
                tagged_enums_coerce_id(asm_, &have, &candidate->second.at[i].second);
            }
        } else {
            EACH (field, candidate->second)
                if (!tagged_enums_emit_zero(l, asm_, &field->second, error))
                    return false;
        }
    }
    uint32_t ty_id = 0;
    if (!tagged_enums_enum_ty_id(l, enum_name, &ty_id, error))
        return false;
    asm__record(asm_, ty_id);
    *out = (struct types_ty){TYPES_TY_TAGGED_ENUM, .tagged_enum = enum_name};
    return true;
}

// Loads the subject of a `match` for the arm code, through the context of `tagged_enums_compile_match`.
static bool tagged_enums_load_subject(void *context, struct lower_lowerer *l, struct asm_ *asm_,
                                      const struct types_scope *scope, uint16_t *locals,
                                      struct lower_error *error) {
    const struct tagged_enums_subject *subject = context;
    return match_view_subject_loader(subject->subject, subject->local, l, asm_, scope, locals, error);
}

// tagged_enums.rs:152-233
bool tagged_enums_compile_match(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *e,
                                const struct expr *subject, const struct outcome_subject *outcome,
                                struct enum_match_arm_list arms, struct syntax_span span,
                                struct local_scope arg7, struct types_ty *out, struct lower_error *error) {
    struct match_subject kind = {};
    if (!match_view_classify_subject(l, subject, outcome, arg7.scope, span, &kind, error))
        return false;
    struct types_ty probed = {};
    struct slice_syntax_span_pair probe_error = {};
    bool has_want = types_scope_probe(arg7.scope, e, &l->types->shapes, &probed, &probe_error);
    struct types_ty_option want_ty = {has_want, probed};

    struct u16_option subj_local = {};
    if (!outcome) {
        struct types_ty subject_ty = {};
        if (!expr_compile(l, asm_, subject, arg7.scope, arg7.locals, &subject_ty, error))
            return false;
        asm__bind_local(asm_);
        uint16_t slot = 0;
        if (!error_next_local(arg7.locals, expr_span(subject), &slot, error))
            return false;
        subj_local = (struct u16_option){true, slot};
    }
    struct tagged_enums_subject loader = {subject, subj_local};

    struct label end = asm__label(asm_);
    struct types_ty out_ty = {TYPES_TY_UNKNOWN};
    for (uint32_t idx = 0; idx < arms.count; idx++) {
        const struct enum_match_arm *arm = &arms.at[idx];
        bool is_last = idx + 1 == arms.count;
        struct label next = asm__label(asm_);
        if (!is_last) {
            if (!match_view_emit_pattern_cond(l, asm_, &kind, &arm->pattern, arg7.scope, arg7.locals,
                                              tagged_enums_load_subject, &loader, error))
                return false;
            asm__jump_if_false(asm_, next);
        }
        struct slice_types_ty_arm_binding_source_triple_list bindings = {};
        if (!match_view_resolve_arm_bindings(l, &kind, &arm->pattern, arm->span, &bindings, error))
            return false;
        struct types_scope inner = types_scope_clone(arg7.scope);
        uint16_t bound_count = 0;
        struct slice_ref_types_ty_triple_list bound_entries = {};
        EACH (binding, bindings) {
            if (!match_view_emit_arm_binding_value(l, asm_, &binding->third, &binding->second, arg7.scope,
                                                   arg7.locals, tagged_enums_load_subject, &loader, error))
                return false;
            asm__bind_local(asm_);
            uint16_t slot = 0;
            if (!error_next_local(arg7.locals, arm->span, &slot, error))
                return false;
            bound_count++;
            PUSH(&bound_entries,
                 ((struct slice_ref_types_ty_triple){binding->first, (struct ref){REF_LOCAL, .local = slot},
                                                     binding->second}));
        }
        if (bound_entries.count)
            types_scope_push(&inner, bound_entries);
        struct types_ty arm_ty = {};
        if (!expr_compile(l, asm_, &arm->body, &inner, arg7.locals, &arm_ty, error))
            return false;
        if (want_ty.some)
            tagged_enums_coerce_id(asm_, &arm_ty, &want_ty.value);
        struct types_ty_option unified = types_ty_unify(&out_ty, &arm_ty);
        out_ty = unified.some ? unified.value : arm_ty;
        for (uint16_t i = 0; i < bound_count; i++) {
            *arg7.locals -= 1;
            asm__drop_local(asm_);
        }
        if (!is_last) {
            asm__jump(asm_, end);
            asm__place(asm_, next);
        }
    }
    asm__place(asm_, end);
    if (subj_local.some) {
        *arg7.locals -= 1;
        asm__drop_local(asm_);
    }
    *out = want_ty.some ? want_ty.value : out_ty;
    return true;
}
