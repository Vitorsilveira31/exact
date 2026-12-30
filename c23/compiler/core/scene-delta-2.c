// engine/core/src/scene_delta.rs
#include "core.h"

// The contexts of the tree reads below: each one holds what its callback reads.
struct prior_row_bool_context {
    const struct scene_delta_tree_text_node *nodes;
    struct slot_id id;
    bool (*read)(void *context, const struct text_node *);
    void *context;
};

struct prior_row_unit_context {
    const struct scene_delta_tree_text_node *nodes;
    struct slot_id id;
    void (*read)(void *context, const struct text_node *);
    void *context;
};

struct resolved_context {
    const struct scene_delta_tree_text_node *nodes;
    struct slot_id id;
    struct slot_id (*read)(void *context, const struct text_node *);
    void *context;
};

struct resolved_option_context {
    const struct scene_delta_tree_text_node *nodes;
    struct slot_id id;
    struct slot_id_option (*read)(void *context, const struct text_node *);
    void *context;
};

struct tree_context {
    const struct scene_delta_tree_text_node *nodes;
};

struct ancestor_context {
    const struct scene_delta_tree_text_node *nodes;
    struct slot_id id;
};

struct number_context {
    struct slot_id id;
};

enum preorder_step {
    PREORDER_DONE,
    PREORDER_ROW,
    PREORDER_FAULT,
};

static bool slot_is(struct slot_id a, struct slot_id b) {
    return slot_id_equal(a, b);
}

static struct bool_option prior_row_bool_read(void *context, struct text_node *handle) {
    struct prior_row_bool_context *c = context;
    const struct text_node *cur = scene_delta_tree_text_node_read_row(c->nodes, handle);
    if (!slot_is(cur->id, c->id))
        return (struct bool_option){};
    return (struct bool_option){true, c->read(c->context, cur)};
}

static bool prior_row_unit_read(void *context, struct text_node *handle) {
    struct prior_row_unit_context *c = context;
    const struct text_node *cur = scene_delta_tree_text_node_read_row(c->nodes, handle);
    if (!slot_is(cur->id, c->id))
        return false;
    c->read(c->context, cur);
    return true;
}

static struct slot_id_option resolved_read(void *context, struct text_node *handle) {
    struct resolved_context *c = context;
    const struct text_node *row = scene_delta_tree_text_node_read_row(c->nodes, handle);
    if (!slot_is(row->id, c->id))
        return (struct slot_id_option){};
    return (struct slot_id_option){true, c->read(c->context, row)};
}

static struct slot_id_option_option resolved_option_read(void *context, struct text_node *handle) {
    struct resolved_option_context *c = context;
    const struct text_node *row = scene_delta_tree_text_node_read_row(c->nodes, handle);
    if (!slot_is(row->id, c->id))
        return (struct slot_id_option_option){};
    return (struct slot_id_option_option){true, c->read(c->context, row)};
}

// The parent of a row, when the row is `id` and has a layout with a parent.
static struct slot_id_option ancestor_parent_read(void *context, struct text_node *handle) {
    const struct ancestor_context *want = context;
    const struct text_node *row = scene_delta_tree_text_node_read_row(want->nodes, handle);
    if (!slot_is(row->id, want->id) || !row->layout.some)
        return (struct slot_id_option){};
    return row->layout.value.parent;
}

static struct slot_id current_row_id(void *context, struct text_node *handle) {
    struct tree_context *c = context;
    return scene_delta_tree_text_node_read_row(c->nodes, handle)->id;
}

static struct u32_option row_number_if_id(void *context, struct text_node *handle) {
    const struct number_context *want = context;
    if (!slot_is(handle->id, want->id))
        return (struct u32_option){};
    return (struct u32_option){true, handle->number};
}

static uint32_t text_node_number(void *context, struct text_node *handle) {
    (void)context;
    return handle->number;
}

