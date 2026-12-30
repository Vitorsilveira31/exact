// plan/src/collection.rs
#include "plan.h"
#include "format.h"

static bool collection_declaration_has_projected_order(const struct collection_declaration *self);
static bool collection_declaration_read_block_true_false(struct u8_list bytes, uint64_t digest,
                                                         struct collection_declaration *out,
                                                         struct collection_error *error);
static bool collection_declaration_read_block_true_true(struct u8_list bytes, uint64_t digest,
                                                        struct collection_declaration *out,
                                                        struct collection_error *error);

// Whether an order payload is exactly one byte, of the given value.
static bool order_is(struct u8_list order, uint8_t byte) {
    return order.count == 1 && order.at[0] == byte;
}

// A `PlanError` that `?` passes up unchanged: `Error::Format`.
static bool format_fail(struct collection_error *error, struct plan_error e) {
    *error = (struct collection_error){.kind = COLLECTION_ERROR_FORMAT, .format = e};
    return false;
}

// A refusal of the named collection.
static bool refuse(struct collection_error *error, struct slice name, enum collection_refusal_kind kind) {
    *error = collection_named(name, (struct collection_refusal){.kind = kind});
    return false;
}

// A refusal of the named collection that carries the error of its declaration.
static bool refuse_declaration(struct collection_error *error, struct slice name, struct plan_error e) {
    *error = collection_named(
        name, (struct collection_refusal){.kind = COLLECTION_REFUSAL_DECLARATION, .declaration = e});
    return false;
}

// Whether a code body is exactly these bytes.
static bool code_equals(struct u8_list code, const uint8_t *bytes, size_t n) {
    if (code.count != n)
        return false;
    for (size_t i = 0; i < n; i++)
        if (code.at[i] != bytes[i])
            return false;
    return true;
}

// Whether a code body is `Number(pitch), Return`, the pitch as eight little-endian bytes.
static bool code_is_pitch(struct u8_list code, double pitch) {
    union {
        double d;
        uint64_t bits;
    } value = {.d = pitch};
    if (code.count != 10 || code.at[0] != OPCODE_NUMBER || code.at[9] != OPCODE_RETURN)
        return false;
    for (int i = 0; i < 8; i++)
        if (code.at[1 + i] != (uint8_t)(value.bits >> (8 * i)))
            return false;
    return true;
}

// Declaration::validate. The projected-order rule applies when `projected` is set.
static bool declaration_validate(const struct collection_declaration *self, bool projected,
                                 struct collection_error *error) {
    if (self->name.length == 0 || self->name.length > MAX_COUNT)
        return refuse(error, self->name, COLLECTION_REFUSAL_NAME);
    bool origin = self->authority == ORIGIN && !self->served.some;
    bool served = self->authority == SERVED && self->served.some && self->sites.count == 0;
    if (!origin && !served)
        return refuse(error, self->name, COLLECTION_REFUSAL_AUTHORITY);
    if (served) {
        const struct served_part *part = &self->served.value;
        if (part->field_pointers.count > ROW_FIELDS)
            return refuse(error, self->name, COLLECTION_REFUSAL_TOO_LARGE);
        EACH (pointer, part->field_pointers)
            if (pointer->length > MAX_COUNT)
                return refuse(error, self->name, COLLECTION_REFUSAL_TOO_LARGE);
        bool all_blank = part->field_pointers.count > 0;
        EACH (pointer, part->field_pointers)
            if (pointer->length > 0)
                all_blank = false;
        if (all_blank)
            return refuse(error, self->name, COLLECTION_REFUSAL_SOURCE);
    }
    if (!order_is(self->order, KEY_ASCENDING)
        && !(self->authority == SERVED && collection_declaration_is_in_served_order(self))
        && (!projected || !collection_declaration_projected_order(self).some))
        return refuse(error, self->name, COLLECTION_REFUSAL_ORDER);
    if (!isfinite(self->pitch) || self->pitch <= 0.0)
        return refuse(error, self->name, COLLECTION_REFUSAL_PITCH);
    if (self->sites.count > MAX_COUNT || self->entities.count > ROW_FIELDS)
        return refuse(error, self->name, COLLECTION_REFUSAL_TOO_LARGE);
    EACH (entity, self->entities)
        if (entity->length > MAX_COUNT)
            return refuse(error, self->name, COLLECTION_REFUSAL_TOO_LARGE);
    return true;
}

