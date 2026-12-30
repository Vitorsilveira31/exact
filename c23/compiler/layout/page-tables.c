// layout/api/src/pages.rs: what the tables of pages share, and the tables of this crate.
#include "page-tables.h"

static void set_tag(struct table_page *page, uint32_t at, uint64_t tag) {
    while (tag && page->tags.count <= at)
        PUSH(&page->tags, 0);
    if (at < page->tags.count)
        page->tags.at[at] = tag;
}

// Makes slot `at` exist, empty when it did not.
static char *reach(struct table_page *page, uint32_t at, struct slot_type type) {
    if (at >= page->slots.count) {
        if (at >= page->slots.room) {
            uint32_t room = at < 64 ? 64 : PER_PAGE;
            char *slots = allocate((size_t)room * type.size);
            if (page->slots.count)
                memcpy(slots, page->slots.at, (size_t)page->slots.count * type.size);
            page->slots.at = slots;
            page->slots.room = room;
        }
        memset(page->slots.at + (size_t)page->slots.count * type.size, 0,
               (size_t)(at + 1 - page->slots.count) * type.size);
        page->slots.count = at + 1;
    }
    return page->slots.at + (size_t)at * type.size;
}

static struct table_page *push_page(struct page_table *self, unsigned __int128 number, uint32_t *index) {
    *index = self->pages.count;
    PUSH(&self->pages, BOX((struct table_page){.number = number}));
    page_index_insert(&self->index, number, *index);
    if (number < OVERFLOW_PAGES)
        self->recent = (struct u32_u32_pair){(uint32_t)number + 1, *index};
    return self->pages.at[*index];
}

static void remove_page(struct page_table *self, uint32_t index) {
    self->recent = (struct u32_u32_pair){};
    page_index_remove(&self->index, self->pages.at[index]->number);
    self->pages.at[index] = self->pages.at[--self->pages.count];
    if (index < self->pages.count)
        page_index_update(&self->index, self->pages.at[index]->number, index);
}

static void *overflow_slot(struct page_table *self, unsigned __int128 key, struct slot_type type) {
    uint32_t index;
    struct size_option found = page_index_get(&self->index, key >> 8);
    struct table_page *page =
        found.some ? self->pages.at[found.value] : push_page(self, key >> 8, &index);
    char *slot = reach(page, key & (PER_PAGE - 1), type);
    if (!slot_full(slot, type))
        page->live++, self->live++, self->overflow++;
    return slot;
}

void *page_table_entry(void *table, unsigned __int128 key, struct slot_type type) {
    struct page_table *self = table;
    if (key >> 96)
        return overflow_slot(self, key, type);
    uint64_t tag = (uint64_t)(key >> 32);
    uint32_t at = key & (PER_PAGE - 1);
    if (tag && self->overflow) {
        struct size_option found = page_index_get(&self->index, key >> 8);
        if (found.some) {
            struct table_page *page = self->pages.at[found.value];
            char *slot = page->slots.at + (size_t)at * type.size;
            if (at < page->slots.count && slot_full(slot, type))
                return slot;
        }
    }
    uint32_t index = primary_index(self, (uint32_t)key >> 8);
    struct table_page *page = index != UINT32_MAX ? self->pages.at[index]
                                            : push_page(self, (uint32_t)key >> 8, &index);
    char *slot = reach(page, at, type);
    if (slot_full(slot, type)) {
        uint64_t stored = tag_at(page, at);
        if (stored == tag)
            return slot;
        if (tag && !(stored && tag > stored))
            return overflow_slot(self, key, type);
        // The newer key takes the place, and the older one moves to an overflow page.
        void *moved = overflow_slot(self, (unsigned __int128)stored << 32 | (uint32_t)key, type);
        memcpy(moved, slot, type.size);
        memset(slot, 0, type.size);
        set_tag(page, at, tag);
        return slot;
    }
    set_tag(page, at, tag);
    page->live++, self->live++;
    return slot;
}

