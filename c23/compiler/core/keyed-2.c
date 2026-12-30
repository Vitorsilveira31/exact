// engine/core/src/keyed.rs
#include "core.h"

enum : size_t { KEYED_GROUP = 16 };

static bool keyed_collection_held_label(const struct keyed_collection *self, const struct keyed_row *row,
                                        uint32_t position, int64_t count, struct slice *out,
                                        struct core_fault *error);
static bool keyed_collection_add_key(struct keyed_collection *self, const struct keyed_scalar *key,
                                     struct core_fault *error);
static void keyed_collection_drop_key(struct keyed_collection *self, const struct keyed_scalar *key);
static bool core_turn_retire_row(struct core_turn *self, struct slot_id id,
                                 struct slot_id_option handled_parent, struct core_fault *error);
static bool core_turn_apply_edits(struct core_turn *self, struct slot_id p, struct keyed_edit_list *edits,
                                  struct slot_id_list *inserted, struct inline_style_option initial,
                                  struct core_fault *error);

// keyed.rs:621-634
bool keyed_collection_label(const struct keyed_collection *self, struct keyed_scalar_list fields,
                            uint32_t position, int64_t count, struct slice *out, struct core_fault *error) {
    const struct keyed_scalar *field = &fields.at[self->binding.text_field];
    if (field->kind != KEYED_SCALAR_UTF8) {
        *error = (struct core_fault){.kind = CORE_FAULT_TYPE_MISMATCH};
        return false;
    }
    if (self->binding.render_with_position)
        return self->binding.render_with_position(field->utf8, count, position, out, error);
    *out = field->utf8;
    return true;
}

// keyed.rs:636-643
struct held_label_context {
    const struct keyed_collection *collection;
    uint32_t position;
    int64_t count;
};

static bool keyed_held_label_text(void *context, struct slice title, struct slice *out,
                                  struct core_fault *error) {
    const struct held_label_context *held = context;
    if (held->collection->binding.render_with_position)
        return held->collection->binding.render_with_position(title, held->count, held->position, out, error);
    return scene_delta_owned_text(title, out, error);
}

static bool keyed_collection_held_label(const struct keyed_collection *self, const struct keyed_row *row,
                                        uint32_t position, int64_t count, struct slice *out,
                                        struct core_fault *error) {
    struct held_label_context context = {self, position, count};
    struct slice_core_fault_result text = {};
    TRY(keyed_row_with_text_field_slice_core_fault_result(row, self->binding.text_field,
                                                          keyed_held_label_text, &context, &text, error));
    if (!text.ok) {
        *error = text.error;
        return false;
    }
    *out = text.value;
    return true;
}

// keyed.rs:644-648
static bool keyed_index_increment_bytes(void *context, struct u8_list bytes, struct core_fault *error) {
    return keyed_index_increment(context, bytes, error);
}

static void keyed_index_decrement_bytes(void *context, struct u8_list bytes) {
    keyed_index_decrement(context, bytes);
}

static bool keyed_collection_add_key(struct keyed_collection *self, const struct keyed_scalar *key,
                                     struct core_fault *error) {
    if (!self->keys)
        return true;
    return keyed_scalar_with_bytes_unit_core_fault_result(key, keyed_index_increment_bytes, self->keys,
                                                          error);
}

// keyed.rs:649-653
static void keyed_collection_drop_key(struct keyed_collection *self, const struct keyed_scalar *key) {
    if (self->keys)
        keyed_scalar_with_bytes_unit(key, keyed_index_decrement_bytes, self->keys);
}

// keyed.rs:694-699
struct keyed_collections keyed_collections_new(uint64_t session) {
    struct keyed_collections keyed = keyed_collections_default();
    keyed.session = session;
    return keyed;
}

// keyed.rs:700-703
struct u64_size_pair keyed_collections_address(struct slot_id parent) {
    size_t slot = parent.slot;
    return (struct u64_size_pair){slot / KEYED_GROUP, slot % KEYED_GROUP};
}

