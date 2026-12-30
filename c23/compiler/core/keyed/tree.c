// engine/core/src/keyed/tree.rs
#include "../../core-regions/core-regions.h"

static bool tree_project_labels_plan_value_slot_id_slice_plan_value_option_triple(
    struct core_turn *turn, struct slot_id parent, struct slot_id_slice_plan_value_option_triple_list *edits,
    struct slice (*text)(const struct plan_value *), bool keep_metadata,
    struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option (*label)(
        void *context, struct slot_id_slice_plan_value_option_triple *),
    void *context, bool *out, struct core_fault *error);
static bool tree_project_labels_plan_value_tree_placed_plan_value(
    struct core_turn *turn, struct slot_id parent, struct tree_placed_plan_value_list *edits,
    struct slice (*text)(const struct plan_value *), bool keep_metadata,
    struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option (*label)(
        void *context, struct tree_placed_plan_value *),
    void *context, bool *out, struct core_fault *error);

// tree.rs:19-24
struct tree_paged_properties_field_option_option tree_paged_properties_field_option_option_new(
    struct properties_field_option_option empty) {
    return (struct tree_paged_properties_field_option_option){.empty = empty};
}

// tree.rs:19-24
struct tree_paged_u32 tree_paged_u32_new(uint32_t empty) {
    return (struct tree_paged_u32){.empty = empty};
}

// tree.rs:27-32
struct properties_field_option_option tree_paged_properties_field_option_option_get(
    const struct tree_paged_properties_field_option_option *self, uint32_t id) {
    uint32_t page = id >> 8;
    if (page >= self->pages.count || !self->pages.at[page])
        return self->empty;
    return self->pages.at[page]->at[id & 255];
}

// tree.rs:27-32
uint32_t tree_paged_u32_get(const struct tree_paged_u32 *self, uint32_t id) {
    uint32_t page = id >> 8;
    if (page >= self->pages.count || !self->pages.at[page])
        return self->empty;
    return self->pages.at[page]->at[id & 255];
}

// tree.rs:34-42
void tree_paged_properties_field_option_option_insert(struct tree_paged_properties_field_option_option *self,
                                                      uint32_t id,
                                                      struct properties_field_option_option val) {
    uint32_t page = id >> 8;
    while (self->pages.count <= page)
        PUSH(&self->pages, nullptr);
    if (!self->pages.at[page]) {
        self->pages.at[page] = NEW(struct properties_field_option_option_x256);
        for (uint32_t i = 0; i < 256; i++)
            self->pages.at[page]->at[i] = self->empty;
    }
    self->pages.at[page]->at[id & 255] = val;
}

// tree.rs:34-42
void tree_paged_u32_insert(struct tree_paged_u32 *self, uint32_t id, uint32_t val) {
    uint32_t page = id >> 8;
    while (self->pages.count <= page)
        PUSH(&self->pages, nullptr);
    if (!self->pages.at[page]) {
        self->pages.at[page] = NEW(struct u32_x256);
        for (uint32_t i = 0; i < 256; i++)
            self->pages.at[page]->at[i] = self->empty;
    }
    self->pages.at[page]->at[id & 255] = val;
}

// tree.rs:46-57
bool tree_paged_properties_field_option_option_get_or_try_insert(
    struct tree_paged_properties_field_option_option *self, uint32_t id,
    bool (*read)(void *context, struct properties_field_option *out, struct slice *error), void *context,
    struct properties_field_option *out, struct slice *error) {
    struct properties_field_option_option known = tree_paged_properties_field_option_option_get(self, id);
    if (known.some) {
        *out = known.value;
        return true;
    }
    struct properties_field_option value = {};
    TRY(read(context, &value, error));
    tree_paged_properties_field_option_option_insert(self, id,
                                                     (struct properties_field_option_option){true, value});
    *out = value;
    return true;
}

// tree.rs:67-72
struct tree_sparse_components_call_shared tree_sparse_components_call_shared_default(void) {
    return (struct tree_sparse_components_call_shared){.index = tree_paged_u32_new(UINT32_MAX)};
}

// tree.rs:67-72
struct tree_sparse_core_regions_region_u32 tree_sparse_core_regions_region_u32_default(void) {
    return (struct tree_sparse_core_regions_region_u32){.index = tree_paged_u32_new(UINT32_MAX)};
}

