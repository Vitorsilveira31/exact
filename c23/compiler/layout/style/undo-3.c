// layout/api/src/style/undo.rs
#include "../layout.h"

static void simple_tree_undo_detach(struct simple_tree *self, struct node_key k, struct ancestor_undo *walk);
static void simple_tree_undo_attach(struct simple_tree *self, struct node_key key,
                                    struct node_key_size_pair place, struct ancestor_undo *walk);
static struct subtree_deps simple_tree_box_deps_for(struct simple_tree *self, struct node_key k);
static struct subtree_deps simple_tree_own_deps_with(struct simple_tree *self, struct node_key k,
                                                     struct subtree_deps d);
static struct subtree_hints simple_tree_own_hints_with(struct simple_tree *self, struct node_key k,
                                                       struct subtree_deps bd);

// undo.rs:960-976
struct tree_node *simple_tree_retire_node_slot(struct simple_tree *self, struct node_key k) {
    if (self->leaves)
        self->leaves->set(self->leaves->self, k, (struct measure_leaf_mut_option){});
    struct u32_tree_node_box_pair *slot = &self->slots.at[k.index];
    struct tree_node *node = slot->second;
    if (!node)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    slot->second = nullptr;
    slot->first += 1;
    if (!(slot->first < NODE_KEY_ANONYMOUS_TEXT))
        panic(TEXT("node generation exhausted"));
    PUSH(&self->free, k.index);
    if (self->removed.some)
        PUSH(&self->removed.value, k);
    return node;
}

// undo.rs:990-1008
// O(1) snapshot of one node's own mutable fields for transactional rollback.
struct node_fields_snapshot simple_tree_snapshot_fields(struct simple_tree *self, struct node_key k,
                                                        struct node_key_epoch_pair_option parent_epoch) {
    bool has_leaf = self->leaves && self->leaves->save(self->leaves->self, k);
    struct tree_node *n = simple_tree_node(self, k);
    return (struct node_fields_snapshot){
        .style = SHARE(n->style),
        .text_style = SHARE(n->text_style),
        .text = SHARE(n->text),
        .refusal =
            n->refusal ? (struct layout_refusal_option){true, *n->refusal} : (struct layout_refusal_option){},
        .paragraph_limit = n->paragraph_limit,
        .epoch = n->epoch,
        .style_epoch = n->style_epoch,
        .has_leaf = has_leaf,
        .parent_epoch = parent_epoch,
    };
}

// undo.rs:1009-1011
struct stored_text *simple_tree_stored_text(struct simple_tree *self, struct node_key k) {
    return SHARE(simple_tree_node(self, k)->text);
}

// undo.rs:1012-1014
struct style_text_style *simple_tree_stored_text_style(struct simple_tree *self, struct node_key k) {
    return SHARE(simple_tree_node(self, k)->text_style);
}

// undo.rs:1016-1055
// Restore a node's fields and prepare the repair of its ancestor summaries.
void simple_tree_restore_fields(struct simple_tree *self, struct node_key k, struct node_fields_snapshot snap,
                                struct ancestor_undo *walk) {
    struct node_key_option parent = simple_tree_parent(self, k);
    uint32_t old_vert = simple_tree_unsupported_boxes(self, k);
    bool same_style = simple_tree_node(self, k)->style == snap.style;
    struct subtree_deps cur_bd = simple_tree_box_deps_for(self, k);
    // What the node counts for now, read before its leaf is put back: a removed
    // leaf no longer counts, and the restored one must be counted again.
    struct subtree_deps cur_d = simple_tree_own_deps_with(self, k, cur_bd);
    struct subtree_hints cur_h = simple_tree_own_hints_with(self, k, cur_bd);
    struct keyword_uses keywords = tree_node_keyword_uses(simple_tree_node(self, k));
    if (self->leaves)
        self->leaves->restore(self->leaves->self, k, snap.has_leaf);
    struct tree_node *node = simple_tree_node_mut(self, k);
    tree_node_apply_refusal(node, snap.refusal);
    node->style = snap.style;
    node->anonymous = (struct style_box_style_box_option){};
    node->text_style = snap.text_style;
    node->text = snap.text;
    node->paragraph_limit = snap.paragraph_limit;
    node->epoch = snap.epoch;
    node->style_epoch = snap.style_epoch;
    node->has_leaf = snap.has_leaf;
    struct subtree_deps new_bd = same_style ? cur_bd : simple_tree_box_deps_for(self, k);
    simple_tree_refresh_node_flags(self, k, (struct subtree_deps_option){true, new_bd});
    struct subtree_deps new_d = simple_tree_own_deps_with(self, k, new_bd);
    struct subtree_hints new_h = simple_tree_own_hints_with(self, k, new_bd);
    walk->refusal = refusal_walk_with_child(
        refusal_walk_new(parent, old_vert, simple_tree_unsupported_boxes(self, k)), k);
    walk->deps = dependency_walk_new((struct node_key_option){true, k}, cur_d, new_d, cur_h, new_h);
    walk->keywords = keyword_walk_new(parent, keywords, tree_node_keyword_uses(simple_tree_node(self, k)));
    simple_tree_bump_natural_gen(self);
}

