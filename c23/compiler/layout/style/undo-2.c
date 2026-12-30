// layout/api/src/style/undo.rs
#include "../layout.h"

static void simple_tree_notify_ancestors(struct simple_tree *self, struct node_key_option next,
                                         void (*crossed)(void *context, struct node_key), void *context);
static struct subtree_deps_subtree_hints_layout_refusal_option_triple simple_tree_style_meta(
    struct simple_tree *self, struct style_box_style *style);

// undo.rs:519-539
// Whether an excused item may be the only other growing one beside `k`. Many edits of a
// long list look at no more than 64 of its items each, and take one past those for excused.
bool simple_tree_may_be_beside_excused(struct simple_tree *self, struct node_key k) {
    enum { LOOKED_AT = 64 };
    struct node_key_option parent = simple_tree_parent(self, k);
    if (!parent.some)
        return false;
    struct subtree_deps deps = simple_tree_deps(self, parent.value);
    if (!subtree_deps_reads_basis(deps, 0, false) && !subtree_deps_reads_basis(deps, 1, false))
        return false;
    struct node_key_list items = simple_tree_children(self, parent.value);
    uint32_t looked = items.count < LOOKED_AT ? items.count : LOOKED_AT;
    bool found = false;
    struct height_readers first = {};
    for (uint32_t i = 0; i < looked; i++) {
        struct node_key c = items.at[i];
        if (node_key_equal(c, k) || !(simple_tree_style(self, c)->flex_grow > 0.))
            continue;
        struct height_readers readers = simple_tree_height_readers(self, c);
        if (!readers.grows)
            continue;
        if (found)
            return false;
        found = true;
        first = readers;
    }
    if (found)
        return first.excuse == EXCUSE_FILLS;
    return items.count > LOOKED_AT;
}

// undo.rs:541-552
static void simple_tree_notify_ancestors(struct simple_tree *self, struct node_key_option next,
                                         void (*crossed)(void *context, struct node_key), void *context) {
    if (crossed)
        while (next.some) {
            crossed(context, next.value);
            next = simple_tree_parent(self, next.value);
        }
}

// undo.rs:554-572
void simple_tree_detach_parent(struct simple_tree *self, struct node_key k,
                               void (*crossed)(void *context, struct node_key), void *context) {
    struct node_key_option parent = simple_tree_parent(self, k);
    if (!parent.some)
        return;
    struct node_key p = parent.value;
    bool local = crossed != nullptr;
    simple_tree_detach_at(self, p, k, nullptr);
    simple_tree_adjust_unsupported(self, (struct node_key_option){true, p},
                                   simple_tree_unsupported_boxes(self, k), 0);
    simple_tree_adjust_keywords(self, (struct node_key_option){true, p},
                                tree_node_keyword_uses(simple_tree_node(self, k)), (struct keyword_uses){});
    simple_tree_adjust_maybe_crossed(self, (struct node_key_option){true, p}, simple_tree_deps(self, k),
                                     (struct subtree_deps){}, simple_tree_node(self, k)->hints,
                                     (struct subtree_hints){}, crossed, context);
    simple_tree_touch_mode(self, p, local);
    simple_tree_node_mut(self, k)->parent = (struct node_key_option){};
}

// undo.rs:574-576
void simple_tree_clear_shared_dependencies(struct simple_tree *self) {
    self->shared_deps.count = 0;
}

// undo.rs:580-586
// Only a scan that succeeded with an empty table can populate this cache.
// Every calculated length reads its entry, so adding entries cannot change a hit.
const struct shared_style_meta *simple_tree_known_meta(struct simple_tree *self,
                                                       struct style_box_style *style) {
    EACH_BACK (meta, self->shared_deps)
        if (meta->style == style)
            return meta;
    return nullptr;
}

