// contract/lower/src/static_data.rs
#include "lower.h"

static bool lower_lowerer_ensure_static_data_derive(struct lower_lowerer *self, struct slice name,
                                                    struct syntax_span span, uint32_t *out,
                                                    struct lower_error *error);
static bool lower_lowerer_emit_constant_value(struct lower_lowerer *self, struct asm_ *asm_,
                                              const struct plan_value *value, const struct types_ty *ty,
                                              struct syntax_span span, struct lower_error *error);

enum constant_task_kind {
    CONSTANT_TASK_VALUE,
    CONSTANT_TASK_WRAP_SOME,
    CONSTANT_TASK_MAKE_LIST,
    CONSTANT_TASK_MAKE_RECORD,
};

// One step of emit_constant_value: a value to emit at a type, or the instruction that builds what
// the steps above it emitted. `count` is the list length, or the record's type id.
struct constant_task {
    enum constant_task_kind kind;
    const struct plan_value *value;
    const struct types_ty *ty;
    uint32_t count;
};
LIST(constant_task_stack, struct constant_task);

// The decoded value of the static data `name`, from its canonical bytes.
static bool static_data_decode(struct slice name, struct u8_list bytes, struct syntax_span span,
                               struct plan_value *out, struct lower_error *error) {
    struct plan_error decode_error = {};
    if (plan_value_from_bytes(bytes, out, &decode_error))
        return true;
    return error_err(
        TEXT("lower-data-value"),
        format("failed to decode validated static data `{}`: {}", name, plan_error_text(&decode_error)), span,
        error);
}

// static_data.rs:22-45
bool lower_lowerer_emit_static_data_ref(struct lower_lowerer *self, struct asm_ *asm_, struct slice name,
                                        struct syntax_span span, struct types_ty *out,
                                        struct lower_error *error) {
    name = vnext_data_name(name);
    const struct types_ty_u8_list_pair *binding =
        slice_types_ty_u8_list_pair_map_get(self->types->shapes.static_data, name);
    if (!binding)
        return error_err(TEXT("lower-unknown-name"), format("unknown name `{}`", name), span, error);
    if (self->in_early_root_slot_init) {
        struct plan_value val = {};
        TRY(static_data_decode(name, binding->second, span, &val, error));
        TRY(lower_lowerer_emit_constant_value(self, asm_, &val, &binding->first, span, error));
    } else {
        uint32_t derive_id = 0;
        TRY(lower_lowerer_ensure_static_data_derive(self, name, span, &derive_id, error));
        asm__load_derive(asm_, derive_id);
    }
    *out = types_ty_clone(&binding->first);
    return true;
}

// static_data.rs:48-74
// Lazily materialize the single shared root constant derive `@data_<name>` for `name`.
static bool lower_lowerer_ensure_static_data_derive(struct lower_lowerer *self, struct slice name,
                                                    struct syntax_span span, uint32_t *out,
                                                    struct lower_error *error) {
    const uint32_t *found = slice_u32_map_get(self->static_data_derives, name);
    if (found) {
        *out = *found;
        return true;
    }
    const struct types_ty_u8_list_pair *binding =
        slice_types_ty_u8_list_pair_map_get(self->types->shapes.static_data, name);
    if (!binding)
        return error_err(TEXT("lower-unknown-name"), format("unknown name `{}`", name), span, error);
    struct plan_value val = {};
    TRY(static_data_decode(name, binding->second, span, &val, error));
    uint32_t ty_id = 0;
    TRY(lower_lowerer_ty_id(self, &binding->first, &ty_id, error));
    struct asm_ body = asm__new();
    TRY(lower_lowerer_emit_constant_value(self, &body, &val, &binding->first, span, error));
    struct plan_code code = plan_builder_code(&self->b, body);
    struct slice derive_name = format("@data_{}", name);
    uint32_t id = plan_builder_derive(&self->b, derive_name, ty_id, code);
    lower_lowerer_derive_site(self, derive_name, span, 0);
    slice_u32_map_put(&self->static_data_derives, name, id);
    *out = id;
    return true;
}

