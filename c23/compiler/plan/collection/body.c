// plan/src/collection/body.rs
#include "../plan.h"

static bool body_fail(struct plan_error e, struct plan_error *error) {
    *error = e;
    return false;
}

static bool body_skip(struct bytes_reader *reader, size_t n, struct plan_error *error) {
    struct u8_list skipped;
    return bytes_reader_bytes(reader, n, &skipped, error);
}

// The index of `bit` in `HEADER_SLOT_BITS`.
static bool header_slot_index(size_t bit, size_t *slot) {
    for (uint32_t i = 0; i < HEADER_SLOT_BITS.count; i++) {
        if (HEADER_SLOT_BITS.at[i] == bit) {
            *slot = i;
            return true;
        }
    }
    return false;
}

// The position of the lowest set bit of a nonzero value.
static uint8_t lowest_bit(unsigned __int128 x) {
    uint8_t i = 0;
    for (; (x & 1) == 0; x >>= 1)
        i++;
    return i;
}

// body.rs:27-197
bool body_body_read(struct u8_list bytes, struct body_body *out, struct plan_error *error) {
    struct bytes_reader reader = bytes_reader_new(bytes);
    struct u8_list magic;
    TRY(bytes_reader_bytes(&reader, 4, &magic, error));
    struct u8_x4 magic_bytes = {};
    for (uint32_t i = 0; i < 4; i++)
        magic_bytes.at[i] = magic.at[i];
    if (!u8_x4_equal(&magic_bytes, GENERATED_MAGIC))
        return body_fail((struct plan_error){.kind = PLAN_ERROR_BAD_MAGIC}, error);
    uint32_t version;
    TRY(bytes_reader_u32(&reader, &version, error));
    if (version != FORMAT_VERSION)
        return body_fail(
            (struct plan_error){.kind = PLAN_ERROR_UNSUPPORTED_VERSION, .unsupported_version = version},
            error);
    uint64_t digest;
    TRY(bytes_reader_u64(&reader, &digest, error));
    if (digest != FORMAT_DIGEST)
        return body_fail((struct plan_error){.kind = PLAN_ERROR_FORMAT_DIGEST_MISMATCH,
                                             .format_digest_mismatch = {FORMAT_DIGEST, digest}},
                         error);
    TRY(body_skip(&reader, 8, error)); // Kernel schema digest.
    size_t app_id_len;
    TRY(bytes_reader_count(&reader, &app_id_len, error));
    TRY(body_skip(&reader, app_id_len, error));
    uint8_t header_mask;
    TRY(bytes_reader_u8(&reader, &header_mask, error));
    uint8_t allowed_mask =
        (uint8_t)(((1u << OPT_HEADER_STRINGS.count) - 1) | HEADER_EXT_FEATURES | HEADER_COMPILER_IDENTITY);
    if ((header_mask & ~allowed_mask) != 0)
        return body_fail((struct plan_error){.kind = PLAN_ERROR_BAD_REFERENCE,
                                             .bad_reference = {TEXT("header"), 0, TEXT("header_mask")}},
                         error);
    struct u32_x3 header_slots = {{UINT32_MAX, UINT32_MAX, UINT32_MAX}};
    for (size_t bit = 0; bit < OPT_HEADER_STRINGS.count; bit++) {
        if ((header_mask & (1u << bit)) == 0)
            continue;
        size_t len = 4;
        if (OPT_HEADER_STRINGS.at[bit])
            TRY(bytes_reader_count(&reader, &len, error));
        struct u8_list field;
        TRY(bytes_reader_bytes(&reader, len, &field, error));
        size_t slot;
        if (header_slot_index(bit, &slot))
            header_slots.at[slot] = collection_word(field, 0);
    }
    if ((header_mask & HEADER_EXT_FEATURES) != 0) {
        uint64_t lo, hi;
        TRY(bytes_reader_u64(&reader, &lo, error));
        TRY(bytes_reader_u64(&reader, &hi, error));
        unsigned __int128 req_tables = lo | ((unsigned __int128)hi << 64);
        unsigned __int128 forbidden = req_tables & ~BODY_TABLES;
        if (forbidden != 0) {
            uint8_t id = lowest_bit(forbidden);
            return body_fail((struct plan_error){.kind = PLAN_ERROR_UNADMITTED_TABLE,
                                                 .unadmitted_table = {id, table_id_name(id)}},
                             error);
        }
        uint8_t opt_count;
        TRY(bytes_reader_u8(&reader, &opt_count, error));
        if (opt_count == 0 || opt_count > 128)
            return body_fail((struct plan_error){.kind = PLAN_ERROR_BAD_COUNT, .bad_count = opt_count},
                             error);
        for (uint32_t n = 0; n < opt_count; n++) {
            uint8_t tid;
            TRY(bytes_reader_u8(&reader, &tid, error));
            uint64_t dig;
            TRY(bytes_reader_u64(&reader, &dig, error));
            if (tid >= COUNT)
                return body_fail((struct plan_error){.kind = PLAN_ERROR_UNADMITTED_TABLE,
                                                     .unadmitted_table = {tid, TEXT("unknown")}},
                                 error);
            if ((BODY_TABLES & ((unsigned __int128)1 << tid)) == 0)
                return body_fail((struct plan_error){.kind = PLAN_ERROR_UNADMITTED_TABLE,
                                                     .unadmitted_table = {tid, table_id_name(tid)}},
                                 error);
            uint64_t expected = table_id_table_digest(tid);
            if (dig != expected)
                return body_fail(
                    (struct plan_error){.kind = PLAN_ERROR_TABLE_DIGEST_MISMATCH,
                                        .table_digest_mismatch = {table_id_name(tid), expected, dig}},
                    error);
        }
    }
    if ((header_mask & HEADER_COMPILER_IDENTITY) != 0)
        TRY(body_skip(&reader, 8, error));
    uint8_t pool_mask;
    TRY(bytes_reader_u8(&reader, &pool_mask, error));
    if ((pool_mask & ~0x07) != 0)
        return body_fail((struct plan_error){.kind = PLAN_ERROR_BAD_REFERENCE,
                                             .bad_reference = {TEXT("header"), 0, TEXT("pool_mask")}},
                         error);
    if ((pool_mask & 1) != 0) {
        size_t strings;
        TRY(bytes_reader_count(&reader, &strings, error));
        for (size_t i = 0; i < strings; i++) {
            size_t len;
            TRY(bytes_reader_count(&reader, &len, error));
            TRY(body_skip(&reader, len, error));
        }
    }
    struct u8_list code = {};
    if ((pool_mask & 2) != 0) {
        size_t n;
        TRY(bytes_reader_count(&reader, &n, error));
        TRY(bytes_reader_bytes(&reader, n, &code, error));
    }
    if ((pool_mask & 4) != 0) {
        size_t data_len;
        TRY(bytes_reader_count(&reader, &data_len, error));
        TRY(body_skip(&reader, data_len, error));
    }

    uint8_t table_count;
    TRY(bytes_reader_u8(&reader, &table_count, error));
    if (table_count > 128)
        return body_fail((struct plan_error){.kind = PLAN_ERROR_BAD_COUNT, .bad_count = table_count}, error);
    uint8_t dir_id[128] = {};
    uint32_t dir_count[128] = {};
    bool has_prev = false;
    uint8_t prev_id = 0;
    for (size_t i = 0; i < table_count; i++) {
        uint32_t entry;
        TRY(bytes_reader_u32(&reader, &entry, error));
        uint8_t id = entry >> 24;
        uint32_t count = entry & MAX_TABLE_ROWS;
        if (id >= COUNT)
            return body_fail((struct plan_error){.kind = PLAN_ERROR_UNADMITTED_TABLE,
                                                 .unadmitted_table = {id, TEXT("unknown")}},
                             error);
        if (count == 0)
            return body_fail((struct plan_error){.kind = PLAN_ERROR_BAD_COUNT, .bad_count = 0}, error);
        if (has_prev && id <= prev_id)
            return body_fail((struct plan_error){.kind = PLAN_ERROR_BAD_REFERENCE,
                                                 .bad_reference = {TEXT("directory"), id, TEXT("table_id")}},
                             error);
        has_prev = true;
        prev_id = id;
        if ((BODY_TABLES & ((unsigned __int128)1 << id)) == 0)
            return body_fail((struct plan_error){.kind = PLAN_ERROR_UNADMITTED_TABLE,
                                                 .unadmitted_table = {id, table_id_name(id)}},
                             error);
        dir_id[i] = id;
        dir_count[i] = count;
    }

    struct u8_list_x79 tables = {};
    size_t regions_at = 0;
    for (size_t i = 0; i < table_count; i++) {
        size_t index = dir_id[i];
        if (index > COLLECTION_NODES)
            break;
        if (index == COLLECTION_REGIONS)
            regions_at = bytes_reader_position(&reader);
        size_t width = ROW_WIDTHS.at[index];
        uint32_t count = dir_count[i];
        if (width != 0 && count > SIZE_MAX / width)
            return body_fail((struct plan_error){.kind = PLAN_ERROR_BAD_COUNT, .bad_count = count}, error);
        TRY(bytes_reader_bytes(&reader, count * width, &tables.at[index], error));
    }
    *out = (struct body_body){tables, header_slots, code, regions_at};
    return true;
}

