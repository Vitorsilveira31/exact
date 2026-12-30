// plan/src/collection.rs
#include "plan.h"

// The `(Code, u8)` pairs of the argument walk, with the flags the checks set on them.
struct collection_unique {
    struct plan_code code;
    uint8_t flags;
};

struct collection_unique_list {
    struct collection_unique *at;
    uint32_t count, room;
};

static struct u32_option collection_built_record(struct u8_list code, uint32_t *visits);
static struct size_bool_pair_option collection_read_unit(struct bytes_reader *reader, uint32_t *visits);

static bool collection_refuse(const struct collection_declaration *self, enum collection_refusal_kind reason,
                              struct collection_error *error) {
    *error = collection_named(self->name, (struct collection_refusal){.kind = reason});
    return false;
}

static int collection_by_offset(const void *a, const void *b) {
    uint32_t x = ((const struct collection_unique *)a)->code.offset;
    uint32_t y = ((const struct collection_unique *)b)->code.offset;
    return (x > y) - (x < y);
}

static int collection_by_code(const void *a, const void *b) {
    const struct plan_code *x = &((const struct collection_unique *)a)->code;
    const struct plan_code *y = &((const struct collection_unique *)b)->code;
    if (x->offset != y->offset)
        return (x->offset > y->offset) - (x->offset < y->offset);
    return (x->len > y->len) - (x->len < y->len);
}

// The entry whose argument starts at `offset`. Every offset is unique once the walk has passed.
static uint32_t collection_lookup(const struct collection_unique_list *entries, uint32_t offset) {
    uint32_t low = 0, high = entries->count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        if (entries->at[mid].code.offset < offset)
            low = mid + 1;
        else
            high = mid;
    }
    if (low == entries->count || entries->at[low].code.offset != offset)
        UNREACHABLE("every site argument was collected");
    return low;
}

static struct slice collection_field_name(const struct plan *plan, uint32_t id) {
    return plan_str(plan, plan_field(plan, id)->name);
}

static bool collection_same_field(const struct plan *plan, uint32_t a, uint32_t b) {
    return plan_field(plan, a)->ty == plan_field(plan, b)->ty
           && slice_equal(collection_field_name(plan, a), collection_field_name(plan, b));
}

static struct type_kind_option collection_scalar_kind(const struct plan *plan, uint32_t ty) {
    if (ty >= plan->types.count)
        return (struct type_kind_option){};
    enum type_kind kind = plan->types.at[ty].kind;
    if (kind == TYPE_KIND_STRING || kind == TYPE_KIND_NUMBER || kind == TYPE_KIND_BOOL)
        return (struct type_kind_option){true, kind};
    return (struct type_kind_option){};
}

