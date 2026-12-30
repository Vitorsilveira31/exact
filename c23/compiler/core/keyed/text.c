// engine/core/src/keyed/text.rs
#include "../core.h"

// A collection whose rows a walk visits, with the position of the next id to visit.
struct named_walk {
    const struct keyed_collection *collection;
    struct slot_id_list ids;
    uint32_t next;
};
LIST(named_walk_list, struct named_walk);

static bool text_fault(struct core_fault *error, enum core_fault_kind kind) {
    *error = (struct core_fault){.kind = kind};
    return false;
}

static size_t text_len_of(void *context, struct slice text) {
    (void)context;
    return text.length;
}

static bool text_never_skip(void *context, struct slot_id id) {
    (void)context;
    (void)id;
    return false;
}

static struct keyed_scalar text_scalar_utf8(struct slice text) {
    return (struct keyed_scalar){.kind = KEYED_SCALAR_UTF8, .utf8 = text};
}

static struct keyed_scalar text_scalar_bool(bool value) {
    return (struct keyed_scalar){.kind = KEYED_SCALAR_BOOL, .bool_ = value};
}

// text.rs:10-17
struct field_desc text_field(uint16_t id, enum wire_kind wire_kind) {
    return (struct field_desc){.id = id, .wire_kind = wire_kind, .offset = 0, .max_len = UINT32_MAX};
}

// text.rs:18-31
static const struct field_desc TEXT_ROW_FIELDS[] = {
    {0, WIRE_KIND_UTF8, 0, UINT32_MAX}, {1, WIRE_KIND_UTF8, 0, UINT32_MAX},
    {2, WIRE_KIND_BOOL, 0, UINT32_MAX}, {3, WIRE_KIND_UTF8, 0, UINT32_MAX},
    {4, WIRE_KIND_BOOL, 0, UINT32_MAX},
};
const struct row_schema TEXT_ROW = {{1, 1, {(void *)TEXT_ROW_FIELDS, 5, 0}}, 0};

// text.rs:33-48
struct keyed_scalar_list text_row_plan_value_fields_2(struct text_row_plan_value self,
                                                      struct slice (*text)(const struct plan_value *),
                                                      struct keyed_scalar_x2 extra) {
    struct keyed_scalar_list fields = {};
    PUSH(&fields, text_scalar_utf8(self.key));
    PUSH(&fields, text_scalar_utf8(self.text.some ? text(&self.text.value) : TEXT("")));
    PUSH(&fields, text_scalar_bool(self.test_id.some));
    PUSH(&fields, text_scalar_utf8(self.test_id.some ? text(&self.test_id.value) : TEXT("")));
    PUSH(&fields, text_scalar_bool(self.text.some));
    for (size_t i = 0; i < 2; i++)
        PUSH(&fields, extra.at[i]);
    return fields;
}

// text.rs:33-48
struct keyed_scalar_list text_row_slice_fields_2(struct text_row_slice self,
                                                 struct slice (*text)(struct slice),
                                                 struct keyed_scalar_x2 extra) {
    struct keyed_scalar_list fields = {};
    PUSH(&fields, text_scalar_utf8(self.key));
    PUSH(&fields, text_scalar_utf8(self.text.some ? text(self.text.value) : TEXT("")));
    PUSH(&fields, text_scalar_bool(self.test_id.some));
    PUSH(&fields, text_scalar_utf8(self.test_id.some ? text(self.test_id.value) : TEXT("")));
    PUSH(&fields, text_scalar_bool(self.text.some));
    for (size_t i = 0; i < 2; i++)
        PUSH(&fields, extra.at[i]);
    return fields;
}

// text.rs:89-91
bool keyed_row_label_bytes(const struct keyed_row *self, size_t *out, struct core_fault *error) {
    return keyed_row_with_text_field_size(self, 1, text_len_of, nullptr, out, error);
}