// Emit the value `v` of type `t`, or push the steps that emit it: the parts first, then the
// instruction that builds the whole.
static bool constant_value_step(struct lower_lowerer *self, struct asm_ *asm_,
                                struct constant_task_stack *stack, const struct plan_value *v,
                                const struct types_ty *t, struct syntax_span span,
                                struct lower_error *error) {
    if (v->kind == PLAN_VALUE_NUMBER) {
        asm__number(asm_, v->number);
    } else if (v->kind == PLAN_VALUE_BOOL) {
        asm__bool(asm_, v->bool_);
    } else if (v->kind == PLAN_VALUE_UNIT) {
        asm__simple(asm_, OPCODE_UNIT);
    } else if (plan_value_is_str(v)) {
        struct slice_option text = plan_value_as_str(v);
        asm__str(asm_, plan_builder_str(&self->b, text.some ? text.value : (struct slice){}));
    } else if (v->kind == PLAN_VALUE_OPTION && !v->option) {
        asm__simple(asm_, OPCODE_NONE);
    } else if (v->kind == PLAN_VALUE_OPTION && t->kind == TYPES_TY_OPTION) {
        PUSH(stack, {.kind = CONSTANT_TASK_WRAP_SOME});
        PUSH(stack, {.kind = CONSTANT_TASK_VALUE, .value = v->option, .ty = t->option});
    } else if (v->kind == PLAN_VALUE_LIST && (t->kind == TYPES_TY_LIST || t->kind == TYPES_TY_BOUNDED_LIST)) {
        const struct types_ty *item = t->kind == TYPES_TY_LIST ? t->list : t->bounded_list.item;
        PUSH(stack, {.kind = CONSTANT_TASK_MAKE_LIST, .count = v->list.count});
        for (uint32_t i = v->list.count; i-- > 0;)
            PUSH(stack, {.kind = CONSTANT_TASK_VALUE, .value = &v->list.at[i], .ty = item});
    } else if (v->kind == PLAN_VALUE_RECORD
               && (t->kind == TYPES_TY_RECORD || t->kind == TYPES_TY_TAGGED_ENUM)) {
        uint32_t ty_id = 0;
        TRY(lower_lowerer_ty_id(self, t, &ty_id, error));
        bool is_record = t->kind == TYPES_TY_RECORD;
        struct slice shape = is_record ? t->record : t->tagged_enum;
        struct slice_types_ty_pair_list fields = {};
        if (is_record) {
            const struct slice_types_ty_pair_list *found =
                slice_slice_types_ty_pair_list_map_get(self->types->shapes.map, shape);
            if (found)
                fields = *found;
        } else {
            struct slice_types_ty_pair_list_option layout =
                types_shapes_enum_record_fields(&self->types->shapes, shape);
            if (layout.some)
                fields = layout.value;
        }
        if (fields.count != v->record.count)
            return error_err(TEXT("lower-data-shape"),
                             is_record
                                 ? format("static data record field count mismatch for `{}`", shape)
                                 : format("static data tagged enum field count mismatch for `{}`", shape),
                             span, error);
        PUSH(stack, {.kind = CONSTANT_TASK_MAKE_RECORD, .count = ty_id});
        for (uint32_t i = fields.count; i-- > 0;)
            PUSH(stack, {.kind = CONSTANT_TASK_VALUE, .value = &v->record.at[i], .ty = &fields.at[i].second});
    } else {
        return error_err(TEXT("lower-data-value"),
                         format("cannot emit static data value of type `{}`", types_ty_text(t)), span, error);
    }
    return true;
}

// static_data.rs:78-192
// Emit `exact_plan::Value` directly as Plan VM bytecode using an explicit stack (bypassing
// `MAX_FN_STEPS` and native call-stack depth limits).
static bool lower_lowerer_emit_constant_value(struct lower_lowerer *self, struct asm_ *asm_,
                                              const struct plan_value *value, const struct types_ty *ty,
                                              struct syntax_span span, struct lower_error *error) {
    struct constant_task_stack stack = {};
    PUSH(&stack, {.kind = CONSTANT_TASK_VALUE, .value = value, .ty = ty});
    while (stack.count) {
        struct constant_task task = *POP(&stack);
        switch (task.kind) {
        case CONSTANT_TASK_VALUE:
            TRY(constant_value_step(self, asm_, &stack, task.value, task.ty, span, error));
            break;
        case CONSTANT_TASK_WRAP_SOME:
            asm__simple(asm_, OPCODE_SOME);
            break;
        case CONSTANT_TASK_MAKE_LIST:
            asm__list(asm_, task.count);
            break;
        case CONSTANT_TASK_MAKE_RECORD:
            asm__record(asm_, task.count);
            break;
        }
    }
    return true;
}