// The pass over the write sites' arguments. It returns the sites it
// visited and the instructions it read (the pool walk, the framing check
// of each argument and each distinct set argument's check: three walks),
// which the counted checks read; a caller that admits drops the counts.
// collection.rs:1014-1089
bool collection_declaration_check_arguments(const struct collection_declaration *self,
                                            const struct plan *plan, struct u8_list wire_code,
                                            bool (*sets)(const struct collection_declaration *,
                                                         const struct plan *, const struct write_site *,
                                                         uint32_t *, struct collection_error *error),
                                            struct u32_u32_pair *out, struct collection_error *error) {
    if (!self->sites.count) {
        *out = (struct u32_u32_pair){};
        return true;
    }
    constexpr uint8_t BIT_SCALAR = 1, BIT_DRAFT_CHECKED = 2;
    uint32_t visits = 0, instructions = 0;
    struct collection_unique_list unique = {};
    EACH (site, write_site_list_read(self->sites)) {
        visits++;
        PUSH(&unique, {site->argument, 0});
    }
    SORT(&unique, collection_by_offset);
    // Keep conflicting lengths at the same offset. Only one can start a unit.
    DEDUP(&unique, collection_by_code);
    // The envelope still owns the validated bytes while we check unit boundaries.
    struct bytes_reader pool = bytes_reader_new(wire_code);
    struct u8_list code_reader = wire_code;
    size_t next = 0;
    while (next < unique.count) {
        uint32_t pos = (uint32_t)bytes_reader_position(&pool);
        struct plan_code want = unique.at[next].code;
        if (pos > want.offset)
            return collection_refuse(self, COLLECTION_REFUSAL_ARGUMENT, error);
        uint32_t before = instructions;
        struct size_bool_pair_option unit = collection_read_unit(&pool, &instructions);
        if (!unit.some)
            return collection_refuse(self, COLLECTION_REFUSAL_ARGUMENT, error);
        if (pos == want.offset) {
            // An empty action can be just Return. An argument leaves a value.
            if (want.len == 1 || unit.value.first != want.len)
                return collection_refuse(self, COLLECTION_REFUSAL_ARGUMENT, error);
            struct code_error code_error = {};
            if (!plan_check_code_in(plan, &code_reader, want, &code_error))
                return collection_refuse(self, COLLECTION_REFUSAL_ARGUMENT, error);
            // The framing check walks the unit's instructions a second time.
            instructions += instructions - before;
            if (unit.value.second)
                unique.at[next].flags |= BIT_SCALAR;
            next++;
        }
    }
    // A set's argument is read as its draft before any other shape, once
    // however many set sites share it: the check reads only the argument.
    EACH (site, write_site_list_read(self->sites)) {
        visits++;
        if (site->operation == COLLECTION_OPERATION_SET) {
            uint32_t idx = collection_lookup(&unique, site->argument.offset);
            if (!(unique.at[idx].flags & BIT_DRAFT_CHECKED)) {
                unique.at[idx].flags |= BIT_DRAFT_CHECKED;
                if (!sets(self, plan, site, &instructions, error))
                    return false;
            }
        }
    }
    // A row argument whose value is decided as a scalar can never be a row.
    EACH (site, write_site_list_read(self->sites)) {
        visits++;
        if (site->operation != COLLECTION_OPERATION_REMOVE
            && (unique.at[collection_lookup(&unique, site->argument.offset)].flags & BIT_SCALAR))
            return collection_refuse(self, COLLECTION_REFUSAL_ARGUMENT, error);
    }
    *out = (struct u32_u32_pair){visits, instructions};
    return true;
}

// collection.rs:1098-1100
bool collection_set_check(const struct collection_declaration *arg0, const struct plan *arg1,
                          const struct write_site *arg2, uint32_t *arg3, struct collection_error *error) {
    struct u32_list fields = {};
    return collection_declaration_set_fields(arg0, arg1, arg2, arg3, &fields, error);
}

// A draft of the row itself holds the row's places: it changes every field
// after the key, which leads. Another draft names the key, then fields of
// the row by name and type, each after the one before it in the row; a
// name then identifies one field only in a row whose names are distinct.
// collection.rs:1108-1153
bool collection_declaration_set_fields(const struct collection_declaration *self,
                                              const struct plan *plan, const struct write_site *site,
                                              uint32_t *visits, struct u32_list *out,
                                              struct collection_error *error) {
    *out = (struct u32_list){};
    // A site from another plan can name code outside this one.
    if (site->argument.offset > plan->code.count
        || site->argument.len > plan->code.count - site->argument.offset)
        return collection_refuse(self, COLLECTION_REFUSAL_SET_FIELDS, error);
    struct u32_option ty = collection_built_record(plan_code_at(plan, site->argument), visits);
    if (!ty.some || ty.value >= plan->types.count || plan->types.at[ty.value].kind != TYPE_KIND_RECORD)
        return collection_refuse(self, COLLECTION_REFUSAL_SET_FIELDS, error);
    const struct types_row *draft = &plan->types.at[ty.value];
    struct fields_range shape = plan_type(plan, self->shape)->fields;
    if (ty.value == self->shape) {
        if (self->key != shape.start || shape.len <= 1)
            return collection_refuse(self, COLLECTION_REFUSAL_SET_FIELDS, error);
        for (uint32_t i = 1; i < shape.len; i++)
            PUSH(out, i);
        return true;
    }
    struct slice_set names = {};
    for (uint32_t i = 0; i < shape.len; i++)
        if (!slice_set_add(&names, collection_field_name(plan, shape.start + i)))
            return collection_refuse(self, COLLECTION_REFUSAL_SET_FIELDS, error);
    if (!draft->fields.len || !collection_same_field(plan, draft->fields.start, self->key))
        return collection_refuse(self, COLLECTION_REFUSAL_SET_FIELDS, error);
    // Each field of the draft is found after the one before it in the row.
    uint32_t rest = 0;
    for (uint32_t i = 1; i < draft->fields.len; i++) {
        uint32_t field = draft->fields.start + i;
        while (rest < shape.len && !collection_same_field(plan, shape.start + rest, field))
            rest++;
        if (rest == shape.len)
            return collection_refuse(self, COLLECTION_REFUSAL_SET_FIELDS, error);
        uint32_t id = shape.start + rest++;
        if (id == self->key)
            return collection_refuse(self, COLLECTION_REFUSAL_SET_FIELDS, error);
        PUSH(out, id - shape.start);
    }
    if (!out->count)
        return collection_refuse(self, COLLECTION_REFUSAL_SET_FIELDS, error);
    return true;
}