// body.rs:199-204
struct u8_list_option body_body_row(const struct body_body *self, size_t table, uint32_t id) {
    size_t width = ROW_WIDTHS.at[table];
    if (id >= self->tables.at[table].count / width)
        return (struct u8_list_option){};
    size_t start = id * width;
    return (struct u8_list_option){true, SUBLIST(self->tables.at[table], start, start + width)};
}

// The result slot, the pending slot and the operation of one write placement.
struct body_write_pair {
    uint32_t result, pending;
    enum collection_operation operation;
};

static bool body_write_pair_equal(const struct body_write_pair *a, const struct body_write_pair *b) {
    return a->result == b->result && a->pending == b->pending && a->operation == b->operation;
}

// One of the eight inline slots of the write placements, holding the pair of the result slot `key`.
struct body_inline_slot {
    bool some;
    uint32_t key;
    struct body_write_pair pair;
};

// The write placements whose result slot finds no inline slot.
MAP(body_overflow, uint32_t, struct body_write_pair, u32_order);

static bool body_refuse(const struct collection_declaration *decl, enum collection_refusal_kind reason,
                        struct collection_error *error) {
    *error = collection_named(decl->name, (struct collection_refusal){.kind = reason});
    return false;
}

static bool body_root_slot(const struct body_body *self, uint32_t id) {
    struct u8_list_option row = body_body_row(self, COLLECTION_SLOTS, id);
    return row.some && collection_word(row.value, SLOTS_OWNER) == UINT32_MAX;
}