// undo.rs:1056-1098
void simple_tree_restore_text_field(struct simple_tree *self, struct node_key k, struct text_field_undo field,
                                    struct epoch old_epoch, struct ancestor_undo *walk) {
    struct node_key_option parent = simple_tree_parent(self, k);
    uint32_t old_vert = simple_tree_unsupported_boxes(self, k);
    struct subtree_deps old_d, new_d;
    struct subtree_hints old_h, new_h;
    switch (field.kind) {
    case TEXT_FIELD_UNDO_PARAGRAPH_LIMIT: {
        struct tree_node *node = simple_tree_node_mut(self, k);
        node->paragraph_limit = field.paragraph_limit;
        node->epoch = old_epoch;
        simple_tree_bump_natural_gen(self);
        return;
    }
    case TEXT_FIELD_UNDO_TEXT: {
        uint32_t was = simple_tree_text(self, k).length != 0;
        uint32_t now = field.text && field.text->bytes.length != 0;
        simple_tree_node_mut(self, k)->text = field.text;
        old_d = (struct subtree_deps){};
        new_d = old_d;
        old_h = undo_unproven_hint(was);
        new_h = undo_unproven_hint(now);
        break;
    }
    case TEXT_FIELD_UNDO_TEXT_STYLE: {
        struct subtree_deps cur_td =
            style_text_style_dependencies(simple_tree_text_style(self, k), &self->calc);
        struct subtree_deps new_td = style_text_style_dependencies(field.text_style, &self->calc);
        uint32_t cur_p = simple_tree_text_style(self, k)->properties.some;
        uint32_t new_p = field.text_style->properties.some;
        simple_tree_node_mut(self, k)->text_style = field.text_style;
        if (cur_td.percentage.at[0] != new_td.percentage.at[0] || cur_td.calc.at[0] != new_td.calc.at[0])
            simple_tree_refresh_node_flags(self, k, (struct subtree_deps_option){});
        old_d = cur_td;
        new_d = new_td;
        old_h = undo_unproven_hint(cur_p);
        new_h = undo_unproven_hint(new_p);
        break;
    }
    }
    struct tree_node *node = simple_tree_node_mut(self, k);
    node->epoch = old_epoch;
    tree_node_apply_refusal(
        node, style_box_style_admission(node->style, node->text_style, tree_node_text_class(node)));
    walk->refusal = refusal_walk_with_child(
        refusal_walk_new(parent, old_vert, simple_tree_unsupported_boxes(self, k)), k);
    walk->deps = dependency_walk_new((struct node_key_option){true, k}, old_d, new_d, old_h, new_h);
    simple_tree_bump_natural_gen(self);
}

// undo.rs:1099-1105
static void simple_tree_undo_detach(struct simple_tree *self, struct node_key k, struct ancestor_undo *walk) {
    struct node_key_option p = simple_tree_parent(self, k);
    if (p.some) {
        simple_tree_detach_at(self, p.value, k, walk);
        simple_tree_node_mut(self, k)->parent = (struct node_key_option){};
        ancestor_undo_record_child(walk, simple_tree_node(self, k), p.value, false);
    }
}

// undo.rs:1111-1132
// One step of putting a reparented node back; whether it is back. A node given
// another parent is detached by one step and attached to its former parent by
// the next: the detach's ancestor repairs read child indices in the former
// parent, so its children move only once those repairs have finished.
bool simple_tree_undo_reparent(struct simple_tree *self, struct node_key key,
                               struct node_key_size_pair_option former, struct ancestor_undo *walk) {
    struct node_key_option parent = simple_tree_parent(self, key);
    if (former.some && parent.some && node_key_equal(parent.value, former.value.first)) {
        simple_tree_move_at(self, former.value.first, key, former.value.second, walk);
    } else if (former.some && !parent.some) {
        simple_tree_node_mut(self, key)->parent = (struct node_key_option){true, former.value.first};
        simple_tree_undo_attach(self, key, former.value, walk);
    } else {
        simple_tree_undo_detach(self, key, walk);
        simple_tree_bump_natural_gen(self);
        return !former.some;
    }
    simple_tree_bump_natural_gen(self);
    return true;
}

