// engine/core/src/keyed.rs
#include "core.h"

enum : size_t { SMALL_ROWS_LIMIT = 6 };

static bool declared_row_meta_eq(struct declared_row *self, bool has_id, struct slice id, bool has_text,
                                 uint32_t decl, uint32_t kind);

// A row deletion, with the index of the edit that makes it.
struct deleted_edit {
    struct slot_id id;
    uint32_t by;
};
LIST(deleted_edit_list, struct deleted_edit);

// Whether a declared row's fields, from the third on, have the kinds a declared row has:
// has_test_id, test id, has_text, declaration, kind.
static bool has_meta_fields(struct keyed_scalar_list fields) {
    return fields.count == 7 && fields.at[2].kind == KEYED_SCALAR_BOOL
           && fields.at[3].kind == KEYED_SCALAR_UTF8 && fields.at[4].kind == KEYED_SCALAR_BOOL
           && fields.at[5].kind == KEYED_SCALAR_U32 && fields.at[6].kind == KEYED_SCALAR_U32;
}

// The bytes of a scalar, as `with_bytes` gives them. Numbers are written into `buffer`.
static struct u8_list scalar_bytes(const struct keyed_scalar *self, uint8_t buffer[8]) {
    switch (self->kind) {
    case KEYED_SCALAR_BOOL:
        buffer[0] = self->bool_;
        return (struct u8_list){buffer, 1, 1};
    case KEYED_SCALAR_U32:
        for (int i = 0; i < 4; i++)
            buffer[i] = (uint8_t)(self->u32 >> (8 * i));
        return (struct u8_list){buffer, 4, 4};
    case KEYED_SCALAR_I64:
        for (int i = 0; i < 8; i++)
            buffer[i] = (uint8_t)((uint64_t)self->i64 >> (8 * i));
        return (struct u8_list){buffer, 8, 8};
    case KEYED_SCALAR_BYTES:
        return self->bytes;
    case KEYED_SCALAR_UTF8:
        return (struct u8_list){(uint8_t *)self->utf8.at, self->utf8.length, self->utf8.length};
    case KEYED_SCALAR_NULL:
        return (struct u8_list){};
    }
    UNREACHABLE("keyed scalar kind");
}

// Whether the bytes are longer than the maximum length in `context`.
static bool longer_than(void *context, struct u8_list bytes) {
    return bytes.count > *(uint32_t *)context;
}

// Whether a type's field ids increase from one field to the next.
static bool field_ids_increase(struct field_desc_list fields) {
    for (uint32_t i = 1; i < fields.count; i++)
        if (fields.at[i - 1].id >= fields.at[i].id)
            return false;
    return true;
}

// The position of `key` in pairs sorted by key: the index of its pair, or where it would go.
static bool small_rows_find(const struct u64_keyed_row_pair_list *rows, uint64_t key, uint32_t *index) {
    uint32_t low = 0, high = rows->count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        if (rows->at[mid].first < key)
            low = mid + 1;
        else
            high = mid;
    }
    *index = low;
    return low < rows->count && rows->at[low].first == key;
}

// The text of the field `with_text_field` reads: the label of a declared row, or a text field.
static bool row_text_field(const struct keyed_row *self, size_t index, struct slice *text,
                           struct core_fault *error) {
    if (self->fields.kind == ROW_FIELDS_DECLARED) {
        if (index != 1) {
            *error = (struct core_fault){.kind = CORE_FAULT_TYPE_MISMATCH};
            return false;
        }
        const struct declared_row *d = self->fields.declared;
        *text = d->text.some ? d->text.value.value : (struct slice){};
        return true;
    }
    const struct keyed_scalar_list *generic = &self->fields.generic;
    if (index < generic->count && generic->at[index].kind == KEYED_SCALAR_UTF8) {
        *text = generic->at[index].utf8;
        return true;
    }
    *error = (struct core_fault){.kind = CORE_FAULT_TYPE_MISMATCH};
    return false;
}

// Orders deletions by row, then by the edit that makes them.
static int by_deleted_edit(const void *a, const void *b) {
    const struct deleted_edit *x = a, *y = b;
    int c = slot_id_compare(x->id, y->id);
    if (c != 0)
        return c;
    return (x->by > y->by) - (x->by < y->by);
}

