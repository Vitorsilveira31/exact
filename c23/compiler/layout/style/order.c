// layout/api/src/style/order.rs
#include "../layout.h"

enum : size_t { ORDER_GROUP = 128 };

static void simple_tree_number_group(struct simple_tree *self, struct node_key parent,
                                     struct size_range range);
static void simple_tree_shift_groups(struct simple_tree *self, struct node_key parent, size_t at, size_t end);
static void simple_tree_shift_offsets(struct simple_tree *self, struct node_key parent, size_t group_start,
                                      struct size_range displaced);
static void simple_tree_extend_group(struct simple_tree *self, struct node_key parent, size_t start,
                                     size_t at, struct node_key child);
static void simple_tree_append_order(struct simple_tree *self, struct node_key parent, struct node_key child);
static void simple_tree_edit_bitmap(struct simple_tree *self, struct node_key parent,
                                    struct bitmap_operation operation, struct ancestor_undo *undo);
static void simple_tree_finish_move(struct simple_tree *self, struct node_key parent, struct size_range first,
                                    struct size_range last, ptrdiff_t delta);

// The refusal flag of one child, set by `append_child`.
struct order_refusal_set {
    size_t index;
    bool refused;
};

// `usize::saturating_add_signed`.
static size_t order_add_signed(size_t x, ptrdiff_t delta) {
    if (delta >= 0)
        return (size_t)delta > SIZE_MAX - x ? SIZE_MAX : x + (size_t)delta;
    size_t down = (size_t)(-(delta + 1)) + 1;
    return down > x ? 0 : x - down;
}

static void order_set_refusal(void *context, struct refusing_children *flags) {
    const struct order_refusal_set *set = context;
    refusing_children_set(flags, set->index, set->refused);
}

// order.rs:27-32
struct size_option simple_tree_child_index(struct simple_tree *self, struct node_key child) {
    struct tree_node *row = simple_tree_node(self, child);
    if (!row->parent.some)
        return (struct size_option){};
    struct ordinal anchor = simple_tree_anchor(self, row->ordinal);
    return (struct size_option){true, (size_t)anchor.at + row->ordinal.offset};
}

// order.rs:35-46
struct ordinal simple_tree_anchor(struct simple_tree *self, struct ordinal position) {
    if (position.length != 0)
        return position;
    // A group's anchor belongs to the same parent and is replaced before
    // its slot can be reused.
    struct tree_node *anchor = self->slots.at[position.at].second;
    if (!anchor)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    return anchor->ordinal;
}

// order.rs:48-52
struct size_range simple_tree_group(struct simple_tree *self, struct node_key child) {
    struct ordinal first = simple_tree_anchor(self, simple_tree_node(self, child)->ordinal);
    size_t start = first.at;
    return (struct size_range){start, start + first.length};
}

// order.rs:54-79
static void simple_tree_number_group(struct simple_tree *self, struct node_key parent,
                                     struct size_range range) {
    struct node_key_list children = simple_tree_children(self, parent);
    if (range.start >= range.end || range.start >= children.count)
        return;
    struct node_key first = children.at[range.start];
    simple_tree_node_mut(self, first)->ordinal = (struct ordinal){
        .at = (uint32_t)range.start,
        .length = (uint8_t)(range.end - range.start),
        .offset = 0,
    };
    for (size_t i = range.start + 1; i < range.end; i++) {
        struct node_key child = children.at[i];
        simple_tree_node_mut(self, child)->ordinal = (struct ordinal){
            .at = first.index,
            .length = 0,
            .offset = (uint8_t)(i - range.start),
        };
    }
}

// order.rs:82-90
void simple_tree_split_group(struct simple_tree *self, struct node_key parent, size_t start, size_t end) {
    if (end - start > ORDER_GROUP) {
        size_t split = start + (end - start) / 2;
        simple_tree_number_group(self, parent, (struct size_range){start, split});
        simple_tree_number_group(self, parent, (struct size_range){split, end});
    } else {
        simple_tree_number_group(self, parent, (struct size_range){start, end});
    }
}

// order.rs:92-104
static void simple_tree_shift_groups(struct simple_tree *self, struct node_key parent, size_t at,
                                     size_t end) {
    while (at < end) {
        struct node_key first = simple_tree_children(self, parent).at[at];
        struct ordinal *ordinal = &simple_tree_node_mut(self, first)->ordinal;
        ordinal->at = (uint32_t)at;
        at += ordinal->length;
    }
}

