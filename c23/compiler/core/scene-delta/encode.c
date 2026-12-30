// engine/core/src/scene_delta/encode.rs
#include "../core.h"

enum : size_t { PAGE_LINKS = 16 };

// encode.rs:14-22
struct encode_tree_cursor_edit_record encode_tree_cursor_edit_record_new(
    const struct scene_delta_tree_edit_record *tree) {
    struct encode_tree_cursor_edit_record cursor = {.tree = tree};
    if (tree->root.some) {
        cursor.stack.at[0] = (struct scene_delta_page_edit_record_shared_size_pair_option){
            true, {SHARE(tree->root.value.page), 0}};
        cursor.depth = 1;
    }
    return cursor;
}

// encode.rs:14-22
struct encode_tree_cursor_pending_splices encode_tree_cursor_pending_splices_new(
    const struct scene_delta_tree_pending_splices *tree) {
    struct encode_tree_cursor_pending_splices cursor = {.tree = tree};
    if (tree->root.some) {
        cursor.stack.at[0] = (struct scene_delta_page_pending_splices_shared_size_pair_option){
            true, {SHARE(tree->root.value.page), 0}};
        cursor.depth = 1;
    }
    return cursor;
}

// Steps to the next occupied row in slot order, and gives the row read from the tree; null at the end.
// A branch hands its children out in turn, and a leaf its occupied rows.
// encode.rs:24-53
static const struct edit_record *encode_edit_record_next(struct encode_tree_cursor_edit_record *self) {
    while (self->depth != 0) {
        size_t top = self->depth - 1;
        struct scene_delta_page_edit_record_shared_size_pair *entry = &self->stack.at[top].value;
        struct scene_delta_page_edit_record *page = entry->first;
        struct scene_delta_page_edit_record *child = nullptr;
        if (page->kind == SCENE_DELTA_PAGE_EDIT_RECORD_BRANCH) {
            struct scene_delta_link_edit_record_option *links = page->branch.at;
            while (entry->second < PAGE_LINKS) {
                struct scene_delta_link_edit_record_option *link = &links[entry->second++];
                if (link->some) {
                    child = SHARE(link->value.page);
                    break;
                }
            }
        } else {
            uint16_t remaining =
                entry->second < PAGE_LINKS ? (uint16_t)(page->leaf.occupied >> entry->second) : 0;
            if (remaining != 0) {
                size_t at = entry->second + (size_t)__builtin_ctz(remaining);
                entry->second = at + 1;
                return scene_delta_tree_edit_record_read_row(self->tree, page->leaf.rows.at[at]);
            }
        }
        if (child) {
            self->stack.at[self->depth] =
                (struct scene_delta_page_edit_record_shared_size_pair_option){true, {child, 0}};
            self->depth++;
        } else {
            self->stack.at[top] = (struct scene_delta_page_edit_record_shared_size_pair_option){};
            self->depth--;
        }
    }
    return nullptr;
}

// Steps to the next occupied row in slot order, and gives the row read from the tree; null at the end.
// A branch hands its children out in turn, and a leaf its occupied rows.
// encode.rs:24-53
static const struct pending_splices *encode_pending_splices_next(
    struct encode_tree_cursor_pending_splices *self) {
    while (self->depth != 0) {
        size_t top = self->depth - 1;
        struct scene_delta_page_pending_splices_shared_size_pair *entry = &self->stack.at[top].value;
        struct scene_delta_page_pending_splices *page = entry->first;
        struct scene_delta_page_pending_splices *child = nullptr;
        if (page->kind == SCENE_DELTA_PAGE_PENDING_SPLICES_BRANCH) {
            struct scene_delta_link_pending_splices_option *links = page->branch.at;
            while (entry->second < PAGE_LINKS) {
                struct scene_delta_link_pending_splices_option *link = &links[entry->second++];
                if (link->some) {
                    child = SHARE(link->value.page);
                    break;
                }
            }
        } else {
            uint16_t remaining =
                entry->second < PAGE_LINKS ? (uint16_t)(page->leaf.occupied >> entry->second) : 0;
            if (remaining != 0) {
                size_t at = entry->second + (size_t)__builtin_ctz(remaining);
                entry->second = at + 1;
                return scene_delta_tree_pending_splices_read_row(self->tree, page->leaf.rows.at[at]);
            }
        }
        if (child) {
            self->stack.at[self->depth] =
                (struct scene_delta_page_pending_splices_shared_size_pair_option){true, {child, 0}};
            self->depth++;
        } else {
            self->stack.at[top] = (struct scene_delta_page_pending_splices_shared_size_pair_option){};
            self->depth--;
        }
    }
    return nullptr;
}

// encode.rs:24-53
struct slot_id_option encode_tree_cursor_edit_record_next_mapped_slot_id(
    struct encode_tree_cursor_edit_record *self,
    struct slot_id (*map)(void *context, const struct edit_record *), void *context) {
    const struct edit_record *row = encode_edit_record_next(self);
    if (!row)
        return (struct slot_id_option){};
    return (struct slot_id_option){true, map(context, row)};
}

// encode.rs:24-53
struct stored_edit_bool_bool_text_node_shared_tuple_option
encode_tree_cursor_edit_record_next_mapped_stored_edit_bool_bool_text_node_shared_tuple(
    struct encode_tree_cursor_edit_record *self,
    struct stored_edit_bool_bool_text_node_shared_tuple (*map)(void *context, const struct edit_record *),
    void *context) {
    const struct edit_record *row = encode_edit_record_next(self);
    if (!row)
        return (struct stored_edit_bool_bool_text_node_shared_tuple_option){};
    return (struct stored_edit_bool_bool_text_node_shared_tuple_option){true, map(context, row)};
}

// encode.rs:24-53
struct slot_id_option encode_tree_cursor_pending_splices_next_mapped_slot_id(
    struct encode_tree_cursor_pending_splices *self,
    struct slot_id (*map)(void *context, const struct pending_splices *), void *context) {
    const struct pending_splices *row = encode_pending_splices_next(self);
    if (!row)
        return (struct slot_id_option){};
    return (struct slot_id_option){true, map(context, row)};
}