// The row `id` names for the edit at index `at`, unless an earlier edit deletes it.
static bool keyed_collection_live(const struct keyed_collection *self, struct deleted_edit_list deleted,
                                  uint32_t at, struct slot_id id, const struct keyed_row **row,
                                  struct core_fault *error) {
    uint32_t low = 0, high = deleted.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        if (slot_id_compare(deleted.at[mid].id, id) < 0)
            low = mid + 1;
        else
            high = mid;
    }
    if (low < deleted.count && slot_id_equal(deleted.at[low].id, id) && deleted.at[low].by < at) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
        return false;
    }
    *row = keyed_collection_row(self, id);
    if (!*row) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
        return false;
    }
    return true;
}

// keyed.rs:31-40
bool keyed_scalar_with_bytes_bool(const struct keyed_scalar *self, bool (*f)(void *context, struct u8_list),
                                  void *context) {
    uint8_t buffer[8] = {};
    return f(context, scalar_bytes(self, buffer));
}

// keyed.rs:31-40
void keyed_scalar_with_bytes_unit(const struct keyed_scalar *self, void (*f)(void *context, struct u8_list),
                                  void *context) {
    uint8_t buffer[8] = {};
    f(context, scalar_bytes(self, buffer));
}

// keyed.rs:31-40
bool keyed_scalar_with_bytes_unit_core_fault_result(const struct keyed_scalar *self,
                                                    bool (*f)(void *context, struct u8_list,
                                                              struct core_fault *error),
                                                    void *context, struct core_fault *error) {
    uint8_t buffer[8] = {};
    return f(context, scalar_bytes(self, buffer), error);
}

// keyed.rs:41-50
enum wire_kind keyed_scalar_kind(const struct keyed_scalar *self) {
    switch (self->kind) {
    case KEYED_SCALAR_BOOL:
        return WIRE_KIND_BOOL;
    case KEYED_SCALAR_U32:
        return WIRE_KIND_U32;
    case KEYED_SCALAR_I64:
        return WIRE_KIND_I64;
    case KEYED_SCALAR_BYTES:
        return WIRE_KIND_BYTES;
    case KEYED_SCALAR_UTF8:
        return WIRE_KIND_UTF8;
    case KEYED_SCALAR_NULL:
        return WIRE_KIND_NULL;
    }
    UNREACHABLE("keyed scalar kind");
}

// keyed.rs:90-96
uint32_t row_binding_field_index(size_t index) {
    return index > UINT16_MAX ? UINT32_MAX : (uint32_t)index;
}

// keyed.rs:97-104
struct row_binding row_binding_text(size_t text_field) {
    return (struct row_binding){.text_field = row_binding_field_index(text_field)};
}

// keyed.rs:106-111
struct row_binding row_binding_positioned(size_t text_field,
                                          bool (*render)(struct slice, int64_t, uint32_t, struct slice *out,
                                                         struct core_fault *error)) {
    struct row_binding binding = row_binding_text(text_field);
    binding.render_with_position = render;
    return binding;
}

// keyed.rs:148-150
bool declared_row_has_test_id(struct declared_row *self) {
    return (self->flags & ROW_HAS_TEST_ID) != 0;
}

// keyed.rs:151-153
bool declared_row_has_text(struct declared_row *self) {
    return (self->flags & ROW_HAS_TEXT) != 0;
}

// keyed.rs:154-156
struct slice declared_row_test_id_str(struct declared_row *self) {
    return self->test_id.some ? self->test_id.value : (struct slice){};
}

// keyed.rs:157-162
bool declared_row_text_eq(struct declared_row *self, struct slice value) {
    if (self->text.some)
        return slice_equal(self->text.value.value, value);
    return value.length == 0;
}

// keyed.rs:163-169
static bool declared_row_meta_eq(struct declared_row *self, bool has_id, struct slice id, bool has_text,
                                 uint32_t decl, uint32_t kind) {
    return decl == self->declaration && kind == self->kind && has_id == declared_row_has_test_id(self)
           && has_text == declared_row_has_text(self) && slice_equal(id, declared_row_test_id_str(self));
}