// tree.rs:67-72
struct tree_sparse_field_run tree_sparse_field_run_default(void) {
    return (struct tree_sparse_field_run){.index = tree_paged_u32_new(UINT32_MAX)};
}

// tree.rs:77-80
struct field_run_option tree_sparse_field_run_get(const struct tree_sparse_field_run *self, uint32_t id) {
    uint32_t idx = tree_paged_u32_get(&self->index, id);
    if (idx == UINT32_MAX)
        return (struct field_run_option){};
    return (struct field_run_option){true, self->entries.at[idx]};
}

// tree.rs:82-93
bool tree_sparse_components_call_shared_get_or_try_insert_trap(
    struct tree_sparse_components_call_shared *self, uint32_t id,
    bool (*read)(void *context, struct components_call **out, struct trap *error), void *context,
    struct components_call **out, struct trap *error) {
    uint32_t idx = tree_paged_u32_get(&self->index, id);
    if (idx != UINT32_MAX) {
        *out = self->entries.at[idx];
        return true;
    }
    struct components_call *value = nullptr;
    TRY(read(context, &value, error));
    tree_sparse_components_call_shared_insert(self, id, value);
    *out = *LAST(self->entries);
    return true;
}

// tree.rs:82-93
bool tree_sparse_core_regions_region_u32_get_or_try_insert_trap(
    struct tree_sparse_core_regions_region_u32 *self, uint32_t id,
    bool (*read)(void *context, struct core_regions_region_u32 *out, struct trap *error), void *context,
    const struct core_regions_region_u32 **out, struct trap *error) {
    uint32_t idx = tree_paged_u32_get(&self->index, id);
    if (idx != UINT32_MAX) {
        *out = &self->entries.at[idx];
        return true;
    }
    struct core_regions_region_u32 value = {};
    TRY(read(context, &value, error));
    tree_sparse_core_regions_region_u32_insert(self, id, value);
    *out = LAST(self->entries);
    return true;
}

// tree.rs:95-99
void tree_sparse_components_call_shared_insert(struct tree_sparse_components_call_shared *self, uint32_t id,
                                               struct components_call *val) {
    uint32_t idx = self->entries.count;
    PUSH(&self->entries, val);
    tree_paged_u32_insert(&self->index, id, idx);
}

// tree.rs:95-99
void tree_sparse_core_regions_region_u32_insert(struct tree_sparse_core_regions_region_u32 *self, uint32_t id,
                                                struct core_regions_region_u32 val) {
    uint32_t idx = self->entries.count;
    PUSH(&self->entries, val);
    tree_paged_u32_insert(&self->index, id, idx);
}

// tree.rs:95-99
void tree_sparse_field_run_insert(struct tree_sparse_field_run *self, uint32_t id, struct field_run val) {
    uint32_t idx = self->entries.count;
    PUSH(&self->entries, val);
    tree_paged_u32_insert(&self->index, id, idx);
}

// tree.rs:126-132
struct tree_declarations_u32 tree_declarations_u32_default(void) {
    return (struct tree_declarations_u32){.entries = tree_sparse_field_run_default()};
}

