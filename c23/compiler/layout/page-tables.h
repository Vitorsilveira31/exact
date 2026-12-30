// layout/api/src/pages.rs: tables of sparse pages from a 128-bit key to a value, written once for
// every type of value. What the tables share works on bytes (`page-tables.c`); the macros here make
// the typed functions, which read and write the slots.
#ifndef LAYOUT_PAGE_TABLES_H
#define LAYOUT_PAGE_TABLES_H
#include "layout.h"

static constexpr uint32_t PER_PAGE = 256;
// Page numbers below this one address pages by index. A page above it holds the keys whose tag met
// another one there, and keys of more than 96 bits.
static constexpr unsigned __int128 OVERFLOW_PAGES = (unsigned __int128)1 << 24;

// Every `pages_page_…` and every `layout_pages_pages_…` has these fields: only a slot's type differs.
struct [[gnu::may_alias]] table_page {
    unsigned __int128 number;
    struct {
        char *at;
        uint32_t count, room;
    } slots;
    struct u64_list tags;
    size_t live;
};
struct [[gnu::may_alias]] page_table {
    struct page_index index;
    struct {
        struct table_page **at;
        uint32_t count, room;
    } pages;
    size_t live, overflow;
    // The number, plus one, and the index of the primary page that a lookup last found. Zero is none,
    // so that a zeroed table is an empty one.
    struct u32_u32_pair recent;
    bool dense;
};

// How a table keeps an optional value: its size, and whether it is a pointer that may be null. The
// others begin with a flag.
struct slot_type {
    uint32_t size;
    bool pointer;
};
struct place {
    struct table_page *page;
    uint32_t index, at;
};

static inline bool slot_full(const char *slot, struct slot_type type) {
    if (!type.pointer)
        return *slot;
    void *value;
    memcpy(&value, slot, sizeof value);
    return value;
}

static inline uint64_t tag_at(const struct table_page *page, uint32_t at) {
    return at < page->tags.count ? page->tags.at[at] : 0;
}

// The index of a primary page or `UINT32_MAX`, through the page last found.
static inline uint32_t primary_index(struct page_table *self, uint32_t number) {
    if (self->recent.first == number + 1)
        return self->recent.second;
    struct size_option index = page_index_get(&self->index, number);
    if (!index.some)
        return UINT32_MAX;
    self->recent = (struct u32_u32_pair){number + 1, (uint32_t)index.value};
    return (uint32_t)index.value;
}

// Where the live value of a key is; no page when there is none.
static inline struct place locate(struct page_table *self, unsigned __int128 key, struct slot_type type) {
    uint32_t at = key & (PER_PAGE - 1);
    if (!(key >> 96)) {
        uint64_t tag = (uint64_t)(key >> 32);
        uint32_t index = primary_index(self, (uint32_t)key >> 8);
        if (index != UINT32_MAX) {
            struct table_page *page = self->pages.at[index];
            if (at < page->slots.count && tag_at(page, at) == tag
                && slot_full(page->slots.at + (size_t)at * type.size, type))
                return (struct place){page, index, at};
        }
        if (!tag || !self->overflow)
            return (struct place){};
    }
    struct size_option index = page_index_get(&self->index, key >> 8);
    if (!index.some)
        return (struct place){};
    struct table_page *page = self->pages.at[index.value];
    if (at >= page->slots.count || !slot_full(page->slots.at + (size_t)at * type.size, type))
        return (struct place){};
    return (struct place){page, (uint32_t)index.value, at};
}

// The slot of a key's live value, or null.
static inline void *find(const void *table, unsigned __int128 key, struct slot_type type) {
    struct place place = locate((struct page_table *)table, key, type);
    return place.page ? place.page->slots.at + (size_t)place.at * type.size : nullptr;
}

// The slot where a key's value stands or goes. It counts as filled: the caller fills it.
void *page_table_entry(void *table, unsigned __int128 key, struct slot_type type);
// Counts a slot that has just been emptied.
void page_table_emptied(void *table, struct place place);
// Takes the last value of the last page: its slot, which stays readable, or null.
void *page_table_pop(void *table, struct slot_type type);

// The key of slot `at` of a page.
static inline unsigned __int128 key_at(const struct table_page *page, uint32_t at) {
    unsigned __int128 key = page->number << 8 | at;
    return page->number < OVERFLOW_PAGES ? key | (unsigned __int128)tag_at(page, at) << 32 : key;
}

// ---- The functions of each table ----------------------------------------------------------------

// `OPTION` is the type of a slot. A box in a table is a pointer that is null in an empty slot; every
// other value stands behind a flag.
#define FLAGGED(OPTION) ((struct slot_type){sizeof(OPTION), false})
#define BOXED ((struct slot_type){sizeof(void *), true})
#define NAME(name, method) layout_pages_pages_##name##_##method
#define TABLE(name) struct layout_pages_pages_##name