// undo.rs:1134-1138
static void simple_tree_undo_attach(struct simple_tree *self, struct node_key key,
                                    struct node_key_size_pair place, struct ancestor_undo *walk) {
    simple_tree_insert_at(self, place.first, place.second, key, walk);
    ancestor_undo_record_child(walk, simple_tree_node(self, key), place.first, true);
}

// undo.rs:1139-1185
uint8_t simple_tree_compute_node_flags(const struct style_box_style *s,
                                       const struct style_text_style *text_style,
                                       const struct calc_table *calc, struct subtree_deps box_deps) {
    uint32_t own_inline_bases = box_deps.percentage.at[0] + box_deps.calc.at[0];
    bool summarized =
        (s->display == STYLE_DISPLAY_BLOCK || s->display == STYLE_DISPLAY_FLEX
         || s->display == STYLE_DISPLAY_GRID)
        && s->position != STYLE_POSITION_STICKY && s->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB
        && !style_box_style_establishes_columns(s) && !style_box_style_size_containment(s).some
        && (s->leaf_sizing.kind == LEAF_SIZING_INTRINSIC || s->leaf_sizing.kind == LEAF_SIZING_BLOCK_TEXT)
        && own_inline_bases <= 1;
    if (summarized && text_style->properties.some) {
        struct subtree_deps td = style_text_style_dependencies(text_style, calc);
        summarized = td.percentage.at[0] == 0 && td.calc.at[0] == 0;
    }
    bool no_own_inline_basis = summarized && own_inline_bases == 0;
    bool only_width_reads_basis = summarized && own_inline_bases == 1
                                  && length_value_reads_basis(s->size.at[0], calc) && !s->aspect_ratio.some;
    bool fixed_px_inline = no_own_inline_basis && length_value_is_nonneg_finite_px(s->size.at[0])
                           && s->min_size.at[0].kind != LENGTH_VALUE_KEYWORD
                           && s->max_size.at[0].kind != LENGTH_VALUE_KEYWORD
                           && flex_item_keywords_equal(s->flex_item_keywords, (struct flex_item_keywords){})
                           && !s->aspect_ratio.some;
    bool no_own_block_basis =
        (s->display == STYLE_DISPLAY_FLEX || s->display == STYLE_DISPLAY_GRID)
        && s->position != STYLE_POSITION_STICKY && s->writing.mode == TYPES_WRITING_MODE_HORIZONTAL_TB
        && !style_box_style_size_containment(s).some && !style_box_style_uses_stretch(s, 1)
        && box_deps.percentage.at[1] == 0 && box_deps.calc.at[1] == 0;
    uint8_t flags = style_box_style_cold_flex_flags(s);
    if (no_own_inline_basis)
        flags |= SUBTREE_HINTS_NODE_NO_OWN_INLINE_BASIS;
    if (fixed_px_inline)
        flags |= SUBTREE_HINTS_NODE_FIXED_PX_INLINE;
    if (no_own_block_basis)
        flags |= SUBTREE_HINTS_NODE_NO_OWN_BLOCK_BASIS;
    if (only_width_reads_basis)
        flags |= SUBTREE_HINTS_NODE_ONLY_WIDTH_READS_BASIS;
    if (s->display == STYLE_DISPLAY_FLEX || s->display == STYLE_DISPLAY_INLINE_FLEX)
        flags |= SUBTREE_HINTS_NODE_NO_OWN_BLOCK_OFFER;
    return flags;
}

// undo.rs:1188-1197
// Read before a style edit, while the subtree totals still describe the old box.
struct subtree_deps simple_tree_previous_box_deps(struct simple_tree *self, struct node_key k) {
    struct tree_node *n = simple_tree_node(self, k);
    if (!n->children.count && n->text_style == self->plain_text) {
        // A measured leaf contributes one block read. Plain text contributes none.
        struct subtree_deps deps = n->deps;
        deps.available_block -= n->has_leaf;
        return deps;
    }
    return simple_tree_box_deps_for(self, k);
}