// Declaration::read_block for a block read with the EXTENDED form, which every decoder here uses.
static bool declaration_read_block(struct u8_list bytes, uint64_t digest, bool projected,
                                   struct collection_declaration *out, struct collection_error *error) {
    struct bytes_reader reader = bytes_reader_new(bytes);
    struct plan_error e = {};
    uint8_t count;
    if (!bytes_reader_u8(&reader, &count, &e))
        return format_fail(error, e);
    if (count == 0)
        return format_fail(error, (struct plan_error){.kind = PLAN_ERROR_BAD_COUNT, .bad_count = 0});
    struct slice name;
    if (!bytes_reader_str(&reader, &name, &e))
        return format_fail(error, e);
    if (!projected && digest == ORIGIN_ORDER_DIGEST) {
        *error = (struct collection_error){.kind = COLLECTION_ERROR_PRODUCT_LINKS, .product_links = {name}};
        return false;
    }
    if (count != 1)
        return refuse(error, name, COLLECTION_REFUSAL_COUNT);
    struct collection_declaration declaration = {};
    if (!collection_declaration_read_fields(&reader, name, (struct served_part_option){}, &declaration, &e))
        return refuse_declaration(error, name, e);
    bool extended = digest == SERVED_EXTENDED_DIGEST;
    if (digest == SERVED_DIGEST || extended) {
        struct served_part part = {};
        if (!served_part_read_fields(&reader, extended, &part, &e))
            return refuse_declaration(error, name, e);
        if (extended != served_part_is_extended(&part, declaration.order))
            return refuse(error, name, COLLECTION_REFUSAL_AUTHORITY);
        declaration.served = (struct served_part_option){.some = true, .value = part};
    }
    if (!bytes_reader_is_empty(&reader))
        return refuse_declaration(error, name,
                                  (struct plan_error){.kind = PLAN_ERROR_TRAILING_BYTES,
                                                      .trailing_bytes = bytes_reader_remaining(&reader)});
    if (!declaration_validate(&declaration, projected, error))
        return false;
    bool origin_order = digest == ORIGIN_ORDER_DIGEST;
    if ((digest == DIGEST || origin_order) && origin_order != !order_is(declaration.order, KEY_ASCENDING))
        return refuse(error, name, COLLECTION_REFUSAL_ORDER);
    *out = declaration;
    return true;
}

// The field of a composite key's part, and the load of it for `collection_composite_key_unit`.
struct composite_key_parts {
    const struct plan *plan;
    uint32_t field[2];
    uint16_t index[2];
};

// collection.rs:884-889
static bool composite_key_load(void *context, struct asm_ *asm_, size_t part, bool *out) {
    const struct composite_key_parts *parts = context;
    asm__field(asm__load_item(asm_, 0), parts->index[part]);
    *out = plan_type(parts->plan, plan_field(parts->plan, parts->field[part])->ty)->kind == TYPE_KIND_STRING;
    return true;
}

// `instruction(&mut code, &mut 0)`: the next instruction and its jump target, if any.
static struct opcode_u32_option_pair_option next_instruction(struct bytes_reader *code) {
    uint32_t visits = 0;
    return collection_instruction(code, &visits);
}

