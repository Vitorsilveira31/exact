// layout/api/src/job_tree.rs
#include "layout.h"

// job_tree.rs:17-19
struct node_key_list *simple_tree_removed_nodes(struct simple_tree *self) {
    if (!self->removed.some)
        self->removed = (struct node_key_list_option){true, {}};
    return &self->removed.value;
}

// job_tree.rs:20-28
struct epoch simple_tree_tree_mutations_begin_turn(struct simple_tree *self) {
    // An edit made outside a turn can copy or drop any length, so the calculations
    // stored so far stay as long as the tree.
    size_t stored = self->calc.expressions.count;
    if (self->calc.owners)
        self->calc.owners->restart(self->calc.owners->self, stored);
    return simple_tree_own_begin_turn(self);
}

// job_tree.rs:29-31
struct epoch simple_tree_tree_mutations_turn(struct simple_tree *self) {
    return simple_tree_own_turn(self);
}

// job_tree.rs:32-34
void simple_tree_tree_mutations_touch_local(struct simple_tree *self, struct node_key node) {
    simple_tree_own_touch_local(self, node);
}
