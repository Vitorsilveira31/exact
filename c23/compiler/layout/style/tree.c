// layout/api/src/style/tree.rs
#include "../layout.h"

static bool simple_tree_check_subtree_slow(struct simple_tree *self, struct node_key node,
                                           struct layout_refusal *error);
static const struct style_box_style *simple_tree_anonymous_node_style(struct tree_node *n);

// tree.rs:7-12
static bool simple_tree_check_subtree_slow(struct simple_tree *self, struct node_key node,
                                           struct layout_refusal *error) {
    struct layout_refusal_option refusal = simple_tree_subtree_refusal(self, node);
    if (refusal.some) {
        *error = refusal.value;
        return false;
    }
    return style_check_lengths(simple_tree_deps(self, node), error);
}

// tree.rs:16-18
static const struct style_box_style *simple_tree_anonymous_node_style(struct tree_node *n) {
    if (!n->anonymous.some)
        n->anonymous = (struct style_box_style_box_option){true, style_anonymous_style(n->style)};
    return n->anonymous.value;
}

// tree.rs:22-24
bool simple_tree_layout_tree_retire_slot(struct simple_tree *self) {
    return simple_tree_own_retire_slot(self);
}

// tree.rs:25-27
bool simple_tree_has_unread_keywords(struct simple_tree *self, struct node_key root) {
    return !node_key_is_anonymous_text(root)
           && !keyword_uses_equal(tree_node_keyword_uses(simple_tree_node(self, root)),
                                  (struct keyword_uses){});
}

// tree.rs:29-31
bool simple_tree_layout_tree_contains(struct simple_tree *self, struct node_key node) {
    return simple_tree_own_contains(self, node);
}

// tree.rs:33-41
bool simple_tree_check_subtree(struct simple_tree *self, struct node_key node, struct layout_refusal *error) {
    if (!node_key_is_anonymous_text(node)) {
        struct tree_node *n = simple_tree_node(self, node);
        if (n->unsupported_boxes == 0 && n->deps.nan_lengths == 0)
            return true;
    }
    return simple_tree_check_subtree_slow(self, node, error);
}

// tree.rs:43-45
bool simple_tree_has_leaf_storage(struct simple_tree *self) {
    return self->leaves != nullptr;
}

// tree.rs:47-52
struct measure_leaf_mut_option simple_tree_leaf_source(struct simple_tree *self, struct node_key node) {
    if (node_key_is_anonymous_text(node) || !simple_tree_node(self, node)->has_leaf)
        return (struct measure_leaf_mut_option){};
    if (!self->leaves)
        return (struct measure_leaf_mut_option){};
    return self->leaves->get(self->leaves->self, node);
}

// The table's functions take the tree as `void *`, so each is a thunk that names the tree type.
static struct node_key_list *mutations_removed_nodes(void *self) {
    return simple_tree_removed_nodes(self);
}

static struct epoch mutations_begin_turn(void *self) {
    return simple_tree_tree_mutations_begin_turn(self);
}

static struct epoch mutations_turn(void *self) {
    return simple_tree_tree_mutations_turn(self);
}

static void mutations_touch_local(void *self, struct node_key node) {
    simple_tree_tree_mutations_touch_local(self, node);
}

// tree.rs:53-55
struct tree_mutations *simple_tree_mutations(struct simple_tree *self) {
    return BOX(((struct tree_mutations){
        .self = self,
        .removed_nodes = mutations_removed_nodes,
        .begin_turn = mutations_begin_turn,
        .turn = mutations_turn,
        .touch_local = mutations_touch_local,
    }));
}

// tree.rs:60-62
bool simple_tree_has_measured_leaf(struct simple_tree *self, struct node_key node) {
    return !node_key_is_anonymous_text(node) && simple_tree_node(self, node)->has_leaf;
}