// collection.rs:576-630
// Decode a collection with the reader selected by its links; `projected` admits an order of its own.
static bool decode_product(struct u8_list bytes, enum collection_admission admission, bool projected,
                           struct collection_plan *out, struct collection_error *error) {
    struct bytes_reader reader = bytes_reader_new(bytes);
    struct plan_error wrong;
    struct u8_list magic, block, body;
    if (!bytes_reader_bytes(&reader, 4, &magic, &wrong))
        return format_fail(error, wrong);
    if (memcmp(magic.at, COLLECTION_MAGIC->at, 4))
        return format_fail(error, (struct plan_error){.kind = PLAN_ERROR_BAD_MAGIC});
    uint64_t digest;
    if (!bytes_reader_u64(&reader, &digest, &wrong))
        return format_fail(error, wrong);
    if (digest != DIGEST && digest != ORIGIN_ORDER_DIGEST && digest != SERVED_DIGEST
        && digest != SERVED_EXTENDED_DIGEST)
        return format_fail(error, (struct plan_error){.kind = PLAN_ERROR_FORMAT_DIGEST_MISMATCH,
                                                      .format_digest_mismatch = {DIGEST, digest}});
    uint32_t length;
    if (!bytes_reader_u32(&reader, &length, &wrong) || !bytes_reader_bytes(&reader, length, &block, &wrong))
        return format_fail(error, wrong);
    struct collection_declaration declaration;
    TRY((projected ? collection_declaration_read_block_true_true
                   : collection_declaration_read_block_true_false)(block, digest, &declaration, error));
    if (admission == COLLECTION_ADMISSION_NO_PORT)
        return refuse(error, declaration.name, COLLECTION_REFUSAL_NO_PORT);
    if (admission == COLLECTION_ADMISSION_IN_PLACE)
        return refuse(error, declaration.name, COLLECTION_REFUSAL_REPLACE_WHOLE);
    if (!bytes_reader_u32(&reader, &length, &wrong) || !bytes_reader_bytes(&reader, length, &body, &wrong))
        return format_fail(error, wrong);
    if (!bytes_reader_is_empty(&reader))
        return format_fail(error, (struct plan_error){.kind = PLAN_ERROR_TRAILING_BYTES,
                                                      .trailing_bytes = bytes_reader_remaining(&reader)});
    struct body_body wire;
    if (!body_body_read(body, &wire, &wrong))
        return format_fail(error, wrong);
    size_t at;
    TRY((projected ? body_body_check_true_true : body_body_check_true_false)(&wire, &declaration,
                                                                             COLLECTION_EACH, &at, error));
    struct u8_list ordinary = COPY(body);
    ordinary.at[at] = REGION_KIND_EACH;
    struct plan plan;
    if (!plan_decode_admitted(ordinary, BODY_TABLES, &plan, &wrong))
        return format_fail(error, wrong);
    TRY(collection_declaration_check_decoded(&declaration, &plan, wire.code, collection_set_check, error));
    *out = (struct collection_plan){
        .plan = plan,
        .declaration = declaration,
        .projected = projected ? collection_declaration_projected_order(&declaration)
                               : (struct u32_bool_pair_option){},
    };
    return true;
}
bool collection_plan_decode_product_true_false_true(struct u8_list bytes, enum collection_admission admission,
                                                    struct collection_plan *out,
                                                    struct collection_error *error) {
    return decode_product(bytes, admission, false, out, error);
}
bool collection_plan_decode_product_true_true_true(struct u8_list bytes, enum collection_admission admission,
                                                   struct collection_plan *out,
                                                   struct collection_error *error) {
    return decode_product(bytes, admission, true, out, error);
}

// collection.rs:639-641
const struct plan *collection_plan_plan(const struct collection_plan *self) {
    return &self->plan;
}

// collection.rs:644-646
const struct collection_declaration *collection_plan_declaration(const struct collection_plan *self) {
    return &self->declaration;
}

// collection.rs:659-661
struct account_partition_option collection_plan_account_partition(const struct collection_plan *self) {
    return self->account;
}

// collection.rs:712-714
// Whether an origin uses the projected order encoding.
static bool collection_declaration_has_projected_order(const struct collection_declaration *self) {
    return self->authority == ORIGIN && !order_is(self->order, KEY_ASCENDING);
}

// collection.rs:718-725
struct u32_bool_pair_option collection_declaration_projected_order(
    const struct collection_declaration *self) {
    if (!collection_declaration_has_projected_order(self))
        return (struct u32_bool_pair_option){};
    struct bytes_reader reader = bytes_reader_new(self->order);
    struct origin_order order = {};
    struct plan_error ignored = {};
    if (!origin_order_read_fields(&reader, &order, &ignored))
        return (struct u32_bool_pair_option){};
    if (!bytes_reader_is_empty(&reader) || (order.field == self->key && !order.descending))
        return (struct u32_bool_pair_option){};
    return (struct u32_bool_pair_option){.some = true, .value = {order.field, order.descending}};
}

// collection.rs:742-744
// Whether this plan takes its window in stored reply order.
bool collection_declaration_is_in_served_order(const struct collection_declaration *self) {
    return order_is(self->order, SERVED_ORDER);
}

// collection.rs:746-788
static bool collection_declaration_read_block_true_false(struct u8_list bytes, uint64_t digest,
                                                         struct collection_declaration *out,
                                                         struct collection_error *error) {
    return declaration_read_block(bytes, digest, false, out, error);
}

// collection.rs:746-788
static bool collection_declaration_read_block_true_true(struct u8_list bytes, uint64_t digest,
                                                        struct collection_declaration *out,
                                                        struct collection_error *error) {
    return declaration_read_block(bytes, digest, true, out, error);
}

// collection.rs:790-825
bool collection_declaration_validate_false(const struct collection_declaration *self,
                                           struct collection_error *error) {
    return declaration_validate(self, false, error);
}

// collection.rs:790-825
bool collection_declaration_validate_true(const struct collection_declaration *self,
                                          struct collection_error *error) {
    return declaration_validate(self, true, error);
}