// keyed.rs:704-706
const struct keyed_collection *keyed_collections_get(const struct keyed_collections *self,
                                                     struct slot_id parent) {
    return keyed_collections_lookup(&self->items, parent);
}

// keyed.rs:707-714
const struct keyed_collection *keyed_collections_lookup(
    const struct directory_directory_collection_group *items, struct slot_id parent) {
    struct u64_size_pair address = keyed_collections_address(parent);
    const struct collection_group *group = directory_directory_collection_group_get(items, address.first);
    if (!group)
        return nullptr;
    const struct keyed_collection *item;
    if (group->kind == COLLECTION_GROUP_ONE) {
        item = &group->one;
    } else {
        item = group->many.at[address.second];
        if (!item)
            return nullptr;
    }
    return slot_id_equal(item->base.parent, parent) ? item : nullptr;
}

// keyed.rs:715-727
struct keyed_collection *keyed_collections_edit(struct keyed_collections *self, struct slot_id parent) {
    struct u64_size_pair address = keyed_collections_address(parent);
    struct collection_group *group =
        directory_directory_collection_group_get_mut(&self->items, address.first);
    if (group && group->kind == COLLECTION_GROUP_ONE && slot_id_equal(group->one.base.parent, parent))
        return &group->one;
    if (group && group->kind == COLLECTION_GROUP_MANY) {
        struct keyed_collection **slot = &group->many.at[address.second];
        if (!*slot || !slot_id_equal((*slot)->base.parent, parent))
            UNREACHABLE("validated source");
        OWN(slot, keyed_collection_clone(*slot));
        return *slot;
    }
    UNREACHABLE("validated source");
}

// keyed.rs:728-757
bool keyed_collections_attach(struct keyed_collections *self, struct keyed_collection collection,
                              struct core_fault *error) {
    struct u64_size_pair address = keyed_collections_address(collection.base.parent);
    struct collection_group *page = directory_directory_collection_group_get_mut(&self->items, address.first);
    if (!page) {
        directory_directory_collection_group_put(
            &self->items, address.first,
            (struct collection_group){.kind = COLLECTION_GROUP_ONE, .one = collection});
        return true;
    }
    if (page->kind == COLLECTION_GROUP_ONE) {
        struct u64_size_pair old = keyed_collections_address(page->one.base.parent);
        if (old.second == address.second) {
            *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
            return false;
        }
        struct keyed_collection first = page->one;
        struct keyed_collection_shared_x16 items = {};
        items.at[address.second] = BOX(collection);
        items.at[old.second] = BOX(first);
        page->kind = COLLECTION_GROUP_MANY;
        page->many = items;
    } else if (page->kind == COLLECTION_GROUP_MANY) {
        if (page->many.at[address.second]) {
            *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
            return false;
        }
        page->many.at[address.second] = BOX(collection);
    }
    return true;
}

// keyed.rs:758-773
void keyed_collections_detach(struct keyed_collections *self, struct slot_id parent) {
    if (!keyed_collections_get(self, parent))
        return;
    struct u64_size_pair address = keyed_collections_address(parent);
    const struct collection_group *group =
        directory_directory_collection_group_get(&self->items, address.first);
    if (group && group->kind == COLLECTION_GROUP_MANY) {
        struct collection_group *many =
            directory_directory_collection_group_get_mut(&self->items, address.first);
        many->many.at[address.second] = nullptr;
        for (size_t i = 0; i < KEYED_GROUP; i++)
            if (many->many.at[i])
                return;
    }
    directory_directory_collection_group_remove(&self->items, address.first);
}

// keyed.rs:776-784
bool core_session_begin_keyed(struct core_session *self, struct receipt_base base, struct core_fault *error) {
    struct slot_id p = base.parent;
    TRY(txn_journal_before_keyed(&self->scratch.journal, &self->keyed, error));
    if (base.version == UINT64_MAX) {
        *error = (struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW};
        return false;
    }
    keyed_collections_edit(&self->keyed, p)->base.version = base.version + 1;
    return true;
}