// undo.rs:588-614
static struct subtree_deps_subtree_hints_layout_refusal_option_triple simple_tree_style_meta(
    struct simple_tree *self, struct style_box_style *style) {
    bool cacheable = is_shared(style) && self->calc.expressions.count == 0;
    if (cacheable) {
        const struct shared_style_meta *meta = simple_tree_known_meta(self, style);
        if (meta)
            return (struct subtree_deps_subtree_hints_layout_refusal_option_triple){meta->deps, meta->hints,
                                                                                    meta->refusal};
    }
    struct subtree_deps deps = style_box_style_dependencies(style, &self->calc);
    struct subtree_hints hints = simple_tree_style_hints(style, &self->calc, deps);
    hints.node_flags = simple_tree_compute_node_flags(style, self->plain_text, &self->calc, deps);
    struct layout_refusal_option refusal =
        style_box_style_admission(style, self->plain_text, (struct text_class_option){});
    if (cacheable) {
        if (self->shared_deps.count == 8)
            REMOVE(&self->shared_deps, 0, 1);
        PUSH(&self->shared_deps, {style, deps, hints, refusal});
    }
    return (struct subtree_deps_subtree_hints_layout_refusal_option_triple){deps, hints, refusal};
}

// undo.rs:616-685
struct node_key simple_tree_insert_box(struct simple_tree *self, struct node_key_option parent,
                                       struct style_box_style *style,
                                       void (*crossed)(void *context, struct node_key), void *context) {
    style = style_computed(style);
    if (parent.some)
        (void)simple_tree_node(self, parent.value);
    struct subtree_deps_subtree_hints_layout_refusal_option_triple meta = simple_tree_style_meta(self, style);
    struct subtree_deps deps = meta.first;
    struct subtree_hints hints = meta.second;
    struct layout_refusal_option refusal = meta.third;
    uint32_t unsupported_boxes = refusal.some;
    bool has_authored_kw = style_box_style_has_flex_item_keywords(style);
    struct tree_node n = {
        .unsupported_boxes = unsupported_boxes,
        .refusal = refusal.some ? BOX(refusal.value) : nullptr,
        .parent = parent,
        .style = style,
        .text_style = SHARE(self->plain_text),
        .epoch = self->turn,
        .style_epoch = self->turn,
        .deps = deps,
        .hints = hints,
    };
    uint32_t index;
    uint32_t *freed = POP(&self->free);
    if (freed) {
        index = *freed;
    } else {
        index = self->slots.count;
        PUSH(&self->slots, {self->min_generation, nullptr});
    }
    struct u32_tree_node_box_pair *slot = &self->slots.at[index];
    slot->second = BOX(n);
    struct node_key key = {index, slot->first};
    if (parent.some) {
        struct node_key p = parent.value;
        bool local = crossed != nullptr;
        simple_tree_append_child(self, p, key);
        if (unsupported_boxes != 0)
            simple_tree_adjust_unsupported(self, (struct node_key_option){true, p}, 0, unsupported_boxes);
        if (has_authored_kw)
            simple_tree_adjust_keywords(self, (struct node_key_option){true, p}, (struct keyword_uses){},
                                        tree_node_keyword_uses(simple_tree_node(self, key)));
        simple_tree_adjust_maybe_crossed(self, (struct node_key_option){true, p}, (struct subtree_deps){},
                                         deps, (struct subtree_hints){}, hints, crossed, context);
        simple_tree_notify_block_reader(self, key, (struct height_readers){}, crossed, context);
        simple_tree_touch_mode(self, p, local);
    }
    simple_tree_bump_natural_gen(self);
    return key;
}

