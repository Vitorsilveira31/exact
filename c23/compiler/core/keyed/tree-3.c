// engine/core/src/keyed/tree.rs
#include "../core.h"

// Rust's Prepared, and the lists and options the walk keeps beside it.
struct tree_prepared_option {
    bool some;
    struct tree_prepared value;
};
LIST(tree_sizes, size_t);
LIST(tree_parts, struct siblings_part_plan_value_list);
struct tree_text_context {
    struct slice (*text)(const struct plan_value *);
};
enum { TREE_PEER_BUCKETS = 32, TREE_BLOCK_BUCKETS = 8 };

static bool tree_begin_children(struct core_turn *turn, struct slot_id parent,
                                struct core_tree_node_plan_value_list nodes,
                                struct slice (*text)(const struct plan_value *), struct core_fault *error);
static bool tree_append_child(struct core_turn *turn, struct slot_id parent,
                              struct core_tree_node_plan_value *node,
                              struct slice (*text)(const struct plan_value *), struct slot_id_list *ids,
                              struct inline_style inline_, struct slot_id_option peer, struct slot_id *out,
                              struct core_fault *error);

static void add_keys_compared(void *context, struct table_counters *counts) {
    counts->keys_compared += *(const uint64_t *)context;
}

static void add_rows_reconciled(void *context, struct table_counters *counts) {
    counts->rows_reconciled += *(const uint64_t *)context;
}

static struct bool_option tree_compare_row(void *context, const struct keyed_row *held,
                                           const struct core_tree_node_plan_value *node, size_t) {
    return tree_matches_row(held, node, ((const struct tree_text_context *)context)->text);
}

static struct keyed_scalar_list tree_take_row(void *context, struct core_tree_node_plan_value *node) {
    return tree_take_fields(node, ((const struct tree_text_context *)context)->text);
}

// tree.rs:769-794
bool tree_reconcile_siblings(
    const struct siblings_plan_value *siblings, struct core_turn *turn, struct slot_id parent,
    struct core_tree_node_plan_value_list nodes, const struct instances_instances_plan_value *previous,
    struct instances_instances_plan_value *next, struct slice (*text)(const struct plan_value *),
    bool (*same)(const struct plan_value *, const struct plan_value *),
    bool (*publish)(void *context, struct properties_field, struct core_turn *, struct slot_id,
                    const struct plan_value *, struct core_fault *error),
    void *context,
    struct value_style_value_option (*literals)(struct style_prop_id, const struct plan_value *,
                                                const struct named_named *),
    struct core_fault *error) {
    struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_list pending = {};
    PUSH(&pending,
         ((struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple){
             parent, nodes,
             siblings ? siblings_plan_value_retained(siblings) : (struct siblings_part_plan_value_list){}}));
    return tree_descend(turn, pending, (struct slot_id_option){true, parent}, previous, next, text, same,
                        publish, context, nullptr, nullptr, literals,
                        siblings ? siblings_plan_value_refreshed(siblings)
                                 : (struct slice_refreshed_plan_value_pair_list){},
                        error);
}

// tree.rs:798-823
bool tree_reconcile_with(const struct siblings_plan_value *siblings, struct core_turn *turn,
                         struct slot_id parent, struct core_tree_node_plan_value_list nodes,
                         const struct instances_instances_plan_value *previous,
                         struct instances_instances_plan_value *next,
                         struct slice (*text)(const struct plan_value *),
                         bool (*same)(const struct plan_value *, const struct plan_value *),
                         bool (*publish)(void *context, struct properties_field, struct core_turn *,
                                         struct slot_id, const struct plan_value *, struct core_fault *error),
                         void *publish_context, bool (*owned)(void *context, struct slice, struct slot_id),
                         void *owned_context, struct core_fault *error) {
    struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_list pending = {};
    PUSH(&pending,
         ((struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple){
             parent, nodes,
             siblings ? siblings_plan_value_retained(siblings) : (struct siblings_part_plan_value_list){}}));
    return tree_descend(turn, pending, (struct slot_id_option){true, parent}, previous, next, text, same,
                        publish, publish_context, owned, owned_context, nullptr,
                        siblings ? siblings_plan_value_refreshed(siblings)
                                 : (struct slice_refreshed_plan_value_pair_list){},
                        error);
}

