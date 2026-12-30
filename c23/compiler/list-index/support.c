// Copies, equality and order of the types of list-index.h.
#include "list-index.h"

struct measurement_token measurement_token_clone(struct measurement_token x) {
    return x;
}
bool measurement_token_equal(struct measurement_token a, struct measurement_token b) {
    return a.epoch == b.epoch && a.generation == b.generation;
}
int measurement_token_compare(struct measurement_token a, struct measurement_token b) {
    int order = (a.epoch > b.epoch) - (a.epoch < b.epoch);
    return order ? order : (a.generation > b.generation) - (a.generation < b.generation);
}
struct row_height row_height_clone(struct row_height x) {
    return x;
}
bool row_height_equal(struct row_height a, struct row_height b) {
    return a.height == b.height && a.epoch == b.epoch;
}
int row_height_compare(struct row_height a, struct row_height b) {
    int order = (a.height > b.height) - (a.height < b.height);
    return order ? order : (a.epoch > b.epoch) - (a.epoch < b.epoch);
}
struct anchor anchor_clone(const struct anchor *x) {
    return *x;
}
bool anchor_equal(const struct anchor *a, const struct anchor *b) {
    return size_option_equal(a->row, b->row) && a->prefix == b->prefix && a->within == b->within && a->follows_end == b->follows_end && a->beyond == b->beyond && a->raw == b->raw;
}
int anchor_compare(const struct anchor *a, const struct anchor *b) {
    int order = size_option_compare(a->row, b->row);
    if (!order) order = (a->prefix > b->prefix) - (a->prefix < b->prefix);
    if (!order) order = (a->within > b->within) - (a->within < b->within);
    if (!order) order = (a->follows_end > b->follows_end) - (a->follows_end < b->follows_end);
    if (!order) order = (a->beyond > b->beyond) - (a->beyond < b->beyond);
    return order ? order : (a->raw > b->raw) - (a->raw < b->raw);
}
struct list_index_row list_index_row_clone(const struct list_index_row *x) {
    return *x;
}
bool list_index_row_equal(const struct list_index_row *a, const struct list_index_row *b) {
    return slice_equal(a->key, b->key) && a->generation == b->generation;
}
int list_index_row_compare(const struct list_index_row *a, const struct list_index_row *b) {
    int order = slice_compare(a->key, b->key);
    return order ? order : (a->generation > b->generation) - (a->generation < b->generation);
}
struct list_index_row_list list_index_row_list_clone(struct list_index_row_list x) {
    struct list_index_row_list copy = COPY(x);
    return copy;
}
bool list_index_row_list_equal(struct list_index_row_list a, struct list_index_row_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(list_index_row_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int list_index_row_list_compare(struct list_index_row_list a, struct list_index_row_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = list_index_row_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct membership membership_clone(const struct membership *x) {
    struct membership copy = *x;
    copy.prefix = list_index_row_list_clone(copy.prefix);
    copy.rows = list_index_row_list_clone(copy.rows);
    copy.suffix = list_index_row_list_clone(copy.suffix);
    copy.positions = slice_size_map_clone(copy.positions);
    return copy;
}
bool membership_equal(const struct membership *a, const struct membership *b) {
    return list_index_row_list_equal(a->prefix, b->prefix) && list_index_row_list_equal(a->rows, b->rows) && list_index_row_list_equal(a->suffix, b->suffix) && slice_size_map_equal(a->positions, b->positions) && a->origin == b->origin;
}
int membership_compare(const struct membership *a, const struct membership *b) {
    int order = list_index_row_list_compare(a->prefix, b->prefix);
    if (!order) order = list_index_row_list_compare(a->rows, b->rows);
    if (!order) order = list_index_row_list_compare(a->suffix, b->suffix);
    if (!order) order = slice_size_map_compare(a->positions, b->positions);
    return order ? order : (a->origin > b->origin) - (a->origin < b->origin);
}
struct list_index_window list_index_window_clone(const struct list_index_window *x) {
    struct list_index_window copy = *x;
    copy.segments = size_range_list_clone(copy.segments);
    return copy;
}
bool list_index_window_equal(const struct list_index_window *a, const struct list_index_window *b) {
    return size_range_equal(a->overscan, b->overscan) && size_range_list_equal(a->segments, b->segments);
}
int list_index_window_compare(const struct list_index_window *a, const struct list_index_window *b) {
    int order = size_range_compare(a->overscan, b->overscan);
    return order ? order : size_range_list_compare(a->segments, b->segments);
}
struct sum_tree sum_tree_clone(const struct sum_tree *x) {
    struct sum_tree copy = *x;
    copy.sums = f64_list_clone(copy.sums);
    copy.measured = u32_list_clone(copy.measured);
    return copy;
}
bool sum_tree_equal(const struct sum_tree *a, const struct sum_tree *b) {
    return f64_list_equal(a->sums, b->sums) && u32_list_equal(a->measured, b->measured) && a->epoch_base == b->epoch_base && a->base == b->base && a->head == b->head && a->len == b->len && a->zeros == b->zeros;
}
int sum_tree_compare(const struct sum_tree *a, const struct sum_tree *b) {
    int order = f64_list_compare(a->sums, b->sums);
    if (!order) order = u32_list_compare(a->measured, b->measured);
    if (!order) order = (a->epoch_base > b->epoch_base) - (a->epoch_base < b->epoch_base);
    if (!order) order = (a->base > b->base) - (a->base < b->base);
    if (!order) order = (a->head > b->head) - (a->head < b->head);
    if (!order) order = (a->len > b->len) - (a->len < b->len);
    return order ? order : (a->zeros > b->zeros) - (a->zeros < b->zeros);
}
struct size_index size_index_clone(const struct size_index *x) {
    struct size_index copy = *x;
    copy.members = membership_clone(&copy.members);
    copy.tree = sum_tree_clone(&copy.tree);
    copy.journal = copy.journal ? BOX(journal_clone(copy.journal)) : nullptr;
    return copy;
}
bool size_index_equal(const struct size_index *a, const struct size_index *b) {
    return membership_equal(&a->members, &b->members) && sum_tree_equal(&a->tree, &b->tree) && a->estimate == b->estimate && a->epoch == b->epoch && a->next_generation == b->next_generation && f64_x2_equal(&a->padding, &b->padding) && (a->journal == b->journal || (a->journal && b->journal && journal_equal(a->journal, b->journal)));
}
int size_index_compare(const struct size_index *a, const struct size_index *b) {
    int order = membership_compare(&a->members, &b->members);
    if (!order) order = sum_tree_compare(&a->tree, &b->tree);
    if (!order) order = (a->estimate > b->estimate) - (a->estimate < b->estimate);
    if (!order) order = (a->epoch > b->epoch) - (a->epoch < b->epoch);
    if (!order) order = (a->next_generation > b->next_generation) - (a->next_generation < b->next_generation);
    if (!order) order = f64_x2_compare(&a->padding, &b->padding);
    return order ? order : (!a->journal || !b->journal ? !!a->journal - !!b->journal : journal_compare(a->journal, b->journal));
}
struct replace_summary replace_summary_clone(const struct replace_summary *x) {
    struct replace_summary copy = *x;
    copy.survived_measured = size_size_pair_list_clone(copy.survived_measured);
    return copy;
}
bool replace_summary_equal(const struct replace_summary *a, const struct replace_summary *b) {
    return a->survived == b->survived && size_size_pair_list_equal(a->survived_measured, b->survived_measured) && a->start_paged == b->start_paged;
}
int replace_summary_compare(const struct replace_summary *a, const struct replace_summary *b) {
    int order = (a->survived > b->survived) - (a->survived < b->survived);
    if (!order) order = size_size_pair_list_compare(a->survived_measured, b->survived_measured);
    return order ? order : (a->start_paged > b->start_paged) - (a->start_paged < b->start_paged);
}
struct list_index_undo_list list_index_undo_list_clone(struct list_index_undo_list x) {
    struct list_index_undo_list copy = COPY(x);
    EACH (item, copy) *item = list_index_undo_clone(item);
    return copy;
}
bool list_index_undo_list_equal(struct list_index_undo_list a, struct list_index_undo_list b) {
    if (a.count != b.count) return false;
    for (uint32_t i = 0; i < a.count; i++)
        if (!(list_index_undo_equal(&a.at[i], &b.at[i]))) return false;
    return true;
}
int list_index_undo_list_compare(struct list_index_undo_list a, struct list_index_undo_list b) {
    for (uint32_t i = 0; i < a.count && i < b.count; i++) {
        int order = list_index_undo_compare(&a.at[i], &b.at[i]);
        if (order) return order;
    }
    return (a.count > b.count) - (a.count < b.count);
}
struct journal journal_clone(const struct journal *x) {
    struct journal copy = *x;
    copy.undo = list_index_undo_list_clone(copy.undo);
    return copy;
}
bool journal_equal(const struct journal *a, const struct journal *b) {
    return u64_u64_f64_x2_triple_option_equal(a->scalars, b->scalars) && list_index_undo_list_equal(a->undo, b->undo);
}
int journal_compare(const struct journal *a, const struct journal *b) {
    int order = u64_u64_f64_x2_triple_option_compare(a->scalars, b->scalars);
    return order ? order : list_index_undo_list_compare(a->undo, b->undo);
}
struct list_index_undo list_index_undo_clone(const struct list_index_undo *x) {
    struct list_index_undo copy = *x;
    switch (copy.kind) {
    case LIST_INDEX_UNDO_TREE:
        copy.tree = copy.tree ? BOX(sum_tree_clone(copy.tree)) : nullptr;
        break;
    case LIST_INDEX_UNDO_MEMBERSHIP:
        copy.membership = copy.membership ? BOX(membership_sum_tree_pair_clone(copy.membership)) : nullptr;
        break;
    default:
        break;
    }
    return copy;
}
bool list_index_undo_equal(const struct list_index_undo *a, const struct list_index_undo *b) {
    if (a->kind != b->kind) return false;
    switch (a->kind) {
    case LIST_INDEX_UNDO_ROW:
        return a->row.first == b->row.first && row_height_equal(a->row.second, b->row.second) && a->row.third == b->row.third;
    case LIST_INDEX_UNDO_PUSH:
        return a->push == b->push;
    case LIST_INDEX_UNDO_POP:
        return a->pop.first == b->pop.first && list_index_row_equal(&a->pop.second, &b->pop.second) && row_height_equal(a->pop.third, b->pop.third);
    case LIST_INDEX_UNDO_TREE:
        return (a->tree == b->tree || (a->tree && b->tree && sum_tree_equal(a->tree, b->tree)));
    case LIST_INDEX_UNDO_MEMBERSHIP:
        return (a->membership == b->membership || (a->membership && b->membership && membership_sum_tree_pair_equal(a->membership, b->membership)));
    default:
        return true;
    }
}
int list_index_undo_compare(const struct list_index_undo *a, const struct list_index_undo *b) {
    if (a->kind != b->kind) return a->kind < b->kind ? -1 : 1;
    switch (a->kind) {
    case LIST_INDEX_UNDO_ROW: {
        int order = (a->row.first > b->row.first) - (a->row.first < b->row.first);
        if (!order) order = row_height_compare(a->row.second, b->row.second);
        return order ? order : (a->row.third > b->row.third) - (a->row.third < b->row.third);
    }
    case LIST_INDEX_UNDO_PUSH: {
        return (a->push > b->push) - (a->push < b->push);
    }
    case LIST_INDEX_UNDO_POP: {
        int order = (a->pop.first > b->pop.first) - (a->pop.first < b->pop.first);
        if (!order) order = list_index_row_compare(&a->pop.second, &b->pop.second);
        return order ? order : row_height_compare(a->pop.third, b->pop.third);
    }
    case LIST_INDEX_UNDO_TREE: {
        return (!a->tree || !b->tree ? !!a->tree - !!b->tree : sum_tree_compare(a->tree, b->tree));
    }
    case LIST_INDEX_UNDO_MEMBERSHIP: {
        return (!a->membership || !b->membership ? !!a->membership - !!b->membership : membership_sum_tree_pair_compare(a->membership, b->membership));
    }
    default:
        return 0;
    }
}
struct membership_sum_tree_pair membership_sum_tree_pair_clone(const struct membership_sum_tree_pair *x) {
    struct membership_sum_tree_pair copy = *x;
    copy.first = membership_clone(&copy.first);
    copy.second = sum_tree_clone(&copy.second);
    return copy;
}
bool membership_sum_tree_pair_equal(const struct membership_sum_tree_pair *a, const struct membership_sum_tree_pair *b) {
    return membership_equal(&a->first, &b->first) && sum_tree_equal(&a->second, &b->second);
}
int membership_sum_tree_pair_compare(const struct membership_sum_tree_pair *a, const struct membership_sum_tree_pair *b) {
    int order = membership_compare(&a->first, &b->first);
    return order ? order : sum_tree_compare(&a->second, &b->second);
}
struct measurement_token_option measurement_token_option_clone(struct measurement_token_option x) {
    return x;
}
bool measurement_token_option_equal(struct measurement_token_option a, struct measurement_token_option b) {
    return a.some == b.some && (!a.some || measurement_token_equal(a.value, b.value));
}
int measurement_token_option_compare(struct measurement_token_option a, struct measurement_token_option b) {
    if (!a.some || !b.some) return a.some - b.some;
    return measurement_token_compare(a.value, b.value);
}
