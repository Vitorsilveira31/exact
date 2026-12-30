// engine/core-plan/src/state/list/generations.rs
#include "../../core-plan.h"

// The vacant mounted rows, in order: each call returns the next one after `cursor`, or null.
static struct list_mounted *generations_next_vacant(struct list_mounted_list *mounted, size_t *cursor) {
    while (*cursor < mounted->count) {
        struct list_mounted *m = &mounted->at[(*cursor)++];
        if (!m->slot.some)
            return m;
    }
    return nullptr;
}

// Gives the next vacant row the inserted id. Returns whether the id stays in the receipt: a
// spacer keeps it until the rows have their generations.
static bool generations_keep_insert(struct generations_mounts *self, struct list_mounted_list *mounted,
                                    size_t *vacant, struct generations_walk *walk,
                                    const struct core_turn *turn, struct slot_id id) {
    struct list_mounted *m = generations_next_vacant(mounted, vacant);
    if (!m)
        UNREACHABLE("inserted wrapper");
    m->slot = (struct slot_id_option){true, id};
    if (m->child.kind == CORE_PLAN_LIST_CHILD_SPACE)
        return true;
    struct slot_id_list subtree = generations_walk_subtree(walk, turn, id);
    for (uint32_t i = 1; i < subtree.count; i++)
        generations_mounts_take(self, subtree.at[i]);
    generations_mounts_take(self, id);
    return false;
}

// generations.rs:24-40
struct slot_id_list generations_walk_subtree(struct generations_walk *self, const struct core_turn *turn,
                                             struct slot_id root) {
    self->pending.count = 0;
    PUSH(&self->pending, root);
    struct slot_id_list order = {};
    struct slot_id *top;
    while ((top = POP(&self->pending))) {
        struct slot_id node = *top;
        PUSH(&order, node);
        const struct keyed_collection *children = core_turn_collection(turn, node);
        if (children) {
            uint32_t start = self->pending.count;
            EXTEND(&self->pending, keyed_collection_iter(children));
            struct slot_id_list added = SUBLIST(self->pending, start, self->pending.count);
            REVERSE(&added);
        }
    }
    return order;
}

// generations.rs:44-48
void generations_mounts_keep_or_take(struct generations_mounts *self, struct slot_id node) {
    if (!slot_id_u32_map_has(self->live, node))
        generations_mounts_take(self, node);
}

// The generation after the last is 1, and never zero: no mount is refused for its
// number.
// generations.rs:52-58
void generations_mounts_take(struct generations_mounts *self, struct slot_id node) {
    uint32_t *last = POP(&self->retired);
    uint32_t generation = (last ? *last : 0) + 1;
    if (generation == 0)
        generation = 1;
    slot_id_u32_map_put(&self->live, node, generation);
}

// generations.rs:59-63
void generations_mounts_retire(struct generations_mounts *self, struct slot_id_list removed) {
    EACH (node, removed) {
        uint32_t generation = 0;
        bool live = slot_id_u32_map_remove(&self->live, *node, &generation);
        PUSH(&self->retired, live ? generation : 1);
    }
}

// generations.rs:64-100
void generations_mounts_exchange(struct generations_mounts *self, struct list_mounted_list *mounted,
                                 struct slot_id_list inserted, struct slot_id_list retired,
                                 struct generations_walk *walk, const struct core_turn *turn) {
    // Inserts follow the final order of children without a slot. Keep
    // the spacers in the receipt until the rows have their generations.
    size_t vacant = 0;
    RETAIN(id, &inserted, generations_keep_insert(self, mounted, &vacant, walk, turn, *id));
    EACH (id, inserted)
        generations_mounts_take(self, *id);
    generations_mounts_retire(self, retired);
}