void page_table_emptied(void *table, struct place place) {
    struct page_table *self = table;
    self->live--;
    if (place.page->number >= OVERFLOW_PAGES)
        self->overflow--;
    if (!--place.page->live)
        remove_page(self, place.index);
}

void *page_table_pop(void *table, struct slot_type type) {
    struct page_table *self = table;
    if (!self->pages.count)
        return nullptr;
    struct table_page *page = self->pages.at[self->pages.count - 1];
    char *slot;
    do
        slot = page->slots.at + (size_t)--page->slots.count * type.size;
    while (!slot_full(slot, type));
    if (page->tags.count > page->slots.count)
        page->tags.count = page->slots.count;
    page_table_emptied(self, (struct place){page, self->pages.count - 1, page->slots.count});
    return slot;
}

DEFAULT(bookmark_box)
IS_EMPTY(bookmark_box, own_is_empty)
GET_BOX(bookmark_box, find, struct bookmark)
GET_BOX(bookmark_box, find_mut, struct bookmark)
GET_BOX(bookmark_box, own_get, struct bookmark)
GET_BOX(bookmark_box, own_get_mut, struct bookmark)
INSERT_BOX(bookmark_box, own_insert, struct bookmark)
REMOVE_BOX(bookmark_box, own_remove, struct bookmark)
REMOVE_IF_BOX(bookmark_box, struct bookmark)
VACATE_BOX(bookmark_box, struct bookmark)
POP_BOX(bookmark_box, struct bookmark)

DEFAULT(declined)
IS_EMPTY(declined, is_empty)
GET(declined, get, struct declined_option)
GET_PLACE(declined, get_mut, struct declined, struct declined_option)
GET_OR_INSERT(declined, struct declined, struct declined_option)
REMOVE_KEY(declined, struct declined_option)
REMOVE_IF(declined, struct declined, struct declined_option, )
VACATE(declined, declined, struct declined_option, struct declined_option)

DEFAULT(epoch_u64_u8_triple)
GET(epoch_u64_u8_triple, get, struct epoch_u64_u8_triple_option)
GET_PLACE(epoch_u64_u8_triple, get_mut, struct epoch_u64_u8_triple, struct epoch_u64_u8_triple_option)
STORE(epoch_u64_u8_triple, insert, struct epoch_u64_u8_triple, struct epoch_u64_u8_triple_option)
REMOVE_KEY(epoch_u64_u8_triple, struct epoch_u64_u8_triple_option)
REMOVE_IF(epoch_u64_u8_triple, struct epoch_u64_u8_triple, struct epoch_u64_u8_triple_option, )
VACATE(epoch_u64_u8_triple, epoch_u64_u8_triple, struct epoch_u64_u8_triple_option, struct epoch_u64_u8_triple_option)
RETIRE(epoch_u64_u8_triple)

DEFAULT(fragment_id_node_key_list_pair)
IS_EMPTY(fragment_id_node_key_list_pair, is_empty)
CONTAINS(fragment_id_node_key_list_pair, struct fragment_id_node_key_list_pair_option)
GET_PLACE(fragment_id_node_key_list_pair, get, const struct fragment_id_node_key_list_pair, struct fragment_id_node_key_list_pair_option)
GET_PLACE(fragment_id_node_key_list_pair, get_mut, struct fragment_id_node_key_list_pair, struct fragment_id_node_key_list_pair_option)
STORE(fragment_id_node_key_list_pair, insert, struct fragment_id_node_key_list_pair, struct fragment_id_node_key_list_pair_option)
REMOVE_KEY(fragment_id_node_key_list_pair, struct fragment_id_node_key_list_pair_option)
REMOVE_IF(fragment_id_node_key_list_pair, const struct fragment_id_node_key_list_pair *, struct fragment_id_node_key_list_pair_option, &)
VACATE(fragment_id_node_key_list_pair, fragment_id_node_key_list_pair, struct fragment_id_node_key_list_pair_option, struct fragment_id_node_key_list_pair_option)
POP_VALUE(fragment_id_node_key_list_pair, struct fragment_id_node_key_list_pair_option)