// Whether `id` is a field of the record, with a text or number type and no nested fields.
static bool body_key_ok(const struct body_body *self, const struct collection_declaration *decl,
                        uint32_t first_field, uint32_t field_count, uint32_t id) {
    if (id < first_field || id - first_field >= field_count)
        return false;
    struct u8_list_option field = body_body_row(self, COLLECTION_FIELDS, id);
    if (!field.some)
        return false;
    struct u8_list_option ty = body_body_row(self, COLLECTION_TYPES, collection_word(field.value, FIELDS_TY));
    if (!ty.some)
        return false;
    bool num = decl->served.some && ty.value.at[TYPES_KIND] == TYPE_KIND_NUMBER;
    return (ty.value.at[TYPES_KIND] == TYPE_KIND_STRING || num)
           && collection_word(ty.value, TYPES_FIELDS + 4) == 0;
}

// Whether the projected order `field` is a field of the record with an empty entity name and a text or
// number type.
static bool body_order_ok(const struct body_body *self, const struct collection_declaration *decl,
                          uint32_t first_field, uint32_t field_count, uint32_t field) {
    bool entity_empty = false;
    if (field >= first_field && field - first_field < field_count) {
        uint32_t i = field - first_field;
        entity_empty = i < decl->entities.count && decl->entities.at[i].length == 0;
    }
    struct u8_list_option row = body_body_row(self, COLLECTION_FIELDS, field);
    if (!entity_empty || !row.some)
        return false;
    struct u8_list_option ty = body_body_row(self, COLLECTION_TYPES, collection_word(row.value, FIELDS_TY));
    return ty.some
           && (ty.value.at[TYPES_KIND] == TYPE_KIND_STRING || ty.value.at[TYPES_KIND] == TYPE_KIND_NUMBER)
           && collection_word(ty.value, TYPES_FIELDS + 4) == 0;
}

