// engine/core/src/scene_delta.rs
#include "core.h"

static struct bool_option core_session_visit_edits(const struct core_session *self, struct u16_option field,
                                                   bool (*visit)(void *context, struct pending_item,
                                                                 struct scene_delta_moved_option),
                                                   void *context);

static struct edit_record *share_edit_record(void *context, struct edit_record *row) {
    (void)context;
    return SHARE(row);
}

static struct text_node *share_text_node(void *context, struct text_node *row) {
    (void)context;
    return SHARE(row);
}

static struct text_node *share_original(struct text_node *node) {
    return node ? SHARE(node) : nullptr;
}

static bool slot_is_current(const struct reader_projection *reader, struct slot_id id) {
    struct slot_id_option current = reader_projection_current(reader, id.slot);
    return current.some && slot_id_equal(current.value, id);
}

// scene_delta.rs:956-1045
bool scene_delta_pending_compose(struct scene_delta_pending *self, const struct reader_projection *base,
                                 struct slot_id id, struct text_node *new, struct extended_option extended,
                                 bool directed, struct core_fault *error) {
    struct edit_record *record =
        scene_delta_tree_edit_record_at_edit_record_shared(&self->edits, id.slot, share_edit_record, nullptr);
    const struct edit_record *previous =
        record ? scene_delta_tree_edit_record_read_row(&self->edits, record) : nullptr;
    bool was_update = previous && previous->edit.kind == STORED_EDIT_UPDATED;
    struct text_node *original =
        previous
            ? share_original(previous->original)
            : scene_delta_tree_text_node_at_text_node_shared(&base->nodes, id.slot, share_text_node, nullptr);
    // A row's border and scroll bounds are known exactly at its first edit; past it the
    // record says only whether the original had either, and an update of one that had
    // is never taken for its original (`1190/quiet-head`).
    struct extended_option original_extended = {};
    bool had;
    if (previous) {
        had = was_update && (previous->extended & EDIT_RECORD_ORIGINAL) != 0;
    } else {
        original_extended = reader_projection_extended(base, id);
        had = original_extended.some;
    }
    const struct text_node *old =
        original ? scene_delta_tree_text_node_read_row(&base->nodes, original) : nullptr;
    if (old && !slot_id_equal(old->id, id)) {
        old = nullptr;
    }
    bool old_directed;
    if (!previous) {
        old_directed =
            old != nullptr && reader_projection_is_member(base, DIRECTED_MEMBERS_DIRECTED, id.slot);
    } else {
        old_directed = old != nullptr && old->layout.some && old->layout.value.parent.some;
    }
    bool promoted = old_directed && new != nullptr && !directed;
    directed = directed || (old_directed && new == nullptr);
    bool changed = old != nullptr && new != nullptr && original != new && !text_node_equal(new, old);
    // Two rows that a dial has painted can be equal and have other colours.
    bool kept = (previous && had)
                || (was_update && new && new->layout.some && layout_output_dialled(&new->layout.value));
    bool existed = old != nullptr;
    bool has_edit = false;
    struct stored_edit edit = {};
    if (!existed && new) {
        has_edit = true;
        edit = (struct stored_edit){.kind = STORED_EDIT_CREATED, .created = new};
    } else if (existed && !new) {
        has_edit = true;
        edit = (struct stored_edit){.kind = STORED_EDIT_REMOVED, .removed = id};
    } else if (existed && new && (changed || !extended_option_equal(original_extended, extended) || kept)) {
        has_edit = true;
        edit = (struct stored_edit){.kind = STORED_EDIT_UPDATED, .updated = new};
    }
    bool is_update = has_edit && edit.kind == STORED_EDIT_UPDATED;
    uint8_t edit_extended = 0;
    if (has_edit && edit.kind != STORED_EDIT_REMOVED) {
        const struct text_node *edited = edit.kind == STORED_EDIT_CREATED ? edit.created : edit.updated;
        if (edited->layout.some) {
            edit_extended = extended.some ? extended_bits(&extended.value) : 0;
        }
    }
    edit_extended |= (uint8_t)((is_update && had) ? EDIT_RECORD_ORIGINAL : 0);
    struct edit_record_option new_edit = {};
    if (has_edit) {
        new_edit = (struct edit_record_option){
            .some = true,
            .value =
                {
                    .original = is_update ? original : nullptr,
                    .edit = edit,
                    .directed = directed,
                    .promoted = promoted,
                    .extended = edit_extended,
                },
        };
    }
    size_t bytes_without = self->bytes - (previous ? edit_record_bytes(previous) : 0);
    size_t bytes = bytes_without + (new_edit.some ? edit_record_bytes(&new_edit.value) : 0);
    if (bytes < bytes_without) {
        *error = (struct core_fault){.kind = CORE_FAULT_ALLOCATION_REFUSED};
        return false;
    }
    if (!scene_delta_tree_edit_record_set(&self->edits, id.slot, new_edit, error)) {
        return false;
    }
    if (is_update != was_update) {
        self->updates = self->updates - (uint32_t)was_update + (uint32_t)is_update;
        self->updated_slots ^= id.slot;
    }
    self->bytes = bytes;
    return true;
}