#define DEFAULT(name)                                                                              \
    TABLE(name) NAME(name, default)(void) {                                                        \
        return (TABLE(name)){};                                                                    \
    }
#define DENSE(name)                                                                                \
    TABLE(name) NAME(name, dense)(void) {                                                          \
        return (TABLE(name)){.dense = true};                                                       \
    }
#define LEN(name)                                                                                  \
    size_t NAME(name, len)(TABLE(name) * self) {                                                   \
        return self->live;                                                                         \
    }
#define IS_EMPTY(name, method)                                                                     \
    bool NAME(name, method)(TABLE(name) * self) {                                                  \
        return !self->live;                                                                        \
    }
#define PAGE_COUNT_OF(name)                                                                        \
    size_t NAME(name, page_count)(TABLE(name) * self) {                                            \
        return self->pages.count;                                                                  \
    }
// Only gives memory back.
#define RETIRE(name)                                                                               \
    void NAME(name, retire)(TABLE(name) self, const struct fragment_arena *arena) {                \
        (void)self, (void)arena;                                                                   \
    }
#define CONTAINS(name, OPTION)                                                                     \
    bool NAME(name, contains_key)(TABLE(name) * self, unsigned __int128 key) {                     \
        return find(self, key, FLAGGED(OPTION));                                                   \
    }

// Reading a value: a copy, or a pointer to it.
#define GET(name, method, OPTION)                                                                  \
    OPTION NAME(name, method)(TABLE(name) * self, unsigned __int128 key) {                         \
        const OPTION *slot = find(self, key, FLAGGED(OPTION));                                     \
        return slot ? *slot : (OPTION){};                                                          \
    }
#define GET_PLACE(name, method, VALUE, OPTION)                                                     \
    VALUE *NAME(name, method)(TABLE(name) * self, unsigned __int128 key) {                         \
        OPTION *slot = find(self, key, FLAGGED(OPTION));                                           \
        return slot ? &slot->value : nullptr;                                                      \
    }
#define GET_BOX(name, method, VALUE)                                                               \
    VALUE *NAME(name, method)(TABLE(name) * self, unsigned __int128 key) {                         \
        VALUE **slot = find(self, key, BOXED);                                                     \
        return slot ? *slot : nullptr;                                                             \
    }

#define GET_OR_INSERT(name, VALUE, OPTION)                                                         \
    VALUE *NAME(name, get_or_insert_with)(TABLE(name) * self, unsigned __int128 key,               \
                                          VALUE (*make)(void *context), void *context) {           \
        OPTION *slot = find(self, key, FLAGGED(OPTION));                                           \
        if (!slot) {                                                                               \
            VALUE value = make(context);                                                           \
            slot = page_table_entry(self, key, FLAGGED(OPTION));                                              \
            *slot = (OPTION){true, value};                                                         \
        }                                                                                          \
        return &slot->value;                                                                       \
    }
#define STORE(name, method, VALUE, OPTION)                                                        \
    OPTION NAME(name, method)(TABLE(name) * self, unsigned __int128 key, VALUE value) {            \
        OPTION *slot = page_table_entry(self, key, FLAGGED(OPTION)), old = *slot;                             \
        *slot = (OPTION){true, value};                                                             \
        return old;                                                                                \
    }
#define INSERT_BOX(name, method, VALUE)                                                            \
    VALUE *NAME(name, method)(TABLE(name) * self, unsigned __int128 key, VALUE *value) {           \
        VALUE **slot = page_table_entry(self, key, BOXED), *old = *slot;                                      \
        *slot = value;                                                                             \
        return old;                                                                                \
    }
// For a key without a value.
#define INSERT_FRESH(name, VALUE, OPTION)                                                          \
    void NAME(name, insert_fresh)(TABLE(name) * self, unsigned __int128 key, VALUE value) {        \
        *(OPTION *)page_table_entry(self, key, FLAGGED(OPTION)) = (OPTION){true, value};                      \
    }
#define INSERT_FRESH_WITH(name, VALUE, OPTION)                                                     \
    void NAME(name, insert_fresh_with)(TABLE(name) * self, unsigned __int128 key,                  \
                                       VALUE (*make)(void *context), void *context) {              \
        VALUE value = make(context);                                                               \
        *(OPTION *)page_table_entry(self, key, FLAGGED(OPTION)) = (OPTION){true, value};                      \
    }

