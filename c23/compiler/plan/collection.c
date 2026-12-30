// plan/src/collection.rs
#include "../lower/lower.h"

// The union of the BASE, REFUSAL, LIVE, TIMEOUT and DEFAULT masks of table_id. The masks are extern,
// so the union is written out as the generator writes the masks.
const unsigned __int128 BODY_TABLES = (unsigned __int128)0x0000000000005f95 << 64 | 0x00007fffffffffff;

static bool collection_plan_encode_with(const struct plan *plan,
                                        struct collection_declaration_list declarations,
                                        bool (*sets)(const struct collection_declaration *,
                                                     const struct plan *, const struct write_site *,
                                                     uint32_t *, struct collection_error *error),
                                        struct u8_list *out, struct collection_error *error);

// collection.rs:94-101
struct u8_list collection_encode_origin_order(uint32_t key, uint32_t field, bool descending) {
    if (field == key && !descending)
        return LIST_OF(struct u8_list, KEY_ASCENDING);
    struct bytes_writer writer = {};
    origin_order_write_fields(&(struct origin_order){field, descending}, &writer);
    return bytes_writer_into_vec(writer);
}

// collection.rs:138-140
bool served_part_is_extended(const struct served_part *self, struct u8_list order) {
    return self->second_key.some || self->field_pointers.count
           || (order.count == 1 && order.at[0] == SERVED_ORDER);
}

// collection.rs:147-153
bool collection_served_graphql_pointer(struct slice path) {
    struct slice rest;
    if (!slice_strip_prefix(path, TEXT("/"), &rest))
        return false;
    struct slice root;
    if (!slice_split_once(rest, TEXT("/"), &root, nullptr))
        root = rest;
    if (!root.length || slice_is(root, "errors"))
        return false;
    for (uint32_t i = 0; i < root.length; i++)
        if (!is_ascii_digit((uint8_t)root.at[i]))
            return true;
    return false;
}

// collection.rs:156-172
struct slice_option collection_unescape_pointer_token(struct slice token) {
    if (slice_find(token, TEXT("~"), 0) == NONE)
        return (struct slice_option){true, token};
    struct slice_list parts = slice_split(token, TEXT("~"));
    struct builder b = {};
    put(&b, parts.at[0]);
    for (uint32_t i = 1; i < parts.count; i++) {
        struct slice part = parts.at[i];
        if (!part.length)
            return (struct slice_option){};
        switch (part.at[0]) {
        case '0':
            put_byte(&b, '~');
            break;
        case '1':
            put_byte(&b, '/');
            break;
        default:
            return (struct slice_option){};
        }
        put(&b, slice_from(part, 1));
    }
    return (struct slice_option){true, built(&b)};
}

// collection.rs:176-188
struct slice_list_option collection_parse_field_pointer(struct slice p) {
    struct slice rest;
    if (!slice_strip_prefix(p, TEXT("/"), &rest))
        return (struct slice_list_option){};
    struct slice_list segments = slice_split(rest, TEXT("/"));
    if (segments.count > FIELD_POINTER_DEPTH)
        return (struct slice_list_option){};
    struct slice_list out = {};
    EACH (segment, segments) {
        struct slice_option token = collection_unescape_pointer_token(*segment);
        if (!token.some)
            return (struct slice_list_option){};
        PUSH(&out, token.value);
    }
    return (struct slice_list_option){true, out};
}

// collection.rs:191-227
// A token run of one path: the tokens `start..end` of the field's pointer, its kind and its slot.
struct field_path {
    uint32_t start, end;
    enum type_kind kind;
    uint32_t slot;
};
LIST(field_path_list, struct field_path);

// Whether the first tokens of `a` equal those of `b`, when `a` is no longer than `b`.
static bool token_run_prefix(struct slice_list tokens, struct field_path a, struct field_path b) {
    uint32_t na = a.end - a.start;
    if (na > b.end - b.start)
        return false;
    for (uint32_t i = 0; i < na; i++)
        if (!slice_equal(tokens.at[a.start + i], tokens.at[b.start + i]))
            return false;
    return true;
}

// Orders two token runs as the slices of their tokens compare: token by token, then by length.
static int token_run_compare(struct slice_list tokens, struct field_path a, struct field_path b) {
    uint32_t na = a.end - a.start, nb = b.end - b.start;
    for (uint32_t i = 0; i < na && i < nb; i++) {
        int order = slice_compare(tokens.at[a.start + i], tokens.at[b.start + i]);
        if (order)
            return order;
    }
    return (na > nb) - (na < nb);
}

static int field_path_order(void *context, const void *a, const void *b) {
    return token_run_compare(*(const struct slice_list *)context, *(const struct field_path *)a,
                             *(const struct field_path *)b);
}

