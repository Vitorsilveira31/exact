// Plan types used for projection and for checking browser writes.
#include "value-types.h"
#include "emit-expr.h"

// An initially empty collection has no row to supply the template's static structure.
// Its element type supplies a temporary value. Live reads still use the browser row.
static bool sample(const struct plan *plan, struct type_kind_detail_pair type, size_t depth,
                   struct plan_value *value) {
    if (depth > MAX_SITE_DEPTH)
        return false;
    const struct types_row *declared =
        type.second.kind == DETAIL_TYPED ? plan_type(plan, type.second.typed) : nullptr;
    switch (type.first) {
    case TYPE_KIND_NUMBER:
        *value = (struct plan_value){.kind = PLAN_VALUE_NUMBER};
        break;
    case TYPE_KIND_STRING: {
        struct slice text = {};
        if (declared && declared->fields.len)
            text = plan_str(plan, plan_field(plan, declared->fields.start)->name);
        else if (type.second.kind == DETAIL_LITERAL)
            text = plan_str(plan, type.second.literal);
        *value = plan_value_str(text);
        break;
    }
    case TYPE_KIND_BOOL:
        *value = (struct plan_value){.kind = PLAN_VALUE_BOOL};
        break;
    case TYPE_KIND_OPTION:
        *value = (struct plan_value){.kind = PLAN_VALUE_OPTION};
        break;
    case TYPE_KIND_LIST:
        *value = (struct plan_value){.kind = PLAN_VALUE_LIST};
        break;
    case TYPE_KIND_RECORD: {
        struct plan_value_list fields = {};
        if (type.second.kind == DETAIL_FAILURE) {
            for (uint32_t i = 0; i < PLAN_FAILURE_FIELDS.count; i++)
                PUSH(&fields, plan_value_str(TEXT("")));
        } else if (declared) {
            for (uint32_t i = 0; i < declared->fields.len; i++) {
                struct plan_value field;
                uint32_t child = plan_field(plan, declared->fields.start + i)->ty;
                if (!sample(plan, stack_declared(plan, child), depth + 1, &field))
                    return false;
                PUSH(&fields, field);
            }
        } else {
            return false;
        }
        *value = plan_value_record(fields);
        break;
    }
    default:
        return false;
    }
    return true;
}

// Keep computed payloads in the same stack type table across lexical reads.
// The result of a map or a match need not be a declared type in the plan.
struct web_item_type {
    const struct web_scope *scope;
    struct type_kind_detail_pair_option item;
    struct web_item_type *next;
};

struct web_subject {
    const struct plan *plan;
    const struct web_scope *scope;
    struct stack_types types;
    struct web_item_type *items;
};

static struct type_kind_detail_pair_option item_type(struct web_subject *subject,
                                                     const struct regions_row *row);

static struct stack_input_option subject_read(void *raw, struct bytecode_instruction step,
                                              struct type_kind_detail_pair_option receiver, size_t next) {
    (void)receiver;
    (void)next;
    struct web_subject *subject = raw;
    const struct plan *plan = subject->plan;
    uint32_t id = (uint32_t)step.args.at[0];
    struct stack_input read = {.kind = STACK_INPUT_DECLARED};
    switch (step.op) {
    case OPCODE_LOAD_SLOT:
        read.declared = plan_slot(plan, id)->ty;
        break;
    case OPCODE_LOAD_RESOURCE:
        read.declared = plan_resource(plan, id)->ty;
        break;
    case OPCODE_LOAD_DERIVE:
        read.declared = plan_derive(plan, id)->ty;
        break;
    case OPCODE_LOAD_INDEX:
        read = (struct stack_input){.kind = STACK_INPUT_KNOWN,
                                    .known = {TYPE_KIND_NUMBER, {.kind = DETAIL_PLAIN}}};
        break;
    case OPCODE_PENDING_RESOURCE:
    case OPCODE_CURRENT_RESOURCE:
    case OPCODE_FAILED_RESOURCE:
    case OPCODE_HAS_MORE_RESOURCE:
    case OPCODE_CAPPED_RESOURCE:
    case OPCODE_PENDING_MORE_RESOURCE:
    case OPCODE_FAILED_MORE_RESOURCE:
        read = (struct stack_input){.kind = STACK_INPUT_KNOWN,
                                    .known = {TYPE_KIND_BOOL, {.kind = DETAIL_PLAIN}}};
        break;
    case OPCODE_LOAD_ITEM:
    case OPCODE_LOAD_BOUND: {
        const struct web_scope *parent = subject->scope;
        for (uint32_t i = 0; i < id && parent; i++)
            parent = parent->caller;
        if (!parent || !parent->region.some)
            return (struct stack_input_option){};
        struct web_item_type *entry = subject->items;
        while (entry && entry->scope != parent)
            entry = entry->next;
        if (!entry) {
            entry = NEW(struct web_item_type);
            entry->scope = parent;
            entry->next = subject->items;
            subject->items = entry;
            const struct web_scope *saved = subject->scope;
            subject->scope = parent->caller;
            entry->item = item_type(subject, plan_region(plan, parent->region.value));
            subject->scope = saved;
        }
        if (!entry->item.some)
            return (struct stack_input_option){};
        read = (struct stack_input){.kind = STACK_INPUT_KNOWN, .known = entry->item.value};
        break;
    }
    default:
        return (struct stack_input_option){};
    }
    return (struct stack_input_option){true, read};
}