// undo.rs:709-823
enum style_change_kind simple_tree_set_shared_style_inner(struct simple_tree *self, struct node_key k,
                                                          struct style_box_style *style,
                                                          struct layout_size_option prev_frag_size,
                                                          void (*crossed)(void *context, struct node_key),
                                                          void *context) {
    style = style_computed(style);
    bool local = crossed != nullptr;
    bool resized = style_box_style_same_but_for_pixels(simple_tree_style(self, k), style);
    // Where a flex basis stands in for a pixel height, `notify_block_reader` has more to do.
    if (resized
        && (length_value_is_auto(style->flex_basis)
            || !length_value_is_nonneg_finite_px(style->size.at[1]))) {
        struct epoch turn = self->turn;
        struct tree_node *node = simple_tree_node_mut(self, k);
        node->style = style;
        node->style_epoch = turn;
        simple_tree_touch_mode(self, k, local);
        struct node_key_option parent = simple_tree_parent(self, k);
        if (parent.some && local)
            simple_tree_own_touch_local(self, parent.value);
        return STYLE_CHANGE_KIND_AFFECTS_PARENT;
    }
    struct height_readers readers = simple_tree_height_readers(self, k);
    struct bool_x2 excused = undo_excuses(simple_tree_style(self, k));
    bool kept = false;
    for (uint32_t i = 0; local && !kept && i < 2; i++)
        kept = excused.at[i] && !undo_excuses(style).at[i];
    bool basis_height = local && simple_tree_has_basis_height(self, k);
    bool turned = local && undo_is_flex_column(simple_tree_style(self, k)) != undo_is_flex_column(style)
                  && simple_tree_direction_decides_readers(self, k);
    struct subtree_deps old = simple_tree_previous_box_deps(self, k);
    bool cacheable = is_shared(style) && self->calc.expressions.count == 0;
    struct subtree_deps_subtree_hints_layout_refusal_option_triple cached = {};
    if (cacheable)
        cached = simple_tree_style_meta(self, style);
    struct subtree_deps new = cacheable ? cached.first : style_box_style_dependencies(style, &self->calc);
    if (subtree_deps_equal(old, new)) {
        struct node_key_option parent = simple_tree_parent(self, k);
        if (parent.some && simple_tree_is_placement_only(self, k, parent.value, style)) {
            struct epoch turn = self->turn;
            struct tree_node *node = simple_tree_node_mut(self, k);
            node->style = style;
            node->style_epoch = turn;
            simple_tree_touch_mode(self, parent.value, local);
            simple_tree_bump_natural_gen(self);
            return STYLE_CHANGE_KIND_PLACEMENT_ONLY;
        }
    }
    struct subtree_hints old_h = simple_tree_style_hints(simple_tree_style(self, k), &self->calc, old);
    struct subtree_hints new_h = cacheable ? cached.second : simple_tree_style_hints(style, &self->calc, new);
    struct node_key_option parent = simple_tree_parent(self, k);
    bool self_only =
        local && subtree_deps_equal(old, new) && subtree_hints_counts_equal(old_h, new_h)
        && !simple_tree_has_measured_leaf(self, k) && parent.some
        && undo_self_only_style_change(simple_tree_style(self, k), style,
                                       simple_tree_style(self, parent.value), prev_frag_size, &self->calc);
    uint32_t visible = simple_tree_unsupported_boxes(self, k);
    struct keyword_uses keywords = tree_node_keyword_uses(simple_tree_node(self, k));
    struct epoch turn = self->turn;
    bool plain_no_text =
        simple_tree_node(self, k)->text_style == self->plain_text && !simple_tree_node(self, k)->text;
    struct tree_node *node = simple_tree_node_mut(self, k);
    struct layout_refusal_option refusal;
    if (cacheable && plain_no_text)
        refusal = cached.third;
    else
        refusal = style_box_style_admission(style, node->text_style, tree_node_text_class(node));
    tree_node_apply_refusal(node, refusal);
    node->anonymous = (struct style_box_style_box_option){};
    node->style = style;
    node->style_epoch = turn;
    uint32_t new_visible = simple_tree_unsupported_boxes(self, k);
    struct keyword_uses new_keywords = tree_node_keyword_uses(simple_tree_node(self, k));
    if (!keyword_uses_equal(keywords, new_keywords))
        simple_tree_adjust_keywords(self, simple_tree_parent(self, k), keywords, new_keywords);
    if (visible != new_visible) {
        simple_tree_adjust_child_refusal(self, k, visible, new_visible);
        simple_tree_notify_ancestors(self, simple_tree_parent(self, k), crossed, context);
    }
    simple_tree_adjust_maybe_crossed(self, (struct node_key_option){true, k}, old, new, old_h, new_h, crossed,
                                     context);
    struct height_readers before = kept || turned || (basis_height && !simple_tree_has_basis_height(self, k))
                                       ? (struct height_readers){}
                                       : readers;
    simple_tree_notify_block_reader(self, k, before, crossed, context);
    if (cacheable && plain_no_text && !simple_tree_node(self, k)->has_leaf)
        simple_tree_node_mut(self, k)->hints.node_flags = cached.second.node_flags;
    else
        simple_tree_refresh_node_flags(self, k, (struct subtree_deps_option){true, new});
    bool stay_local = self_only && visible == new_visible && keyword_uses_equal(keywords, new_keywords);
    simple_tree_touch_mode(self, k, local);
    parent = simple_tree_parent(self, k);
    if (parent.some && local && !stay_local)
        simple_tree_own_touch_local(self, parent.value);
    if (!resized)
        simple_tree_bump_natural_gen(self);
    return stay_local ? STYLE_CHANGE_KIND_SELF_ONLY : STYLE_CHANGE_KIND_AFFECTS_PARENT;
}

