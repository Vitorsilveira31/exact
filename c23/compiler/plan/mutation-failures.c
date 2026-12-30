// plan/src/mutation_failures.rs
#include "plan.h"

static const struct slice PLAN_FAILURE_FIELDS_1[] = {TEXT("code"), TEXT("message"), TEXT("reason")};
const struct slice_list PLAN_FAILURE_FIELDS = {(void *)PLAN_FAILURE_FIELDS_1, 3, 0};

static bool plan_valid_pending_slot(const struct plan *self, size_t index, const struct types_row *ty);
static bool plan_failure_shape(const struct plan *self, const struct types_row *ty, bool require_plain_text);
static bool plan_check_keys(const struct plan *self, struct u8_list *code, struct plan_code body,
                            struct params_range_option params, struct plan_error *error);
static bool plan_is_reply_row(const struct plan *self, const struct mutation_failures_row *row);

// A reference error in one of the tables of this file.
static struct plan_error plan_ref_error(struct slice table, uint32_t row, struct slice field) {
    return (struct plan_error){PLAN_ERROR_BAD_REFERENCE, .bad_reference = {table, row, field}};
}

// Two optional owners are equal when both are absent or both hold the same id.
static bool same_option(struct u32_option a, struct u32_option b) {
    return a.some == b.some && (!a.some || a.value == b.value);
}

// The position of the first `send_keys` row whose mutation is not before `mutation`.
static uint32_t send_keys_before(const struct plan *self, uint32_t mutation) {
    uint32_t lo = 0, hi = self->send_keys.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (self->send_keys.at[mid].mutation < mutation)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo;
}

static struct type_kind_option some_kind(enum type_kind kind) {
    return (struct type_kind_option){true, kind};
}

struct send_keys_check {
    const struct plan *plan;
    struct u8_list *code;
    bool failed;
    struct plan_error error;
};

static void check_step_body(void *context, struct plan_code body) {
    struct send_keys_check *check = context;
    if (!check->failed)
        check->failed =
            !plan_check_keys(check->plan, check->code, body, (struct params_range_option){}, &check->error);
}

// mutation_failures.rs:7-11
void plan_builder_read_failure_payload(struct plan_builder *self, uint32_t id, uint32_t slot) {
    struct slice name = plan_str(&self->plan, plan_mutation(&self->plan, id)->name);
    struct str_id failure = plan_builder_str(self, format("@failure:{}", name));
    self->plan.slots.at[slot].name = failure;
}

// mutation_failures.rs:24-30
struct u32_x2_option plan_mutation_status(const struct plan *self, size_t index) {
    uint32_t id = self->mutations.at[index].slot;
    if ((size_t)id + 1 >= self->slots.count)
        return (struct u32_x2_option){};
    if (!slice_starts(plan_str(self, self->slots.at[id + 1].name), TEXT("@pending:")))
        return (struct u32_x2_option){};
    struct u32_x2 slots = {{id + 1, id + 2}};
    return (struct u32_x2_option){true, slots};
}

