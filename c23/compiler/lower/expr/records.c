// contract/lower/src/expr/records.rs
#include "../lower.h"

static bool records_emit_record_fields(struct lower_lowerer *l, struct asm_ *asm_, struct slice shape,
                                       struct expr_list args, struct u16_syntax_span_pair_option base,
                                       const struct types_scope *scope, uint16_t *locals,
                                       struct types_ty *out, struct lower_error *error);

// records.rs:13-30
bool records_record(struct lower_lowerer *l, struct asm_ *asm_, struct slice shape, struct expr_list args,
                    const struct types_scope *scope, uint16_t *locals, struct types_ty *out,
                    struct lower_error *error) {
    struct u16_syntax_span_pair_option base = {};
    const struct expr *base_expr = records_base(args);
    if (base_expr) {
        struct types_ty ignored;
        TRY(expr_compile(l, asm_, base_expr, scope, locals, &ignored, error));
        asm__bind_local(asm_);
        uint16_t local;
        TRY(error_next_local(locals, expr_span(base_expr), &local, error));
        base = (struct u16_syntax_span_pair_option){true, {local, expr_span(base_expr)}};
    }
    return records_emit_record_fields(l, asm_, shape, args, base, scope, locals, out, error);
}

// records.rs:33-61
bool records_compile_record_update(struct lower_lowerer *l, struct asm_ *asm_, const struct expr *base_expr,
                                   struct expr_list fields, struct syntax_span span,
                                   const struct types_scope *scope, uint16_t *locals, struct types_ty *out,
                                   struct lower_error *error) {
    struct types_ty base_ty;
    TRY(expr_compile(l, asm_, base_expr, scope, locals, &base_ty, error));
    if (base_ty.kind != TYPES_TY_RECORD)
        return error_err(TEXT("lower-record-base"),
                         format("`with {{ … }}` updates a record value, given `{}`", types_ty_text(&base_ty)),
                         span, error);
    asm__bind_local(asm_);
    uint16_t local;
    TRY(error_next_local(locals, expr_span(base_expr), &local, error));
    struct u16_syntax_span_pair_option base = {true, {local, expr_span(base_expr)}};
    return records_emit_record_fields(l, asm_, base_ty.record, fields, base, scope, locals, out, error);
}

// records.rs:69-121
static bool records_emit_record_fields(struct lower_lowerer *l, struct asm_ *asm_, struct slice shape,
                                       struct expr_list args, struct u16_syntax_span_pair_option base,
                                       const struct types_scope *scope, uint16_t *locals,
                                       struct types_ty *out, struct lower_error *error) {
    struct slice_types_ty_pair_list *found =
        slice_slice_types_ty_pair_list_map_get(l->types->shapes.map, shape);
    if (!found)
        UNREACHABLE("a record's shape is declared before its fields are read");
    struct slice_types_ty_pair_list fields = *found;
    // Resolve every supplied argument to its declared field slot once, then
    // emit values in declaration order (`LLP 1184`).
    struct expr_ref_list overrides = {};
    for (uint32_t i = 0; i < fields.count; i++)
        PUSH(&overrides, nullptr);
    EACH (arg, args) {
        if (arg->kind != EXPR_NAMED_ARG)
            continue;
        struct size_types_ty_ref_pair_option index =
            records_field(&l->types->shapes, shape, arg->named_arg.name);
        if (index.some && !overrides.at[index.value.first])
            overrides.at[index.value.first] = arg->named_arg.value;
    }
    for (uint32_t i = 0; i < fields.count; i++) {
        const struct slice_types_ty_pair *field = &fields.at[i];
        const struct expr *named = overrides.at[i];
        if (named) {
            struct types_ty have;
            TRY(expr_compile(l, asm_, named, scope, locals, &have, error));
            tagged_enums_coerce_id(asm_, &have, &field->second);
        } else if (base.some) {
            asm__load_local(asm_, base.value.first);
            uint16_t operand;
            TRY(records_field_operand(i, field->first, base.value.second, &operand, error));
            asm__field(asm_, operand);
        } else {
            return error_err(TEXT("lower-record-field"), format("`{}(…)` has no `{}`", shape, field->first),
                             args.count ? expr_span(&args.at[0]) : (struct syntax_span){}, error);
        }
    }
    struct types_ty ty = {.kind = TYPES_TY_RECORD, .record = shape};
    uint32_t id;
    TRY(lower_lowerer_ty_id(l, &ty, &id, error));
    asm__record(asm_, id);
    if (base.some) {
        *locals -= 1;
        asm__drop_local(asm_);
    }
    *out = ty;
    return true;
}

struct field_operand_context {
    size_t index;
    struct slice field;
};

static struct slice records_field_operand_what(void *context, uint64_t most) {
    struct field_operand_context *c = context;
    return format(
        "field `{}` is at index {} of its record, past {}, the last a field read addresses: move it "
        "and the fields after it into a nested shape",
        c->field, c->index, most);
}

// records.rs:258-262
bool records_field_operand(size_t index, struct slice field, struct syntax_span span, uint16_t *out,
                           struct lower_error *error) {
    struct field_operand_context context = {index, field};
    TRY(error_operand(index, span, records_field_operand_what, &context, error));
    *out = index;
    return true;
}