// tree.rs:64-69
struct node_key_list simple_tree_children(struct simple_tree *self, struct node_key k) {
    if (node_key_is_anonymous_text(k))
        return (struct node_key_list){};
    return simple_tree_node(self, k)->children;
}

// tree.rs:71-76
struct node_key_option simple_tree_parent(struct simple_tree *self, struct node_key k) {
    if (node_key_is_anonymous_text(k))
        return (struct node_key_option){true, node_key_owner(k)};
    return simple_tree_node(self, k)->parent;
}

// tree.rs:78-85
const struct style_box_style *simple_tree_style(struct simple_tree *self, struct node_key k) {
    struct tree_node *n = simple_tree_node(self, k);
    if (node_key_is_anonymous_text(k))
        return simple_tree_anonymous_node_style(n);
    return n->style;
}

// tree.rs:87-89
const struct style_text_style *simple_tree_text_style(struct simple_tree *self, struct node_key k) {
    return simple_tree_node(self, k)->text_style;
}

// tree.rs:91-93
struct u32_option simple_tree_paragraph_limit(struct simple_tree *self, struct node_key k) {
    return simple_tree_node(self, k)->paragraph_limit;
}

// tree.rs:95-97
struct slice simple_tree_text(struct simple_tree *self, struct node_key k) {
    return tree_node_text(simple_tree_node(self, k));
}

// tree.rs:98-105
struct slice_text_version_option_text_source_id_ref_triple simple_tree_text_source(struct simple_tree *self,
                                                                                   struct node_key k) {
    struct tree_node *node = simple_tree_node(self, k);
    struct text_version_option version = {};
    if (node->text)
        version = (struct text_version_option){true, node->text->version};
    if (!self->text_identity.some)
        self->text_identity = (struct text_source_id_option){true, text_source_id_default()};
    return (struct slice_text_version_option_text_source_id_ref_triple){
        .first = tree_node_text(node),
        .second = version,
        .third = &self->text_identity.value,
    };
}

// tree.rs:107-109
struct epoch simple_tree_epoch(struct simple_tree *self, struct node_key k) {
    return simple_tree_node(self, k)->epoch;
}

// tree.rs:111-113
struct epoch simple_tree_style_epoch(struct simple_tree *self, struct node_key k) {
    return simple_tree_node(self, k)->style_epoch;
}

// tree.rs:115-117
struct u64_option simple_tree_natural_gen(struct simple_tree *self) {
    return (struct u64_option){true, self->natural_gen};
}

// tree.rs:119-124
struct subtree_deps simple_tree_deps(struct simple_tree *self, struct node_key k) {
    if (node_key_is_anonymous_text(k))
        return self->anonymous_deps;
    return simple_tree_node(self, k)->deps;
}

// tree.rs:126-131
struct subtree_hints simple_tree_hints(struct simple_tree *self, struct node_key k) {
    if (node_key_is_anonymous_text(k))
        return SUBTREE_HINTS_UNPROVEN;
    return simple_tree_node(self, k)->hints;
}

// tree.rs:133-135
const struct calc_table *simple_tree_calc_table(struct simple_tree *self) {
    return &self->calc;
}

// tree.rs:137-162
struct node_info simple_tree_node_info(struct simple_tree *self, struct node_key k) {
    struct tree_node *n = simple_tree_node(self, k);
    if (node_key_is_anonymous_text(k)) {
        return (struct node_info){
            .style = simple_tree_anonymous_node_style(n),
            .children = {},
            .deps = self->anonymous_deps,
            .hints = SUBTREE_HINTS_UNPROVEN,
            .epoch = n->epoch,
            .style_epoch = n->style_epoch,
            .has_text = n->text != nullptr,
            .has_leaf = false,
        };
    }
    return (struct node_info){
        .style = n->style,
        .children = n->children,
        .deps = n->deps,
        .hints = n->hints,
        .epoch = n->epoch,
        .style_epoch = n->style_epoch,
        .has_text = n->text != nullptr,
        .has_leaf = n->has_leaf,
    };
}
