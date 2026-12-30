// engine/core-layout/src/state.rs
#include "core-layout.h"

// state.rs:181-198
void flush_marks_push(struct flush_marks *self, struct slot_id_list *slots, struct slot_id slot) {
    if (node_marks_is_empty(&self->first)) {
        EACH (prev, *slots)
            if (slot_id_equal(*prev, slot))
                return;
        if (slots->count < FLUSH_MARKS_LIMIT) {
            PUSH(slots, slot);
            return;
        }
        EACH (prev, *slots)
            node_marks_insert(&self->first, core_layout_slot_key(*prev));
    }
    if (node_marks_insert(&self->first, core_layout_slot_key(slot)))
        PUSH(slots, slot);
}

// state.rs:201-204
// Gives the marks' memory back to the arena, which nothing observes.
void flush_marks_drop(struct flush_marks *self) {
    (void)self;
}

// state.rs:222-234
struct layout_delta published_delta_to_delta(const struct published_delta *self, struct slot_id id) {
    return (struct layout_delta){
        .id = id,
        .rect = self->rect,
        .baseline = self->baseline,
        .first_line = self->first_line,
        .shrunk = self->shrunk,
        .participates = self->participates,
        .interior = {self->interior != nullptr,
                     self->interior ? *self->interior : (struct layout_interior){}},
    };
}

// state.rs:247-254
struct i32_option node_meta_travel_left(const struct node_meta *self) {
    if (!self->interior || self->interior->kind != LAYOUT_INTERIOR_SCROLL)
        return (struct i32_option){};
    const struct scroll_bounds *bounds = &self->interior->scroll;
    // `saturating_sub` in 64 bits, clamped to `i32`.
    int64_t diff = (int64_t)bounds->overflow_width - bounds->width;
    int32_t travel = diff < INT32_MIN ? INT32_MIN : diff > INT32_MAX ? INT32_MAX : (int32_t)diff;
    bool scrolls = self->kind == LAYOUT_KIND_SCROLL && computed_style_scrolls_left(self->style);
    if (!(travel > 0 && scrolls))
        return (struct i32_option){};
    return (struct i32_option){true, travel};
}

// state.rs:255-260
struct root_meta *node_meta_root(struct constraints_option space, struct node_key_option viewport) {
    if (!space.some && !viewport.some)
        return nullptr;
    return BOX(((struct root_meta){space, viewport}));
}

// state.rs:261-263
struct constraints_option node_meta_root_space(const struct node_meta *self) {
    return self->root ? self->root->space : (struct constraints_option){};
}

// state.rs:264-266
struct node_key_option node_meta_viewport(const struct node_meta *self) {
    return self->root ? self->root->viewport : (struct node_key_option){};
}

// state.rs:269-271
// Whether this box is in the top layer: a root that still has a parent.
bool node_meta_in_top_layer(const struct node_meta *self) {
    return self->parent.some && node_meta_viewport(self).some;
}

// state.rs:272-274
struct root_meta *node_meta_root_mut(struct node_meta *self) {
    if (!self->root)
        self->root = NEW(struct root_meta);
    return self->root;
}