// tree.rs:827-834
struct bool_option tree_matches_row(const struct keyed_row *held,
                                    const struct core_tree_node_plan_value *node,
                                    struct slice (*text)(const struct plan_value *)) {
    struct slice_option value = {}, name = {};
    if (node->row.text.some)
        value = (struct slice_option){true, text(&node->row.text.value)};
    if (node->row.test_id.some)
        name = (struct slice_option){true, text(&node->row.test_id.value)};
    return tree_matches_values(held, node, value, name);
}

// tree.rs:836-851
struct bool_option tree_matches_values(const struct keyed_row *held,
                                       const struct core_tree_node_plan_value *node,
                                       struct slice_option value, struct slice_option name) {
    return keyed_row_matches_declared(held, node->row.key, value.some ? value.value : (struct slice){},
                                      name.some, name.some ? name.value : (struct slice){}, value.some,
                                      node->declaration, (uint32_t)node->kind);
}

static bool begin_children_stage(void *context, struct core_session *s, struct core_fault *error) {
    const struct keyed_collection *collection = core_session_collection(s, *(const struct slot_id *)context);
    if (!collection) {
        *error = (struct core_fault){CORE_FAULT_INVALID_PLAN};
        return false;
    }
    return core_session_begin_keyed(s, keyed_collection_base(collection), error);
}

// tree.rs:855-881
// The children of a just-attached collection arrive in source order. Check the complete receipt
// before mounting, borrowing text until the scene owns it.
static bool tree_begin_children(struct core_turn *turn, struct slot_id parent,
                                struct core_tree_node_plan_value_list nodes,
                                struct slice (*text)(const struct plan_value *), struct core_fault *error) {
    // A text longer than u32::MAX bytes cannot be made here: lengths are uint32_t, so that refusal is left out.
    (void)text;
    uint64_t keys = 2 * (uint64_t)nodes.count;
    table_work_table_work_count(core_turn_table_work(turn), add_keys_compared, &keys);
    return core_turn_stage_unit(turn, begin_children_stage, &parent, error);
}

// tree.rs:883-925
static bool tree_append_child(struct core_turn *turn, struct slot_id parent,
                              struct core_tree_node_plan_value *node,
                              struct slice (*text)(const struct plan_value *), struct slot_id_list *ids,
                              struct inline_style inline_, struct slot_id_option peer, struct slot_id *out,
                              struct core_fault *error) {
    struct text_row_plan_value *row = &node->row;
    struct slice label = row->text.some ? text(&row->text.value) : (struct slice){};
    struct slice_option name = {};
    if (row->test_id.some)
        name = (struct slice_option){true, text(&row->test_id.value)};
    struct insert_point before = {INSERT_POINT_BEFORE, .before = parent};
    struct slot_id id = {};
    TRY(core_turn_mount_row(turn, parent, &before, label, node->kind, (struct style_site_option){}, inline_,
                            peer, &id, error));
    TRY(core_turn_body_paint(turn, id, (struct u32_option){true, node->declaration}, error));
    TRY(core_turn_text_present(turn, id, row->text.some, error));
    if (name.some)
        TRY(core_turn_set_string_property(turn, id, STRING_PROPERTY_TEST_ID, name.value, error));
    struct scene_delta_text_option text_option = {};
    if (label.length) {
        const struct scene_delta_text *current = core_session_current_text(turn->session, id);
        if (!current)
            UNREACHABLE("mounted text");
        text_option = (struct scene_delta_text_option){true, scene_delta_text_clone(current)};
    }
    struct slice_option test_id = {};
    if (name.some && name.value.length)
        test_id = name;
    struct slice key = TAKE(&row->key);
    struct declared_row *declared = BOX((struct declared_row){
        .key = {KEYED_SCALAR_UTF8, .utf8 = key},
        .text = text_option,
        .test_id = test_id,
        .declaration = node->declaration,
        .kind = (uint32_t)node->kind,
        .flags = (uint8_t)((name.some ? ROW_HAS_TEST_ID : 0) | (row->text.some ? ROW_HAS_TEXT : 0)),
    });
    struct row_fields fields = {ROW_FIELDS_DECLARED, .declared = declared};
    struct core_fault install_error = {};
    if (!core_turn_install_row(turn, parent, id, ids->count, fields, ids, &install_error)) {
        turn->fault = (struct core_fault_option){true, install_error};
        *error = install_error;
        return false;
    }
    *out = id;
    return true;
}