// undo.rs:824-871
void simple_tree_set_text_style_inner(struct simple_tree *self, struct node_key k,
                                      struct style_text_style style,
                                      void (*crossed)(void *context, struct node_key), void *context) {
    bool local = crossed != nullptr;
    struct subtree_deps old = style_text_style_dependencies(simple_tree_text_style(self, k), &self->calc);
    uint32_t old_unproven = simple_tree_text_style_unproven(self, k);
    struct subtree_deps new = style_text_style_dependencies(&style, &self->calc);
    bool restyled = !style_text_style_equal(simple_tree_text_style(self, k), &style);
    if (self->leaves && restyled) {
        struct leaf_table *table = self->leaves;
        struct measure_leaf_mut_option entry = table->get(table->self, k);
        if (entry.some && entry.value)
            table->set(table->self, k, (struct measure_leaf_mut_option){true, nullptr});
    }
    uint32_t visible = simple_tree_unsupported_boxes(self, k);
    struct tree_node *n = simple_tree_node_mut(self, k);
    // The fieldset reads this alignment even when the legend keeps its size.
    if (n->style->part.some && n->style->part.value == BOX_PART_RENDERED_LEGEND
        && n->text_style->text_align != style.text_align) {
        if (n->parent.some && crossed)
            crossed(context, n->parent.value);
    }
    tree_node_apply_refusal(n, style_box_style_admission(n->style, &style, tree_node_text_class(n)));
    n->text_style = BOX(style);
    uint32_t new_visible = simple_tree_unsupported_boxes(self, k);
    if (visible != new_visible) {
        simple_tree_adjust_child_refusal(self, k, visible, new_visible);
        simple_tree_notify_ancestors(self, simple_tree_parent(self, k), crossed, context);
    }
    uint32_t new_unproven = simple_tree_text_style_unproven(self, k);
    simple_tree_adjust_maybe_crossed(self, (struct node_key_option){true, k}, old, new,
                                     undo_unproven_hint(old_unproven), undo_unproven_hint(new_unproven),
                                     crossed, context);
    if (old.percentage.at[0] != new.percentage.at[0] || old.calc.at[0] != new.calc.at[0])
        simple_tree_refresh_node_flags(self, k, (struct subtree_deps_option){});
    simple_tree_touch_mode(self, k, local);
    simple_tree_bump_natural_gen(self);
}

// undo.rs:873-879
// Update `k`'s paragraph line-clamp limit without walking ancestor epochs.
void simple_tree_set_paragraph_limit_local(struct simple_tree *self, struct node_key key,
                                           struct u32_option limit) {
    simple_tree_set_paragraph_limit_inner(self, key, limit, true);
}