// order.rs:106-115
static void simple_tree_shift_offsets(struct simple_tree *self, struct node_key parent, size_t group_start,
                                      struct size_range displaced) {
    for (size_t i = displaced.start; i < displaced.end; i++) {
        struct node_key child = simple_tree_children(self, parent).at[i];
        simple_tree_node_mut(self, child)->ordinal.offset = (uint8_t)(i - group_start);
    }
}

// order.rs:117-130
static void simple_tree_extend_group(struct simple_tree *self, struct node_key parent, size_t start,
                                     size_t at, struct node_key child) {
    struct node_key anchor = simple_tree_children(self, parent).at[start];
    simple_tree_node_mut(self, anchor)->ordinal.length += 1;
    simple_tree_node_mut(self, child)->ordinal = (struct ordinal){
        .at = anchor.index,
        .length = 0,
        .offset = (uint8_t)(at - start),
    };
}

// order.rs:132-139
void simple_tree_append_child(struct simple_tree *self, struct node_key parent, struct node_key child) {
    bool refused = simple_tree_unsupported_boxes(self, child) != 0;
    if (refused || refusing_children_count(&simple_tree_node(self, parent)->refusing_children) != 0) {
        struct order_refusal_set set = {simple_tree_children(self, parent).count, refused};
        simple_tree_edit_refusal_flags_unit(self, parent, order_set_refusal, &set);
    }
    simple_tree_append_order(self, parent, child);
}

// order.rs:141-151
static void simple_tree_append_order(struct simple_tree *self, struct node_key parent,
                                     struct node_key child) {
    struct node_key_list list = simple_tree_children(self, parent);
    size_t end = list.count;
    struct size_range_option tail = {};
    if (list.count)
        tail = (struct size_range_option){true, simple_tree_group(self, list.at[list.count - 1])};
    PUSH(&simple_tree_node_mut(self, parent)->children, child);
    if (tail.some && tail.value.end - tail.value.start < ORDER_GROUP)
        simple_tree_extend_group(self, parent, tail.value.start, end, child);
    else
        simple_tree_number_group(self, parent, (struct size_range){end, end + 1});
}

// order.rs:154-184
void simple_tree_detach_at(struct simple_tree *self, struct node_key parent, struct node_key child,
                           struct ancestor_undo *undo) {
    struct size_option index = simple_tree_child_index(self, child);
    if (!index.some)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    size_t i = index.value;
    struct size_range group = simple_tree_group(self, child);
    size_t end = simple_tree_children(self, parent).count;
    struct size_range_option next = {};
    if (group.end - group.start <= ORDER_GROUP / 2 && group.end < end)
        next = (struct size_range_option){
            true, simple_tree_group(self, simple_tree_children(self, parent).at[group.end])};
    simple_tree_edit_bitmap(
        self, parent, (struct bitmap_operation){.kind = BITMAP_OPERATION_REMOVE, .remove = {i, end - 1}},
        undo);
    REMOVE(&simple_tree_node_mut(self, parent)->children, i, 1);
    size_t stop = (next.some ? next.value.end : group.end) - 1;
    if (i != group.start && !next.some) {
        struct node_key anchor = simple_tree_children(self, parent).at[group.start];
        simple_tree_node_mut(self, anchor)->ordinal.length -= 1;
        simple_tree_shift_offsets(self, parent, group.start, (struct size_range){i, stop});
    } else {
        simple_tree_split_group(self, parent, group.start, stop);
    }
    simple_tree_shift_groups(self, parent, stop, end - 1);
}

// order.rs:187-210
void simple_tree_insert_at(struct simple_tree *self, struct node_key parent, size_t i, struct node_key child,
                           struct ancestor_undo *undo) {
    size_t end = simple_tree_children(self, parent).count;
    bool refused = simple_tree_unsupported_boxes(self, child) != 0;
    simple_tree_edit_bitmap(
        self, parent, (struct bitmap_operation){.kind = BITMAP_OPERATION_INSERT, .insert = {i, refused}},
        undo);
    if (i == end) {
        simple_tree_append_order(self, parent, child);
        return;
    }
    struct size_range group = simple_tree_group(self, simple_tree_children(self, parent).at[i]);
    INSERT(&simple_tree_node_mut(self, parent)->children, i, child);
    if (i != group.start && group.end - group.start < ORDER_GROUP) {
        simple_tree_extend_group(self, parent, group.start, i, child);
        simple_tree_shift_offsets(self, parent, group.start, (struct size_range){i + 1, group.end + 1});
    } else {
        simple_tree_split_group(self, parent, group.start, group.end + 1);
    }
    simple_tree_shift_groups(self, parent, group.end + 1, end + 1);
}

