// layout/api/src/style/slots.rs
#include "../layout.h"

static void simple_tree_invalid_node(void);

// slots.rs:14-28
struct dependency_walk dependency_walk_new(struct node_key_option next, struct subtree_deps old,
                                           struct subtree_deps new, struct subtree_hints old_h,
                                           struct subtree_hints new_h) {
    bool changed = !subtree_deps_equal(old, new) || !subtree_hints_counts_equal(old_h, new_h);
    return (struct dependency_walk){
        .next = next.some && changed ? next : (struct node_key_option){},
        .old = old,
        .new = new,
        .old_h = old_h,
        .new_h = new_h,
    };
}

// slots.rs:39-45
struct keyword_walk keyword_walk_new(struct node_key_option next, struct keyword_uses old,
                                     struct keyword_uses new) {
    return (struct keyword_walk){
        .next = next.some && !keyword_uses_equal(old, new) ? next : (struct node_key_option){},
        .old = old,
        .new = new,
    };
}

// slots.rs:49-65
bool simple_tree_own_retire_slot(struct simple_tree *self) {
    struct u32_tree_node_box_pair *popped = POP(&self->slots);
    if (popped) {
        uint32_t generation = popped->first;
        if (popped->second && self->leaves) {
            struct node_key key = {.index = self->slots.count, .generation = generation};
            self->leaves->set(self->leaves->self, key, (struct measure_leaf_mut_option){});
        }
        return true;
    }
    return self->leaves && self->leaves->retire_saved(self->leaves->self);
}

// slots.rs:67-69
struct epoch simple_tree_own_turn(struct simple_tree *self) {
    return self->turn;
}

// slots.rs:70-73
struct epoch simple_tree_own_begin_turn(struct simple_tree *self) {
    if (self->turn.value == UINT64_MAX)
        panic(TEXT("turn counter exhausted"));
    self->turn.value++;
    return self->turn;
}

// slots.rs:74-76
void simple_tree_own_touch_local(struct simple_tree *self, struct node_key key) {
    simple_tree_node_mut(self, key)->epoch = self->turn;
}

// slots.rs:77-79
void simple_tree_touch_style(struct simple_tree *self, struct node_key key) {
    simple_tree_node_mut(self, key)->style_epoch = self->turn;
}

// slots.rs:81-83
void simple_tree_bump_natural_gen(struct simple_tree *self) {
    self->natural_gen++;
}

// slots.rs:85-90
void simple_tree_set_node_has_leaf(struct simple_tree *self, struct node_key key, bool has_leaf) {
    struct tree_node *node = simple_tree_node_mut(self, key);
    node->has_leaf = has_leaf;
    // The other flags do not hold of a measured box.
    node->hints.node_flags &= SUBTREE_HINTS_NODE_PLAIN_ITEM;
}

// slots.rs:91-97
void simple_tree_replace_text(struct simple_tree *self, struct node_key key, struct slice bytes) {
    struct stored_text *text = nullptr;
    if (bytes.length) {
        if (!self->text_identity.some)
            self->text_identity = (struct text_source_id_option){true, text_source_id_default()};
        text = BOX(stored_text_new(bytes, text_source_id_next_version(&self->text_identity.value)));
    }
    simple_tree_node_mut(self, key)->text = text;
}

// slots.rs:98-100
void simple_tree_set_epoch(struct simple_tree *self, struct node_key key, struct epoch epoch) {
    simple_tree_node_mut(self, key)->epoch = epoch;
}

// slots.rs:103-105
static void simple_tree_invalid_node(void) {
    UNREACHABLE("removed node");
}

// The slot of an index; an index past the table panics as Rust's indexing does.
static struct u32_tree_node_box_pair *simple_tree_slot(struct simple_tree *self, uint32_t index) {
    if (index >= self->slots.count)
        panic(format("index out of bounds: the len is {} but the index is {}", self->slots.count, index));
    return &self->slots.at[index];
}

// slots.rs:107-116
struct tree_node *simple_tree_node(struct simple_tree *self, struct node_key key) {
    struct u32_tree_node_box_pair *slot = simple_tree_slot(self, key.index);
    if (slot->first != node_key_owner(key).generation)
        simple_tree_invalid_node();
    if (!slot->second)
        simple_tree_invalid_node();
    return slot->second;
}

// slots.rs:118-127
struct tree_node *simple_tree_node_mut(struct simple_tree *self, struct node_key key) {
    struct u32_tree_node_box_pair *slot = simple_tree_slot(self, key.index);
    if (slot->first != key.generation)
        simple_tree_invalid_node();
    if (!slot->second)
        simple_tree_invalid_node();
    return slot->second;
}

// slots.rs:130-134
bool simple_tree_own_contains(struct simple_tree *self, struct node_key key) {
    if (key.index >= self->slots.count)
        return false;
    struct u32_tree_node_box_pair *slot = &self->slots.at[key.index];
    return slot->first == node_key_owner(key).generation && slot->second != nullptr;
}

// slots.rs:135-146
void simple_tree_touch(struct simple_tree *self, struct node_key key) {
    struct node_key_option next = {true, key};
    struct epoch turn = self->turn;
    while (next.some) {
        struct tree_node *n = simple_tree_node_mut(self, next.value);
        if (epoch_equal(n->epoch, turn))
            break;
        n->epoch = turn;
        next = n->parent;
    }
}

// slots.rs:147-160
void simple_tree_adjust(struct simple_tree *self, struct node_key_option next, struct subtree_deps old,
                        struct subtree_deps new, struct subtree_hints old_h, struct subtree_hints new_h) {
    size_t left = SIZE_MAX;
    struct dependency_walk walk = dependency_walk_new(next, old, new, old_h, new_h);
    simple_tree_advance_deps(self, &walk, &left);
}

// slots.rs:162-178
bool simple_tree_advance_deps(struct simple_tree *self, struct dependency_walk *walk, size_t *left) {
    while (walk->next.some) {
        if (*left == 0)
            return false;
        *left -= 1;
        struct tree_node *n = simple_tree_node_mut(self, walk->next.value);
        subtree_deps_replace(&n->deps, walk->old, walk->new);
        subtree_hints_replace(&n->hints, walk->old_h, walk->new_h);
        walk->next = n->parent;
    }
    return true;
}

// slots.rs:181-189
void simple_tree_adjust_keywords(struct simple_tree *self, struct node_key_option parent,
                                 struct keyword_uses old, struct keyword_uses new) {
    size_t left = SIZE_MAX;
    struct keyword_walk walk = keyword_walk_new(parent, old, new);
    simple_tree_advance_keywords(self, &walk, &left);
}

// slots.rs:191-210
bool simple_tree_advance_keywords(struct simple_tree *self, struct keyword_walk *walk, size_t *left) {
    while (walk->next.some) {
        if (*left == 0)
            return false;
        *left -= 1;
        struct tree_node *node = simple_tree_node_mut(self, walk->next.value);
        struct keyword_uses old = tree_node_keyword_uses(node);
        node->keyword_children.items = node->keyword_children.items - walk->old.items + walk->new.items;
        node->keyword_children.unread = node->keyword_children.unread - walk->old.unread + walk->new.unread;
        *walk = keyword_walk_new(node->parent, old, tree_node_keyword_uses(node));
    }
    return true;
}