// keyed.rs:170-179
bool declared_row_equals_fields(struct declared_row *self, struct keyed_scalar_list fields) {
    if (!has_meta_fields(fields) || fields.at[1].kind != KEYED_SCALAR_UTF8)
        return false;
    return keyed_scalar_equal(&fields.at[0], &self->key)
           && declared_row_meta_eq(self, fields.at[2].bool_, fields.at[3].utf8, fields.at[4].bool_,
                                   fields.at[5].u32, fields.at[6].u32)
           && declared_row_text_eq(self, fields.at[1].utf8);
}

// keyed.rs:180-187
bool declared_row_renamed(struct declared_row *self, struct keyed_scalar_list fields) {
    if (!has_meta_fields(fields))
        return true;
    return !declared_row_meta_eq(self, fields.at[2].bool_, fields.at[3].utf8, fields.at[4].bool_,
                                 fields.at[5].u32, fields.at[6].u32);
}

// keyed.rs:197-228
struct row_fields row_fields_new(struct keyed_scalar_list fields, bool declared, const struct core_session *session, struct slot_id id) {
    struct row_fields generic = {.kind = ROW_FIELDS_GENERIC, .generic = fields};
    if (!declared || !has_meta_fields(fields) || fields.at[1].kind != KEYED_SCALAR_UTF8)
        return generic;
    // An independent text write can leave a different label on the node.
    // The receipt must keep the source value for the next reconciliation.
    const struct slice value = fields.at[1].utf8;
    struct scene_delta_text_option text = {};
    if (value.length) {
        const struct scene_delta_text *current = core_session_current_text(session, id);
        if (!current || !slice_equal(current->value, value))
            return generic;
        text = (struct scene_delta_text_option){true, scene_delta_text_clone(current)};
    }
    uint8_t flags =
        (uint8_t)((fields.at[2].bool_ ? ROW_HAS_TEST_ID : 0) | (fields.at[4].bool_ ? ROW_HAS_TEXT : 0));
    struct declared_row row = {
        .key = fields.at[0],
        .text = text,
        .test_id = fields.at[3].utf8.length ? (struct slice_option){true, fields.at[3].utf8}
                                            : (struct slice_option){},
        .declaration = fields.at[5].u32,
        .kind = fields.at[6].u32,
        .flags = flags,
    };
    return (struct row_fields){.kind = ROW_FIELDS_DECLARED, .declared = BOX(row)};
}

// keyed.rs:253-259
const struct keyed_scalar *keyed_row_key(const struct keyed_row *self, size_t key_field) {
    if (self->fields.kind == ROW_FIELDS_DECLARED)
        return key_field == 0 ? &self->fields.declared->key : nullptr;
    const struct keyed_scalar_list *generic = &self->fields.generic;
    return key_field < generic->count ? &generic->at[key_field] : nullptr;
}

// keyed.rs:260-268
struct u32_option keyed_row_declaration(const struct keyed_row *self) {
    if (self->fields.kind == ROW_FIELDS_DECLARED)
        return (struct u32_option){true, self->fields.declared->declaration};
    const struct keyed_scalar_list *generic = &self->fields.generic;
    if (generic->count <= 5 || generic->at[5].kind != KEYED_SCALAR_U32)
        return (struct u32_option){};
    return (struct u32_option){true, generic->at[5].u32};
}

// keyed.rs:269-274
bool keyed_row_equals_fields(const struct keyed_row *self, struct keyed_scalar_list fields) {
    if (self->fields.kind == ROW_FIELDS_DECLARED)
        return declared_row_equals_fields(self->fields.declared, fields);
    return keyed_scalar_list_equal(self->fields.generic, fields);
}