// order.rs:213-248
void simple_tree_move_at(struct simple_tree *self, struct node_key parent, struct node_key child, size_t to,
                         struct ancestor_undo *undo) {
    struct size_option index = simple_tree_child_index(self, child);
    if (!index.some)
        UNREACHABLE("called `Option::unwrap()` on a `None` value");
    size_t from = index.value;
    if (from == to)
        return;
    struct size_range source = simple_tree_group(self, child);
    struct size_range target = simple_tree_group(self, simple_tree_children(self, parent).at[to]);
    size_t start = from < to ? from : to;
    size_t end = (from > to ? from : to) + 1;
    simple_tree_edit_bitmap(
        self, parent, (struct bitmap_operation){.kind = BITMAP_OPERATION_MOVE, .move = {from, to}}, undo);
    struct node_key *items = simple_tree_node_mut(self, parent)->children.at + start;
    size_t n = end - start;
    if (from < to) {
        struct node_key head = items[0];
        memmove(items, items + 1, (n - 1) * sizeof *items);
        items[n - 1] = head;
    } else {
        struct node_key tail = items[n - 1];
        memmove(items + 1, items, (n - 1) * sizeof *items);
        items[0] = tail;
    }
    if (source.start == target.start && source.end == target.end) {
        if (start == source.start)
            simple_tree_number_group(self, parent, source);
        else
            simple_tree_shift_offsets(self, parent, source.start, (struct size_range){start, end});
        return;
    }
    struct size_range first = source, last = target;
    ptrdiff_t delta = -1;
    if (from >= to) {
        first = target;
        last = source;
        delta = 1;
    }
    simple_tree_finish_move(self, parent, first, last, delta);
}

// order.rs:251-276
static void simple_tree_edit_bitmap(struct simple_tree *self, struct node_key parent,
                                    struct bitmap_operation operation, struct ancestor_undo *undo) {
    const struct tree_node *node = simple_tree_node(self, parent);
    const struct refusing_children *flags = &node->refusing_children;
    struct bitmap_edit edit = {};
    switch (operation.kind) {
    case BITMAP_OPERATION_INSERT:
        if (operation.insert.first == node->children.count)
            edit = bitmap_edit_setting(operation.insert.first, operation.insert.second);
        else
            edit = refusing_children_inserting(flags, operation.insert.first, operation.insert.second);
        break;
    case BITMAP_OPERATION_REMOVE:
        edit = refusing_children_removing(flags, operation.remove.first, operation.remove.second);
        break;
    case BITMAP_OPERATION_MOVE:
        edit = refusing_children_rotating(flags, operation.move.x, operation.move.y);
        break;
    }
    if (bitmap_edit_is_empty(&edit))
        return;
    if (undo) {
        undo->bitmap = (struct node_key_bitmap_edit_pair_option){true, {parent, edit}};
    } else {
        size_t left = SIZE_MAX;
        simple_tree_advance_bitmap(self, parent, &edit, &left);
    }
}

// order.rs:278-306
static void simple_tree_finish_move(struct simple_tree *self, struct node_key parent, struct size_range first,
                                    struct size_range last, ptrdiff_t delta) {
    size_t shifted_first = order_add_signed(first.end, delta);
    size_t shifted_last = order_add_signed(last.start, delta);
    if (first.end == last.start
        && (shifted_first - first.start < ORDER_GROUP / 2 || last.end - shifted_last < ORDER_GROUP / 2)) {
        simple_tree_split_group(self, parent, first.start, last.end);
        return;
    }
    simple_tree_split_group(self, parent, first.start, shifted_first);
    simple_tree_shift_groups(self, parent, shifted_first, shifted_last);
    simple_tree_split_group(self, parent, shifted_last, last.end);
    // A move may shrink a boundary below the minimum. Join its nearest
    // group inside the moved interval before another edit can shrink it.
    if (shifted_first - first.start < ORDER_GROUP / 2 && shifted_first < shifted_last) {
        struct size_range next =
            simple_tree_group(self, simple_tree_children(self, parent).at[shifted_first]);
        simple_tree_split_group(self, parent, first.start, next.end);
    }
    if (last.end - shifted_last < ORDER_GROUP / 2 && shifted_first < shifted_last) {
        struct size_range previous =
            simple_tree_group(self, simple_tree_children(self, parent).at[shifted_last - 1]);
        simple_tree_split_group(self, parent, previous.start, last.end);
    }
}