// tree.rs:136-177
bool tree_declarations_u32_resolve(struct tree_declarations_u32 *self, uint32_t id,
                                   bool (*read)(void *context, struct properties_field_u32_pair_list *,
                                                enum layout_kind *out, struct trap *error),
                                   void *read_context,
                                   bool (*lower)(void *context, uint32_t, uint32_t *out, struct trap *error),
                                   void *lower_context, struct field_run *out, struct trap *error) {
    struct field_run_option known = tree_sparse_field_run_get(&self->entries, id);
    if (known.some) {
        *out = known.value;
        return true;
    }
    self->scratch.count = 0;
    enum layout_kind kind = LAYOUT_KIND_CONTAINER;
    TRY(read(read_context, &self->scratch, &kind, error));
    uint32_t len = self->scratch.count;
    struct field_run entry = {.chunk = 0, .start = 0, .len = len, .stored = 0, .kind = kind};
    if (len != 0) {
        struct field_entry_u32_list *last = LAST(self->chunks);
        if (!last || last->room - last->count < len) {
            // Small forests start small. An oversized declaration gets a whole chunk.
            uint32_t capacity = last ? (2 * last->room < 4096 ? 2 * last->room : 4096) : 32;
            if (capacity < len)
                capacity = len;
            struct field_entry_u32_list chunk = {};
            list_grow((void **)&chunk.at, &chunk.room, 0, capacity, sizeof *chunk.at);
            PUSH(&self->chunks, chunk);
        }
        entry.chunk = self->chunks.count - 1;
        struct field_entry_u32_list *chunk = LAST(self->chunks);
        entry.start = chunk->count;
        EACH (pair, self->scratch) {
            uint32_t body = 0;
            if (!lower(lower_context, pair->second, &body, error)) {
                chunk->count = entry.start;
                return false;
            }
            entry.stored += !properties_field_unsets_on_refusal(pair->first);
            PUSH(chunk, ((struct field_entry_u32){pair->first, pair->second, body}));
        }
    }
    tree_sparse_field_run_insert(&self->entries, id, entry);
    *out = entry;
    return true;
}

// tree.rs:179-185
struct field_entry_u32_list tree_declarations_u32_fields(const struct tree_declarations_u32 *self,
                                                         struct field_run entry) {
    if (entry.len == 0)
        return (struct field_entry_u32_list){};
    struct field_entry_u32_list *chunk = &self->chunks.at[entry.chunk];
    return (struct field_entry_u32_list){.at = chunk->at + entry.start, .count = entry.len};
}

// tree.rs:187-215
bool tree_declarations_u32_evaluate(const struct tree_declarations_u32 *self, struct field_run entry,
                                    uint32_t id, struct slice key,
                                    bool (*evaluate)(void *context, struct field_entry_u32,
                                                     struct plan_value_option *out, struct trap *error),
                                    void *context, struct core_tree_node_plan_value *out,
                                    struct trap *error) {
    struct text_row_plan_value row = {.key = key};
    struct properties_field_plan_value_option_pair_list fields = {};
    EACH (binding, tree_declarations_u32_fields(self, entry)) {
        struct plan_value_option value = {};
        TRY(evaluate(context, *binding, &value, error));
        if (binding->field.kind == PROPERTIES_FIELD_TEXT)
            row.text = value;
        else if (binding->field.kind == PROPERTIES_FIELD_STRING
                 && binding->field.string == STRING_PROPERTY_TEST_ID)
            row.test_id = value;
        else
            PUSH(&fields, ((struct properties_field_plan_value_option_pair){binding->field, value}));
    }
    *out = (struct core_tree_node_plan_value){
        .row = row,
        .declaration = id,
        .kind = entry.kind,
        .fields = fields,
    };
    return true;
}

// tree.rs:226-253
bool tree_attach(struct core_turn *turn, struct slot_id parent, struct core_fault *error) {
    struct field_desc_list fields =
        LIST_OF(struct field_desc_list, text_field(0, WIRE_KIND_UTF8), text_field(1, WIRE_KIND_UTF8),
                text_field(2, WIRE_KIND_BOOL), text_field(3, WIRE_KIND_UTF8), text_field(4, WIRE_KIND_BOOL),
                text_field(5, WIRE_KIND_U32), text_field(6, WIRE_KIND_U32));
    struct row_schema schema = {.desc = {.tag = 2, .version = 1, .fields = fields}, .key_field = 0};
    struct row_binding binding = {.text_field = 1, .named_text = true, .declared_kind = {true, 6}};
    return core_turn_mount_collection(turn, parent, schema, binding, error);
}

// tree.rs:262-272
struct keyed_scalar_list tree_take_fields(struct core_tree_node_plan_value *node,
                                          struct slice (*text)(const struct plan_value *)) {
    struct text_row_plan_value row = {
        .key = TAKE(&node->row.key),
        .text = TAKE(&node->row.text),
        .test_id = TAKE(&node->row.test_id),
    };
    struct keyed_scalar_x2 extra = {{{.kind = KEYED_SCALAR_U32, .u32 = node->declaration},
                                     {.kind = KEYED_SCALAR_U32, .u32 = node->kind}}};
    return text_row_plan_value_fields_2(row, text, extra);
}