static bool resolved_id(const struct reader_projection *self, uint32_t number, struct slot_id *out) {
    if (number <= SLOT_LIMIT) {
        if (!number)
            return false;
        *out = (struct slot_id){.slot = number - 1, .generation = 0};
        return true;
    }
    struct slot_id_option found = directory_directory_slot_id_get(&self->numbers, number);
    *out = found.value;
    return found.some;
}

static struct slot_id resolved_row_id(void *context, const struct text_node *row) {
    (void)context;
    return row->id;
}

// Reverses the elements of `list` from `start` to its end.
static void reverse_from(struct slot_id_list *list, uint32_t start) {
    for (uint32_t low = start, high = list->count; low + 1 < high; low++) {
        struct slot_id moved = list->at[low];
        list->at[low] = list->at[--high];
        list->at[high] = moved;
    }
}

// Starts a preorder walk: the roots, the first popped last.
static struct slot_id_list preorder_roots(struct slot_id_list roots) {
    struct slot_id_list pending = {};
    for (uint32_t i = roots.count; i-- > 0;)
        PUSH(&pending, roots.at[i]);
    return pending;
}

// Takes the next node of a preorder walk: its row, and its children, which are pushed to `pending`.
// A missing row ends the walk of that node without reading its children.
static enum preorder_step preorder_next(const struct reader_projection *self, struct slot_id_list *pending,
                                        struct slot_id_list *children, struct text_node *row,
                                        struct core_fault *error) {
    struct slot_id *top = POP(pending);
    if (!top)
        return PREORDER_DONE;
    struct slot_id id = *top;
    struct text_node_option found = reader_projection_get(self, id);
    if (!found.some) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
        return PREORDER_FAULT;
    }
    *row = found.value;
    children->count = 0;
    const struct child_order *order = directory_directory_child_order_get(&self->orders, slot_id_bits(id));
    if (order) {
        child_order_children(order, 0, child_order_len(order), children);
        for (uint32_t i = children->count; i-- > 0;)
            PUSH(pending, children->at[i]);
    }
    return PREORDER_ROW;
}

// scene_delta.rs:542-547
struct bool_option reader_projection_prior_row_bool(const struct reader_projection *self, struct slot_id id,
                                                    bool (*read)(void *context, const struct text_node *),
                                                    void *context) {
    struct prior_row_bool_context c = {&self->nodes, id, read, context};
    struct bool_option_option found =
        scene_delta_tree_text_node_at_bool_option(&self->nodes, id.slot, prior_row_bool_read, &c);
    return found.some ? found.value : (struct bool_option){};
}

// scene_delta.rs:542-547
bool reader_projection_prior_row_unit(const struct reader_projection *self, struct slot_id id,
                                      void (*read)(void *context, const struct text_node *), void *context) {
    struct prior_row_unit_context c = {&self->nodes, id, read, context};
    struct bool_option found =
        scene_delta_tree_text_node_at_bool(&self->nodes, id.slot, prior_row_unit_read, &c);
    return found.some && found.value;
}

// scene_delta.rs:548-561
bool reader_projection_set_directed(struct reader_projection *self, struct slot_id id, bool directed,
                                    struct core_fault *error) {
    return reader_projection_set_member(self, DIRECTED_MEMBERS_DIRECTED, id.slot, directed, error);
}

// scene_delta.rs:562-581
bool reader_projection_set_member(struct reader_projection *self, enum directed_members set, uint32_t slot,
                                  bool present, struct core_fault *error) {
    if (reader_projection_is_member(self, set, slot) == present)
        return true;
    if (!self->sets.some)
        self->sets = (struct node_sets_option){.some = true};
    return node_sets_set(&self->sets.value, set, slot, present, error);
}

// scene_delta.rs:582-584
uint64_t reader_projection_epoch(const struct reader_projection *self) {
    return self->epoch;
}

// scene_delta.rs:585-587
uint32_t reader_projection_len(const struct reader_projection *self) {
    return scene_delta_tree_text_node_len(&self->nodes);
}

// scene_delta.rs:591-593
struct text_node_option reader_projection_get(const struct reader_projection *self, struct slot_id id) {
    struct text_node_option node = scene_delta_tree_text_node_get(&self->nodes, id.slot);
    if (node.some && slot_is(node.value.id, id))
        return node;
    return (struct text_node_option){};
}