// keyed.rs:275-304
struct bool_option keyed_row_matches_declared(const struct keyed_row *self, struct slice key,
                                              struct slice value, bool has_id, struct slice id, bool has_text,
                                              uint32_t declaration, uint32_t kind) {
    if (self->fields.kind == ROW_FIELDS_DECLARED) {
        struct declared_row *d = self->fields.declared;
        if (d->key.kind != KEYED_SCALAR_UTF8 || !slice_equal(d->key.utf8, key))
            return (struct bool_option){};
        return (struct bool_option){true, declared_row_meta_eq(d, has_id, id, has_text, declaration, kind)
                                              && declared_row_text_eq(d, value)};
    }
    const struct keyed_scalar_list *generic = &self->fields.generic;
    if (!has_meta_fields(*generic) || generic->at[0].kind != KEYED_SCALAR_UTF8
        || generic->at[1].kind != KEYED_SCALAR_UTF8)
        return (struct bool_option){};
    const struct keyed_scalar *held = generic->at;
    if (!slice_equal(held[0].utf8, key))
        return (struct bool_option){};
    return (struct bool_option){true, held[2].bool_ == has_id && held[4].bool_ == has_text
                                          && held[5].u32 == declaration && held[6].u32 == kind
                                          && slice_equal(held[1].utf8, value)
                                          && slice_equal(held[3].utf8, id)};
}

// keyed.rs:305-313
bool keyed_row_text_field_eq(const struct keyed_row *self, size_t index, const struct keyed_scalar *value) {
    if (self->fields.kind == ROW_FIELDS_DECLARED)
        return index == 1 && value->kind == KEYED_SCALAR_UTF8
               && declared_row_text_eq(self->fields.declared, value->utf8);
    const struct keyed_scalar_list *generic = &self->fields.generic;
    return index < generic->count && keyed_scalar_equal(&generic->at[index], value);
}

// keyed.rs:314-319
bool keyed_row_renamed_after_text(const struct keyed_row *self, struct keyed_scalar_list fields) {
    if (self->fields.kind == ROW_FIELDS_DECLARED)
        return declared_row_renamed(self->fields.declared, fields);
    struct keyed_scalar_list held = self->fields.generic;
    if (held.count < 2 || fields.count < 2)
        UNREACHABLE("slice index starts at 2 but the row has fewer fields");
    if (held.count != fields.count)
        return true;
    for (uint32_t i = 2; i < held.count; i++)
        if (!keyed_scalar_equal(&held.at[i], &fields.at[i]))
            return true;
    return false;
}

// keyed.rs:320-336
bool keyed_row_with_text_field_bool(const struct keyed_row *self, size_t index,
                                    bool (*f)(void *context, struct slice), void *context, bool *out,
                                    struct core_fault *error) {
    struct slice text = {};
    TRY(row_text_field(self, index, &text, error));
    *out = f(context, text);
    return true;
}

// keyed.rs:320-336
bool keyed_row_with_text_field_size(const struct keyed_row *self, size_t index,
                                    size_t (*f)(void *context, struct slice), void *context, size_t *out,
                                    struct core_fault *error) {
    struct slice text = {};
    TRY(row_text_field(self, index, &text, error));
    *out = f(context, text);
    return true;
}

// keyed.rs:320-336
bool keyed_row_with_text_field_slice_core_fault_result(const struct keyed_row *self, size_t index,
                                                       bool (*f)(void *context, struct slice,
                                                                 struct slice *out, struct core_fault *error),
                                                       void *context, struct slice_core_fault_result *out,
                                                       struct core_fault *error) {
    struct slice text = {};
    TRY(row_text_field(self, index, &text, error));
    struct slice value = {};
    struct core_fault fault = {};
    out->ok = f(context, text, &value, &fault);
    if (out->ok)
        out->value = value;
    else
        out->error = fault;
    return true;
}

// keyed.rs:350-359
const struct keyed_row *keyed_rows_get(const struct keyed_rows *self, uint64_t key) {
    switch (self->kind) {
    case KEYED_ROWS_EMPTY:
        return nullptr;
    case KEYED_ROWS_SMALL: {
        uint32_t index;
        if (!small_rows_find(self->small, key, &index))
            return nullptr;
        return &self->small->at[index].second;
    }
    case KEYED_ROWS_LARGE:
        return directory_directory_keyed_row_get(&self->large, key);
    }
    UNREACHABLE("keyed rows kind");
}