static struct type_kind_detail_pair_option item_type(struct web_subject *subject,
                                                     const struct regions_row *row) {
    const struct plan *plan = subject->plan;
    struct u8_list code = plan_code(plan, row->subject);
    struct type_kind_detail_pair_option result =
        stack_types_expression_true(&subject->types, plan, code, EXPRESSION_PRODUCER, (struct u32_option){},
                                    nullptr, subject_read, subject);
    if (!result.some || (result.value.first != TYPE_KIND_LIST && result.value.first != TYPE_KIND_OPTION))
        return (struct type_kind_detail_pair_option){};
    return stack_types_element(&subject->types, plan, result.value.second);
}

bool web_sample_item(const struct web_projection *context, const struct regions_row *row,
                     struct plan_value *out, struct slice *error) {
    const struct plan *plan = context->plan;
    struct web_subject subject = {.plan = plan, .scope = context->scope};
    struct type_kind_detail_pair_option item = item_type(&subject, row);
    if (item.some && sample(plan, item.value, 0, out))
        return true;
    *error = format("Use a typed list or option for initially empty region {}",
                    (uint32_t)(row - plan->regions.at));
    return false;
}

// A baked record can shift the type table without changing a scalar action.
// Reserve the first four check numbers for types with a single runtime shape.
uint32_t web_check_id(const struct plan *plan, uint32_t ty) {
    const struct types_row *type = plan_type(plan, ty);
    switch (type->kind) {
    case TYPE_KIND_NUMBER:
        return 0;
    case TYPE_KIND_BOOL:
        return 1;
    case TYPE_KIND_UNIT:
        return 2;
    case TYPE_KIND_STRING:
        if (!type->fields.len)
            return 3;
        break;
    default:
        break;
    }
    return 4 + ty;
}

// Each slot write checks the same structure as plan_value_conforms, including
// declared list limits inside records. A type shared across actions needs one check.
static bool validator(const struct plan *plan, uint32_t ty, struct u32_set *seen, size_t depth,
                      struct builder *out, struct slice *error) {
    uint32_t id = web_check_id(plan, ty);
    if (!u32_set_add(seen, id))
        return true;
    if (depth > MAX_SITE_DEPTH) {
        *error = TEXT("State exceeds the plan nesting limit");
        return false;
    }
    const struct types_row *type = plan_type(plan, ty);
    if (type->kind == TYPE_KIND_OPTION || type->kind == TYPE_KIND_LIST) {
        if (!type->elem.some
            || (type->kind == TYPE_KIND_OPTION
                && plan_type(plan, type->elem.value)->kind == TYPE_KIND_OPTION)) {
            *error = TEXT("Use typed collections with at most one layer of optional values");
            return false;
        }
        TRY(validator(plan, type->elem.value, seen, depth + 1, out, error));
    } else if (type->kind == TYPE_KIND_RECORD) {
        for (uint32_t i = 0; i < type->fields.len; i++)
            TRY(validator(plan, plan_field(plan, type->fields.start + i)->ty, seen, depth + 1, out, error));
    }
    put_format(out, "function check{}(x){{", id);
    switch (type->kind) {
    case TYPE_KIND_NUMBER:
        put(out, TEXT("if(!Number.isFinite(x))throw RangeError('non-finite number');"));
        break;
    case TYPE_KIND_BOOL:
        put(out, TEXT("if(typeof x!=='boolean')throw TypeError('expected Boolean');"));
        break;
    case TYPE_KIND_UNIT:
        put(out, TEXT("if(x!==undefined)throw TypeError('expected Unit');"));
        break;
    case TYPE_KIND_STRING:
        put(out, TEXT("if(typeof x!=='string')throw TypeError('expected string');"));
        if (type->fields.len) {
            put(out, TEXT("if(!["));
            for (uint32_t i = 0; i < type->fields.len; i++) {
                if (i)
                    put_byte(out, ',');
                struct slice text = plan_str(plan, plan_field(plan, type->fields.start + i)->name);
                TRY(web_emit_value(plan_value_str(text), out, error));
            }
            put(out, TEXT("].includes(x))throw TypeError('invalid choice');"));
        } else {
            put_format(out, "if(new TextEncoder().encode(x).length>{})throw RangeError('string too long');",
                       (size_t)MAX_STRING);
        }
        break;
    case TYPE_KIND_OPTION:
        put_format(out, "if(x!==null)check{}(x);", web_check_id(plan, type->elem.value));
        break;
    case TYPE_KIND_LIST: {
        struct u32_option maximum = plan_list_maximum(plan, ty);
        put_format(out,
                   "if(!Array.isArray(x)||x.length>{})throw RangeError('invalid list');"
                   "for(const item of x)check{}(item);",
                   maximum.some ? maximum.value : (uint32_t)MAX_LISTS, web_check_id(plan, type->elem.value));
        break;
    }
    case TYPE_KIND_RECORD:
        put_format(out, "if(!Array.isArray(x)||x.length!=={})throw TypeError('invalid record');",
                   type->fields.len);
        for (uint32_t i = 0; i < type->fields.len; i++)
            put_format(out, "check{}(x[{}]);", web_check_id(plan, plan_field(plan, type->fields.start + i)->ty), i);
        break;
    }
    put(out, TEXT("return x}"));
    return true;
}

bool web_check_types(const struct plan *plan, struct u32_set checks, struct builder *script,
                     struct slice *error) {
    struct u32_set seen = {};
    EACH (ty, checks)
        TRY(validator(plan, *ty, &seen, 0, script, error));
    return true;
}
