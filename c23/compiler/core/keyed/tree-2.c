// engine/core/src/keyed/tree.rs
#include "../core.h"

static bool tree_same_prefix(const struct core_tree_node_plan_value *node,
                             struct properties_field_plan_value_option_pair_list prior, size_t n,
                             bool (*same)(const struct plan_value *, const struct plan_value *));
static bool tree_initial_style(const struct core_turn *turn, struct tree_placed_plan_value_list edits,
                               bool (*same)(const struct plan_value *, const struct plan_value *),
                               struct value_style_value_option (*read)(struct style_prop_id,
                                                                       const struct plan_value *,
                                                                       const struct named_named *),
                               struct inline_style_size_pair *out, struct core_fault *error);

// tree.rs:472-502
bool tree_prepare(const struct core_turn *turn, const struct core_tree_node_plan_value *node,
                  struct value_style_value_option (*read)(struct style_prop_id, const struct plan_value *,
                                                          const struct named_named *),
                  bool through_roles, struct inline_style_size_pair *out, struct core_fault *error) {
    struct inline_style inline_ = {};
    const struct named_named *names = layout_seam_names(&turn->session->layout);
    size_t len = 0;
    while (len < node->fields.count
           && (node->fields.at[len].first.kind == PROPERTIES_FIELD_STYLE
               || (through_roles && node->fields.at[len].first.kind == PROPERTIES_FIELD_ROLE)))
        len++;
    if (len < node->fields.count && node->fields.at[len].first.kind == PROPERTIES_FIELD_BORDER) {
        *out = (struct inline_style_size_pair){};
        return true;
    }
    for (size_t i = 0; i < len; i++) {
        const struct properties_field_plan_value_option_pair *entry = &node->fields.at[i];
        if (entry->first.kind != PROPERTIES_FIELD_STYLE)
            continue;
        struct value_style_value_option typed = {};
        if (entry->second.some)
            typed = read(entry->first.style.id, &entry->second.value, names);
        if (!typed.some) {
            *out = (struct inline_style_size_pair){};
            return true;
        }
        struct style_operand operand = style_operand_binding(typed.value, entry->first.style.value);
        bool changed = false;
        if (!inline_style_set(&inline_, entry->first.style.id, (struct style_operand_option){true, operand},
                              (uint8_t)(len < 16 ? len : 16), &changed, error))
            return false;
    }
    *out = (struct inline_style_size_pair){inline_, len};
    return true;
}

// tree.rs:504-514
static bool tree_same_prefix(const struct core_tree_node_plan_value *node,
                             struct properties_field_plan_value_option_pair_list prior, size_t n,
                             bool (*same)(const struct plan_value *, const struct plan_value *)) {
    if (n < node->fields.count && properties_field_styles(node->fields.at[n].first))
        return false;
    if (prior.count < n || node->fields.count < n)
        return false;
    for (size_t i = 0; i < n; i++) {
        const struct properties_field_plan_value_option_pair *a = &node->fields.at[i];
        const struct properties_field_plan_value_option_pair *b = &prior.at[i];
        if (!properties_field_equal(a->first, b->first))
            return false;
        if (!a->second.some || !b->second.some || !same(&a->second.value, &b->second.value))
            return false;
    }
    return true;
}

// tree.rs:523-526
bool tree_prepared_matches(const struct tree_prepared *self, const struct core_tree_node_plan_value *node,
                           const struct instances_instances_plan_value *next,
                           bool (*same)(const struct plan_value *, const struct plan_value *)) {
    if (self->count < node->fields.count && node->fields.at[self->count].first.kind == PROPERTIES_FIELD_ROLE)
        return false;
    return tree_same_prefix(node, instances_instances_plan_value_fields(next, self->id), self->count, same);
}

// The next insert's node at or after `*from`, or null. Moves `*from` past the node it returns.
static const struct core_tree_node_plan_value *tree_next_insert(
    const struct tree_placed_plan_value_list *edits, uint32_t *from) {
    while (*from < edits->count) {
        const struct tree_placed_plan_value *edit = &edits->at[(*from)++];
        if (edit->kind == TREE_PLACED_PLAN_VALUE_INSERT)
            return &edit->insert.node;
    }
    return nullptr;
}

// Whether an inserted node shares the leading inline block of the first one.
static bool tree_shares_prefix(const struct core_tree_node_plan_value *other,
                               const struct core_tree_node_plan_value *first, size_t n,
                               bool (*same)(const struct plan_value *, const struct plan_value *)) {
    return other->declaration == first->declaration && other->kind == first->kind
           && tree_same_prefix(other, first->fields, n, same);
}