// collection.rs:827-1006
bool collection_declaration_check_decoded(const struct collection_declaration *self, const struct plan *plan,
                                          struct u8_list wire_code,
                                          bool (*sets)(const struct collection_declaration *,
                                                       const struct plan *, const struct write_site *,
                                                       uint32_t *, struct collection_error *error),
                                          struct collection_error *error) {
    // EXTENDED is true for every decoder that reaches this check, so its EXTENDED branches are taken.
    const struct regions_row *repeat = plan_region(plan, self->region);
    if (!repeat->parent.some)
        return refuse(error, self->name, COLLECTION_REFUSAL_REGION);
    struct nodes_row list = plan_node(plan, repeat->parent.value);
    bool virtualized = false;
    bool matching_pitch = false;
    for (uint32_t id = list.bindings.start; id < list.bindings.start + list.bindings.len; id++) {
        struct bindings_row binding = plan_binding(plan, id);
        if (binding.kind != BINDING_KIND_PROP)
            continue;
        struct u8_list code = plan_code_at(plan, binding.expr);
        if (binding.id == VIRTUALIZED_PROP) {
            const uint8_t bool_true[3] = {OPCODE_BOOL, 1, OPCODE_RETURN};
            virtualized = code_equals(code, bool_true, 3);
        } else if (binding.id == ESTIMATED_ITEM_HEIGHT_PROP) {
            matching_pitch = code_is_pitch(code, self->pitch);
        }
    }
    if (!virtualized || !u32_option_equal(repeat->arm, list.arm))
        return refuse(error, self->name, COLLECTION_REFUSAL_REGION);
    if (!matching_pitch)
        return refuse(error, self->name, COLLECTION_REFUSAL_PITCH);

    uint32_t fields_start = plan_type(plan, self->shape)->fields.start;
    uint32_t key_delta = self->key - fields_start;
    if (key_delta > UINT16_MAX)
        return refuse(error, self->name, COLLECTION_REFUSAL_REGION);
    uint16_t key_index = (uint16_t)key_delta;
    const uint8_t empty_list_subject[6] = {OPCODE_LIST, 0, 0, 0, 0, OPCODE_RETURN};
    if (!code_equals(plan_code_at(plan, repeat->subject), empty_list_subject, 6))
        return refuse(error, self->name, COLLECTION_REFUSAL_REGION);

    struct u8_list repeat_key = plan_code_at(plan, repeat->key);
    bool key_matches;
    if (self->served.some && self->served.value.second_key.some) {
        uint32_t second = self->served.value.second_key.value;
        uint32_t second_delta = second - fields_start;
        if (second_delta > UINT16_MAX)
            return refuse(error, self->name, COLLECTION_REFUSAL_REGION);
        struct str_id colon = {};
        bool has_colon = false;
        for (uint32_t i = 0; i < plan->strings.count && !has_colon; i++)
            if (slice_is(plan->strings.at[i], ":")) {
                colon.value = i;
                has_colon = true;
            }
        if (!has_colon)
            return refuse(error, self->name, COLLECTION_REFUSAL_REGION);
        struct composite_key_parts parts = {plan, {self->key, second}, {key_index, (uint16_t)second_delta}};
        struct asm_ key = asm__new();
        if (!collection_composite_key_unit(&key, colon, composite_key_load, &parts))
            return refuse(error, self->name, COLLECTION_REFUSAL_REGION);
        key_matches = u8_list_equal(repeat_key, asm__finish(key));
    } else {
        const uint8_t expected[7] = {
            OPCODE_LOAD_ITEM, 0, 0, OPCODE_FIELD, (uint8_t)key_index, (uint8_t)(key_index >> 8),
            OPCODE_RETURN};
        key_matches = code_equals(repeat_key, expected, 7);
    }
    if (!key_matches)
        return refuse(error, self->name, COLLECTION_REFUSAL_REGION);

    uint32_t start = 0;
    bool has_previous = false;
    uint32_t previous = 0;
    struct write_site_list sites = write_site_list_read(self->sites);
    while (start < sites.count) {
        uint32_t action = sites.at[start].action;
        uint32_t end = start + 1;
        while (end < sites.count && sites.at[end].action == action)
            end++;
        if (has_previous && action <= previous)
            return refuse(error, self->name, COLLECTION_REFUSAL_STATEMENT);
        has_previous = true;
        previous = action;
        struct u8_list body = plan_code_at(plan, plan_action(plan, action)->body);
        struct bytes_reader code = bytes_reader_new(body);
        // A marker inside an inline callback body would run with the callback in
        // progress; one at the body's end runs after it.
        size_t callback_end = 0;
        for (uint32_t i = start; i < end; i++) {
            const struct write_site *site = &sites.at[i];
            size_t offset = site->statement_offset;
            while (bytes_reader_position(&code) < offset) {
                struct opcode_u32_option_pair_option next = next_instruction(&code);
                if (!next.some)
                    return refuse(error, self->name, COLLECTION_REFUSAL_STATEMENT);
                enum opcode op = next.value.first;
                if (op == OPCODE_MAP || op == OPCODE_FILTER) {
                    size_t target = next.value.second.some ? next.value.second.value : 0;
                    if (target > callback_end)
                        callback_end = target;
                }
            }
            if (bytes_reader_position(&code) != offset || offset < callback_end)
                return refuse(error, self->name, COLLECTION_REFUSAL_STATEMENT);
            struct opcode_u32_option_pair_option result = next_instruction(&code);
            if (!result.some || (result.value.first != OPCODE_UNIT && result.value.first != OPCODE_NONE))
                return refuse(error, self->name, COLLECTION_REFUSAL_STATEMENT);
            bool has_result = result.value.first == OPCODE_NONE;
            struct opcode_u32_option_pair_option pop = next_instruction(&code);
            bool bind_local = pop.some && pop.value.first == OPCODE_BIND_LOCAL && has_result
                              && site->operation == COLLECTION_OPERATION_ADD;
            if (!pop.some || (pop.value.first != OPCODE_POP && !bind_local))
                return refuse(error, self->name, COLLECTION_REFUSAL_STATEMENT);
            if (has_result != site->result.some)
                return refuse(error, self->name, COLLECTION_REFUSAL_RESULT_SLOT);
        }
        start = end;
    }

    struct u32_u32_pair arguments = {};
    if (!collection_declaration_check_arguments(self, plan, wire_code, sets, &arguments, error))
        return false;

    if (!collection_is_bool_slot(plan, self->pending, true)
        || !collection_is_bool_slot(plan, self->current, false)
        || !collection_is_outcome_slot(plan, self->failure))
        return refuse(error, self->name, COLLECTION_REFUSAL_STATUS_SLOT);
    EACH (site, write_site_list_read(self->sites))
        if (site->result.some && site->pending.some
            && (!collection_is_outcome_slot(plan, site->result.value)
                || !collection_is_bool_slot(plan, site->pending.value, false)))
            return refuse(error, self->name, COLLECTION_REFUSAL_RESULT_SLOT);

    struct fields_range fields = plan_type(plan, self->shape)->fields;
    if (self->entities.count != fields.len)
        return refuse(error, self->name, COLLECTION_REFUSAL_SHAPE);
    bool served = self->served.some;
    for (uint32_t id = fields.start; id < fields.start + fields.len; id++)
        if (!collection_row_field(plan, plan_field(plan, id)->ty, served).some)
            return refuse(error, self->name, COLLECTION_REFUSAL_SHAPE);

    if (self->served.some) {
        const struct served_part *part = &self->served.value;
        // The source answers a list of the collection's rows, and nothing else, and its
        // name names this one request: no other fetch row shares it.
        if (part->source >= plan->fetches.count)
            return refuse(error, self->name, COLLECTION_REFUSAL_SOURCE);
        const struct fetches_row *fetch = &plan->fetches.at[part->source];
        if (slice_is(plan_str(plan, fetch->body), "graphql")
            && !collection_served_graphql_pointer(plan_str(plan, fetch->pointer)))
            return refuse(error, self->name, COLLECTION_REFUSAL_SOURCE);
        const struct sources_row *source =
            fetch->source < plan->sources.count ? &plan->sources.at[fetch->source] : NULL;
        const struct types_row *answers =
            (source && source->ty < plan->types.count) ? &plan->types.at[source->ty] : NULL;
        if (!answers || answers->kind != TYPE_KIND_LIST || !answers->elem.some
            || answers->elem.value != self->shape)
            return refuse(error, self->name, COLLECTION_REFUSAL_SOURCE);
        struct slice name = plan_str(plan, source->name);
        size_t named_alike = 0;
        for (uint32_t i = 0; i < plan->fetches.count; i++) {
            uint32_t other = plan->fetches.at[i].source;
            if (other < plan->sources.count
                && slice_equal(plan_str(plan, plan->sources.at[other].name), name))
                named_alike++;
        }
        if (named_alike != 1)
            return refuse(error, self->name, COLLECTION_REFUSAL_SOURCE);
        const struct slice_list *pointers = &part->field_pointers;
        if (pointers->count > 0
            && (pointers->count != fields.len
                || collection_invalid_field_pointer(plan, self->shape, *pointers).some))
            return refuse(error, self->name, COLLECTION_REFUSAL_SOURCE);
    }
    return true;
}