struct size_option collection_invalid_field_pointer(const struct plan *plan, uint32_t shape,
                                                    struct slice_list pointers) {
    struct u32_list fields = fields_range_iter(plan_type(plan, shape)->fields);
    struct slice_list tokens = {};
    struct field_path_list paths = {};
    for (uint32_t slot = 0; slot < fields.count && slot < pointers.count; slot++) {
        const struct fields_row *field = plan_field(plan, fields.at[slot]);
        uint32_t start = tokens.count;
        struct slice ptr = pointers.at[slot];
        if (!ptr.length) {
            PUSH(&tokens, plan_str(plan, field->name));
        } else {
            struct slice rest;
            if (!slice_strip_prefix(ptr, TEXT("/"), &rest))
                return (struct size_option){true, slot};
            struct slice_list segments = slice_split(rest, TEXT("/"));
            if (segments.count > FIELD_POINTER_DEPTH)
                return (struct size_option){true, slot};
            EACH (segment, segments) {
                struct slice_option token = collection_unescape_pointer_token(*segment);
                if (!token.some)
                    return (struct size_option){true, slot};
                PUSH(&tokens, token.value);
            }
        }
        struct type_kind_bool_pair_option kind = collection_row_field(plan, field->ty, true);
        if (!kind.some)
            return (struct size_option){};
        PUSH(&paths, ((struct field_path){start, tokens.count, kind.value.first, slot}));
    }
    SORT_WITH(&paths, field_path_order, &tokens);
    for (uint32_t i = 1; i < paths.count; i++) {
        struct field_path a = paths.at[i - 1], b = paths.at[i];
        bool same = a.end - a.start == b.end - b.start && token_run_prefix(tokens, a, b);
        bool shorter = a.end - a.start < b.end - b.start && token_run_prefix(tokens, a, b);
        if ((same && a.kind != b.kind) || shorter)
            return (struct size_option){true, pointers.at[b.slot].length ? b.slot : a.slot};
    }
    return (struct size_option){};
}

// collection.rs:324-326
struct collection_error collection_error_from_plan_error(struct plan_error error) {
    return (struct collection_error){.kind = COLLECTION_ERROR_FORMAT, .format = error};
}

static void put_collection_head(struct builder *b, struct slice name) {
    put(b, TEXT("collection "));
    put_text_debug(b, name);
    put(b, TEXT(": "));
}

// collection.rs:330-387
void collection_error_put(struct builder *b, const struct collection_error *self) {
    if (self->kind == COLLECTION_ERROR_FORMAT) {
        plan_error_put(b, &self->format);
        return;
    }
    if (self->kind == COLLECTION_ERROR_PRODUCT_LINKS) {
        put_collection_head(b, self->product_links.name);
        put(b, TEXT("regenerate its product links from the admitted plan"));
        return;
    }
    struct slice name = self->collection.name;
    const struct collection_refusal *reason = &self->collection.reason;
    struct slice fix = {};
    switch (reason->kind) {
    case COLLECTION_REFUSAL_COUNT:
        fix = TEXT("declare exactly one collection");
        break;
    case COLLECTION_REFUSAL_NAME:
        fix = TEXT("supply a nonempty collection name within the wire limit");
        break;
    case COLLECTION_REFUSAL_AUTHORITY:
        fix = TEXT("use origin authority, or served authority with its source and no writes");
        break;
    case COLLECTION_REFUSAL_ORDER:
        fix = TEXT(
            "use `order (field asc)` or `order (field desc)` with one required string or number field on an "
            "origin. Use ascending key on a served collection, or `order served` to keep reply order");
        break;
    case COLLECTION_REFUSAL_PITCH:
        fix = TEXT("use the list's finite positive literal estimated item height");
        break;
    case COLLECTION_REFUSAL_SHAPE:
        fix = TEXT("reference a record type in the plan");
        break;
    case COLLECTION_REFUSAL_KEY:
        fix = TEXT(
            "reference an unrestricted string field of the collection record (a served collection's may be a "
            "number)");
        break;
    case COLLECTION_REFUSAL_REGION:
        fix = TEXT("reference a repeated region in the same arm as its parent list with virtualized=true");
        break;
    case COLLECTION_REFUSAL_ACTION:
        fix = TEXT("reference an action in the plan");
        break;
    case COLLECTION_REFUSAL_STATEMENT:
        fix = TEXT("supply a distinct write marker within the action body");
        break;
    case COLLECTION_REFUSAL_ARGUMENT:
        fix = TEXT("reference a whole argument expression in the code pool");
        break;
    case COLLECTION_REFUSAL_RESULT_SLOT:
        fix = TEXT("bind a named write to a dedicated root pending and option<Failure> pair");
        break;
    case COLLECTION_REFUSAL_STATUS_SLOT:
        fix = TEXT("bind collection status to dedicated root opening, current and option<Failure> slots");
        break;
    case COLLECTION_REFUSAL_BODY_GUARD:
        fix = TEXT("re-encode the collection operation with its declaration");
        break;
    case COLLECTION_REFUSAL_TOO_LARGE:
        fix = TEXT("reduce the declaration or inner plan to fit the envelope");
        break;
    case COLLECTION_REFUSAL_NO_PORT:
        fix = TEXT("select a target with a collection port");
        break;
    case COLLECTION_REFUSAL_REPLACE_WHOLE:
        fix = TEXT("replace the whole collection plan");
        break;
    case COLLECTION_REFUSAL_SET_FIELDS:
        fix =
            TEXT("build a set's argument as a record of the key, then one or more other fields of the row in "
                 "ascending order");
        break;
    case COLLECTION_REFUSAL_ACCOUNT_POLICY:
        fix = TEXT("use `partition account keep-sealed`");
        break;
    case COLLECTION_REFUSAL_ACCOUNT_SOURCE:
        fix = TEXT("declare `resource account = exactAccount() as shape Account` in the root component");
        break;
    case COLLECTION_REFUSAL_ACCOUNT_PROJECTION:
        fix = TEXT(
            "give `exactAccount()` a record containing only its public string fields: state, subject and "
            "error");
        break;
    case COLLECTION_REFUSAL_ACCOUNT_FETCH:
        put_collection_head(b, name);
        put(b, TEXT("remove the HTTP source declaration for the host account source `"));
        put(b, reason->account_fetch);
        put_byte(b, '`');
        return;
    case COLLECTION_REFUSAL_DECLARATION:
        put_collection_head(b, name);
        put(b, TEXT("re-encode the declaration ("));
        plan_error_put(b, &reason->declaration);
        put_byte(b, ')');
        return;
    case COLLECTION_REFUSAL_SOURCE:
        fix = TEXT("reference the request of a declared source that answers a list of the collection's rows");
        break;
    }
    put_collection_head(b, name);
    put(b, fix);
}