// text.rs:93-105
struct bool_slice_option_pair_option keyed_row_text_role(const struct keyed_row *self) {
    if (self->fields.kind == ROW_FIELDS_DECLARED) {
        struct declared_row *declared = self->fields.declared;
        struct slice_option test_id = {};
        if (declared_row_has_test_id(declared))
            test_id = (struct slice_option){true, declared_row_test_id_str(declared)};
        return (struct bool_slice_option_pair_option){true, {declared_row_has_text(declared), test_id}};
    }
    const struct keyed_scalar_list *fields = &self->fields.generic;
    if (fields->count < 5 || fields->at[2].kind != KEYED_SCALAR_BOOL
        || fields->at[3].kind != KEYED_SCALAR_UTF8 || fields->at[4].kind != KEYED_SCALAR_BOOL)
        return (struct bool_slice_option_pair_option){};
    bool named = fields->at[2].bool_;
    struct slice name = fields->at[3].utf8;
    bool shown = fields->at[4].bool_;
    struct slice_option name_option = named ? (struct slice_option){true, name} : (struct slice_option){};
    return (struct bool_slice_option_pair_option){true, {shown, name_option}};
}

// text.rs:107-109
struct slot_id_slice_bool_triple_list text_named(const struct core_session *core, struct slot_id parent) {
    return text_named_except(core, parent, text_never_skip, nullptr);
}

// The walk of the collection of `id`, unless `skip` leaves it out or it has no collection.
static bool named_walk_open(const struct core_session *core, struct slot_id id,
                            bool (*skip)(void *context, struct slot_id), void *context,
                            struct named_walk *out) {
    if (skip(context, id))
        return false;
    const struct keyed_collection *collection = core_session_collection(core, id);
    if (!collection)
        return false;
    *out = (struct named_walk){collection, keyed_collection_iter(collection), 0};
    return true;
}

// text.rs:113-139
struct slot_id_slice_bool_triple_list text_named_except(const struct core_session *core, struct slot_id parent, bool (*skip)(void *context, struct slot_id), void *context) {
    struct slot_id_slice_bool_triple_list out = {};
    struct named_walk_list stack = {};
    struct named_walk first;
    if (named_walk_open(core, parent, skip, context, &first))
        PUSH(&stack, first);
    while (stack.count) {
        struct named_walk *top = LAST(stack);
        if (top->next >= top->ids.count) {
            POP(&stack);
            continue;
        }
        struct slot_id id = top->ids.at[top->next++];
        const struct keyed_row *row = keyed_collection_row(top->collection, id);
        if (!row)
            break;
        struct named_walk child;
        if (named_walk_open(core, id, skip, context, &child))
            PUSH(&stack, child);
        struct bool_slice_option_pair_option role = keyed_row_text_role(row);
        if (role.some && role.value.second.some)
            PUSH(&out, {id, role.value.second.value, role.value.first});
    }
    return out;
}

// text.rs:152-156
struct slot_id_option text_find(const struct core_session *core, struct slot_id parent, struct slice test_id) {
    struct slot_id_slice_bool_triple_list named = text_named(core, parent);
    EACH (entry, named)
        if (slice_equal(entry->second, test_id))
            return (struct slot_id_option){true, entry->first};
    return (struct slot_id_option){};
}

// text.rs:159-180
bool core_turn_stage_row_name(bool fresh, struct core_turn *self, struct slot_id id,
                              struct keyed_scalar_list fields, struct core_fault *error) {
    if (fields.count < 5 || fields.at[4].kind != KEYED_SCALAR_BOOL)
        return text_fault(error, CORE_FAULT_TYPE_MISMATCH);
    bool shown = fields.at[4].bool_;
    if (fields.count > 5 && fields.at[5].kind == KEYED_SCALAR_U32)
        TRY(core_turn_body_paint(self, id, (struct u32_option){true, fields.at[5].u32}, error));
    TRY(core_turn_text_present(self, id, shown, error));
    const struct keyed_scalar *named = &fields.at[2], *name = &fields.at[3];
    if (named->kind == KEYED_SCALAR_BOOL && named->bool_ && name->kind == KEYED_SCALAR_UTF8)
        return core_turn_set_string_property(self, id, STRING_PROPERTY_TEST_ID, name->utf8, error);
    if (named->kind == KEYED_SCALAR_BOOL && !named->bool_) {
        if (fresh)
            return true;
        return core_turn_clear_string_property(self, id, STRING_PROPERTY_TEST_ID, error);
    }
    return text_fault(error, CORE_FAULT_TYPE_MISMATCH);
}