// mutation_failures.rs:34-68
bool plan_valid_mutation_owner(const struct plan *self, size_t index, struct u32_option owner) {
    struct u32_x2_option status = plan_mutation_status(self, index);
    if (status.some) {
        uint32_t p = status.value.at[0], f = status.value.at[1];
        if ((size_t)f >= self->slots.count)
            return false;
        const struct slots_row *pending = plan_slot(self, p);
        const struct slots_row *failure = plan_slot(self, f);
        struct slice name = plan_str(self, self->mutations.at[index].name);
        struct slice rest = {};
        if (!slice_strip_prefix(plan_str(self, pending->name), TEXT("@pending:"), &rest)
            || !slice_equal(rest, name))
            return false;
        struct slice before = {}, after = {};
        bool split = slice_split_once(plan_str(self, failure->name), TEXT(":"), &before, &after);
        if (!split || !(slice_is(before, "@failure") || slice_is(before, "@failed"))
            || !slice_equal(after, name))
            return false;
        const struct types_row *failure_ty = plan_type(self, failure->ty);
        if (!owner.some || !same_option(pending->owner, owner) || !same_option(failure->owner, owner)
            || !plan_valid_pending_slot(self, index, plan_type(self, pending->ty))
            || failure_ty->kind != TYPE_KIND_OPTION || !failure_ty->elem.some
            || !plan_is_failure_record(self, failure_ty->elem.value))
            return false;
    }
    for (size_t depth = 0; depth <= MAX_SITE_DEPTH; depth++) {
        if (!owner.some)
            break;
        uint32_t parent = plan_arm(self, owner.value)->region;
        const struct regions_row *region = plan_region(self, parent);
        if ((region->kind == REGION_KIND_EACH && !status.some) || plan_is_component_region(self, parent))
            return false;
        owner = region->arm;
    }
    return !owner.some;
}

// mutation_failures.rs:71-76
// A keyed mutation keeps the keys of its outstanding sends, any other a flag.
static bool plan_valid_pending_slot(const struct plan *self, size_t index, const struct types_row *ty) {
    struct u32_option key = plan_send_key_type(self, (uint32_t)index);
    if (key.some)
        return ty->kind == TYPE_KIND_LIST && ty->elem.some && ty->elem.value == key.value;
    return ty->kind == TYPE_KIND_BOOL;
}

// mutation_failures.rs:82-85
bool plan_is_failure_record(const struct plan *self, uint32_t id) {
    const struct types_row *failure = plan_type(self, id);
    return plan_failure_shape(self, failure, true) && slice_is(plan_str(self, failure->name), "Failure");
}

// mutation_failures.rs:87-101
static bool plan_failure_shape(const struct plan *self, const struct types_row *ty, bool require_plain_text) {
    if (ty->kind != TYPE_KIND_RECORD || ty->fields.len != PLAN_FAILURE_FIELDS.count)
        return false;
    for (uint32_t i = 0; i < ty->fields.len; i++) {
        const struct fields_row *field = plan_field(self, ty->fields.start + i);
        const struct types_row *field_ty = plan_type(self, field->ty);
        if (!slice_equal(plan_str(self, field->name), PLAN_FAILURE_FIELDS.at[i])
            || field_ty->kind != TYPE_KIND_STRING || (require_plain_text && field_ty->fields.len != 0))
            return false;
    }
    return true;
}

// mutation_failures.rs:112-124
// The scalar type shared by sends, pending reads and the optional failure parameter.
struct u32_option plan_send_key_type(const struct plan *self, uint32_t mutation) {
    uint32_t i = send_keys_before(self, mutation);
    if (i < self->send_keys.count && self->send_keys.at[i].mutation == mutation)
        return (struct u32_option){true, self->send_keys.at[i].ty};
    return (struct u32_option){};
}

// mutation_failures.rs:127-168
bool plan_validate_send_keys_in(const struct plan *self, struct u8_list *code, struct plan_error *error) {
    struct u32_option previous = {};
    for (uint32_t i = 0; i < self->send_keys.count; i++) {
        const struct send_keys_row *row = &self->send_keys.at[i];
        const struct mutations_row *mutation = plan_mutation(self, row->mutation);
        if ((previous.some && previous.value >= row->mutation)
            || mutation->mode != GENERATED_MUTATION_MODE_PARALLEL) {
            *error = plan_ref_error(TEXT("send_keys"), i, TEXT("mutation"));
            return false;
        }
        const struct types_row *ty = plan_type(self, row->ty);
        if (!(ty->kind == TYPE_KIND_BOOL || ty->kind == TYPE_KIND_NUMBER || ty->kind == TYPE_KIND_STRING)
            || ty->elem.some || ty->fields.len != 0) {
            *error = plan_ref_error(TEXT("send_keys"), i, TEXT("ty"));
            return false;
        }
        previous = (struct u32_option){true, row->mutation};
    }
    if (self->send_keys.count == 0)
        return true;
    struct send_keys_check check = {self, code, false, {}};
    plan_each_step_body(self, check_step_body, &check);
    if (check.failed) {
        *error = check.error;
        return false;
    }
    // Only an action body knows the types of its parameters.
    for (uint32_t i = 0; i < self->actions.count; i++) {
        const struct actions_row *action = &self->actions.at[i];
        if (!plan_check_keys(self, code, action->body, (struct params_range_option){true, action->params},
                             error))
            return false;
    }
    return true;
}