// The record type a unit builds last: `Record` comes just before its final `Return`, and no
// branch or earlier `Return` passes it.
// collection.rs:1159-1173
static struct u32_option collection_built_record(struct u8_list code, uint32_t *visits) {
    struct bytes_reader reader = bytes_reader_new(code);
    size_t furthest = 0, last_at = 0;
    uint32_t last_ty = 0;
    bool returned = false, has_last = false;
    for (;;) {
        size_t pc = bytes_reader_position(&reader);
        struct opcode_u32_option_pair_option instruction = collection_instruction(&reader, visits);
        if (!instruction.some)
            return (struct u32_option){};
        enum opcode op = instruction.value.first;
        size_t target = instruction.value.second.some ? instruction.value.second.value : 0;
        if (target > furthest)
            furthest = target;
        if (op == OPCODE_RETURN && pc >= furthest) {
            if (!has_last || returned || furthest > last_at)
                return (struct u32_option){};
            return (struct u32_option){true, last_ty};
        }
        returned |= op == OPCODE_RETURN;
        has_last = op == OPCODE_RECORD;
        if (has_last) {
            last_at = pc;
            last_ty = collection_word(code, pc + 1);
        }
    }
}

// Use the ordinary validator's generated opcode layouts to find boundaries.
// `visits` counts the instructions read, for the counted checks.
// collection.rs:1178-1212
struct opcode_u32_option_pair_option collection_instruction(struct bytes_reader *reader, uint32_t *visits) {
    *visits += 1;
    struct plan_error ignored = {};
    uint8_t byte = 0;
    if (!bytes_reader_u8(reader, &byte, &ignored))
        return (struct opcode_u32_option_pair_option){};
    struct opcode_option op = opcode_from_wire(byte);
    if (!op.some)
        return (struct opcode_u32_option_pair_option){};
    struct u32_option target = {};
    struct generated_operand_list operands = opcode_operands(op.value);
    EACH (operand, operands) {
        switch (operand->kind) {
        case GENERATED_OPERAND_U8:
        case GENERATED_OPERAND_ENUM:
            if (!bytes_reader_u8(reader, &byte, &ignored))
                return (struct opcode_u32_option_pair_option){};
            break;
        case GENERATED_OPERAND_U16: {
            uint16_t half = 0;
            if (!bytes_reader_u16(reader, &half, &ignored))
                return (struct opcode_u32_option_pair_option){};
            break;
        }
        case GENERATED_OPERAND_U32: {
            uint32_t value = 0;
            if (!bytes_reader_u32(reader, &value, &ignored))
                return (struct opcode_u32_option_pair_option){};
            if (op.value == OPCODE_JUMP || op.value == OPCODE_JUMP_IF_FALSE || op.value == OPCODE_JUMP_IF_NONE
                || op.value == OPCODE_MAP || op.value == OPCODE_FILTER)
                target = (struct u32_option){true, value};
            break;
        }
        case GENERATED_OPERAND_STR:
        case GENERATED_OPERAND_IDX: {
            uint32_t value = 0;
            if (!bytes_reader_u32(reader, &value, &ignored))
                return (struct opcode_u32_option_pair_option){};
            break;
        }
        case GENERATED_OPERAND_F64: {
            double number = 0;
            if (!bytes_reader_f64(reader, &number, &ignored))
                return (struct opcode_u32_option_pair_option){};
            break;
        }
        }
    }
    return (struct opcode_u32_option_pair_option){true, {op.value, target}};
}