DEFAULT(fragment_u32_pair)
DENSE(fragment_u32_pair)
LEN(fragment_u32_pair)
GET_PLACE(fragment_u32_pair, get, const struct fragment_u32_pair, struct fragment_u32_pair_option)
GET_PLACE(fragment_u32_pair, get_mut, struct fragment_u32_pair, struct fragment_u32_pair_option)
INSERT_FRESH_WITH(fragment_u32_pair, struct fragment_u32_pair, struct fragment_u32_pair_option)
VACATE(fragment_u32_pair, space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple, struct fragment_u32_pair_option, struct space_id_exclusion_space_id_option_break_token_id_option_lines_id_option_triple_option_released_size_result_triple_option)

DEFAULT(leaf_memo)
GET_PLACE(leaf_memo, get, const struct leaf_memo, struct leaf_memo_option)
GET_PLACE(leaf_memo, get_mut, struct leaf_memo, struct leaf_memo_option)
GET_OR_INSERT(leaf_memo, struct leaf_memo, struct leaf_memo_option)
STORE(leaf_memo, insert, struct leaf_memo, struct leaf_memo_option)
REMOVE_KEY(leaf_memo, struct leaf_memo_option)
REMOVE_IF(leaf_memo, const struct leaf_memo *, struct leaf_memo_option, &)
VACATE(leaf_memo, leaf_memo, struct leaf_memo_option, struct leaf_memo_option)
RETIRE(leaf_memo)

DEFAULT(lines_entry)
GET_PLACE(lines_entry, get, const struct lines_entry, struct lines_entry_option)
GET_PLACE(lines_entry, get_mut, struct lines_entry, struct lines_entry_option)
GET_OR_INSERT(lines_entry, struct lines_entry, struct lines_entry_option)
REMOVE_KEY(lines_entry, struct lines_entry_option)
REMOVE_IF(lines_entry, const struct lines_entry *, struct lines_entry_option, &)
VACATE(lines_entry, lines_entry, struct lines_entry_option, struct lines_entry_option)

DEFAULT(measure_leaf_mut)
GET(measure_leaf_mut, get, struct measure_leaf_mut_option)
GET_PLACE(measure_leaf_mut, get_mut, struct measure_leaf *, struct measure_leaf_mut_option)
STORE(measure_leaf_mut, insert, struct measure_leaf *, struct measure_leaf_mut_option)
REMOVE_KEY(measure_leaf_mut, struct measure_leaf_mut_option)
REMOVE_IF(measure_leaf_mut, struct measure_leaf *, struct measure_leaf_mut_option, )
VACATE(measure_leaf_mut, measure_leaf_mut, struct measure_leaf_mut_option, struct measure_leaf_mut_option)

DEFAULT(node_cache)
IS_EMPTY(node_cache, is_empty)
LEN(node_cache)
CONTAINS(node_cache, struct node_cache_option)
GET_PLACE(node_cache, get, const struct node_cache, struct node_cache_option)
GET_PLACE(node_cache, get_mut, struct node_cache, struct node_cache_option)
GET_OR_INSERT(node_cache, struct node_cache, struct node_cache_option)
STORE(node_cache, insert, struct node_cache, struct node_cache_option)
REMOVE_KEY(node_cache, struct node_cache_option)
REMOVE_IF(node_cache, const struct node_cache *, struct node_cache_option, &)
VACATE(node_cache, node_cache, struct node_cache_option, struct node_cache_option)
POP_VALUE(node_cache, struct node_cache_option)

DEFAULT(receipt_edge)
LEN(receipt_edge)
PAGE_COUNT_OF(receipt_edge)
GET_PLACE(receipt_edge, get, const struct receipt_edge, struct receipt_edge_option)
GET_PLACE(receipt_edge, get_mut, struct receipt_edge, struct receipt_edge_option)
INSERT_FRESH(receipt_edge, struct receipt_edge, struct receipt_edge_option)
INSERT_FRESH_WITH(receipt_edge, struct receipt_edge, struct receipt_edge_option)
REMOVE_IF(receipt_edge, const struct receipt_edge *, struct receipt_edge_option, &)
VACATE(receipt_edge, receipt_edge, struct receipt_edge_option, struct receipt_edge_option)
RETIRE(receipt_edge)