// mutation_failures.rs:173-222
// Refuse a key that its last instruction shows to be of another type. The engine checks the value
// of a key that comes from a row, a field or a call.
static bool plan_check_keys(const struct plan *self, struct u8_list *code, struct plan_code body,
                            struct params_range_option params, struct plan_error *error) {
    if ((uint64_t)body.offset + body.len > code->count) {
        *error = plan_ref_error(TEXT("send_keys"), 0, TEXT("mutation"));
        return false;
    }
    struct u8_list bytes = SUBLIST(*code, body.offset, body.offset + body.len);
    struct bytecode_instruction_bytecode_decode_error_result_list steps = bytecode_instructions(bytes);
    struct type_kind_option key = {};
    EACH (step, steps) {
        if (!step->ok)
            continue;
        const struct bytecode_instruction *instruction = &step->value;
        size_t id = instruction->args.at[0];
        if ((instruction->op == OPCODE_SEND_KEY || instruction->op == OPCODE_PENDING_KEY) && key.some) {
            uint32_t mutation = (uint32_t)id;
            uint32_t row = send_keys_before(self, mutation);
            struct u32_option ty = plan_send_key_type(self, mutation);
            if (!ty.some) {
                *error = plan_ref_error(TEXT("send_keys"), row, TEXT("mutation"));
                return false;
            }
            if (plan_type(self, ty.value)->kind != key.value) {
                *error = plan_ref_error(TEXT("send_keys"), row, TEXT("key"));
                return false;
            }
        }
        struct type_kind_option next = {};
        switch (instruction->op) {
        case OPCODE_STR:
        case OPCODE_CONCAT:
            next = some_kind(TYPE_KIND_STRING);
            break;
        case OPCODE_NUMBER:
        case OPCODE_LOAD_INDEX:
        case OPCODE_NEG:
        case OPCODE_ADD:
        case OPCODE_SUB:
        case OPCODE_MUL:
        case OPCODE_DIV:
        case OPCODE_REM:
            next = some_kind(TYPE_KIND_NUMBER);
            break;
        case OPCODE_BOOL:
        case OPCODE_NOT:
        case OPCODE_EQ:
        case OPCODE_NE:
        case OPCODE_LT:
        case OPCODE_LE:
        case OPCODE_GT:
        case OPCODE_GE:
        case OPCODE_PENDING_KEY:
        case OPCODE_PENDING_MUTATION:
        case OPCODE_FAILED_MUTATION:
            next = some_kind(TYPE_KIND_BOOL);
            break;
        case OPCODE_UNIT:
            next = some_kind(TYPE_KIND_UNIT);
            break;
        case OPCODE_NONE:
        case OPCODE_SOME:
            next = some_kind(TYPE_KIND_OPTION);
            break;
        case OPCODE_LIST:
            next = some_kind(TYPE_KIND_LIST);
            break;
        case OPCODE_RECORD:
            next = some_kind(TYPE_KIND_RECORD);
            break;
        case OPCODE_LOAD_SLOT:
            next = some_kind(plan_type(self, self->slots.at[id].ty)->kind);
            break;
        case OPCODE_LOAD_DERIVE:
            next = some_kind(plan_type(self, self->derives.at[id].ty)->kind);
            break;
        case OPCODE_LOAD_RESOURCE:
            next = some_kind(plan_type(self, self->resources.at[id].ty)->kind);
            break;
        case OPCODE_LOAD_PARAM:
            if (params.some && id < params.value.len)
                next = some_kind(
                    plan_type(self, plan_param(self, (uint32_t)(params.value.start + id))->ty)->kind);
            break;
        default:
            break;
        }
        key = next;
    }
    return true;
}