// undo.rs:1199-1208
void simple_tree_refresh_node_flags(struct simple_tree *self, struct node_key k,
                                    struct subtree_deps_option known) {
    struct tree_node *n = simple_tree_node(self, k);
    uint8_t flags;
    if (n->has_leaf) {
        flags = style_box_style_cold_flex_flags(n->style) & SUBTREE_HINTS_NODE_PLAIN_ITEM;
    } else {
        struct subtree_deps deps =
            known.some ? known.value : style_box_style_dependencies(n->style, &self->calc);
        flags = simple_tree_compute_node_flags(n->style, n->text_style, &self->calc, deps);
    }
    simple_tree_node_mut(self, k)->hints.node_flags = flags;
}

// undo.rs:1210-1233
struct subtree_hints simple_tree_style_hints(const struct style_box_style *s, const struct calc_table *calc,
                                             struct subtree_deps deps) {
    bool natural_ok = natural_style_natural_ok(s, calc, deps);
    return (struct subtree_hints){
        .unproven_natural_height = !natural_ok,
        .intrinsic_depends_on_block =
            style_box_style_uses_ratio(s) || s->writing.mode != TYPES_WRITING_MODE_HORIZONTAL_TB || s->block
            || (leaf_sizing_is_replaced(s->leaf_sizing)
                && (length_value_is_auto_or_intrinsic(s->size.at[0]) || length_value_is_stretch(s->size.at[0])
                    || length_value_reads_basis(s->size.at[0], calc)
                    || style_box_style_has_intrinsic_bounds(s, 0) || !length_value_is_auto(s->flex_basis))
                && (length_value_is_auto(s->size.at[1]) || subtree_deps_reads_basis(deps, 1, false)))
            || ((s->display == STYLE_DISPLAY_FLEX || s->display == STYLE_DISPLAY_INLINE_FLEX)
                && style_flex_direction_is_column(s->flex_direction)
                && s->flex_wrap != STYLE_FLEX_WRAP_NOWRAP)
            // The height counts the repeats, and so places the items in the columns.
            || s->grid_container.auto_repeat.at[1].some,
    };
}

// undo.rs:1235-1239
static struct subtree_deps simple_tree_box_deps_for(struct simple_tree *self, struct node_key k) {
    struct tree_node *n = simple_tree_node(self, k);
    const struct shared_style_meta *meta = simple_tree_known_meta(self, n->style);
    return meta ? meta->deps : style_box_style_dependencies(n->style, &self->calc);
}

// undo.rs:1241-1251
static struct subtree_deps simple_tree_own_deps_with(struct simple_tree *self, struct node_key k,
                                                     struct subtree_deps d) {
    struct tree_node *n = simple_tree_node(self, k);
    subtree_deps_replace(&d, (struct subtree_deps){},
                         style_text_style_dependencies(n->text_style, &self->calc));
    if (simple_tree_has_measured_leaf(self, k))
        d.available_block += 1;
    return d;
}

// undo.rs:1253-1259
static struct subtree_hints simple_tree_own_hints_with(struct simple_tree *self, struct node_key k,
                                                       struct subtree_deps bd) {
    struct tree_node *n = simple_tree_node(self, k);
    struct subtree_hints h = simple_tree_style_hints(n->style, &self->calc, bd);
    h.unproven_natural_height +=
        simple_tree_text_style_unproven(self, k) + (n->text && n->text->bytes.length != 0);
    return h;
}

// undo.rs:1262-1275
// Undo `insert_box` in O(depth + siblings), restoring exact slot/free-list state
// without advancing generation.
void simple_tree_undo_insert(struct simple_tree *self, struct node_key k, bool grew_slots,
                             struct ancestor_undo *walk) {
    simple_tree_undo_detach(self, k, walk);
    if (self->leaves)
        self->leaves->set(self->leaves->self, k, (struct measure_leaf_mut_option){});
    self->slots.at[k.index].second = nullptr;
    if (grew_slots)
        (void)POP(&self->slots);
    else
        PUSH(&self->free, k.index);
    simple_tree_bump_natural_gen(self);
}

// undo.rs:1276-1278
size_t simple_tree_slot_count(struct simple_tree *self) {
    return self->slots.count;
}

// undo.rs:1279-1281
bool simple_tree_will_grow_slots(struct simple_tree *self) {
    return self->free.count == 0;
}

// undo.rs:1284-1318
// Rebuild the free list from high to low so the next insert takes the
// lowest hole. Only a committed turn can change the order of reuse.
bool simple_tree_trim_post_burst(struct simple_tree *self, bool start, bool commit) {
    if (start && commit && self->free.count) {
        self->free.count = 0;
        self->trim_cursor = self->slots.count;
    }
    if (!start && self->trim_cursor == 0)
        return true;
    uint32_t stop = self->trim_cursor > 256 ? self->trim_cursor - 256 : 0;
    while (self->trim_cursor > stop) {
        self->trim_cursor -= 1;
        uint32_t i = self->trim_cursor;
        struct u32_tree_node_box_pair *slot = &self->slots.at[i];
        if (!slot->second) {
            if (i + 1 == self->slots.count) {
                if (slot->first > self->min_generation)
                    self->min_generation = slot->first;
                (void)POP(&self->slots);
            } else {
                PUSH(&self->free, self->trim_cursor);
            }
        }
    }
    if (stop != 0)
        return false;
    return true;
}

