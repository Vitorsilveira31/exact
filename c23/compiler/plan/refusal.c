// plan/src/refusal.rs
#include "plan.h"

// refusal.rs:188-195
struct plan_error code_error_at(struct code_error self, struct slice table, uint32_t row,
                                struct slice field) {
    return (struct plan_error){.kind = PLAN_ERROR_BAD_CODE, .bad_code = {table, row, field, self}};
}

// The derived Debug of a CodeError.
static void code_error_put_debug(struct builder *b, const struct code_error *self) {
    switch (self->kind) {
    case CODE_ERROR_EMPTY:
        put(b, TEXT("Empty"));
        break;
    case CODE_ERROR_TRUNCATED:
        put_format(b, "Truncated {{ pc: {} }}", self->truncated.pc);
        break;
    case CODE_ERROR_UNKNOWN_OPCODE:
        put_format(b, "UnknownOpcode {{ pc: {}, byte: {} }}", self->unknown_opcode.pc,
                   self->unknown_opcode.byte);
        break;
    case CODE_ERROR_NON_FINITE:
        put_format(b, "NonFinite {{ pc: {} }}", self->non_finite.pc);
        break;
    case CODE_ERROR_BAD_INDEX:
        put_format(b, "BadIndex {{ pc: {}, table: ", self->bad_index.pc);
        put_text_debug(b, self->bad_index.table);
        put_format(b, ", index: {} }}", self->bad_index.index);
        break;
    case CODE_ERROR_BAD_ENUM:
        put_format(b, "BadEnum {{ pc: {}, name: ", self->bad_enum.pc);
        put_text_debug(b, self->bad_enum.name);
        put_format(b, ", value: {} }}", self->bad_enum.value);
        break;
    case CODE_ERROR_NO_RETURN:
        put(b, TEXT("NoReturn"));
        break;
    case CODE_ERROR_BAD_JUMP:
        put_format(b, "BadJump {{ pc: {}, target: {} }}", self->bad_jump.pc, self->bad_jump.target);
        break;
    }
}

// The derived Debug of a RegionKind.
static struct slice refusal_region_kind_name(enum region_kind kind) {
    switch (kind) {
    case REGION_KIND_WHEN:
        return TEXT("When");
    case REGION_KIND_MATCH:
        return TEXT("Match");
    case REGION_KIND_EACH:
        return TEXT("Each");
    }
    UNREACHABLE("region kind");
}