// scene_delta.rs:595-597
struct extended_option reader_projection_extended(const struct reader_projection *self, struct slot_id id) {
    const struct extended *value = directory_directory_extended_get(&self->extended, slot_id_bits(id));
    return value ? (struct extended_option){true, *value} : (struct extended_option){};
}

// scene_delta.rs:598-604
void reader_projection_set_extended(struct reader_projection *self, struct slot_id id,
                                    struct extended_option value) {
    uint64_t key = slot_id_bits(id);
    if (value.some)
        directory_directory_extended_put(&self->extended, key, value.value);
    else if (directory_directory_extended_get(&self->extended, key))
        directory_directory_extended_remove(&self->extended, key);
}

// scene_delta.rs:617-648
bool reader_projection_shown_texts(const struct reader_projection *self, struct slot_id_option root,
                                   struct text_query_option (*role)(void *context, struct slot_id),
                                   void *context, struct slice_list *out, struct core_fault *error) {
    struct slot_id_list pending = {};
    if (root.some)
        PUSH(&pending, root.value);
    for (;;) {
        struct slot_id *top = POP(&pending);
        if (!top)
            break;
        struct slot_id id = *top;
        // The role callback can advance the session while this snapshot stays live.
        struct text_node_option row = reader_projection_get(self, id);
        if (!row.some) {
            *error = (struct core_fault){.kind = CORE_FAULT_STALE_SLOT};
            return false;
        }
        struct text_query_option query = role(context, row.value.id);
        if (query.some && query.value.kind == TEXT_QUERY_TEXT) {
            struct slice text;
            if (!scene_delta_text_try_string(&row.value.text, &text, error))
                return false;
            PUSH(out, text);
        } else if (query.some && query.value.kind == TEXT_QUERY_FIELD) {
            struct scene_delta_text_option value =
                properties_properties_string(&row.value.properties, STRING_PROPERTY_VALUE);
            if (value.some) {
                struct slice text;
                // A secure field shows its mask; an empty value shows nothing to hide.
                struct slice_option mask = query.value.field.mask;
                if (mask.some && scene_delta_text_len(&value.value) != 0) {
                    if (!scene_delta_owned_text(mask.value, &text, error))
                        return false;
                } else if (!scene_delta_text_try_string(&value.value, &text, error)) {
                    return false;
                }
                PUSH(out, text);
            }
            continue;
        }
        const struct child_order *order =
            directory_directory_child_order_get(&self->orders, slot_id_bits(id));
        if (order) {
            uint32_t start = pending.count;
            child_order_children(order, 0, child_order_len(order), &pending);
            reverse_from(&pending, start);
        }
    }
    return true;
}

// scene_delta.rs:649-663
struct slot_id_option reader_projection_ancestor(const struct reader_projection *self, struct slot_id id,
                                                 bool (*accepts)(void *context, struct slot_id),
                                                 void *context) {
    for (;;) {
        if (accepts(context, id))
            return (struct slot_id_option){true, id};
        struct ancestor_context want = {&self->nodes, id};
        struct slot_id_option_option found =
            scene_delta_tree_text_node_at_slot_id_option(&self->nodes, id.slot, ancestor_parent_read, &want);
        if (!found.some || !found.value.some)
            return (struct slot_id_option){};
        id = found.value.value;
    }
}

// scene_delta.rs:665-670
struct text_node_slot_id_list_pair_core_fault_result_list reader_projection_preorder(
    const struct reader_projection *self, struct slot_id_list roots) {
    struct text_node_slot_id_list_pair_core_fault_result_list out = {};
    struct slot_id_list pending = preorder_roots(roots);
    struct slot_id_list children = {};
    struct text_node row = {};
    struct core_fault error = {};
    enum preorder_step step = preorder_next(self, &pending, &children, &row, &error);
    while (step != PREORDER_DONE) {
        struct text_node_slot_id_list_pair_core_fault_result item = {};
        if (step == PREORDER_FAULT) {
            item.error = error;
        } else {
            item.ok = true;
            item.value = (struct text_node_slot_id_list_pair){row, TAKE(&children)};
        }
        PUSH(&out, item);
        step = preorder_next(self, &pending, &children, &row, &error);
    }
    return out;
}