DEFAULT(space_id_solver_fragment_id_triple)
CONTAINS(space_id_solver_fragment_id_triple, struct space_id_solver_fragment_id_triple_option)
GET_PLACE(space_id_solver_fragment_id_triple, get, const struct space_id_solver_fragment_id_triple, struct space_id_solver_fragment_id_triple_option)
GET_PLACE(space_id_solver_fragment_id_triple, get_mut, struct space_id_solver_fragment_id_triple, struct space_id_solver_fragment_id_triple_option)
STORE(space_id_solver_fragment_id_triple, insert, struct space_id_solver_fragment_id_triple, struct space_id_solver_fragment_id_triple_option)
REMOVE_KEY(space_id_solver_fragment_id_triple, struct space_id_solver_fragment_id_triple_option)
REMOVE_IF(space_id_solver_fragment_id_triple, const struct space_id_solver_fragment_id_triple *, struct space_id_solver_fragment_id_triple_option, &)
VACATE(space_id_solver_fragment_id_triple, space_id_solver_fragment_id_triple, struct space_id_solver_fragment_id_triple_option, struct space_id_solver_fragment_id_triple_option)
POP_VALUE(space_id_solver_fragment_id_triple, struct space_id_solver_fragment_id_triple_option)

DEFAULT(u32)
CONTAINS(u32, struct u32_option)
GET(u32, get, struct u32_option)
GET_PLACE(u32, get_mut, uint32_t, struct u32_option)
GET_OR_INSERT(u32, uint32_t, struct u32_option)
REMOVE_KEY(u32, struct u32_option)
REMOVE_IF(u32, uint32_t, struct u32_option, )
VACATE(u32, u32, struct u32_option, struct u32_option)
POP_VALUE(u32, struct u32_option)

DEFAULT(u32_bool_min_max_sizes_pair_option_pair)
LEN(u32_bool_min_max_sizes_pair_option_pair)
GET(u32_bool_min_max_sizes_pair_option_pair, get, struct u32_bool_min_max_sizes_pair_option_pair_option)
GET_PLACE(u32_bool_min_max_sizes_pair_option_pair, get_mut, struct u32_bool_min_max_sizes_pair_option_pair, struct u32_bool_min_max_sizes_pair_option_pair_option)
STORE(u32_bool_min_max_sizes_pair_option_pair, insert, struct u32_bool_min_max_sizes_pair_option_pair, struct u32_bool_min_max_sizes_pair_option_pair_option)
REMOVE_KEY(u32_bool_min_max_sizes_pair_option_pair, struct u32_bool_min_max_sizes_pair_option_pair_option)
REMOVE_IF(u32_bool_min_max_sizes_pair_option_pair, struct u32_bool_min_max_sizes_pair_option_pair, struct u32_bool_min_max_sizes_pair_option_pair_option, )
VACATE(u32_bool_min_max_sizes_pair_option_pair, u32_bool_min_max_sizes_pair_option_pair, struct u32_bool_min_max_sizes_pair_option_pair_option, struct u32_bool_min_max_sizes_pair_option_pair_option)
RETIRE(u32_bool_min_max_sizes_pair_option_pair)

DEFAULT(u64)
IS_EMPTY(u64, is_empty)
CONTAINS(u64, struct u64_option)
GET(u64, get, struct u64_option)
GET_PLACE(u64, get_mut, uint64_t, struct u64_option)
STORE(u64, insert, uint64_t, struct u64_option)
REMOVE_KEY(u64, struct u64_option)
REMOVE_IF(u64, uint64_t, struct u64_option, )
VACATE(u64, u64, struct u64_option, struct u64_option)
RETIRE(u64)