static bool body_result_slot(const struct body_inline_slot inline_slots[8], struct body_overflow overflow,
                             uint32_t id) {
    for (size_t s = 0; s < 8; s++)
        if (inline_slots[s].some && inline_slots[s].key == id)
            return true;
    return body_overflow_has(overflow, id);
}

// body.rs:206-350, with the const parameters EXTENDED and PROJECTED as arguments.
static bool body_check(const struct body_body *self, const struct collection_declaration *decl,
                       uint8_t expected_kind, bool extended, bool projected, size_t *out,
                       struct collection_error *error) {
    struct u8_list_option shape = body_body_row(self, COLLECTION_TYPES, decl->shape);
    if (!shape.some || shape.value.at[TYPES_KIND] != TYPE_KIND_RECORD)
        return body_refuse(decl, COLLECTION_REFUSAL_SHAPE, error);
    uint32_t first_field = collection_word(shape.value, TYPES_FIELDS);
    uint32_t field_count = collection_word(shape.value, TYPES_FIELDS + 4);
    if (!body_key_ok(self, decl, first_field, field_count, decl->key)
        || (extended && decl->served.some && decl->served.value.second_key.some
            && (decl->served.value.second_key.value == decl->key
                || !body_key_ok(self, decl, first_field, field_count, decl->served.value.second_key.value))))
        return body_refuse(decl, COLLECTION_REFUSAL_KEY, error);
    if (projected) {
        struct u32_bool_pair_option order = collection_declaration_projected_order(decl);
        if (order.some && !body_order_ok(self, decl, first_field, field_count, order.value.first))
            return body_refuse(decl, COLLECTION_REFUSAL_ORDER, error);
    }
    struct u8_list_option region = body_body_row(self, COLLECTION_REGIONS, decl->region);
    if (!region.some)
        return body_refuse(decl, COLLECTION_REFUSAL_REGION, error);
    uint32_t parent = collection_word(region.value, REGIONS_PARENT);
    uint8_t kind = region.value.at[REGIONS_KIND];
    struct u8_list_option node = body_body_row(self, COLLECTION_NODES, parent);
    if ((kind != REGION_KIND_EACH && kind != COLLECTION_EACH) || !node.some
        || node.value.at[NODES_NODE_TYPE] != LIST_NODE)
        return body_refuse(decl, COLLECTION_REFUSAL_REGION, error);
    if (kind != expected_kind)
        return body_refuse(decl, COLLECTION_REFUSAL_BODY_GUARD, error);

    uint32_t status[3] = {decl->pending, decl->current, decl->failure};
    for (size_t i = 0; i < 3; i++) {
        bool repeated = false;
        for (size_t j = 0; j < i; j++)
            if (status[j] == status[i])
                repeated = true;
        if (!body_root_slot(self, status[i]) || repeated)
            return body_refuse(decl, COLLECTION_REFUSAL_STATUS_SLOT, error);
    }

    // A slot stays in the first free position or, once full, in the overflow map.
    struct body_inline_slot inline_slots[8] = {};
    struct body_overflow overflow = {};
    EACH (site, write_site_list_read(decl->sites)) {
        struct u8_list_option action = body_body_row(self, COLLECTION_ACTIONS, site->action);
        if (!action.some)
            return body_refuse(decl, COLLECTION_REFUSAL_ACTION, error);
        if (site->statement_offset >= collection_word(action.value, ACTIONS_BODY + 4))
            return body_refuse(decl, COLLECTION_REFUSAL_STATEMENT, error);
        if (site->argument.len == 0
            || (uint64_t)site->argument.offset + site->argument.len > (uint64_t)self->code.count)
            return body_refuse(decl, COLLECTION_REFUSAL_ARGUMENT, error);
        bool has_result = site->result.some;
        bool has_pending = site->pending.some;
        if (!has_result && !has_pending)
            continue;
        if (!has_result || !has_pending || site->result.value == site->pending.value)
            return body_refuse(decl, COLLECTION_REFUSAL_RESULT_SLOT, error);
        struct body_write_pair pair = {site->result.value, site->pending.value, site->operation};
        uint32_t ids[2] = {pair.result, pair.pending};
        for (size_t k = 0; k < 2; k++) {
            uint32_t id = ids[k];
            if (!body_root_slot(self, id) || id == status[0] || id == status[1] || id == status[2])
                return body_refuse(decl, COLLECTION_REFUSAL_RESULT_SLOT, error);
            struct body_inline_slot *slot = nullptr;
            for (size_t s = 0; s < 8 && !slot; s++)
                if (!inline_slots[s].some || inline_slots[s].key == id)
                    slot = &inline_slots[s];
            bool had_previous = false;
            struct body_write_pair previous = {};
            if (slot) {
                had_previous = slot->some;
                previous = slot->pair;
                *slot = (struct body_inline_slot){true, id, pair};
            } else {
                struct body_write_pair *old = body_overflow_get(overflow, id);
                had_previous = old != nullptr;
                if (had_previous)
                    previous = *old;
                body_overflow_put(&overflow, id, pair);
            }
            if (had_previous && !body_write_pair_equal(&previous, &pair))
                return body_refuse(decl, COLLECTION_REFUSAL_RESULT_SLOT, error);
        }
    }
    if (inline_slots[0].some) {
        for (size_t i = 0; i < 3; i++)
            if (body_result_slot(inline_slots, overflow, self->header_slots.at[i]))
                return body_refuse(decl, COLLECTION_REFUSAL_RESULT_SLOT, error);
        for (size_t t = 0; t < 2; t++) {
            size_t table = t == 0 ? COLLECTION_MUTATIONS : COLLECTION_WRITES;
            size_t field = t == 0 ? MUTATIONS_SLOT : WRITES_SLOT;
            size_t rows = self->tables.at[table].count / ROW_WIDTHS.at[table];
            for (size_t row = 0; row < rows; row++) {
                struct u8_list_option r = body_body_row(self, table, row);
                if (body_result_slot(inline_slots, overflow, collection_word(r.value, field)))
                    return body_refuse(decl, COLLECTION_REFUSAL_RESULT_SLOT, error);
            }
        }
    }
    *out = self->regions_at + (size_t)decl->region * ROW_WIDTHS.at[COLLECTION_REGIONS] + REGIONS_KIND;
    return true;
}

// body.rs:206-350
bool body_body_check_true_false(const struct body_body *self, const struct collection_declaration *decl,
                                uint8_t expected_kind, size_t *out, struct collection_error *error) {
    return body_check(self, decl, expected_kind, true, false, out, error);
}

// body.rs:206-350
bool body_body_check_true_true(const struct body_body *self, const struct collection_declaration *decl,
                               uint8_t expected_kind, size_t *out, struct collection_error *error) {
    return body_check(self, decl, expected_kind, true, true, out, error);
}