// scene_delta.rs:671-692
struct host_row_core_fault_result_list reader_projection_map_preorder_host_row(
    const struct reader_projection *self, struct slot_id_list roots,
    bool (*visit)(void *context, struct text_node, struct slot_id_list *, struct host_row *out,
                  struct core_fault *error),
    void *context) {
    struct host_row_core_fault_result_list out = {};
    struct slot_id_list pending = preorder_roots(roots);
    struct slot_id_list children = {};
    struct text_node row = {};
    struct core_fault error = {};
    enum preorder_step step = preorder_next(self, &pending, &children, &row, &error);
    while (step != PREORDER_DONE) {
        struct host_row_core_fault_result item = {};
        if (step == PREORDER_FAULT) {
            item.error = error;
        } else {
            struct host_row value = {};
            struct core_fault fault = {};
            item.ok = visit(context, row, &children, &value, &fault);
            if (item.ok)
                item.value = value;
            else
                item.error = fault;
        }
        PUSH(&out, item);
        step = preorder_next(self, &pending, &children, &row, &error);
    }
    return out;
}

// scene_delta.rs:671-692
struct text_node_slot_id_list_pair_core_fault_result_list
reader_projection_map_preorder_text_node_slot_id_list_pair(
    const struct reader_projection *self, struct slot_id_list roots,
    bool (*visit)(void *context, struct text_node, struct slot_id_list *,
                  struct text_node_slot_id_list_pair *out, struct core_fault *error),
    void *context) {
    struct text_node_slot_id_list_pair_core_fault_result_list out = {};
    struct slot_id_list pending = preorder_roots(roots);
    struct slot_id_list children = {};
    struct text_node row = {};
    struct core_fault error = {};
    enum preorder_step step = preorder_next(self, &pending, &children, &row, &error);
    while (step != PREORDER_DONE) {
        struct text_node_slot_id_list_pair_core_fault_result item = {};
        if (step == PREORDER_FAULT) {
            item.error = error;
        } else {
            struct text_node_slot_id_list_pair value = {};
            struct core_fault fault = {};
            item.ok = visit(context, row, &children, &value, &fault);
            if (item.ok)
                item.value = value;
            else
                item.error = fault;
        }
        PUSH(&out, item);
        step = preorder_next(self, &pending, &children, &row, &error);
    }
    return out;
}

// scene_delta.rs:693-695
struct slot_id_option reader_projection_current(const struct reader_projection *self, uint32_t slot) {
    struct tree_context c = {&self->nodes};
    return scene_delta_tree_text_node_at_slot_id(&self->nodes, slot, current_row_id, &c);
}

// scene_delta.rs:697-704
struct u32_option reader_projection_number(const struct reader_projection *self, struct slot_id id) {
    if (id.generation == 0)
        return (struct u32_option){true, id.slot + 1};
    struct number_context want = {id};
    struct u32_option_option found =
        scene_delta_tree_text_node_at_u32_option(&self->nodes, id.slot, row_number_if_id, &want);
    return found.some ? found.value : (struct u32_option){};
}

// scene_delta.rs:706-708
struct slot_id_option reader_projection_resolve(const struct reader_projection *self, uint32_t number) {
    return reader_projection_with_resolved_slot_id(self, number, resolved_row_id, nullptr);
}

// scene_delta.rs:711-724
struct slot_id_option reader_projection_with_resolved_slot_id(
    const struct reader_projection *self, uint32_t number,
    struct slot_id (*read)(void *context, const struct text_node *), void *context) {
    struct slot_id id;
    if (!resolved_id(self, number, &id))
        return (struct slot_id_option){};
    struct resolved_context c = {&self->nodes, id, read, context};
    struct slot_id_option_option found =
        scene_delta_tree_text_node_at_slot_id_option(&self->nodes, id.slot, resolved_read, &c);
    return found.some ? found.value : (struct slot_id_option){};
}