DEFAULT(u64_constraint_space_size_triple)
GET_PLACE(u64_constraint_space_size_triple, get, const struct u64_constraint_space_size_triple, struct u64_constraint_space_size_triple_option)
GET_PLACE(u64_constraint_space_size_triple, get_mut, struct u64_constraint_space_size_triple, struct u64_constraint_space_size_triple_option)
STORE(u64_constraint_space_size_triple, insert, struct u64_constraint_space_size_triple, struct u64_constraint_space_size_triple_option)
REMOVE_KEY(u64_constraint_space_size_triple, struct u64_constraint_space_size_triple_option)
REMOVE_IF(u64_constraint_space_size_triple, const struct u64_constraint_space_size_triple *, struct u64_constraint_space_size_triple_option, &)
VACATE(u64_constraint_space_size_triple, u64_constraint_space_size_triple, struct u64_constraint_space_size_triple_option, struct u64_constraint_space_size_triple_option)

DEFAULT(u64_exclusion_space_size_triple)
GET_PLACE(u64_exclusion_space_size_triple, get, const struct u64_exclusion_space_size_triple, struct u64_exclusion_space_size_triple_option)
GET_PLACE(u64_exclusion_space_size_triple, get_mut, struct u64_exclusion_space_size_triple, struct u64_exclusion_space_size_triple_option)
STORE(u64_exclusion_space_size_triple, insert, struct u64_exclusion_space_size_triple, struct u64_exclusion_space_size_triple_option)
REMOVE_KEY(u64_exclusion_space_size_triple, struct u64_exclusion_space_size_triple_option)
REMOVE_IF(u64_exclusion_space_size_triple, const struct u64_exclusion_space_size_triple *, struct u64_exclusion_space_size_triple_option, &)
VACATE(u64_exclusion_space_size_triple, u64_exclusion_space_size_triple, struct u64_exclusion_space_size_triple_option, struct u64_exclusion_space_size_triple_option)

DEFAULT(u64_u32_pair)
GET(u64_u32_pair, get, struct u64_u32_pair_option)
GET_PLACE(u64_u32_pair, get_mut, struct u64_u32_pair, struct u64_u32_pair_option)
GET_OR_INSERT(u64_u32_pair, struct u64_u32_pair, struct u64_u32_pair_option)
REMOVE_KEY(u64_u32_pair, struct u64_u32_pair_option)
REMOVE_IF(u64_u32_pair, struct u64_u32_pair, struct u64_u32_pair_option, )
VACATE(u64_u32_pair, u64_u32_pair, struct u64_u32_pair_option, struct u64_u32_pair_option)
POP_VALUE(u64_u32_pair, struct u64_u32_pair_option)

DEFAULT(u64_u8_list_size_triple)
GET_PLACE(u64_u8_list_size_triple, get, const struct u64_u8_list_size_triple, struct u64_u8_list_size_triple_option)
GET_PLACE(u64_u8_list_size_triple, get_mut, struct u64_u8_list_size_triple, struct u64_u8_list_size_triple_option)
REMOVE_KEY(u64_u8_list_size_triple, struct u64_u8_list_size_triple_option)
REMOVE_IF(u64_u8_list_size_triple, const struct u64_u8_list_size_triple *, struct u64_u8_list_size_triple_option, &)
VACATE(u64_u8_list_size_triple, u64_u8_list_size_triple, struct u64_u8_list_size_triple_option, struct u64_u8_list_size_triple_option)

struct u128_node_cache_ref_pair_list
layout_pages_pages_node_cache_iter(struct layout_pages_pages_node_cache *self) {
    ALL(FLAGGED(struct node_cache_option), struct u128_node_cache_ref_pair, key, &slot->value);
}
struct node_key_node_cache_ref_pair_list
layout_pages_pages_node_cache_nodes(struct layout_pages_pages_node_cache *self) {
    ALL(FLAGGED(struct node_cache_option), struct node_key_node_cache_ref_pair,
        ((struct node_key){.index = (uint32_t)key, .generation = (uint32_t)(key >> 32)}), &slot->value);
}
