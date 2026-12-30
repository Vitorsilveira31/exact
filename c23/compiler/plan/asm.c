// plan/src/asm.rs
#include "plan.h"

static struct asm_ *asm__jump_like(struct asm_ *self, enum opcode op, struct label label);

// The text of `{op:?}`.
static struct slice asm__opcode_text(enum opcode op) {
    struct builder b = {};
    opcode_debug(&b, op);
    return built(&b);
}

// The text of `{operand:?}`.
static struct slice asm__operand_text(const struct generated_operand *operand) {
    struct builder b = {};
    switch (operand->kind) {
    case GENERATED_OPERAND_U8:
        put(&b, TEXT("U8"));
        break;
    case GENERATED_OPERAND_U16:
        put(&b, TEXT("U16"));
        break;
    case GENERATED_OPERAND_U32:
        put(&b, TEXT("U32"));
        break;
    case GENERATED_OPERAND_F64:
        put(&b, TEXT("F64"));
        break;
    case GENERATED_OPERAND_STR:
        put(&b, TEXT("Str"));
        break;
    case GENERATED_OPERAND_ENUM:
        put(&b, TEXT("Enum("));
        put_text_debug(&b, operand->enum_);
        put(&b, TEXT(")"));
        break;
    case GENERATED_OPERAND_IDX:
        put(&b, TEXT("Idx("));
        put_text_debug(&b, operand->idx);
        put(&b, TEXT(")"));
        break;
    }
    return built(&b);
}

// The text of `{arg:?}`.
static struct slice asm__arg_text(const struct asm_arg *arg) {
    struct builder b = {};
    switch (arg->kind) {
    case ASM_ARG_U8:
        put_format(&b, "U8({})", arg->u8);
        break;
    case ASM_ARG_U16:
        put_format(&b, "U16({})", arg->u16);
        break;
    case ASM_ARG_U32:
        put_format(&b, "U32({})", arg->u32);
        break;
    case ASM_ARG_F64:
        put(&b, TEXT("F64("));
        put_f64_debug(&b, arg->f64);
        put(&b, TEXT(")"));
        break;
    case ASM_ARG_STR:
        put_format(&b, "Str(StrId({}))", arg->str.value);
        break;
    case ASM_ARG_ENUM:
        put_format(&b, "Enum({})", arg->enum_);
        break;
    case ASM_ARG_IDX:
        put_format(&b, "Idx({})", arg->idx);
        break;
    }
    return built(&b);
}

// Writes `arg` as the operand `operand` of its opcode; false when the two do not match.
static bool asm__write_arg(struct bytes_writer *w, const struct generated_operand *operand,
                           const struct asm_arg *arg) {
    switch (operand->kind) {
    case GENERATED_OPERAND_U8:
        if (arg->kind != ASM_ARG_U8)
            return false;
        bytes_writer_u8(w, arg->u8);
        return true;
    case GENERATED_OPERAND_U16:
        if (arg->kind != ASM_ARG_U16)
            return false;
        bytes_writer_u16(w, arg->u16);
        return true;
    case GENERATED_OPERAND_U32:
        if (arg->kind != ASM_ARG_U32)
            return false;
        bytes_writer_u32(w, arg->u32);
        return true;
    case GENERATED_OPERAND_F64:
        if (arg->kind != ASM_ARG_F64)
            return false;
        bytes_writer_f64(w, arg->f64);
        return true;
    case GENERATED_OPERAND_STR:
        if (arg->kind != ASM_ARG_STR)
            return false;
        bytes_writer_u32(w, arg->str.value);
        return true;
    case GENERATED_OPERAND_ENUM:
        if (arg->kind != ASM_ARG_ENUM)
            return false;
        bytes_writer_u8(w, arg->enum_);
        return true;
    case GENERATED_OPERAND_IDX:
        if (arg->kind != ASM_ARG_IDX)
            return false;
        bytes_writer_u32(w, arg->idx);
        return true;
    }
    return false;
}

// asm.rs:93-95
struct asm_ asm__new(void) {
    return (struct asm_){};
}

// asm.rs:99-101
uint32_t asm__position(const struct asm_ *self) {
    return (uint32_t)bytes_writer_len(&self->w);
}

// asm.rs:104-107
struct asm_ *asm__emit(struct asm_ *self, enum opcode op, struct u8_list tail) {
    bytes_writer_push_op(&self->w, (uint8_t)op, tail);
    return self;
}

// Emits `op` with a little-endian u16 operand.
static struct asm_ *asm__u16_op(struct asm_ *self, enum opcode op, uint16_t v) {
    asm__emit(self, op, (struct u8_list){});
    bytes_writer_u16(&self->w, v);
    return self;
}

// Emits `op` with a little-endian u32 operand.
static struct asm_ *asm__u32_op(struct asm_ *self, enum opcode op, uint32_t v) {
    asm__emit(self, op, (struct u8_list){});
    bytes_writer_u32(&self->w, v);
    return self;
}