// scene_delta.rs:1159-1165
struct scene_base scene_delta_scene_splice_base(const struct scene_delta_scene *self) {
    return (struct scene_base){
        .acknowledged = self->acked,
        .frozen = self->flight,
        .head = self->reader.epoch,
    };
}

static bool scene_delta_visible_edit(void *context, struct edit_record *row) {
    const struct slot_id *id = context;
    return slot_id_equal(stored_edit_id(&row->edit), *id) && row->edit.kind != STORED_EDIT_CREATED;
}

// scene_delta.rs:1166-1175
bool scene_delta_scene_visible(const struct scene_delta_scene *self, struct slot_id id) {
    // A removed published slot cannot be live again until its removal is acknowledged.
    struct bool_option visible =
        scene_delta_tree_edit_record_at_bool(&self->pending.edits, id.slot, scene_delta_visible_edit, &id);
    if (visible.some) {
        return visible.value;
    }
    return slot_is_current(&self->reader, id);
}

// scene_delta.rs:1215-1222
bool scene_delta_scene_ack(struct scene_delta_scene *self, uint64_t epoch, struct core_fault *error) {
    if (!(self->flight.some && self->flight.value == epoch)) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
        return false;
    }
    self->acked = epoch;
    self->flight = (struct u64_option){};
    return true;
}

// scene_delta.rs:1228-1255
void core_session_release_records(struct core_session *self) {
    // Gives memory back only: nothing a session reports depends on it.
    (void)self;
}

static struct f32_x4_option reader_frame_of(void *context, struct text_node *row) {
    const struct slot_id *id = context;
    if (!slot_id_equal(row->id, *id)) {
        return (struct f32_x4_option){};
    }
    return (struct f32_x4_option){.some = true, .value = text_node_frame(row)};
}

// scene_delta.rs:1257-1263
struct f32_x4_option core_session_reader_frame(const struct core_session *self, struct slot_id id) {
    struct f32_x4_option_option at =
        scene_delta_tree_text_node_at_f32_x4_option(&self->scene.reader.nodes, id.slot, reader_frame_of, &id);
    if (!at.some) {
        return (struct f32_x4_option){};
    }
    return at.value;
}

struct height_change {
    struct slot_id id;
    struct f64_option (*retained)(void *context);
    void *context;
};

static bool height_changed(void *context, struct edit_record *record) {
    struct height_change *change = context;
    if (record->edit.kind == STORED_EDIT_CREATED) {
        const struct text_node *row = record->edit.created;
        if (!slot_id_equal(row->id, change->id)) {
            return false;
        }
        struct f64_option old = change->retained(change->context);
        return old.some && old.value != (double)text_node_frame(row).at[3];
    }
    const struct text_node *old = record->original;
    if (record->edit.kind != STORED_EDIT_UPDATED || !old) {
        return false;
    }
    const struct text_node *row = record->edit.updated;
    return slot_id_equal(row->id, change->id) && text_node_frame(row).at[3] != text_node_frame(old).at[3];
}

// scene_delta.rs:1267-1287
bool core_session_pending_height_change(const struct core_session *self, struct slot_id id,
                                        struct f64_option (*retained)(void *context), void *context) {
    struct height_change change = {id, retained, context};
    struct bool_option at =
        scene_delta_tree_edit_record_at_bool(&self->scene.pending.edits, id.slot, height_changed, &change);
    return at.some && at.value;
}

static bool property_changed(void *context, struct edit_record *record) {
    (void)context;
    const struct text_node *old = record->original;
    if (record->edit.kind != STORED_EDIT_UPDATED || !old) {
        return true;
    }
    const struct text_node *next = record->edit.updated;
    return !properties_properties_equal(&old->properties, &next->properties);
}

// scene_delta.rs:1291-1302
bool core_session_pending_property_change(const struct core_session *self, struct slot_id id) {
    struct bool_option at =
        scene_delta_tree_edit_record_at_bool(&self->scene.pending.edits, id.slot, property_changed, nullptr);
    return at.some && at.value;
}