// tree.rs:273-294: the label of an update; the other edits have none.
static struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option tree_apply_labels_label(
    void *context, struct tree_placed_plan_value *edit) {
    (void)context;
    if (edit->kind != TREE_PLACED_PLAN_VALUE_UPDATE)
        return (struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option){};
    struct core_tree_node_plan_value *node = &edit->update.node;
    if (node->row.test_id.some || !node->row.text.some)
        return (struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option){};
    return (struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option){
        true, {edit->update.id, &node->row.key, &node->row.text.value, node->declaration, node->kind}};
}

// tree.rs:273-294
bool tree_apply_labels(struct core_turn *turn, struct slot_id parent,
                       struct tree_placed_plan_value_list *edits,
                       struct slice (*text)(const struct plan_value *), bool *out, struct core_fault *error) {
    return tree_project_labels_plan_value_tree_placed_plan_value(
        turn, parent, edits, text, false, tree_apply_labels_label, nullptr, out, error);
}

// tree.rs:298-308: the label of a retained text leaf, with the declaration it is given.
static struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option tree_update_labels_label(
    void *context, struct slot_id_slice_plan_value_option_triple *edit) {
    uint32_t declaration = *(uint32_t *)context;
    if (!edit->third.some)
        return (struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option){};
    return (struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option){
        true, {edit->first, &edit->second, &edit->third.value, declaration, LAYOUT_KIND_TEXT}};
}

// A retained text leaf needs no children or declarations to publish.
// A refused text or stale identity leaves all keys available for full placement.
// tree.rs:298-308
bool tree_update_labels(struct core_turn *turn, struct slot_id parent, uint32_t declaration,
                        struct slot_id_slice_plan_value_option_triple_list *labels,
                        struct slice (*text)(const struct plan_value *), bool *out,
                        struct core_fault *error) {
    return tree_project_labels_plan_value_slot_id_slice_plan_value_option_triple(
        turn, parent, labels, text, true, tree_update_labels_label, &declaration, out, error);
}

struct tree_change {
    struct slot_id id;
    struct slice key;
    struct slice value;
};
LIST(tree_change_list, struct tree_change);

// The label of each edit, computed before any change: its row, key, text, declaration and kind.
LIST(tree_label_list, struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option);

struct tree_stage {
    struct slot_id parent;
    struct receipt_base base;
    struct tree_change_list changes;
};

static bool tree_text_is(void *context, struct slice s) {
    return slice_equal(s, *(struct slice *)context);
}

// The labels still stand for the rows they name: each is a live declared row with the same key,
// declaration and kind, and, unless metadata is kept, no test id.
static bool tree_labels_match(struct core_turn *turn, const struct keyed_collection *current,
                              struct tree_label_list labels, bool keep_metadata) {
    EACH (label, labels) {
        if (!label->some)
            return false;
        const struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple *l = &label->value;
        const struct keyed_row *krow = keyed_collection_row(current, l->first);
        if (!krow || krow->fields.kind != ROW_FIELDS_DECLARED)
            return false;
        struct declared_row *row = krow->fields.declared;
        if (!slot_allocator_contains(&turn->session->arena, l->first) || !declared_row_has_text(row))
            return false;
        if (!keep_metadata && (declared_row_has_test_id(row) || row->test_id.some))
            return false;
        if (row->declaration != l->fourth || row->kind != (uint32_t)l->fifth)
            return false;
        if (row->key.kind != KEYED_SCALAR_UTF8 || !slice_equal(row->key.utf8, *l->second))
            return false;
    }
    return true;
}

static bool tree_stage_changes(void *context, struct core_session *s, struct core_fault *error) {
    struct tree_stage *stage = context;
    const struct keyed_collection *c = core_session_collection(s, stage->parent);
    if (!slot_allocator_contains(&s->arena, stage->parent) || !c
        || !receipt_base_equal(keyed_collection_base(c), stage->base)) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
        return false;
    }
    return core_session_begin_keyed(s, stage->base, error);
}