// asm.rs:110-132
struct asm_ *asm__op(struct asm_ *self, enum opcode op, struct asm_arg_list args) {
    struct generated_operand_list layout = opcode_operands(op);
    if (layout.count != args.count)
        panic(format("assertion `left == right` failed: {} takes {} operands\n  left: {}\n right: {}",
                     asm__opcode_text(op), layout.count, layout.count, args.count));
    asm__emit(self, op, (struct u8_list){});
    for (uint32_t i = 0; i < layout.count; i++)
        if (!asm__write_arg(&self->w, &layout.at[i], &args.at[i]))
            panic(format("{}: operand {} given {}", asm__opcode_text(op), asm__operand_text(&layout.at[i]),
                         asm__arg_text(&args.at[i])));
    return self;
}

// asm.rs:136-138
struct asm_ *asm__number(struct asm_ *self, double n) {
    asm__emit(self, OPCODE_NUMBER, (struct u8_list){});
    bytes_writer_f64(&self->w, n);
    return self;
}

// asm.rs:142-144
struct asm_ *asm__bool(struct asm_ *self, bool b) {
    asm__emit(self, OPCODE_BOOL, (struct u8_list){});
    bytes_writer_u8(&self->w, b);
    return self;
}

// asm.rs:148-150
struct asm_ *asm__call(struct asm_ *self, enum stdlib f) {
    asm__emit(self, OPCODE_CALL, (struct u8_list){});
    bytes_writer_u8(&self->w, (uint8_t)f);
    return self;
}

// asm.rs:152-186
struct asm_ *asm__call_fn(struct asm_ *self, uint32_t v) {
    return asm__u32_op(self, OPCODE_CALL_FN, v);
}

// asm.rs:152-186
struct asm_ *asm__current_resource(struct asm_ *self, uint32_t v) {
    return asm__u32_op(self, OPCODE_CURRENT_RESOURCE, v);
}

// asm.rs:152-186
struct asm_ *asm__failed_mutation(struct asm_ *self, uint32_t v) {
    return asm__u32_op(self, OPCODE_FAILED_MUTATION, v);
}

// asm.rs:152-186
struct asm_ *asm__failed_resource(struct asm_ *self, uint32_t v) {
    return asm__u32_op(self, OPCODE_FAILED_RESOURCE, v);
}

// asm.rs:152-186
struct asm_ *asm__failure_mutation(struct asm_ *self, uint32_t v) {
    return asm__u32_op(self, OPCODE_FAILURE_MUTATION, v);
}

// asm.rs:152-186
struct asm_ *asm__failure_resource(struct asm_ *self, uint32_t v) {
    return asm__u32_op(self, OPCODE_FAILURE_RESOURCE, v);
}

// asm.rs:152-186
struct asm_ *asm__load_derive(struct asm_ *self, uint32_t v) {
    return asm__u32_op(self, OPCODE_LOAD_DERIVE, v);
}

// asm.rs:152-186
struct asm_ *asm__load_resource(struct asm_ *self, uint32_t v) {
    return asm__u32_op(self, OPCODE_LOAD_RESOURCE, v);
}

// asm.rs:152-186
struct asm_ *asm__load_slot(struct asm_ *self, uint32_t v) {
    return asm__u32_op(self, OPCODE_LOAD_SLOT, v);
}

// asm.rs:152-186
struct asm_ *asm__pending_mutation(struct asm_ *self, uint32_t v) {
    return asm__u32_op(self, OPCODE_PENDING_MUTATION, v);
}

// asm.rs:152-186
struct asm_ *asm__pending_resource(struct asm_ *self, uint32_t v) {
    return asm__u32_op(self, OPCODE_PENDING_RESOURCE, v);
}

// asm.rs:152-186
struct asm_ *asm__record(struct asm_ *self, uint32_t v) {
    return asm__u32_op(self, OPCODE_RECORD, v);
}

// asm.rs:152-186
struct asm_ *asm__refresh(struct asm_ *self, uint32_t v) {
    return asm__u32_op(self, OPCODE_REFRESH, v);
}

// asm.rs:152-186
struct asm_ *asm__store_slot(struct asm_ *self, uint32_t v) {
    return asm__u32_op(self, OPCODE_STORE_SLOT, v);
}

// asm.rs:152-186
struct asm_ *asm__str(struct asm_ *self, struct str_id v) {
    return asm__u32_op(self, OPCODE_STR, v.value);
}

// asm.rs:188-206
struct asm_ *asm__field(struct asm_ *self, uint16_t v) {
    return asm__u16_op(self, OPCODE_FIELD, v);
}

// asm.rs:188-206
struct asm_ *asm__list(struct asm_ *self, uint32_t v) {
    return asm__u32_op(self, OPCODE_LIST, v);
}