// scene_delta.rs:711-724
struct slot_id_option_option reader_projection_with_resolved_slot_id_option(
    const struct reader_projection *self, uint32_t number,
    struct slot_id_option (*read)(void *context, const struct text_node *), void *context) {
    struct slot_id id;
    if (!resolved_id(self, number, &id))
        return (struct slot_id_option_option){};
    struct resolved_option_context c = {&self->nodes, id, read, context};
    struct slot_id_option_option_option found =
        scene_delta_tree_text_node_at_slot_id_option_option(&self->nodes, id.slot, resolved_option_read, &c);
    return found.some ? found.value : (struct slot_id_option_option){};
}

// scene_delta.rs:725-727
struct text_node_option reader_projection_node_at(const struct reader_projection *self, uint32_t index) {
    return scene_delta_tree_text_node_select(&self->nodes, index);
}

// scene_delta.rs:728-773
bool reader_projection_set(struct reader_projection *self, uint32_t slot, struct text_node_option node,
                           struct text_node **out, struct core_fault *error) {
    if (slot >= SLOT_LIMIT) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    struct u32_option old_number = {};
    if (!directory_directory_slot_id_is_empty(&self->numbers))
        old_number = scene_delta_tree_text_node_at_u32(&self->nodes, slot, text_node_number, nullptr);
    bool pane = node.some && properties_properties_navigates(&node.value.properties);
    bool named = node.some && properties_properties_has_string(&node.value.properties, STRING_PROPERTY_ID);
    if (!reader_projection_set_member(self, DIRECTED_MEMBERS_PANE, slot, pane, error))
        return false;
    if (!reader_projection_set_member(self, DIRECTED_MEMBERS_NAMED, slot, named, error))
        return false;
    struct text_node *row = nullptr;
    if (node.some)
        row = BOX(node.value);
    // The row is kept by the tree and returned to the caller: two owners.
    if (!scene_delta_tree_text_node_set_handle(&self->nodes, slot, row ? SHARE(row) : nullptr, error))
        return false;
    if (old_number.some && old_number.value > SLOT_LIMIT) {
        if (!(node.some && node.value.number == old_number.value))
            directory_directory_slot_id_remove(&self->numbers, old_number.value);
    }
    if (node.some && node.value.number > SLOT_LIMIT) {
        if (!(old_number.some && old_number.value == node.value.number))
            directory_directory_slot_id_put(&self->numbers, node.value.number, node.value.id);
    }
    *out = row;
    return true;
}

// scene_delta.rs:796-801
struct slot_id stored_edit_id(const struct stored_edit *self) {
    if (self->kind == STORED_EDIT_REMOVED)
        return self->removed;
    const struct text_node *node = self->kind == STORED_EDIT_CREATED ? self->created : self->updated;
    return node->id;
}

// scene_delta.rs:809-819
size_t stored_edit_encoded_len(const struct stored_edit *self) {
    if (self->kind == STORED_EDIT_REMOVED)
        return 13;
    bool created = self->kind == STORED_EDIT_CREATED;
    const struct text_node *node = created ? self->created : self->updated;
    size_t layout = node->layout.some ? layout_output_wire_size(node->layout.value) : 0;
    return 13 + (created ? 4 : 0) + scene_delta_text_len(&node->text)
           + properties_properties_bytes(&node->properties) + layout;
}

// scene_delta.rs:846-851
size_t edit_record_bytes(const struct edit_record *self) {
    uint8_t extended_bits = self->extended & (uint8_t)~EDIT_RECORD_ORIGINAL;
    size_t bytes =
        stored_edit_encoded_len(&self->edit) + extended_wire_size(extended_bits) + (self->promoted ? 4 : 0);
    bool directed_edit = self->directed && self->edit.kind != STORED_EDIT_UPDATED;
    return bytes - (directed_edit ? 4 : 0);
}