// collection.rs:396-417
bool collection_composite_key_lower_error(struct asm_ *asm_, struct str_id colon,
                                          bool (*load)(void *context, struct asm_ *, size_t, bool *out,
                                                       struct lower_error *error),
                                          void *context, struct lower_error *error) {
    bool text;
    TRY(load(context, asm_, 0, &text, error));
    asm__call(asm_, STDLIB_TO_STRING);
    asm__call(asm_, STDLIB_LENGTH);
    asm__call(asm_, STDLIB_TO_STRING);
    asm__str(asm_, colon);
    asm__simple(asm_, OPCODE_CONCAT);
    for (size_t part = 0; part < 2; part++) {
        TRY(load(context, asm_, part, &text, error));
        if (!text)
            asm__call(asm_, STDLIB_TO_STRING);
        asm__simple(asm_, OPCODE_CONCAT);
        if (part == 0) {
            asm__str(asm_, colon);
            asm__simple(asm_, OPCODE_CONCAT);
        }
    }
    return true;
}

// The unit-error load of the composite key as the lower-error load, which it never fails.
struct composite_key_unit_load {
    bool (*load)(void *context, struct asm_ *, size_t, bool *out);
    void *context;
};

static bool composite_key_unit_adapter(void *context, struct asm_ *asm_, size_t part, bool *out,
                                       struct lower_error *error) {
    (void)error;
    const struct composite_key_unit_load *unit = context;
    return unit->load(unit->context, asm_, part, out);
}

// collection.rs:396-417
bool collection_composite_key_unit(struct asm_ *asm_, struct str_id colon,
                                   bool (*load)(void *context, struct asm_ *, size_t, bool *out),
                                   void *context) {
    struct composite_key_unit_load unit = {load, context};
    struct lower_error ignored = {};
    return collection_composite_key_lower_error(asm_, colon, composite_key_unit_adapter, &unit, &ignored);
}

// collection.rs:419-424
struct collection_error collection_named(struct slice name, struct collection_refusal reason) {
    return (struct collection_error){.kind = COLLECTION_ERROR_COLLECTION, .collection = {name, reason}};
}

// collection.rs:443-448
bool collection_plan_equal(const struct collection_plan *self, const struct collection_plan *other) {
    bool paging = self->paging && other->paging ? paging_equal(self->paging, other->paging)
                                                : self->paging == other->paging;
    return plan_equal(&self->plan, &other->plan)
           && collection_declaration_equal(&self->declaration, &other->declaration)
           && account_partition_option_equal(self->account, other->account) && paging;
}