// keyed.rs:785-787
const struct keyed_collection *core_session_collection(const struct core_session *self, struct slot_id parent) {
    return keyed_collections_get(&self->keyed, parent);
}

// keyed.rs:803-805
struct scene_base core_session_scene_base(const struct core_session *self) {
    return scene_delta_scene_splice_base(&self->scene);
}

// keyed.rs:808-815
const struct keyed_collection *core_turn_collection(const struct core_turn *self, struct slot_id parent) {
    if (self->fault.some) {
        const struct keyed_collections *original =
            txn_journal_original_keyed(&self->session->scratch.journal);
        if (original)
            return keyed_collections_get(original, parent);
    }
    return keyed_collections_get(&self->session->keyed, parent);
}

// keyed.rs:816-850
struct mount_collection_args {
    struct slot_id parent;
    struct row_schema schema;
    struct row_binding binding;
};

static bool core_turn_mount_collection_stage(void *context, struct core_session *s,
                                             struct core_fault *error) {
    const struct mount_collection_args *args = context;
    struct slot_id parent = args->parent;
    if (!slot_allocator_contains(&s->arena, parent) || keyed_collections_get(&s->keyed, parent)) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
        return false;
    }
    // Keyed tree regions (`declared_kind.is_some()`, e.g. `if`/`for` branches containing
    // multi-run `text:` paragraphs) may attach child text runs onto a `Text`/`AbsentText`
    // paragraph parent; ordinary keyed collections still require a container (`1190/mount-container`).
    bool is_text_run_parent =
        args->binding.declared_kind.some && layout_seam_is_text_paragraph(&s->layout, parent);
    if (!is_text_run_parent)
        TRY(core_session_require_region_parent(s, parent, error));
    struct keyed_collection collection;
    TRY(keyed_collection_new(s->keyed.session, parent, args->schema, args->binding,
                             order_pool_clone(&s->keyed.orders), &collection, error));
    TRY(txn_journal_before_keyed(&s->scratch.journal, &s->keyed, error));
    if (!collection.binding.declared_kind.some
        || directory_directory_counted_order_tree_get(&s->keyed.parents, slot_id_bits(parent))) {
        struct counted_order_tree *order;
        TRY(keyed_collections_children(&s->keyed, parent, &order, error));
        uint32_t rank;
        TRY(counted_order_tree_insert_in_turn(order, counted_order_tree_len(order), parent, 0, &rank, error));
    }
    return keyed_collections_attach(&s->keyed, collection, error);
}

bool core_turn_mount_collection(struct core_turn *self, struct slot_id parent, struct row_schema schema,
                                struct row_binding binding, struct core_fault *error) {
    struct mount_collection_args args = {parent, schema, binding};
    return core_turn_stage_unit(self, core_turn_mount_collection_stage, &args, error);
}

// keyed.rs:886-888
bool core_turn_apply_keyed(struct core_turn *self, struct keyed_receipt receipt, struct core_fault *error) {
    return core_turn_apply_batch(self, receipt.base, &receipt.edits, nullptr, (struct inline_style_option){},
                                 error);
}

// keyed.rs:890-920
struct apply_batch_context {
    struct receipt_base base;
    struct keyed_edit_list *edits;
};

static bool core_turn_apply_batch_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct apply_batch_context *batch = context;
    struct slot_id p = batch->base.parent;
    if (!slot_allocator_contains(&s->arena, p)) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
        return false;
    }
    const struct keyed_collection *collection = keyed_collections_get(&s->keyed, p);
    if (!collection) {
        *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
        return false;
    }
    TRY(keyed_collection_validate(collection, batch->base, *batch->edits, error));
    TRY(core_session_begin_keyed(s, batch->base, error));
    // A removal changes the source before it detaches the child.
    bool removes = false;
    for (uint32_t i = 0; i < batch->edits->count; i++)
        removes |= batch->edits->at[i].kind != KEYED_EDIT_UPDATE;
    if (!directory_directory_counted_order_tree_get(&s->keyed.parents, slot_id_bits(p)) && removes) {
        struct counted_order_tree *order;
        TRY(keyed_collections_children(&s->keyed, p, &order, error));
    }
    return true;
}