static bool freeze_removed_edit(void *context, const struct edit_record *record) {
    const struct slot_freezer *freeze = context;
    if (record->edit.kind == STORED_EDIT_REMOVED)
        freeze->call(freeze->context, record->edit.removed);
    return true;
}

// scene_delta.rs:865-878
void scene_delta_pending_freeze_slots(const struct scene_delta_pending *self, struct slot_allocator *arena) {
    struct slot_freezer freeze = slot_allocator_freeze_removals(arena);
    if (!freeze.call)
        return;
    scene_delta_tree_edit_record_for_each_while(&self->edits, freeze_removed_edit, &freeze);
}

// scene_delta.rs:887-893
bool scene_delta_pending_any(const struct scene_delta_pending *self) {
#if EXACT_POSITIONS
    if (self->positions.some)
        return true;
#endif
    return scene_delta_pending_has_rows(self);
}

// scene_delta.rs:894-896
bool scene_delta_pending_has_rows(const struct scene_delta_pending *self) {
    return scene_delta_tree_edit_record_len(&self->edits) != 0
           || (self->children.some && scene_delta_tree_pending_splices_len(&self->children.value) != 0);
}

// scene_delta.rs:897-907
struct scene_delta_pending scene_delta_pending_empty_like(const struct scene_delta_pending *self) {
    struct scene_delta_pending out = {
#if EXACT_POSITIONS
        .positions = {},
#endif
    };
    out.edits = scene_delta_tree_edit_record_empty_like(&self->edits);
    if (self->children.some)
        out.children = (struct scene_delta_tree_pending_splices_option){
            true, scene_delta_tree_pending_splices_empty_like(&self->children.value)};
    return out;
}

// scene_delta.rs:908-924
bool scene_delta_pending_splice(struct scene_delta_pending *self, const struct splice_batch *batch,
                                struct reader_projection *reader, uint64_t epoch, struct core_fault *error) {
    struct splice_edit_list_list batches =
        LIST_OF(struct splice_edit_list_list, staged_edits_deref(&batch->edits));
    return scene_delta_pending_splice_batches(self, batch->base, batch->parent, batches, reader, epoch,
                                              error);
}

// scene_delta.rs:925-955
bool scene_delta_pending_splice_batches(struct scene_delta_pending *self, struct scene_base base,
                                        struct slot_id parent, struct splice_edit_list_list batches,
                                        struct reader_projection *reader, uint64_t epoch,
                                        struct core_fault *error) {
    if (!self->children.some)
        self->children = (struct scene_delta_tree_pending_splices_option){
            true, scene_delta_tree_pending_splices_default()};
    struct scene_delta_tree_pending_splices *children = &self->children.value;
    struct pending_splices_option old = scene_delta_tree_pending_splices_get(children, parent.slot);
    size_t old_bytes = old.some ? pending_splices_encoded_len(&old.value) : 0;
    struct pending_splices p =
        old.some ? old.value
                 : pending_splices_new(base, parent, reader_projection_child_order(reader, parent));
    // Acknowledging a flight changes the named base, but the suffix already
    // references precisely that order. Other parents may have advanced the epoch.
    p.base = base;
    struct pending_splices next = {};
    if (!splices_coalesce_splices_batches(&p, base, parent, epoch, (struct u32_slot_id_pair_list){}, batches,
                                          &next, error))
        return false;
    size_t bytes = pending_splices_encoded_len(&next);
    size_t total = self->bytes - old_bytes;
    if (total > SIZE_MAX - bytes) {
        *error = (struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW};
        return false;
    }
    self->bytes = total + bytes;
    const struct child_order *order = pending_splices_order(&next);
    if (child_order_is_empty(order))
        directory_directory_child_order_remove(&reader->orders, slot_id_bits(parent));
    else
        directory_directory_child_order_put(&reader->orders, slot_id_bits(parent), child_order_clone(order));
    return scene_delta_tree_pending_splices_set(children, parent.slot,
                                                (struct pending_splices_option){bytes != 0, next}, error);
}