// scene_delta.rs:1305-1307
bool core_session_has_revision(const struct core_session *self) {
    return !self->scene.flight.some && scene_delta_pending_any(&self->scene.pending);
}

// scene_delta.rs:1310-1312
bool core_session_awaiting_presentation(const struct core_session *self) {
    return self->scene.flight.some || scene_delta_pending_any(&self->scene.pending);
}

// scene_delta.rs:1338-1340
uint32_t core_session_pending_edit_count(const struct core_session *self) {
    return scene_delta_tree_edit_record_len(&self->scene.pending.edits);
}

// scene_delta.rs:1343-1345
uint32_t core_session_pending_update_count(const struct core_session *self) {
    return self->scene.pending.updates;
}

static struct slot_id edit_slot_id(void *context, const struct edit_record *record) {
    (void)context;
    return stored_edit_id(&record->edit);
}

// scene_delta.rs:1349-1352
struct slot_id_list core_session_pending_edit_ids(const struct core_session *self) {
    struct slot_id_list ids = {};
    struct encode_tree_cursor_edit_record cursor =
        scene_delta_tree_edit_record_iter(&self->scene.pending.edits);
    for (;;) {
        struct slot_id_option next =
            encode_tree_cursor_edit_record_next_mapped_slot_id(&cursor, edit_slot_id, nullptr);
        if (!next.some) {
            break;
        }
        PUSH(&ids, next.value);
    }
    return ids;
}

// scene_delta.rs:1357-1359
struct pending_change_option core_session_pending_change(const struct core_session *self) {
    return core_session_pending_change_moving(self, (struct u16_option){});
}

static bool pending_change_visit(void *context, struct pending_item item,
                                 struct scene_delta_moved_option moved) {
    struct pending_change *change = context;
    switch (item.kind) {
    case PENDING_ITEM_UPDATED:
        if (moved.some) {
            PUSH(&change->moved, moved.value);
        } else {
            PUSH(&change->updated, text_node_clone(item.updated));
        }
        break;
    case PENDING_ITEM_CREATED:
        PUSH(&change->created, item.created->id);
        break;
    case PENDING_ITEM_REMOVED:
        PUSH(&change->removed, item.removed);
        break;
    case PENDING_ITEM_PARENT:
        PUSH(&change->parents, item.parent);
        break;
    }
    return true;
}

// scene_delta.rs:1363-1383
struct pending_change_option core_session_pending_change_moving(const struct core_session *self,
                                                                struct u16_option field) {
    struct pending_change change = {};
    struct bool_option visited = core_session_visit_edits(self, field, pending_change_visit, &change);
    if (!visited.some) {
        return (struct pending_change_option){};
    }
    return (struct pending_change_option){.some = true, .value = change};
}

struct visit_pending_context {
    bool (*visit)(void *context, struct pending_item);
    void *context;
};

static bool visit_pending_item(void *context, struct pending_item item,
                               struct scene_delta_moved_option moved) {
    (void)moved;
    struct visit_pending_context *v = context;
    return v->visit(v->context, item);
}

// scene_delta.rs:1389-1391
struct bool_option core_session_visit_pending(const struct core_session *self,
                                              bool (*visit)(void *context, struct pending_item),
                                              void *context) {
    struct visit_pending_context v = {visit, context};
    return core_session_visit_edits(self, (struct u16_option){}, visit_pending_item, &v);
}

struct edit_visit {
    const struct core_session *self;
    struct u16_option field;
    bool (*visit)(void *context, struct pending_item, struct scene_delta_moved_option);
    void *context;
};

// A border, scroll bounds and typography are compared by the whole row.
static struct text_node *edit_original(const struct edit_record *record, struct u16_option field) {
#if EXACT_MOVED_ROWS
    bool plain = field.some && record->extended == 0;
    return plain ? share_original(record->original) : nullptr;
#else
    (void)record;
    (void)field;
    return nullptr;
#endif
}

static struct scene_delta_moved_option edit_moved(const struct edit_visit *v, struct text_node *original,
                                                  const struct text_node *node) {
    if (!original || !v->field.some) {
        return (struct scene_delta_moved_option){};
    }
    if (reader_projection_extended(&v->self->scene.reader, node->id).some) {
        return (struct scene_delta_moved_option){};
    }
    return text_node_moved(node, original, v->field.value);
}