// undo.rs:880-892
void simple_tree_set_paragraph_limit_inner(struct simple_tree *self, struct node_key key,
                                           struct u32_option limit, bool local) {
    struct tree_node *node = simple_tree_node_mut(self, key);
    if (!u32_option_equal(node->paragraph_limit, limit)) {
        node->paragraph_limit = limit;
        simple_tree_touch_mode(self, key, local);
        simple_tree_bump_natural_gen(self);
    }
}

// undo.rs:893-921
void simple_tree_set_text_inner(struct simple_tree *self, struct node_key k, struct slice text,
                                void (*crossed)(void *context, struct node_key), void *context) {
    bool local = crossed != nullptr;
    bool was_nonempty = simple_tree_text(self, k).length != 0;
    bool now_nonempty = text.length != 0;
    simple_tree_replace_text(self, k, text);
    if (was_nonempty != now_nonempty)
        simple_tree_adjust_maybe_crossed(self, (struct node_key_option){true, k}, (struct subtree_deps){},
                                         (struct subtree_deps){}, undo_unproven_hint((uint32_t)was_nonempty),
                                         undo_unproven_hint((uint32_t)now_nonempty), crossed, context);
    struct tree_node *n = simple_tree_node_mut(self, k);
    struct u32_u32_pair change = tree_node_replace_refusal(
        n, style_box_style_admission(n->style, n->text_style, tree_node_text_class(n)));
    if (change.first != change.second) {
        simple_tree_adjust_unsupported(self, (struct node_key_option){true, k}, change.first, change.second);
        simple_tree_notify_ancestors(self, simple_tree_parent(self, k), crossed, context);
    }
    simple_tree_touch_mode(self, k, local);
    simple_tree_bump_natural_gen(self);
}

// undo.rs:922-959
void simple_tree_reparent_inner(struct simple_tree *self, struct node_key k, struct node_key p, size_t index,
                                void (*crossed)(void *context, struct node_key), void *context) {
    bool local = crossed != nullptr;
    struct node_key_option ancestor = {true, p};
    while (ancestor.some) {
        if (node_key_equal(ancestor.value, k))
            panic(format("assertion `left != right` failed: cycle in layout tree\n"
                         "  left: NodeKey {{ index: {}, generation: {} }}\n"
                         " right: NodeKey {{ index: {}, generation: {} }}",
                         ancestor.value.index, ancestor.value.generation, k.index, k.generation));
        ancestor = simple_tree_parent(self, ancestor.value);
    }
    struct node_key_option former = simple_tree_parent(self, k);
    bool same_parent = former.some && node_key_equal(former.value, p);
    if (index > (size_t)simple_tree_children(self, p).count - same_parent)
        panic(TEXT("assertion failed: index <= self.children(p).len() - usize::from(same_parent)"));
    if (same_parent) {
        simple_tree_move_at(self, p, k, index, nullptr);
        simple_tree_touch_mode(self, p, local);
        simple_tree_bump_natural_gen(self);
        return;
    }
    simple_tree_detach_parent(self, k, crossed, context);
    simple_tree_node_mut(self, k)->parent = (struct node_key_option){true, p};
    simple_tree_insert_at(self, p, index, k, nullptr);
    simple_tree_adjust_unsupported(self, (struct node_key_option){true, p}, 0,
                                   simple_tree_unsupported_boxes(self, k));
    simple_tree_adjust_keywords(self, (struct node_key_option){true, p}, (struct keyword_uses){},
                                tree_node_keyword_uses(simple_tree_node(self, k)));
    simple_tree_adjust_maybe_crossed(self, (struct node_key_option){true, p}, (struct subtree_deps){},
                                     simple_tree_deps(self, k), (struct subtree_hints){},
                                     simple_tree_node(self, k)->hints, crossed, context);
    simple_tree_notify_block_reader(self, k, (struct height_readers){}, crossed, context);
    simple_tree_touch_mode(self, p, local);
    simple_tree_bump_natural_gen(self);
}