// refusal.rs:198-201
// The derived Debug of the refusal, which is what its Display writes.
void plan_error_put(struct builder *b, const struct plan_error *self) {
    switch (self->kind) {
    case PLAN_ERROR_TRUNCATED:
        put_format(b, "Truncated {{ needed: {}, available: {} }}", self->truncated.needed,
                   self->truncated.available);
        break;
    case PLAN_ERROR_BAD_MAGIC:
        put(b, TEXT("BadMagic"));
        break;
    case PLAN_ERROR_DERIVE_ORDER:
        put_format(b, "DeriveOrder {{ row: {}, dependency: {} }}", self->derive_order.row,
                   self->derive_order.dependency);
        break;
    case PLAN_ERROR_WRONG_ENTRY:
        put(b, TEXT("WrongEntry"));
        break;
    case PLAN_ERROR_WRONG_SURFACE:
        put(b, TEXT("WrongSurface { plan: "));
        put_text_debug(b, self->wrong_surface.plan);
        put(b, TEXT(", host: "));
        put_text_debug(b, self->wrong_surface.host);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_UNSUPPORTED_VERSION:
        put_format(b, "UnsupportedVersion({})", self->unsupported_version);
        break;
    case PLAN_ERROR_FORMAT_DIGEST_MISMATCH:
        put_format(b, "FormatDigestMismatch {{ expected: {}, actual: {} }}",
                   self->format_digest_mismatch.expected, self->format_digest_mismatch.actual);
        break;
    case PLAN_ERROR_UNADMITTED_TABLE:
        put_format(b, "UnadmittedTable {{ id: {}, table: ", self->unadmitted_table.id);
        put_text_debug(b, self->unadmitted_table.table);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_TABLE_DIGEST_MISMATCH:
        put(b, TEXT("TableDigestMismatch { table: "));
        put_text_debug(b, self->table_digest_mismatch.table);
        put_format(b, ", expected: {}, actual: {} }}", self->table_digest_mismatch.expected,
                   self->table_digest_mismatch.actual);
        break;
    case PLAN_ERROR_BAD_COUNT:
        put_format(b, "BadCount({})", self->bad_count);
        break;
    case PLAN_ERROR_BAD_UTF8:
        put(b, TEXT("BadUtf8"));
        break;
    case PLAN_ERROR_TRAILING_BYTES:
        put_format(b, "TrailingBytes({})", self->trailing_bytes);
        break;
    case PLAN_ERROR_UNKNOWN_ENUM:
        put(b, TEXT("UnknownEnum { table: "));
        put_text_debug(b, self->unknown_enum.table);
        put(b, TEXT(", field: "));
        put_text_debug(b, self->unknown_enum.field);
        put_format(b, ", value: {} }}", self->unknown_enum.value);
        break;
    case PLAN_ERROR_BAD_REFERENCE:
        put(b, TEXT("BadReference { table: "));
        put_text_debug(b, self->bad_reference.table);
        put_format(b, ", row: {}, field: ", self->bad_reference.row);
        put_text_debug(b, self->bad_reference.field);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_BAD_CODE:
        put(b, TEXT("BadCode { table: "));
        put_text_debug(b, self->bad_code.table);
        put_format(b, ", row: {}, field: ", self->bad_code.row);
        put_text_debug(b, self->bad_code.field);
        put(b, TEXT(", error: "));
        code_error_put_debug(b, &self->bad_code.error);
        put(b, TEXT(" }"));
        break;
    case PLAN_ERROR_UNKNOWN_VALUE_TAG:
        put_format(b, "UnknownValueTag({})", self->unknown_value_tag);
        break;
    case PLAN_ERROR_NON_FINITE_VALUE:
        put(b, TEXT("NonFiniteValue"));
        break;
    case PLAN_ERROR_VALUE_TOO_DEEP:
        put(b, TEXT("ValueTooDeep"));
        break;
    case PLAN_ERROR_REGION_ARMS:
        put_format(b, "RegionArms {{ region: {}, kind: ", self->region_arms.region);
        put(b, refusal_region_kind_name(self->region_arms.kind));
        put_format(b, ", arms: {} }}", self->region_arms.arms);
        break;
    case PLAN_ERROR_ARM_OWNER:
        put_format(b, "ArmOwner {{ arm: {} }}", self->arm_owner.arm);
        break;
    case PLAN_ERROR_TIMER_WAIT:
        put_format(b, "TimerWait {{ timer: {} }}", self->timer_wait.timer);
        break;
    case PLAN_ERROR_ZERO_INTERVAL:
        put_format(b, "ZeroInterval {{ timer: {} }}", self->zero_interval.timer);
        break;
    case PLAN_ERROR_FRAME_TIMER:
        put_format(b, "FrameTimer {{ timer: {} }}", self->frame_timer.timer);
        break;
    case PLAN_ERROR_TIMER_DELAY:
        put_format(b, "TimerDelay {{ timer: {} }}", self->timer_delay.timer);
        break;
    case PLAN_ERROR_MUTATION_SLOT_OWNED:
        put_format(b, "MutationSlotOwned {{ mutation: {}, slot: {} }}", self->mutation_slot_owned.mutation,
                   self->mutation_slot_owned.slot);
        break;
    case PLAN_ERROR_MUTATION_SLOT_TYPE:
        put_format(b, "MutationSlotType {{ mutation: {}, slot: {} }}", self->mutation_slot_type.mutation,
                   self->mutation_slot_type.slot);
        break;
    case PLAN_ERROR_FACE_WEIGHT:
        put_format(b, "FaceWeight {{ face: {}, weight: {} }}", self->face_weight.face,
                   self->face_weight.weight);
        break;
    case PLAN_ERROR_FACE_STRETCH:
        put_format(b, "FaceStretch {{ face: {} }}", self->face_stretch.face);
        break;
    case PLAN_ERROR_FACE_SOURCE:
        put_format(b, "FaceSource {{ face: {} }}", self->face_source.face);
        break;
    case PLAN_ERROR_DUPLICATE_FACE:
        put_format(b, "DuplicateFace {{ family: {}, face: {}, weight: {}, italic: {} }}",
                   self->duplicate_face.family, self->duplicate_face.face, self->duplicate_face.weight,
                   self->duplicate_face.italic);
        break;
    case PLAN_ERROR_STACK_MEMBERS:
        put_format(b, "StackMembers {{ stack: {}, members: {} }}", self->stack_members.stack,
                   self->stack_members.members);
        break;
    case PLAN_ERROR_STACK_MEMBER:
        put_format(b, "StackMember {{ member: {} }}", self->stack_member.member);
        break;
    case PLAN_ERROR_GENERIC_STACKS:
        put(b, TEXT("GenericStacks"));
        break;
    case PLAN_ERROR_TOO_MANY_STACKS:
        put_format(b, "TooManyStacks({})", self->too_many_stacks);
        break;
    case PLAN_ERROR_SITE_TOO_DEEP:
        put(b, TEXT("SiteTooDeep { table: "));
        put_text_debug(b, self->site_too_deep.table);
        put_format(b, ", row: {} }}", self->site_too_deep.row);
        break;
    case PLAN_ERROR_TYPE_CYCLE:
        put_format(b, "TypeCycle {{ ty: {} }}", self->type_cycle.ty);
        break;
    }
}