// keyed.rs:360-369
struct keyed_row *keyed_rows_get_mut(struct keyed_rows *self, uint64_t key) {
    switch (self->kind) {
    case KEYED_ROWS_EMPTY:
        return nullptr;
    case KEYED_ROWS_SMALL: {
        uint32_t index;
        if (!small_rows_find(self->small, key, &index))
            return nullptr;
        OWN(&self->small, u64_keyed_row_pair_list_clone(*self->small));
        return &self->small->at[index].second;
    }
    case KEYED_ROWS_LARGE:
        return directory_directory_keyed_row_get_mut(&self->large, key);
    }
    UNREACHABLE("keyed rows kind");
}

// keyed.rs:370-391
void keyed_rows_put(struct keyed_rows *self, uint64_t key, struct keyed_row value) {
    switch (self->kind) {
    case KEYED_ROWS_EMPTY: {
        struct u64_keyed_row_pair_list rows = {};
        PUSH(&rows, {key, value});
        self->kind = KEYED_ROWS_SMALL;
        self->small = BOX(rows);
        return;
    }
    case KEYED_ROWS_SMALL: {
        uint32_t index;
        if (small_rows_find(self->small, key, &index)) {
            OWN(&self->small, u64_keyed_row_pair_list_clone(*self->small));
            self->small->at[index].second = value;
            return;
        }
        if (self->small->count < SMALL_ROWS_LIMIT) {
            OWN(&self->small, u64_keyed_row_pair_list_clone(*self->small));
            INSERT(self->small, index, {key, value});
            return;
        }
        struct directory_directory_keyed_row dir = directory_directory_keyed_row_default();
        EACH (pair, *self->small)
            directory_directory_keyed_row_put(&dir, pair->first, keyed_row_clone(&pair->second));
        directory_directory_keyed_row_put(&dir, key, value);
        self->kind = KEYED_ROWS_LARGE;
        self->large = dir;
        return;
    }
    case KEYED_ROWS_LARGE:
        directory_directory_keyed_row_put(&self->large, key, value);
        return;
    }
}

// keyed.rs:392-412
void keyed_rows_remove(struct keyed_rows *self, uint64_t key) {
    switch (self->kind) {
    case KEYED_ROWS_EMPTY:
        return;
    case KEYED_ROWS_SMALL: {
        uint32_t index;
        if (!small_rows_find(self->small, key, &index))
            return;
        if (self->small->count == 1) {
            self->kind = KEYED_ROWS_EMPTY;
            return;
        }
        OWN(&self->small, u64_keyed_row_pair_list_clone(*self->small));
        REMOVE(self->small, index, 1);
        return;
    }
    case KEYED_ROWS_LARGE:
        directory_directory_keyed_row_remove(&self->large, key);
        if (directory_directory_keyed_row_is_empty(&self->large))
            self->kind = KEYED_ROWS_EMPTY;
        return;
    }
}

// keyed.rs:445-485
bool keyed_collection_new(uint64_t session, struct slot_id parent, struct row_schema schema,
                          struct row_binding binding, struct order_pool pool, struct keyed_collection *out,
                          struct core_fault *error) {
    const struct type_desc *desc = &schema.desc;
    if (!field_ids_increase(desc->fields) || schema.key_field >= desc->fields.count
        || binding.text_field >= desc->fields.count
        || desc->fields.at[binding.text_field].wire_kind != WIRE_KIND_UTF8) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    struct receipt_base base = {
        .session = session,
        .parent = parent,
        .version = 0,
        .tag = desc->tag,
        .schema_version = desc->version,
    };
    struct keyed_index *keys =
        binding.declared_kind.some ? nullptr : BOX(keyed_index_new(session ^ slot_id_bits(parent)));
    struct counted_order_tree order = counted_order_tree_new(pool);
    *out = (struct keyed_collection){
        .base = base,
        .schema = schema,
        .binding = binding,
        .order = order,
        .keys = keys,
    };
    return true;
}

// keyed.rs:486-488
struct receipt_base keyed_collection_base(const struct keyed_collection *self) {
    return self->base;
}

// keyed.rs:492-494
const struct counted_order_tree *keyed_collection_order(const struct keyed_collection *self) {
    return &self->order;
}

// keyed.rs:495-497
struct slot_id_list keyed_collection_iter(const struct keyed_collection *self) {
    return counted_order_tree_iter(&self->order);
}

