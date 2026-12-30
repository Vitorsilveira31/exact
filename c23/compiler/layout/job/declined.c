// layout/api/src/job/declined.rs
#include "../layout.h"

static struct declined declined_fresh(void *context) {
    (void)context;
    return (struct declined){};
}

// Whether the layout `prev` keeps the width that `space` asks in the epoch of `node`.
static bool keeps_width(struct job_state *self, struct layout_tree *tree, struct node_key node,
                        const struct constraint_space *space, struct fragment_id prev) {
    const struct fragment *fragment = fragment_arena_get(&self->arena, prev);
    struct space_id id = fragment->key.first;
    struct epoch epoch = fragment->key.second;
    struct constraint_space old = fragment_arena_space(&self->arena, id);
    return epoch_equal(epoch, tree->epoch(tree->self, node))
           && layout_unit_definite_pair_option_equal(old.fixed.at[0], space->fixed.at[0])
           && available_equal(old.available.at[0], space->available.at[0]);
}

// declined.rs:20-25
bool job_state_is_misfit(struct job_state *self, struct layout_tree *tree, struct node_key node) {
    if (!self->deferred.resizes)
        return false;
    struct declined_option declined = layout_pages_pages_declined_get(&self->declined, node_key_slot(node));
    return declined.some && declined.value.misfit.some
           && u64_option_equal(declined.value.misfit, tree->natural_gen(tree->self))
           && !declined.value.at_given_height;
}

// declined.rs:29-56
bool job_state_leaves_out(struct job_state *self, struct layout_tree *tree, const struct job_question *q,
                          struct fragment_id_option prev) {
    struct node_key node = q->node;
    if (layout_pages_pages_declined_is_empty(&self->declined))
        return false;
    if (q->kind.kind == QUESTION_KIND_LAYOUT) {
        const struct constraint_space *space = &q->kind.layout;
        if (job_state_is_misfit(self, tree, node)
            && !(prev.some && keeps_width(self, tree, node, space, prev.value)))
            return true;
    }
    struct declined *declined = layout_pages_pages_declined_get_mut(&self->declined, node_key_slot(node));
    if (!declined)
        return false;
    bool left_out = declined->left > 0 && tree->children(tree->self, node).count < 16;
    declined->left -= (uint8_t)left_out;
    return left_out;
}

// declined.rs:60-65
void job_state_note_decline(struct job_state *self, struct node_key node) {
    struct declined *declined = layout_pages_pages_declined_get_or_insert_with(
        &self->declined, node_key_slot(node), declined_fresh, nullptr);
    uint8_t streak = (uint8_t)(declined->streak + 1);
    if (streak > 7)
        streak = 7;
    declined->streak = streak;
    declined->left = (uint8_t)((1u << (streak > 3 ? streak - 3 : 0)) - 1);
}

// declined.rs:69-71
bool job_state_any_patched(struct job_state *self) {
    return !deferred_deferred_follows(&self->deferred)
           && (self->any_patched_descendant
               || !layout_pages_pages_fragment_id_node_key_list_pair_is_empty(&self->patched_live));
}

// declined.rs:76-85
void job_state_note_misfit(struct job_state *self, struct layout_tree *tree, struct node_key misfit,
                           struct node_key asked) {
    struct u64_option gen = tree->natural_gen(tree->self);
    self->declined_under = gen;
    struct node_key_option at = {true, misfit};
    while (at.some) {
        struct node_key node = at.value;
        struct declined *declined = layout_pages_pages_declined_get_or_insert_with(
            &self->declined, node_key_slot(node), declined_fresh, nullptr);
        declined->misfit = gen;
        declined->at_given_height = false;
        at = tree->parent(tree->self, node);
        if (node_key_equal(node, asked))
            at = (struct node_key_option){};
    }
}
