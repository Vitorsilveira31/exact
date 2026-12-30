// layout/api/src/incremental/pending.rs
#include "../layout.h"

static void pending_questions_insert_past_few(struct pending_questions *self, struct node_key node,
                                              struct epoch_u64_u8_triple matched);

// pending.rs:24-30
struct epoch_u64_u8_triple_option pending_questions_get(const struct pending_questions *self,
                                                        struct node_key node) {
    if (self->few.count) {
        const struct epoch_u64_u8_triple *found = node_key_epoch_u64_u8_triple_map_get(self->few, node);
        if (found)
            return (struct epoch_u64_u8_triple_option){true, *found};
    }
    if (!self->rest)
        return (struct epoch_u64_u8_triple_option){};
    return layout_pages_pages_epoch_u64_u8_triple_get(self->rest, node_key_slot(node));
}

// pending.rs:33-39
void pending_questions_insert(struct pending_questions *self, struct node_key node,
                              struct epoch_u64_u8_triple matched) {
    if (self->few.count < PENDING_FEW && !self->rest)
        node_key_epoch_u64_u8_triple_map_put(&self->few, node, matched);
    else
        pending_questions_insert_past_few(self, node, matched);
}

// pending.rs:43-50
static void pending_questions_insert_past_few(struct pending_questions *self, struct node_key node,
                                              struct epoch_u64_u8_triple matched) {
    struct epoch_u64_u8_triple *entry = node_key_epoch_u64_u8_triple_map_get(self->few, node);
    if (entry) {
        *entry = matched;
        return;
    }
    if (!self->rest)
        self->rest = BOX(layout_pages_pages_epoch_u64_u8_triple_default());
    layout_pages_pages_epoch_u64_u8_triple_insert(self->rest, node_key_slot(node), matched);
}

// pending.rs:53-59
struct epoch_u64_u8_triple_option pending_questions_remove(struct pending_questions *self,
                                                           struct node_key node) {
    struct epoch_u64_u8_triple_option found = {};
    if (self->few.count) {
        struct epoch_u64_u8_triple value;
        if (node_key_epoch_u64_u8_triple_map_remove(&self->few, node, &value))
            found = (struct epoch_u64_u8_triple_option){true, value};
    }
    if (found.some || !self->rest)
        return found;
    return layout_pages_pages_epoch_u64_u8_triple_remove(self->rest, node_key_slot(node));
}

// pending.rs:62-66
void pending_questions_retire(struct pending_questions *self, const struct fragment_arena *arena) {
    struct layout_pages_pages_epoch_u64_u8_triple *rest = TAKE(&self->rest);
    if (rest)
        layout_pages_pages_epoch_u64_u8_triple_retire(*rest, arena);
}

// pending.rs:69-75
void pending_questions_clear(struct pending_questions *self, size_t kept) {
    // The map gives its memory back past `kept` places in Rust; only the entries matter here.
    (void)kept;
    self->few.count = 0;
}