// Emptying the slot of a key. `take` leaves it empty when it returns what it read there.
#define VACATE(name, result, OPTION, RESULT)                                                       \
    RESULT NAME(name, vacate_##result)(TABLE(name) * self, unsigned __int128 key,                  \
                                       RESULT (*take)(void *context, OPTION *), void *context) {   \
        struct place place = locate((struct page_table *)self, key, FLAGGED(OPTION));                   \
        if (!place.page)                                                                           \
            return (RESULT){};                                                                     \
        RESULT taken = take(context, (OPTION *)place.page->slots.at + place.at);                   \
        if (taken.some)                                                                            \
            page_table_emptied(self, place);                                                                  \
        return taken;                                                                              \
    }
#define VACATE_BOX(name, VALUE)                                                                    \
    VALUE *NAME(name, vacate_##name)(TABLE(name) * self, unsigned __int128 key,                    \
                                     VALUE *(*take)(void *context, VALUE **), void *context) {     \
        struct place place = locate((struct page_table *)self, key, BOXED);                             \
        if (!place.page)                                                                           \
            return nullptr;                                                                        \
        VALUE *taken = take(context, (VALUE **)place.page->slots.at + place.at);                   \
        if (taken)                                                                                 \
            page_table_emptied(self, place);                                                                  \
        return taken;                                                                              \
    }
// `PASS` is `&` when the test reads the value where it is.
#define REMOVE_IF(name, PARAMETER, OPTION, PASS)                                                   \
    OPTION NAME(name, remove_if)(TABLE(name) * self, unsigned __int128 key,                        \
                                 bool (*predicate)(void *context, PARAMETER), void *context) {     \
        struct place place = locate((struct page_table *)self, key, FLAGGED(OPTION));                   \
        OPTION *slot = place.page ? (OPTION *)place.page->slots.at + place.at : nullptr;           \
        if (!slot || !predicate(context, PASS slot->value))                                        \
            return (OPTION){};                                                                     \
        OPTION taken = TAKE(slot);                                                                 \
        page_table_emptied(self, place);                                                                      \
        return taken;                                                                              \
    }
#define REMOVE_IF_BOX(name, VALUE)                                                                 \
    VALUE *NAME(name, remove_if)(TABLE(name) * self, unsigned __int128 key,                        \
                                 bool (*predicate)(void *context, VALUE *), void *context) {       \
        struct place place = locate((struct page_table *)self, key, BOXED);                             \
        VALUE **slot = place.page ? (VALUE **)place.page->slots.at + place.at : nullptr;           \
        if (!slot || !predicate(context, *slot))                                                   \
            return nullptr;                                                                        \
        VALUE *taken = TAKE(slot);                                                                 \
        page_table_emptied(self, place);                                                                      \
        return taken;                                                                              \
    }
#define REMOVE_KEY(name, OPTION)                                                                   \
    OPTION NAME(name, remove)(TABLE(name) * self, unsigned __int128 key) {                         \
        struct place place = locate((struct page_table *)self, key, FLAGGED(OPTION));                   \
        if (!place.page)                                                                           \
            return (OPTION){};                                                                     \
        OPTION taken = TAKE((OPTION *)place.page->slots.at + place.at);                            \
        page_table_emptied(self, place);                                                                      \
        return taken;                                                                              \
    }
#define REMOVE_BOX(name, method, VALUE)                                                            \
    VALUE *NAME(name, method)(TABLE(name) * self, unsigned __int128 key) {                         \
        struct place place = locate((struct page_table *)self, key, BOXED);                             \
        if (!place.page)                                                                           \
            return nullptr;                                                                        \
        VALUE *taken = TAKE((VALUE **)place.page->slots.at + place.at);                            \
        page_table_emptied(self, place);                                                                      \
        return taken;                                                                              \
    }
#define POP_VALUE(name, OPTION)                                                                    \
    OPTION NAME(name, pop)(TABLE(name) * self) {                                                   \
        const OPTION *slot = page_table_pop(self, FLAGGED(OPTION));                                           \
        return slot ? *slot : (OPTION){};                                                          \
    }
#define POP_BOX(name, VALUE)                                                                       \
    VALUE *NAME(name, pop)(TABLE(name) * self) {                                                   \
        VALUE *const *slot = page_table_pop(self, BOXED);                                                     \
        return slot ? *slot : nullptr;                                                             \
    }
// The pairs of `table` in the order of its pages: `first` is made of `key`, `second` of `slot`.
#define ALL(name, PAIR, FIRST, SECOND)                                                             \
    PAIR##_list pairs = {};                                                                        \
    EACH (page, self->pages)                                                                       \
        for (uint32_t at = 0; at < (*page)->slots.count; at++) {                                   \
            typeof(&(*page)->slots.at[at]) slot = &(*page)->slots.at[at];                          \
            unsigned __int128 key = key_at((const struct table_page *)*page, at);                        \
            if (slot_full((const char *)slot, name))                                               \
                PUSH(&pairs, ((PAIR){FIRST, SECOND}));                                             \
        }                                                                                          \
    return pairs
#endif