// collection.rs:463-479
bool collection_plan_from_plan(struct plan plan, struct collection_declaration declaration,
                               struct collection_plan_u8_list_pair *out, struct collection_error *error) {
    struct collection_declaration_list declarations = {&declaration, 1, 1};
    struct u8_list bytes;
    TRY(collection_plan_encode(&plan, declarations, &bytes, error));
    out->first = (struct collection_plan){
        .plan = plan,
        .declaration = declaration,
        .projected = collection_declaration_projected_order(&declaration),
    };
    out->second = bytes;
    return true;
}

// collection.rs:483-485
bool collection_plan_encode(const struct plan *plan, struct collection_declaration_list declarations,
                            struct u8_list *out, struct collection_error *error) {
    return collection_plan_encode_with(plan, declarations, collection_set_check, out, error);
}

// collection.rs:487-543
static bool collection_plan_encode_with(const struct plan *plan,
                                        struct collection_declaration_list declarations,
                                        bool (*sets)(const struct collection_declaration *,
                                                     const struct plan *, const struct write_site *,
                                                     uint32_t *, struct collection_error *error),
                                        struct u8_list *out, struct collection_error *error) {
    if (!declarations.count) {
        *error = collection_error_from_plan_error(
            (struct plan_error){.kind = PLAN_ERROR_BAD_COUNT, .bad_count = 0});
        return false;
    }
    const struct collection_declaration *first = declarations.at;
    if (declarations.count != 1) {
        *error = collection_named(first->name, (struct collection_refusal){.kind = COLLECTION_REFUSAL_COUNT});
        return false;
    }
#if PLAN_ACCOUNT_WORK
    if (!first->sites.work)
        declarations.at[0].sites.work = NEW(struct write_site_work);
    atomic_fetch_add_explicit(&first->sites.work->encodes, 1, memory_order_relaxed);
#endif
    TRY(collection_declaration_validate_true(first, error));
    if (plan->snapshot_entry.length) {
        *error = collection_error_from_plan_error((struct plan_error){.kind = PLAN_ERROR_WRONG_ENTRY});
        return false;
    }
    if (slice_is(plan->surface, "terminal")) {
        *error = collection_error_from_plan_error((struct plan_error){
            .kind = PLAN_ERROR_WRONG_SURFACE, .wrong_surface = {TEXT("terminal"), TEXT("gui")}});
        return false;
    }
    struct u8_list body = plan_encode(plan);
    struct body_body wire;
    struct plan_error plan_failure;
    if (!body_body_read(body, &wire, &plan_failure)) {
        *error = collection_error_from_plan_error(plan_failure);
        return false;
    }
    size_t at;
    TRY(body_body_check_true_true(&wire, first, REGION_KIND_EACH, &at, error));
    if (!plan_validate(plan, &plan_failure)) {
        *error = collection_error_from_plan_error(plan_failure);
        return false;
    }
    TRY(collection_declaration_check_decoded(first, plan, wire.code, sets, error));
    body.at[at] = COLLECTION_EACH;

    struct bytes_writer block = {};
    bytes_writer_u8(&block, 1);
    bytes_writer_string(&block, first->name);
    collection_declaration_write_fields(first, &block);
    uint64_t digest = DIGEST;
    if (first->served.some) {
        bool extended = served_part_is_extended(&first->served.value, first->order);
        served_part_write_fields(&first->served.value, &block, extended);
        digest = extended ? SERVED_EXTENDED_DIGEST : SERVED_DIGEST;
    } else if (!(first->order.count == 1 && first->order.at[0] == KEY_ASCENDING)) {
        digest = ORIGIN_ORDER_DIGEST;
    }
    struct u8_list block_bytes = bytes_writer_into_vec(block);
    struct bytes_writer envelope = bytes_writer_with_capacity(20 + block_bytes.count + body.count);
    for (size_t i = 0; i < 4; i++)
        bytes_writer_u8(&envelope, COLLECTION_MAGIC->at[i]);
    bytes_writer_u64(&envelope, digest);
    struct u8_list parts[] = {block_bytes, body};
    for (size_t i = 0; i < 2; i++) {
        if (parts[i].count > UINT32_MAX) {
            *error = collection_named(first->name,
                                      (struct collection_refusal){.kind = COLLECTION_REFUSAL_TOO_LARGE});
            return false;
        }
        bytes_writer_u32(&envelope, (uint32_t)parts[i].count);
        bytes_writer_bytes(&envelope, parts[i]);
    }
    *out = bytes_writer_into_vec(envelope);
    return true;
}

// collection.rs:557-559
bool collection_plan_decode_extended(struct u8_list bytes, enum collection_admission admission,
                                     struct collection_plan *out, struct collection_error *error) {
    return collection_plan_decode_product_true_true_true(bytes, admission, out, error);
}

// collection.rs:569-573
bool collection_plan_decode_served_extended(struct u8_list bytes, enum collection_admission admission,
                                            struct collection_plan *out, struct collection_error *error) {
    return collection_plan_decode_product_true_false_true(bytes, admission, out, error);
}