bool core_turn_apply_batch(struct core_turn *self, struct receipt_base base, struct keyed_edit_list *edits,
                           struct slot_id_list *inserted, struct inline_style_option initial,
                           struct core_fault *error) {
    struct slot_id p = base.parent;
    struct apply_batch_context batch = {base, edits};
    TRY(core_turn_stage_unit(self, core_turn_apply_batch_stage, &batch, error));
    if (!core_turn_apply_edits(self, p, edits, inserted, initial, error)) {
        self->fault = (struct core_fault_option){true, *error};
        return false;
    }
    return true;
}

// keyed.rs:921-938
static bool core_turn_retire_row(struct core_turn *self, struct slot_id id,
                                 struct slot_id_option handled_parent, struct core_fault *error) {
    struct journal_write remove = {.kind = JOURNAL_WRITE_REMOVE, .remove = id};
    PUSH(&self->session->scratch.writes, remove);
    const struct keyed_collection *children = core_turn_collection(self, id);
    if (children) {
        if (children->binding.declared_kind.some) {
            // Detaching the parent drops the declared collection. Share its order
            // while retiring descendants without rebuilding or editing that order.
            struct counted_order_tree order;
            TRY(counted_order_tree_try_clone(&children->order, &order, error));
            struct slot_id_list ids = counted_order_tree_iter(&order);
            EACH (child, ids)
                TRY(core_turn_retire_row(self, *child, (struct slot_id_option){true, id}, error));
        } else {
            TRY(core_turn_replace_keyed(self, id, (struct keyed_scalar_list_list){}, error));
        }
    }
    return core_session_unmount_node(self->session, id, handled_parent, error);
}

// keyed.rs:940-969
bool core_turn_mount_row(struct core_turn *self, struct slot_id p, struct insert_point *before,
                         struct slice text, enum layout_kind kind, struct style_site_option site,
                         struct inline_style inline_, struct slot_id_option peer, struct slot_id *out,
                         struct core_fault *error) {
    struct style_site style;
    if (site.some) {
        style = site.value;
    } else if (self->session->keyed.row_site.some) {
        style = style_site_clone(&self->session->keyed.row_site.value);
    } else {
        struct style_rule rule = style_rule_initial_content_box();
        struct style_ir compiled;
        TRY(style_ir_compile(LIST_OF(struct style_rule_list, rule), &compiled, error));
        style = style_site_new(compiled);
        self->session->keyed.row_site = (struct style_site_option){true, style_site_clone(&style)};
    }
    return core_turn_layout_node_before(self, text, (struct slot_id_option){true, p}, kind,
                                        (struct constraints){}, style, inline_, peer, before, out, error);
}

// keyed.rs:971-999
bool core_turn_install_row(struct core_turn *self, struct slot_id p, struct slot_id id, uint32_t at,
                           struct row_fields row_fields, struct slot_id_list *inserted,
                           struct core_fault *error) {
    struct keyed_collection *c = keyed_collections_edit(&self->session->keyed, p);
    if (row_fields.kind == ROW_FIELDS_GENERIC)
        TRY(keyed_collection_add_key(c, &row_fields.generic.at[c->schema.key_field], error));
    uint32_t rank;
    TRY(counted_order_tree_insert_in_turn(&c->order, at, id, 1, &rank, error));
    keyed_rows_put(&c->rows, slot_id_bits(id),
                   (struct keyed_row){.fields = row_fields, .local_count = 0, .position = at});
    keyed_collection_count_visit(c);
    // A later edit can move this row away from the insertion index.
    if (inserted)
        PUSH(inserted, id);
    return true;
}

// keyed.rs:1001-1136
struct apply_next {
    bool some;
    uint32_t at;
    struct insert_point point;
};