// keyed.rs:498-502
const struct keyed_row *keyed_collection_row(const struct keyed_collection *self, struct slot_id id) {
    return keyed_rows_get(&self->rows, slot_id_bits(id));
}

// keyed.rs:522-524
bool keyed_collection_unindexed(const struct keyed_collection *self) {
    return self->keys == nullptr;
}

// keyed.rs:531-536
void keyed_collection_count_visit(struct keyed_collection *self) {
    (void)self;
}

// keyed.rs:537-547
bool keyed_collection_check(const struct keyed_collection *self, struct keyed_scalar_list fields,
                            struct core_fault *error) {
    const struct type_desc *desc = &self->schema.desc;
    bool mismatch = fields.count != desc->fields.count;
    for (uint32_t i = 0; !mismatch && i < fields.count; i++) {
        uint32_t max_len = desc->fields.at[i].max_len;
        mismatch = keyed_scalar_kind(&fields.at[i]) != desc->fields.at[i].wire_kind
                   || keyed_scalar_with_bytes_bool(&fields.at[i], longer_than, &max_len);
    }
    if (mismatch) {
        *error = (struct core_fault){.kind = CORE_FAULT_TYPE_MISMATCH};
        return false;
    }
    return true;
}

// keyed.rs:548-620
bool keyed_collection_validate(const struct keyed_collection *self, struct receipt_base base,
                               struct keyed_edit_list edits, struct core_fault *error) {
    if (!receipt_base_equal(self->base, base)) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
        return false;
    }
    // Each row the receipt deletes, with the edit that deletes it, in one list whose
    // room is asked for: a refused allocation is the turn's verdict.
    uint32_t delete_count = 0;
    for (uint32_t at = 0; at < edits.count; at++)
        delete_count += edits.at[at].kind == KEYED_EDIT_DELETE;
    struct deleted_edit_list deleted = {};
    if (delete_count != 0) {
        array_reserve(&deleted, delete_count);
        for (uint32_t at = 0; at < edits.count; at++)
            if (edits.at[at].kind == KEYED_EDIT_DELETE)
                PUSH(&deleted, {edits.at[at].delete, at});
        SORT(&deleted, by_deleted_edit);
    }
    uint32_t len = counted_order_tree_len(&self->order);
    for (uint32_t at = 0; at < edits.count; at++) {
        // A row is live to an edit until an earlier edit deletes it.
        const struct keyed_edit *edit = &edits.at[at];
        const struct keyed_row *row = nullptr;
        switch (edit->kind) {
        case KEYED_EDIT_INSERT:
            TRY(keyed_collection_check(self, edit->insert.fields, error));
            if (edit->insert.at > len) {
                *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
                return false;
            }
            if (len == UINT32_MAX) {
                *error = (struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW};
                return false;
            }
            len++;
            break;
        case KEYED_EDIT_UPDATE: {
            TRY(keyed_collection_check(self, edit->update.fields, error));
            TRY(keyed_collection_live(self, deleted, at, edit->update.id, &row, error));
            const struct keyed_scalar *key = keyed_row_key(row, self->schema.key_field);
            if (!key || !keyed_scalar_equal(key, &edit->update.fields.at[self->schema.key_field])) {
                *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
                return false;
            }
            break;
        }
        case KEYED_EDIT_DELETE:
            TRY(keyed_collection_live(self, deleted, at, edit->delete, &row, error));
            len--;
            break;
        case KEYED_EDIT_MOVE:
            TRY(keyed_collection_live(self, deleted, at, edit->move.id, &row, error));
            if (edit->move.dest_after_removal >= len) {
                *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
                return false;
            }
            break;
        case KEYED_EDIT_MOVE_BEFORE: {
            TRY(keyed_collection_live(self, deleted, at, edit->move_before.id, &row, error));
            if (edit->move_before.anchor.some) {
                if (slot_id_equal(edit->move_before.anchor.value, edit->move_before.id)) {
                    *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
                    return false;
                }
                TRY(keyed_collection_live(self, deleted, at, edit->move_before.anchor.value, &row, error));
            }
            break;
        }
        }
    }
    return true;
}