// asm.rs:188-206
struct asm_ *asm__load_bound(struct asm_ *self, uint16_t v) {
    return asm__u16_op(self, OPCODE_LOAD_BOUND, v);
}

// asm.rs:188-206
struct asm_ *asm__load_index(struct asm_ *self, uint16_t v) {
    return asm__u16_op(self, OPCODE_LOAD_INDEX, v);
}

// asm.rs:188-206
struct asm_ *asm__load_item(struct asm_ *self, uint16_t v) {
    return asm__u16_op(self, OPCODE_LOAD_ITEM, v);
}

// asm.rs:188-206
struct asm_ *asm__load_local(struct asm_ *self, uint16_t v) {
    return asm__u16_op(self, OPCODE_LOAD_LOCAL, v);
}

// asm.rs:188-206
struct asm_ *asm__load_param(struct asm_ *self, uint16_t v) {
    return asm__u16_op(self, OPCODE_LOAD_PARAM, v);
}

// asm.rs:188-206
struct asm_ *asm__native_props(struct asm_ *self, uint32_t v) {
    return asm__u32_op(self, OPCODE_NATIVE_PROPS, v);
}

// asm.rs:209-213
struct asm_ *asm__command(struct asm_ *self, struct str_id name, uint16_t n) {
    asm__u32_op(self, OPCODE_COMMAND, name.value);
    bytes_writer_u16(&self->w, n);
    return self;
}

// asm.rs:216-220
struct asm_ *asm__call_action_prop(struct asm_ *self, uint32_t prop, uint16_t n) {
    asm__u32_op(self, OPCODE_CALL_ACTION_PROP, prop);
    bytes_writer_u16(&self->w, n);
    return self;
}

// asm.rs:223-228
struct asm_ *asm__send(struct asm_ *self, uint32_t m, struct str_id source, uint16_t n) {
    asm__u32_op(self, OPCODE_SEND, m);
    bytes_writer_u32(&self->w, source.value);
    bytes_writer_u16(&self->w, n);
    return self;
}

// asm.rs:231-233
struct asm_ *asm__bind_local(struct asm_ *self) {
    return asm__emit(self, OPCODE_BIND_LOCAL, (struct u8_list){});
}

// asm.rs:236-238
struct asm_ *asm__drop_local(struct asm_ *self) {
    return asm__emit(self, OPCODE_DROP_LOCAL, (struct u8_list){});
}

// asm.rs:242-244
struct label asm__label(struct asm_ *self) {
    PUSH(&self->labels, {});
    return (struct label){self->labels.count - 1};
}

// asm.rs:248-251
struct asm_ *asm__place(struct asm_ *self, struct label label) {
    self->labels.at[label.value] = (struct u32_option){true, asm__position(self)};
    return self;
}

// asm.rs:254-259
static struct asm_ *asm__jump_like(struct asm_ *self, enum opcode op, struct label label) {
    size_t patch_at = bytes_writer_len(&self->w) + 1;
    asm__emit(self, op, (struct u8_list){});
    bytes_writer_u32(&self->w, 0);
    PUSH(&self->patches, {patch_at, label.value});
    return self;
}

// asm.rs:262-264
struct asm_ *asm__jump(struct asm_ *self, struct label label) {
    return asm__jump_like(self, OPCODE_JUMP, label);
}

// asm.rs:268-270
struct asm_ *asm__jump_if_false(struct asm_ *self, struct label label) {
    return asm__jump_like(self, OPCODE_JUMP_IF_FALSE, label);
}

// asm.rs:273-275
struct asm_ *asm__jump_if_none(struct asm_ *self, struct label label) {
    return asm__jump_like(self, OPCODE_JUMP_IF_NONE, label);
}

// asm.rs:279-285
struct asm_ *asm__each_item(struct asm_ *self, enum opcode op, struct label end) {
    if (op != OPCODE_MAP && op != OPCODE_FILTER)
        panic(format("{} has no body", asm__opcode_text(op)));
    return asm__jump_like(self, op, end);
}

// asm.rs:289-293
struct asm_ *asm__simple(struct asm_ *self, enum opcode op) {
    struct generated_operand_list layout = opcode_operands(op);
    if (layout.count)
        panic(format("{} takes {} operands", asm__opcode_text(op), layout.count));
    return asm__emit(self, op, (struct u8_list){});
}

// asm.rs:297-308
struct u8_list asm__finish(struct asm_ self) {
    bytes_writer_u8(&self.w, OPCODE_RETURN);
    struct u8_list bytes = bytes_writer_into_vec(self.w);
    EACH (patch, self.patches) {
        struct u32_option target = self.labels.at[patch->second];
        if (!target.some)
            UNREACHABLE("every jumped-to label is placed");
        for (uint32_t i = 0; i < 4; i++)
            bytes.at[patch->first + i] = (uint8_t)(target.value >> (8 * i));
    }
    return bytes;
}