// mutation_failures.rs:225-232
// The private action for an accepted failure (LLP 1172.013 E11).
struct u32_option plan_failure_action(const struct plan *self, size_t index) {
    uint32_t lo = 0, hi = self->mutation_failures.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if ((size_t)self->mutation_failures.at[mid].mutation < index)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo >= self->mutation_failures.count)
        return (struct u32_option){};
    const struct mutation_failures_row *row = &self->mutation_failures.at[lo];
    bool failed = (size_t)row->mutation == index && !plan_is_reply_row(self, row);
    return failed ? (struct u32_option){true, row->action} : (struct u32_option){};
}

// mutation_failures.rs:241-244
static bool plan_is_reply_row(const struct plan *self, const struct mutation_failures_row *row) {
    const struct mutations_row *mutation = plan_mutation(self, row->mutation);
    return plan_receives_replies(self, row->mutation) && mutation->then.some
           && mutation->then.value == row->action;
}

// mutation_failures.rs:248-252
bool plan_receives_replies(const struct plan *self, size_t index) {
    const struct mutations_row *row = &self->mutations.at[index];
    return row->then.some
           && (row->mode == GENERATED_MUTATION_MODE_PARALLEL
               || plan_action(self, row->then.value)->params.len != 0);
}

// mutation_failures.rs:254-309
bool plan_validate_mutation_failures(const struct plan *self, struct plan_error *error) {
    struct u32_option previous = {};
    size_t answers = 0;
    for (uint32_t i = 0; i < self->mutation_failures.count; i++) {
        const struct mutation_failures_row *row = &self->mutation_failures.at[i];
        uint32_t index = row->mutation;
        bool last =
            i + 1 >= self->mutation_failures.count || self->mutation_failures.at[i + 1].mutation != index;
        bool receives = plan_receives_replies(self, index);
        if (previous.some && (previous.value > index || (previous.value == index && !(last && receives)))) {
            *error = plan_ref_error(TEXT("mutation_failures"), i, TEXT("mutation"));
            return false;
        }
        bool answer = plan_is_reply_row(self, row);
        // Two rows, also without a failure action: an engine that delivers no replies
        // refuses the second, where it could take a lone one for a failure's.
        if (receives && last) {
            if (!answer || !(previous.some && previous.value == index)) {
                *error = plan_ref_error(TEXT("mutation_failures"), i, TEXT("action"));
                return false;
            }
            answers++;
        }
        previous = (struct u32_option){true, index};
        struct params_range params = plan_action(self, row->action)->params;
        struct u32_option key = plan_send_key_type(self, index);
        if (params.len != 1
            && !(params.len == 2 && key.some && key.value == plan_param(self, params.start + 1)->ty)) {
            *error = plan_ref_error(TEXT("mutation_failures"), i, TEXT("action"));
            return false;
        }
        uint32_t ty = plan_param(self, params.start)->ty;
        bool accepts = answer ? ty == plan_mutation(self, index)->ty
                              : plan_failure_shape(self, plan_type(self, ty), false);
        if (!accepts) {
            *error = plan_ref_error(TEXT("mutation_failures"), i, TEXT("action"));
            return false;
        }
    }
    size_t receivers = 0;
    for (uint32_t i = 0; i < self->mutations.count; i++)
        if (plan_receives_replies(self, i))
            receivers++;
    if (receivers != answers) {
        *error = plan_ref_error(TEXT("mutations"), 0, TEXT("then"));
        return false;
    }
    return true;
}