// tree.rs:929-1058
// Reconcile each parent's complete children, then theirs. Rows at `region` are counted as the
// region's rows.
bool tree_descend(
    struct core_turn *turn,
    struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_list pending,
    struct slot_id_option region, const struct instances_instances_plan_value *previous,
    struct instances_instances_plan_value *next, struct slice (*text)(const struct plan_value *),
    bool (*same)(const struct plan_value *, const struct plan_value *),
    bool (*publish)(void *context, struct properties_field, struct core_turn *, struct slot_id,
                    const struct plan_value *, struct core_fault *error),
    void *publish_context, bool (*owned)(void *context, struct slice, struct slot_id), void *owned_context,
    struct value_style_value_option (*literals)(struct style_prop_id, const struct plan_value *,
                                                const struct named_named *),
    struct slice_refreshed_plan_value_pair_list refreshed, struct core_fault *error) {
    // One recent slot per bucket for this walk only. A collision costs a miss.
    struct slot_id_option peers[TREE_PEER_BUCKETS] = {};
    struct tree_prepared_option blocks[TREE_BLOCK_BUCKETS] = {};
    struct slot_id_list ids = {};
    struct tree_sizes prepared = {};
    struct siblings_replaced replaced = {};
    bool partial = pending.count && pending.at[0].third.count;
    struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple *top;
    while ((top = POP(&pending))) {
        struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple item = *top;
        struct slot_id parent = item.first;
        struct core_tree_node_plan_value_list nodes = item.second;
        struct siblings_part_plan_value_list parts = item.third;
        if (region.some && slot_id_equal(region.value, parent)) {
            uint64_t reconciled = nodes.count;
            table_work_table_work_count(core_turn_table_work(turn), add_rows_reconciled, &reconciled);
        }
        prepared.count = 0;
        siblings_replaced_record(&replaced, parts);
        bool fresh = !core_turn_collection(turn, parent);
        if (fresh) {
            if (!nodes.count)
                continue;
            TRY(tree_attach(turn, parent, error));
        }
        if (parts.count) {
            ids = (struct slot_id_list){};
            TRY(siblings_replaced_place(&replaced, parts, turn, parent, &nodes, refreshed, previous, text,
                                        &ids, error));
        } else {
            ids.count = 0;
            if (fresh) {
                TRY(tree_begin_children(turn, parent, nodes, text, error));
                EACH (node, nodes) {
                    size_t at = node->declaration;
                    struct slot_id_option peer = peers[at % TREE_PEER_BUCKETS];
                    struct tree_prepared_option *block = &blocks[at % TREE_BLOCK_BUCKETS];
                    struct inline_style inline_ = {};
                    size_t skip = 0;
                    if (block->some && peer.some && slot_id_equal(peer.value, block->value.id)
                        && tree_prepared_matches(&block->value, node, next, same)) {
                        inline_ = inline_style_clone(&block->value.inline_);
                        skip = block->value.count;
                    } else if (literals) {
                        struct inline_style_size_pair style = {};
                        TRY(tree_prepare(turn, node, literals, true, &style, error));
                        inline_ = style.first;
                        skip = style.second;
                    }
                    if (inline_.kind == INLINE_STYLE_OWNED)
                        inline_.kind = INLINE_STYLE_SHARED;
                    struct slot_id id = {};
                    TRY(tree_append_child(turn, parent, node, text, &ids, inline_style_clone(&inline_), peer,
                                          &id, error));
                    if (skip > 0)
                        *block = (struct tree_prepared_option){true, {id, skip, inline_}};
                    if (literals)
                        PUSH(&prepared, skip);
                }
            } else {
                struct tree_text_context context = {text};
                bool matched = false;
                TRY(core_turn_update_matching_core_tree_node_plan_value(
                    turn, parent, &nodes, tree_compare_row, &context, tree_take_row, &context, &matched,
                    error));
                if (!matched) {
                    struct keyed_scalar_list_list rows = {};
                    EACH (node, nodes)
                        PUSH(&rows, tree_take_fields(node, text));
                    TRY(core_turn_replace_order(turn, parent, rows, error));
                }
                const struct keyed_collection *collection = core_turn_collection(turn, parent);
                if (!collection) {
                    *error = (struct core_fault){CORE_FAULT_INVALID_PLAN};
                    return false;
                }
                EXTEND(&ids, keyed_collection_iter(collection));
            }
        }
        // The walk below each node: the spans of the parts that are not reused, each repeated by its rows.
        struct tree_parts below = {};
        struct siblings_part_plan_value_ref_list spans = siblings_spans(parts);
        EACH (part, spans) {
            if ((*part)->reuse)
                continue;
            for (size_t row = 0; row < (*part)->rows; row++)
                PUSH(&below, siblings_part_plan_value_below(*part));
        }
        for (uint32_t i = 0; i < ids.count && i < nodes.count; i++) {
            struct slot_id id = ids.at[i];
            struct core_tree_node_plan_value *node = &nodes.at[i];
            size_t skip = i < prepared.count ? prepared.at[i] : 0;
            // Only the style was installed at mount. Retain the full field history.
            for (size_t f = 0; f < skip; f++) {
                struct properties_field_plan_value_option_pair *pair = &node->fields.at[f];
                if (pair->first.kind == PROPERTIES_FIELD_ROLE)
                    TRY(publish(publish_context, pair->first, turn, id,
                                pair->second.some ? &pair->second.value : nullptr, error));
            }
            struct siblings_part_plan_value_list nested =
                i < below.count ? below.at[i] : (struct siblings_part_plan_value_list){};
            struct core_tree_node_plan_value_list children = node->children;
            size_t at = node->declaration % TREE_PEER_BUCKETS;
            TRY(tree_publish_from(turn, id, peers[at], skip, node->fields, previous, next, same, publish,
                                  publish_context, error));
            peers[at] = (struct slot_id_option){true, id};
            if (owned) {
                bool owns = false;
                TRY(tree_owns(turn, parent, id, owned, owned_context, &owns, error));
                if (owns)
                    continue;
            }
            // A leaf needs a visit only to retire a previously mounted collection.
            if (nested.count || children.count || core_turn_collection(turn, id)) {
                struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple child = {
                    id, children, nested};
                PUSH(&pending, child);
            }
        }
    }
    if (REFRESHES) {
        EACH (pair, refreshed)
            TRY(refreshed_plan_value_publish(&pair->second, turn, previous, same, publish, publish_context,
                                             error));
    }
    if (partial) {
        struct instances_instances_plan_value taken = TAKE(next);
        *next = instances_instances_plan_value_staged_sites(previous, replaced.paths, replaced.fields, taken);
    }
    return true;
}