// The closure of `remove_one_capturing` that records each node it crosses.
static void simple_tree_push_crossed(void *context, struct node_key key) {
    PUSH((struct node_key_list *)context, key);
}

// undo.rs:1321-1346
// Remove a single node while capturing everything needed for exact O(1) rollback.
// Its children are orphaned after, by `orphan_children`.
struct removed_node simple_tree_remove_one_capturing(struct simple_tree *self, struct node_key k,
                                                     struct node_key_list *crossed, bool save_leaf) {
    struct node_key_option parent = simple_tree_parent(self, k);
    struct size_option index = simple_tree_child_index(self, k);
    struct epoch_option parent_epoch = {};
    if (parent.some)
        parent_epoch = (struct epoch_option){true, simple_tree_epoch(self, parent.value)};
    simple_tree_detach_parent(self, k, simple_tree_push_crossed, crossed);
    bool has_leaf = save_leaf && self->leaves && self->leaves->save(self->leaves->self, k);
    struct tree_node *node = simple_tree_retire_node_slot(self, k);
    // Its children keep it for a parent until `orphan_children` has taken each.
    node->parent = parent;
    simple_tree_bump_natural_gen(self);
    return (struct removed_node){
        .key = k,
        .parent = parent,
        .parent_epoch = parent_epoch,
        .index = index,
        .node = node,
        .has_leaf = has_leaf,
    };
}

// undo.rs:1349-1360
// Leaves up to 64 more children of a removed box without a parent, each at the
// turn's epoch, and returns them.
struct node_key_list simple_tree_orphan_children(struct simple_tree *self, struct removed_node *removed) {
    uint32_t from = removed->child_epochs.count;
    uint32_t left = removed->node->children.count - from;
    struct node_key_list children = SUBLIST(removed->node->children, from, from + (left < 64 ? left : 64));
    EACH (c, children) {
        struct tree_node *child = simple_tree_node(self, *c);
        PUSH(&removed->child_epochs,
             ((struct node_key_epoch_ordinal_triple){*c, child->epoch, child->ordinal}));
        simple_tree_node_mut(self, *c)->parent = (struct node_key_option){};
        simple_tree_own_touch_local(self, *c);
    }
    return children;
}

// undo.rs:1363-1374
// Gives up to 64 children of a removed box their parent, place and epoch back,
// before the box itself is restored; whether more remain.
bool simple_tree_restore_children(struct simple_tree *self, struct removed_node *removed) {
    for (uint32_t n = 0; n < 64; n++) {
        struct node_key_epoch_ordinal_triple *popped = POP(&removed->child_epochs);
        if (!popped)
            return false;
        struct tree_node *child = simple_tree_node_mut(self, popped->first);
        child->ordinal = popped->third;
        child->parent = (struct node_key_option){true, removed->key};
        child->epoch = popped->second;
    }
    return removed->child_epochs.count != 0;
}

// undo.rs:1377-1396
// Exact inverse of `remove_one_capturing`, once `restore_children` has restored
// every child.
void simple_tree_restore_removed(struct simple_tree *self, struct removed_node removed,
                                 struct ancestor_undo *walk) {
    (void)POP(&self->free);
    struct u32_tree_node_box_pair *slot = &self->slots.at[removed.key.index];
    slot->first -= 1;
    slot->second = removed.node;
    if (self->leaves)
        self->leaves->restore(self->leaves->self, removed.key, removed.has_leaf);
    slot->second->has_leaf = removed.has_leaf;
    if (removed.parent.some && removed.index.some) {
        struct node_key p = removed.parent.value;
        simple_tree_undo_attach(self, removed.key, (struct node_key_size_pair){p, removed.index.value}, walk);
        if (removed.parent_epoch.some)
            simple_tree_node_mut(self, p)->epoch = removed.parent_epoch.value;
    }
    simple_tree_bump_natural_gen(self);
}

// undo.rs:1413-1415
// Whether `orphan_children` has taken every child.
bool removed_node_orphaned(const struct removed_node *self) {
    return self->child_epochs.count == self->node->children.count;
}