// tree.rs:529-558
static bool tree_initial_style(const struct core_turn *turn, struct tree_placed_plan_value_list edits,
                               bool (*same)(const struct plan_value *, const struct plan_value *),
                               struct value_style_value_option (*read)(struct style_prop_id,
                                                                       const struct plan_value *,
                                                                       const struct named_named *),
                               struct inline_style_size_pair *out, struct core_fault *error) {
    uint32_t at = 0;
    const struct core_tree_node_plan_value *first = tree_next_insert(&edits, &at);
    if (!first) {
        *out = (struct inline_style_size_pair){};
        return true;
    }
    struct inline_style_size_pair prepared = {};
    if (!tree_prepare(turn, first, read, false, &prepared, error))
        return false;
    size_t n = prepared.second;
    const struct core_tree_node_plan_value *second = tree_next_insert(&edits, &at);
    if (!second) {
        *out = prepared;
        return true;
    }
    if (n == 0 || !tree_shares_prefix(second, first, n, same)) {
        *out = (struct inline_style_size_pair){};
        return true;
    }
    for (const struct core_tree_node_plan_value *other = tree_next_insert(&edits, &at); other;
         other = tree_next_insert(&edits, &at)) {
        if (!tree_shares_prefix(other, first, n, same)) {
            *out = (struct inline_style_size_pair){};
            return true;
        }
    }
    struct inline_style values = prepared.first;
    if (values.kind != INLINE_STYLE_OWNED)
        UNREACHABLE("inline style is not owned");
    *out = (struct inline_style_size_pair){{.kind = INLINE_STYLE_SHARED, .shared = values.owned}, n};
    return true;
}

// The table counters of a reconciliation: `rows_reconciled` counts the rows it compared or edited.
static void tree_add_rows_reconciled(void *context, struct table_counters *counters) {
    counters->rows_reconciled += *(const uint64_t *)context;
}

// A row's optional text, as the keyed text row takes it.
static struct slice_option tree_option_text(const struct plan_value_option *value,
                                            struct slice (*text)(const struct plan_value *)) {
    if (!value->some)
        return (struct slice_option){};
    return (struct slice_option){true, text(&value->value)};
}

// The identity of text that is already a slice.
static struct slice tree_text_as_is(struct slice text) {
    return text;
}