// The position of `n` in the order, or `fallback` when it is out of range.
static struct slot_id order_select_or(const struct counted_order_tree *order, uint32_t n,
                                      struct slot_id fallback) {
    struct slot_id id;
    struct core_fault ignored;
    return counted_order_tree_select_logical(order, n, &id, &ignored) ? id : fallback;
}

static bool core_turn_apply_edits(struct core_turn *self, struct slot_id p, struct keyed_edit_list *edits,
                                  struct slot_id_list *inserted, struct inline_style_option initial,
                                  struct core_fault *error) {
    bool positioned =
        keyed_collections_get(&self->session->keyed, p)->binding.render_with_position != nullptr;
    size_t detached;
    TRY(core_session_detach_leading_rows(self->session, p, *edits, positioned, &detached, error));
    // The loop takes every edit out of the list, as Rust's drain does.
    struct keyed_edit_list drained = *edits;
    edits->count = 0;
    struct slot_id_option peer = {};
    struct apply_next next = {};
    for (size_t i = 0; i < drained.count; i++) {
        struct keyed_edit *edit = &drained.at[i];
        struct apply_next prior = next;
        next = (struct apply_next){};
        const struct keyed_collection *c = keyed_collections_get(&self->session->keyed, p);
        uint32_t n = counted_order_tree_len(&c->order);
        uint32_t pos_start = 0, pos_end = 0;
        switch (edit->kind) {
        case KEYED_EDIT_INSERT: {
            uint32_t at = edit->insert.at;
            struct keyed_scalar_list fields = edit->insert.fields;
            struct slice text;
            TRY(keyed_collection_label(c, fields, at, 0, &text, error));
            bool named = c->binding.named_text;
            bool is_declared = c->binding.declared_kind.some;
            struct insert_point point;
            if (prior.some && prior.at == at)
                point = prior.point;
            else
                point = (struct insert_point){.kind = INSERT_POINT_BEFORE,
                                              .before = order_select_or(&c->order, at, p)};
            enum layout_kind kind;
            struct style_site_option site;
            if (c->binding.declared_kind.some) {
                uint8_t index = c->binding.declared_kind.value;
                if (index >= fields.count || fields.at[index].kind != KEYED_SCALAR_U32) {
                    *error = (struct core_fault){.kind = CORE_FAULT_TYPE_MISMATCH};
                    return false;
                }
                struct layout_kind_option wire = layout_kind_wire(fields.at[index].u32);
                if (!wire.some) {
                    *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
                    return false;
                }
                kind = wire.value;
                site = (struct style_site_option){};
            } else {
                kind = LAYOUT_KIND_TEXT;
                site = (struct style_site_option){true, (struct style_site){}};
            }
            struct inline_style inline_;
            if (initial.some && initial.value.kind == INLINE_STYLE_SHARED)
                inline_ = inline_style_clone(&initial.value);
            else
                inline_ = TAKE(&initial).value;
            struct slot_id id;
            TRY(core_turn_mount_row(self, p, &point, text, kind, site, inline_, peer, &id, error));
            peer = (struct slot_id_option){true, id};
            next = (struct apply_next){true, at + 1, point};
            if (named)
                TRY(core_turn_stage_row_name(true, self, id, fields, error));
            struct row_fields row_fields = row_fields_new(fields, is_declared, self->session, id);
            TRY(core_turn_install_row(self, p, id, at, row_fields, inserted, error));
            pos_start = at + 1;
            pos_end = n + 1;
            break;
        }
        case KEYED_EDIT_UPDATE: {
            struct slot_id id = edit->update.id;
            struct keyed_scalar_list fields = edit->update.fields;
            const struct keyed_row *row = keyed_collection_row(c, id);
            if (!row) {
                *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
                return false;
            }
            if (keyed_row_equals_fields(row, fields))
                continue;
            bool is_declared = c->binding.declared_kind.some;
            bool renamed = c->binding.named_text && keyed_row_renamed_after_text(row, fields);
            size_t text_field = c->binding.text_field;
            if (!keyed_row_text_field_eq(row, text_field, &fields.at[text_field])) {
                uint32_t pos = row->position;
                struct slice text;
                TRY(keyed_collection_label(c, fields, pos, row->local_count, &text, error));
                TRY(core_turn_set_text(self, id, text, error));
            }
            if (renamed)
                TRY(core_turn_stage_row_name(false, self, id, fields, error));
            struct row_fields row_fields = row_fields_new(fields, is_declared, self->session, id);
            struct keyed_collection *edited = keyed_collections_edit(&self->session->keyed, p);
            keyed_rows_get_mut(&edited->rows, slot_id_bits(id))->fields = row_fields;
            keyed_collection_count_visit(edited);
            break;
        }
        case KEYED_EDIT_DELETE: {
            struct slot_id id = edit->delete;
            struct keyed_scalar key = {};
            bool has_key = false;
            if (!keyed_collection_unindexed(c)) {
                const struct keyed_row *row = keyed_collection_row(c, id);
                const struct keyed_scalar *row_key = row ? keyed_row_key(row, c->schema.key_field) : nullptr;
                if (!row_key) {
                    *error = (struct core_fault){.kind = CORE_FAULT_STALE_BASE};
                    return false;
                }
                key = keyed_scalar_clone(row_key);
                has_key = true;
            }
            struct keyed_collection *edited = keyed_collections_edit(&self->session->keyed, p);
            if (positioned || i >= detached) {
                struct u32_u32_pair removed;
                TRY(counted_order_tree_remove_in_turn(&edited->order, id, &removed, error));
                pos_start = removed.first;
                pos_end = n - 1;
            }
            if (has_key)
                keyed_collection_drop_key(edited, &key);
            keyed_rows_remove(&edited->rows, slot_id_bits(id));
            keyed_collection_count_visit(edited);
            struct slot_id_option handled_parent = {};
            if (i < detached)
                handled_parent = (struct slot_id_option){true, p};
            TRY(core_turn_retire_row(self, id, handled_parent, error));
            break;
        }
        case KEYED_EDIT_MOVE:
        case KEYED_EDIT_MOVE_BEFORE: {
            struct slot_id id = edit->kind == KEYED_EDIT_MOVE ? edit->move.id : edit->move_before.id;
            uint32_t old;
            TRY(counted_order_tree_rank_logical(&c->order, id, &old, error));
            uint32_t to;
            if (edit->kind == KEYED_EDIT_MOVE) {
                to = edit->move.dest_after_removal;
            } else {
                uint32_t rank = n;
                struct slot_id_option anchor = edit->move_before.anchor;
                if (anchor.some)
                    TRY(counted_order_tree_rank_logical(&c->order, anchor.value, &rank, error));
                to = rank - (uint32_t)(rank > old);
            }
            if (old == to)
                continue;
            struct keyed_collection *edited = keyed_collections_edit(&self->session->keyed, p);
            struct u32_u32_u32_triple moved;
            TRY(counted_order_tree_move_in_turn(&edited->order, id, to, &moved, error));
            struct slot_id anchor = order_select_or(&edited->order, to + 1, p);
            TRY(core_session_place_child(self->session, p, id, anchor, (struct bool_option){true, to > old},
                                         error));
            pos_start = old < to ? old : to;
            pos_end = (old > to ? old : to) + 1;
            break;
        }
        }
        if (positioned) {
            for (uint32_t pos = pos_start; pos < pos_end; pos++) {
                struct keyed_collection *edited = keyed_collections_edit(&self->session->keyed, p);
                struct slot_id id;
                TRY(counted_order_tree_select_logical(&edited->order, pos, &id, error));
                const struct keyed_row *row = keyed_collection_row(edited, id);
                struct slice text;
                TRY(keyed_collection_held_label(edited, row, pos, row->local_count, &text, error));
                keyed_rows_get_mut(&edited->rows, slot_id_bits(id))->position = pos;
                keyed_collection_count_visit(edited);
                TRY(core_turn_set_text(self, id, text, error));
            }
        }
    }
    return true;
}