// A unit's length, and whether its value is a scalar constant decided from its last instructions:
// the one before its final `Return` pushes a constant, no `Return` comes earlier, and no branch
// lands on the final one.
// collection.rs:1217-1239
static struct size_bool_pair_option collection_read_unit(struct bytes_reader *reader, uint32_t *visits) {
    size_t start = bytes_reader_position(reader);
    size_t furthest_target = 0;
    enum opcode last = OPCODE_NUMBER;
    bool has_last = false, returned = false;
    for (;;) {
        size_t pc = bytes_reader_position(reader) - start;
        struct opcode_u32_option_pair_option instruction = collection_instruction(reader, visits);
        if (!instruction.some)
            return (struct size_bool_pair_option){};
        enum opcode op = instruction.value.first;
        if (instruction.value.second.some && instruction.value.second.value > furthest_target)
            furthest_target = instruction.value.second.value;
        // A branch or inline body can carry the unit past an earlier Return.
        if (op == OPCODE_RETURN && pc >= furthest_target) {
            bool constant = has_last
                            && (last == OPCODE_NUMBER || last == OPCODE_BOOL || last == OPCODE_STR
                                || last == OPCODE_UNIT);
            bool scalar = constant && !returned && furthest_target < pc;
            return (struct size_bool_pair_option){true, {bytes_reader_position(reader) - start, scalar}};
        }
        returned |= op == OPCODE_RETURN;
        has_last = true;
        last = op;
    }
}

// A collection row field's scalar kind, and whether it is an option of it: a string, a
// number or a bool, or in a served collection's row an option of one; any other kind is
// none. The one rule the plan's check and the engine that opens the rows apply.
// collection.rs:1244-1257
struct type_kind_bool_pair_option collection_row_field(const struct plan *plan, uint32_t ty, bool served) {
    struct type_kind_option scalar = collection_scalar_kind(plan, ty);
    if (scalar.some)
        return (struct type_kind_bool_pair_option){true, {scalar.value, false}};
    if (ty >= plan->types.count)
        return (struct type_kind_bool_pair_option){};
    const struct types_row *row = &plan->types.at[ty];
    if (!row->elem.some || !served || row->kind != TYPE_KIND_OPTION)
        return (struct type_kind_bool_pair_option){};
    struct type_kind_option inner = collection_scalar_kind(plan, row->elem.value);
    if (!inner.some)
        return (struct type_kind_bool_pair_option){};
    return (struct type_kind_bool_pair_option){true, {inner.value, true}};
}

// collection.rs:1259-1265
bool collection_is_bool_slot(const struct plan *plan, uint32_t id, bool initial) {
    const struct slots_row *slot = plan_slot(plan, id);
    if (slot->persist || slot->late || plan_type(plan, slot->ty)->kind != TYPE_KIND_BOOL)
        return false;
    struct u8_list code = plan_code_at(plan, slot->init);
    return code.count == 3 && code.at[0] == OPCODE_BOOL && code.at[1] == (uint8_t)initial
           && code.at[2] == OPCODE_RETURN;
}

// collection.rs:1267-1277
bool collection_is_outcome_slot(const struct plan *plan, uint32_t id) {
    const struct slots_row *slot = plan_slot(plan, id);
    if (slot->persist || slot->late)
        return false;
    struct u8_list code = plan_code_at(plan, slot->init);
    if (code.count != 2 || code.at[0] != OPCODE_NONE || code.at[1] != OPCODE_RETURN)
        return false;
    const struct types_row *option = plan_type(plan, slot->ty);
    return option->kind == TYPE_KIND_OPTION && option->elem.some
           && plan_is_failure_record(plan, option->elem.value);
}

// collection.rs:1279-1289
bool collection_read_sites(struct bytes_reader *reader, struct write_site_list *out,
                                  struct plan_error *error) {
    size_t count = 0;
    if (!bytes_reader_count(reader, &count, error))
        return false;
    if (count > bytes_reader_remaining(reader) / SITE_WIDTH) {
        *error = (struct plan_error){.kind = PLAN_ERROR_BAD_COUNT, .bad_count = (uint32_t)count};
        return false;
    }
    struct write_site_list sites = {};
    for (size_t i = 0; i < count; i++) {
        struct write_site site = {};
        if (!write_site_read_fields(reader, &site, error))
            return false;
        PUSH(&sites, site);
    }
#if PLAN_ACCOUNT_WORK
    sites.work = NEW(struct write_site_work);
#endif
    *out = sites;
    return true;
}

// collection.rs:1302-1304
uint32_t collection_word(struct u8_list row, size_t offset) {
    if (offset > row.count || row.count - offset < 4)
        UNREACHABLE("a word lies inside its row");
    const uint8_t *b = row.at + offset;
    return (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
}