// tree.rs:564-672
bool tree_place_prepared(
    struct core_turn *turn, struct slot_id parent, struct tree_placed_plan_value_list edits,
    const struct instances_instances_plan_value *previous, struct instances_instances_plan_value *next,
    struct slice (*text)(const struct plan_value *),
    bool (*same)(const struct plan_value *, const struct plan_value *),
    bool (*publish)(void *context, struct properties_field, struct core_turn *, struct slot_id,
                    const struct plan_value *, struct core_fault *error),
    void *publish_context, bool (*owned)(void *context, struct slice, struct slot_id), void *owned_context,
    struct value_style_value_option (*literals)(struct style_prop_id, const struct plan_value *,
                                                const struct named_named *),
    struct slot_id_list *out, struct core_fault *error) {
    struct inline_style_size_pair initial = {};
    if (literals && !tree_initial_style(turn, edits, same, literals, &initial, error))
        return false;
    uint64_t rows = edits.count;
    table_work_table_work_count(core_turn_table_work(turn), tree_add_rows_reconciled, &rows);
    struct slot_id_list slots = {};
    bool labelled = false;
    if (!tree_apply_labels(turn, parent, &edits, text, &labelled, error))
        return false;
    if (!labelled) {
        // The Rust reserves the keyed edits first (`try_reserve_exact`); an allocation here is never refused.
        struct keyed_edit_list keyed = {};
        // Take only the receipt fields: the bindings and children stay in the edits until every row is placed.
        EACH (edit, edits) {
            if (edit->kind == TREE_PLACED_PLAN_VALUE_DELETE) {
                PUSH(&keyed, ((struct keyed_edit){.kind = KEYED_EDIT_DELETE, .delete = edit->delete}));
            } else if (edit->kind == TREE_PLACED_PLAN_VALUE_MOVE) {
                PUSH(&keyed, ((struct keyed_edit){
                                 .kind = KEYED_EDIT_MOVE,
                                 .move = {.id = edit->move.id, .dest_after_removal = edit->move.to}}));
            } else if (edit->kind == TREE_PLACED_PLAN_VALUE_INSERT) {
                PUSH(&keyed,
                     ((struct keyed_edit){.kind = KEYED_EDIT_INSERT,
                                          .insert = {.at = edit->insert.at,
                                                     .fields = tree_take_fields(&edit->insert.node, text)}}));
            } else {
                struct core_tree_node_plan_value *node = &edit->update.node;
                struct slice_option value_text = tree_option_text(&node->row.text, text);
                struct slice_option name = tree_option_text(&node->row.test_id, text);
                const struct keyed_collection *collection = core_turn_collection(turn, parent);
                const struct keyed_row *held =
                    collection ? keyed_collection_row(collection, edit->update.id) : nullptr;
                if (held) {
                    struct bool_option matches = tree_matches_values(held, node, value_text, name);
                    if (matches.some && matches.value)
                        continue;
                }
                struct text_row_slice row = {
                    .key = TAKE(&node->row.key), .text = value_text, .test_id = name};
                struct keyed_scalar_x2 extra = {
                    .at = {{.kind = KEYED_SCALAR_U32, .u32 = node->declaration},
                           {.kind = KEYED_SCALAR_U32, .u32 = (uint32_t)node->kind}}};
                PUSH(&keyed, ((struct keyed_edit){.kind = KEYED_EDIT_UPDATE,
                                                  .update = {.id = edit->update.id,
                                                             .fields = text_row_slice_fields_2(
                                                                 row, tree_text_as_is, extra)}}));
            }
        }
        if (keyed.count) {
            const struct keyed_collection *collection = core_turn_collection(turn, parent);
            if (!collection) {
                *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
                return false;
            }
            if (!core_turn_apply_batch(turn, keyed_collection_base(collection), &keyed, &slots,
                                       (struct inline_style_option){true, initial.first}, error))
                return false;
        }
    }
    size_t fresh = 0;
    struct slot_id_option peer = {};
    struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple_list pending = {};
    EACH (edit, edits) {
        if (edit->kind == TREE_PLACED_PLAN_VALUE_DELETE || edit->kind == TREE_PLACED_PLAN_VALUE_MOVE)
            continue;
        struct slot_id id;
        struct core_tree_node_plan_value *node;
        size_t start;
        if (edit->kind == TREE_PLACED_PLAN_VALUE_INSERT) {
            if (fresh >= slots.count) {
                *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
                return false;
            }
            id = slots.at[fresh++];
            node = &edit->insert.node;
            start = initial.second;
        } else {
            id = edit->update.id;
            node = &edit->update.node;
            start = 0;
        }
        struct properties_field_plan_value_option_pair_list fields = node->fields;
        struct core_tree_node_plan_value_list children = node->children;
        if (!tree_publish_from(turn, id, peer, start, fields, previous, next, same, publish, publish_context,
                               error))
            return false;
        peer = (struct slot_id_option){true, id};
        if (owned) {
            bool inside = false;
            if (!tree_owns(turn, parent, id, owned, owned_context, &inside, error))
                return false;
            if (inside)
                continue;
        }
        if (children.count || core_turn_collection(turn, id))
            PUSH(&pending,
                 ((struct slot_id_core_tree_node_plan_value_list_siblings_part_plan_value_list_triple){
                     id, children, {}}));
    }
    if (pending.count) {
        if (!tree_descend(turn, pending, (struct slot_id_option){}, previous, next, text, same, publish,
                          publish_context, owned, owned_context, literals,
                          (struct slice_refreshed_plan_value_pair_list){}, error))
            return false;
    }
    *out = slots;
    return true;
}

// tree.rs:675-685
bool tree_publish_fields(struct core_turn *turn, struct slot_id id,
                         struct properties_field_plan_value_option_pair_list fields,
                         const struct instances_instances_plan_value *previous,
                         struct instances_instances_plan_value *next,
                         bool (*same)(const struct plan_value *, const struct plan_value *),
                         bool (*publish)(void *context, struct properties_field, struct core_turn *,
                                         struct slot_id, const struct plan_value *, struct core_fault *error),
                         void *context, struct core_fault *error) {
    return tree_publish_from(turn, id, (struct slot_id_option){}, 0, fields, previous, next, same, publish,
                             context, error);
}