// Validate the whole receipt before projecting a value or consuming a key.
// tree.rs:313-416
static bool tree_project_labels_core(struct core_turn *turn, struct slot_id parent,
                                     struct tree_label_list labels,
                                     struct slice (*text)(const struct plan_value *), bool keep_metadata,
                                     bool *out, struct core_fault *error) {
    const struct keyed_collection *current = core_turn_collection(turn, parent);
    if (!current || !current->binding.declared_kind.some
        || !tree_labels_match(turn, current, labels, keep_metadata)) {
        *out = false;
        return true;
    }
    // Compare against the original receipt, including repeated IDs.
    struct tree_change_list changes = {};
    EACH (label, labels) {
        const struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple *l = &label->value;
        struct slice value = text(l->third);
        const struct keyed_row *row = keyed_collection_row(current, l->first);
        if (!row)
            UNREACHABLE("validated label");
        bool same = false;
        TRY(keyed_row_with_text_field_bool(row, 1, tree_text_is, &value, &same, error));
        if (!same)
            PUSH(&changes, ((struct tree_change){l->first, TAKE(l->second), value}));
    }
    if (!changes.count) {
        *out = true;
        return true;
    }
    struct tree_stage stage = {.parent = parent, .base = keyed_collection_base(current), .changes = changes};
    TRY(core_turn_stage_unit(turn, tree_stage_changes, &stage, error));
    EACH (change, changes) {
        const struct keyed_collection *c = keyed_collections_get(&turn->session->keyed, parent);
        if (!c)
            UNREACHABLE("validated parent");
        const struct keyed_row *krow = keyed_collection_row(c, change->id);
        if (!krow || krow->fields.kind != ROW_FIELDS_DECLARED)
            UNREACHABLE("validated declared row");
        struct declared_row *row = krow->fields.declared;
        if (declared_row_text_eq(row, change->value))
            continue;
        uint32_t declaration = row->declaration;
        uint32_t kind = row->kind;
        uint8_t flags = row->flags;
        struct slice_option test_id = row->test_id;
        TRY(core_turn_set_text(turn, change->id, change->value, error));
        struct scene_delta_text_option new_text = {};
        if (change->value.length) {
            const struct scene_delta_text *staged = core_session_current_text(turn->session, change->id);
            if (!staged)
                UNREACHABLE("set_text stages the value for a live slot");
            new_text = (struct scene_delta_text_option){true, *staged};
        }
        struct declared_row *fresh = BOX((struct declared_row){
            .key = {KEYED_SCALAR_UTF8, .utf8 = change->key},
            .text = new_text,
            .test_id = test_id,
            .declaration = declaration,
            .kind = kind,
            .flags = flags,
        });
        struct keyed_collection *edited = keyed_collections_edit(&turn->session->keyed, parent);
        struct keyed_row *target = keyed_rows_get_mut(&edited->rows, slot_id_bits(change->id));
        if (!target)
            UNREACHABLE("validated declared row");
        target->fields = (struct row_fields){.kind = ROW_FIELDS_DECLARED, .declared = fresh};
    }
    *out = true;
    return true;
}

// tree.rs:313-416
static bool tree_project_labels_plan_value_slot_id_slice_plan_value_option_triple(
    struct core_turn *turn, struct slot_id parent, struct slot_id_slice_plan_value_option_triple_list *edits,
    struct slice (*text)(const struct plan_value *), bool keep_metadata,
    struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option (*label)(
        void *context, struct slot_id_slice_plan_value_option_triple *),
    void *context, bool *out, struct core_fault *error) {
    struct tree_label_list labels = {};
    EACH (edit, *edits)
        PUSH(&labels, label(context, edit));
    return tree_project_labels_core(turn, parent, labels, text, keep_metadata, out, error);
}

// tree.rs:313-416
static bool tree_project_labels_plan_value_tree_placed_plan_value(
    struct core_turn *turn, struct slot_id parent, struct tree_placed_plan_value_list *edits,
    struct slice (*text)(const struct plan_value *), bool keep_metadata,
    struct slot_id_slice_mut_plan_value_ref_u32_layout_kind_tuple_option (*label)(
        void *context, struct tree_placed_plan_value *),
    void *context, bool *out, struct core_fault *error) {
    struct tree_label_list labels = {};
    EACH (edit, *edits)
        PUSH(&labels, label(context, edit));
    return tree_project_labels_core(turn, parent, labels, text, keep_metadata, out, error);
}