// tree.rs:1060-1072
bool tree_owns(const struct core_turn *turn, struct slot_id parent, struct slot_id id,
               bool (*owned)(void *context, struct slice, struct slot_id), void *context, bool *out,
               struct core_fault *error) {
    const struct keyed_collection *collection = core_turn_collection(turn, parent);
    if (!collection) {
        *error = (struct core_fault){CORE_FAULT_INVALID_PLAN};
        return false;
    }
    const struct keyed_row *row = keyed_collection_row(collection, id);
    if (!row) {
        *error = (struct core_fault){CORE_FAULT_STALE_SLOT};
        return false;
    }
    const struct keyed_scalar *key = keyed_row_key(row, 0);
    if (!key || key->kind != KEYED_SCALAR_UTF8) {
        *error = (struct core_fault){CORE_FAULT_TYPE_MISMATCH};
        return false;
    }
    *out = owned(context, key->utf8, id);
    return true;
}

// tree.rs:1075-1077
struct u32_option core_turn_declaration(const struct core_turn *self, struct slot_id id) {
    return core_session_declaration(self->session, id);
}

// tree.rs:1081-1084
const struct keyed_row *core_session_repeated_row(const struct core_session *self, struct slot_id id) {
    struct slot_id_option parent = {};
    struct core_fault ignored = {};
    if (!layout_seam_parent(&self->layout, id, &parent, &ignored) || !parent.some)
        return nullptr;
    const struct keyed_collection *collection = core_session_collection(self, parent.value);
    if (!collection)
        return nullptr;
    return keyed_collection_row(collection, id);
}

// tree.rs:1085-1087
struct u32_option core_session_declaration(const struct core_session *self, struct slot_id id) {
    const struct keyed_row *row = core_session_repeated_row(self, id);
    if (!row)
        return (struct u32_option){};
    return keyed_row_declaration(row);
}