// The fields of one run of style fields that `tree_publish_from` publishes together.
struct tree_publish_run {
    struct properties_field_plan_value_option_pair_list fields;
    struct properties_field_plan_value_option_pair_list old;
    size_t from, to;
    struct slot_id id;
    bool (*same)(const struct plan_value *, const struct plan_value *);
    bool (*publish)(void *context, struct properties_field, struct core_turn *, struct slot_id,
                    const struct plan_value *, struct core_fault *error);
    void *context;
};

static bool tree_publish_run(struct tree_publish_run *run, struct core_turn *turn, struct core_fault *error) {
    for (size_t i = run->from; i < run->to; i++) {
        const struct properties_field_plan_value_option_pair *entry = &run->fields.at[i];
        bool held = false;
        if (i < run->old.count) {
            const struct properties_field_plan_value_option_pair *old = &run->old.at[i];
            held = properties_field_equal(old->first, entry->first);
            if (held) {
                if (old->second.some && entry->second.some)
                    held = run->same(&old->second.value, &entry->second.value);
                else
                    held = !old->second.some && !entry->second.some;
            }
        }
        if (held)
            continue;
        const struct plan_value *value = entry->second.some ? &entry->second.value : nullptr;
        if (!run->publish(run->context, entry->first, turn, run->id, value, error))
            return false;
    }
    return true;
}

static bool tree_publish_run_in_style(void *context, struct core_turn *turn, struct core_fault *error) {
    return tree_publish_run(context, turn, error);
}

// tree.rs:687-752
bool tree_publish_from(struct core_turn *turn, struct slot_id id, struct slot_id_option peer, size_t start,
                       struct properties_field_plan_value_option_pair_list fields,
                       const struct instances_instances_plan_value *previous,
                       struct instances_instances_plan_value *next,
                       bool (*same)(const struct plan_value *, const struct plan_value *),
                       bool (*publish)(void *context, struct properties_field, struct core_turn *,
                                       struct slot_id, const struct plan_value *, struct core_fault *error),
                       void *context, struct core_fault *error) {
    if (!fields.count)
        return true;
    struct properties_field_plan_value_option_pair_list old =
        instances_instances_plan_value_fields(previous, id);
    // Regional mounts have no static layout program to carry the container rule.
#if !EXACT_CORE_PRODUCT
    if (!old.count && turn->baked) {
        struct u32_option site = core_turn_declaration(turn, id);
        if (site.some && turn->baked->contains_fixed(turn->baked->self, site.value)) {
            struct style_operand keyword = {.kind = STYLE_OPERAND_IMPLIED,
                                            .implied = {.kind = VALUE_STYLE_VALUE_KEYWORD, .keyword = 1}};
            if (!core_turn_set_style_value(turn, id, STYLE_PROP_ID_FIXED_CONTAINER,
                                           (struct style_operand_option){true, keyword}, error))
                return false;
        }
    }
#endif
    if (start > fields.count) {
        *error = (struct core_fault){.kind = CORE_FAULT_INVALID_PLAN};
        return false;
    }
    for (size_t run_start = start; run_start < fields.count;) {
        size_t run_end = run_start + 1;
        while (run_end < fields.count && properties_field_styles(fields.at[run_end - 1].first)
               && properties_field_styles(fields.at[run_end].first))
            run_end++;
        struct tree_publish_run run = {
            .fields = fields,
            .old = old,
            .from = run_start,
            .to = run_end,
            .id = id,
            .same = same,
            .publish = publish,
            .context = context,
        };
        if (run_end - run_start > 1) {
            if (!core_turn_with_style_run(turn, id, peer, run_end - run_start, tree_publish_run_in_style,
                                          &run, error))
                return false;
        } else {
            if (!tree_publish_run(&run, turn, error))
                return false;
            if (properties_field_styles(fields.at[run_start].first))
                core_turn_share_inline_style(turn, id, peer);
        }
        run_start = run_end;
    }
    instances_instances_plan_value_set_fields(next, id, fields);
    return true;
}

// tree.rs:754-767
bool tree_reconcile(struct core_turn *turn, struct slot_id parent,
                    struct core_tree_node_plan_value_list nodes,
                    const struct instances_instances_plan_value *previous,
                    struct instances_instances_plan_value *next,
                    struct slice (*text)(const struct plan_value *),
                    bool (*same)(const struct plan_value *, const struct plan_value *),
                    bool (*publish)(void *context, struct properties_field, struct core_turn *,
                                    struct slot_id, const struct plan_value *, struct core_fault *error),
                    void *context, struct core_fault *error) {
    return tree_reconcile_siblings(nullptr, turn, parent, nodes, previous, next, text, same, publish, context,
                                   nullptr, error);
}