static struct stored_edit_bool_bool_text_node_shared_tuple edit_step(void *context,
                                                                     const struct edit_record *record) {
    const struct edit_visit *v = context;
    return (struct stored_edit_bool_bool_text_node_shared_tuple){
        stored_edit_clone(&record->edit),
        record->directed,
        record->promoted,
        edit_original(record, v->field),
    };
}

static bool edit_is_created_at(void *context, struct edit_record *record) {
    (void)context;
    return record->edit.kind == STORED_EDIT_CREATED;
}

static bool edit_is_created(const struct scene_delta_pending *pending, struct slot_id id) {
    struct bool_option at =
        scene_delta_tree_edit_record_at_bool(&pending->edits, id.slot, edit_is_created_at, nullptr);
    return at.some && at.value;
}

static struct slot_id splice_parent(void *context, const struct pending_splices *splices) {
    (void)context;
    return pending_splices_parent(splices);
}

// scene_delta.rs:1393-1459
static struct bool_option core_session_visit_edits(const struct core_session *self, struct u16_option field,
                                                   bool (*visit)(void *context, struct pending_item,
                                                                 struct scene_delta_moved_option),
                                                   void *context) {
    const struct scene_delta_pending *pending = &self->scene.pending;
    // A visitor may release a frozen delta that shares these directory pools.
    struct edit_visit v = {self, field, visit, context};
    struct encode_tree_cursor_edit_record edits = scene_delta_tree_edit_record_iter(&pending->edits);
    for (;;) {
        struct stored_edit_bool_bool_text_node_shared_tuple_option next =
            encode_tree_cursor_edit_record_next_mapped_stored_edit_bool_bool_text_node_shared_tuple(
                &edits, edit_step, &v);
        if (!next.some) {
            break;
        }
        struct stored_edit edit = next.value.first;
        bool directed = next.value.second;
        bool promoted = next.value.third;
        struct text_node *original = next.value.fourth;
        if (promoted) {
            return (struct bool_option){};
        }
        bool keep = false;
        switch (edit.kind) {
        case STORED_EDIT_UPDATED:
            keep =
                visit(context, (struct pending_item){.kind = PENDING_ITEM_UPDATED, .updated = edit.updated},
                      edit_moved(&v, original, edit.updated));
            break;
        case STORED_EDIT_CREATED:
            if (!directed) {
                return (struct bool_option){};
            }
            keep =
                visit(context, (struct pending_item){.kind = PENDING_ITEM_CREATED, .created = edit.created},
                      (struct scene_delta_moved_option){});
            break;
        case STORED_EDIT_REMOVED:
            if (!directed) {
                return (struct bool_option){};
            }
            keep =
                visit(context, (struct pending_item){.kind = PENDING_ITEM_REMOVED, .removed = edit.removed},
                      (struct scene_delta_moved_option){});
            break;
        }
        if (!keep) {
            return (struct bool_option){.some = true, .value = false};
        }
    }
    if (pending->children.some) {
        struct encode_tree_cursor_pending_splices cursor =
            scene_delta_tree_pending_splices_iter(&pending->children.value);
        for (;;) {
            struct slot_id_option next =
                encode_tree_cursor_pending_splices_next_mapped_slot_id(&cursor, splice_parent, nullptr);
            if (!next.some) {
                break;
            }
            struct slot_id parent = next.value;
            if (slot_is_current(&self->scene.reader, parent) && !edit_is_created(pending, parent)
                && !visit(context, (struct pending_item){.kind = PENDING_ITEM_PARENT, .parent = parent},
                          (struct scene_delta_moved_option){})) {
                return (struct bool_option){.some = true, .value = false};
            }
        }
    }
    return (struct bool_option){.some = true, .value = true};
}

// scene_delta.rs:1463-1465
bool core_session_republish_whole(struct core_session *self, uint64_t refused, uint64_t *out,
                                  struct core_fault *error) {
    return core_session_freeze_reader(self, (struct u64_option){.some = true, .value = refused}, out, error);
}

// scene_delta.rs:1467-1476
bool core_session_freeze_reader(struct core_session *self, struct u64_option previous, uint64_t *out,
                                struct core_fault *error) {
    struct scene_delta_scene *scene = &self->scene;
    if (!u64_option_equal(scene->flight, previous)) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
        return false;
    }
    scene_delta_pending_freeze_slots(&scene->pending, &self->arena);
    scene->flight = (struct u64_option){.some = true, .value = scene->reader.epoch};
    scene->pending = scene_delta_pending_empty_like(&scene->pending);
    *out = scene->reader.epoch;
    return true;
}
