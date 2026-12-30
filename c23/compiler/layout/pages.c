// layout/api/src/pages.rs
#include "layout.h"

enum : uint32_t { PAGES_ABSENT = 4294967295u };
enum : size_t { INLINE_MARKS = 8 };
enum : uint8_t { INLINE_SPILLED = 255 };
enum : size_t { MARKS_PER_CHUNK = 256 };
enum : size_t { DENSE_MARK_PAGES = 256 };

static struct u128_size_u64_triple_option pages_split_primary(unsigned __int128 slot);
static void node_marks_write_mark(struct node_marks *self, size_t index, struct pages_mark mark);
static size_t node_marks_push_mark(struct node_marks *self, struct pages_mark mark);
static void node_marks_spill_inline(struct node_marks *self);
static bool node_marks_insert_spilled(struct node_marks *self, struct node_key key);
static bool node_marks_insert_sparse(struct node_marks *self, struct node_key key);
static void node_marks_clear_spilled(struct node_marks *self);
static void node_marks_reclaim_spilled(struct node_marks *self, const struct fragment_arena *arena);

// pages.rs:18-20
unsigned __int128 u32_slot(uint32_t self) {
    return self;
}

// pages.rs:25-27
unsigned __int128 fragment_id_slot(struct fragment_id self) {
    return self.value;
}

// pages.rs:32-34
unsigned __int128 node_key_slot(struct node_key self) {
    return ((unsigned __int128)self.generation << 32) | self.index;
}

// pages.rs:40-42
unsigned __int128 node_key_u32_pair_slot(struct node_key_u32_pair self) {
    return ((unsigned __int128)self.second << 64) | node_key_slot(self.first);
}

// pages.rs:52-58
[[maybe_unused]]
static struct u128_size_u64_triple_option pages_split_primary(unsigned __int128 slot) {
    if ((slot >> 96) != 0)
        return (struct u128_size_u64_triple_option){};
    return (struct u128_size_u64_triple_option){
        true,
        {(unsigned __int128)((uint32_t)slot >> 8), (size_t)(slot & 255), (uint64_t)(slot >> 32)},
    };
}

// pages.rs:164-166
struct size_size_pair_option page_index_place(const struct page_index *self, unsigned __int128 slot) {
    struct size_option number = page_index_get(self, slot >> 8);
    if (!number.some)
        return (struct size_size_pair_option){};
    return (struct size_size_pair_option){true, {number.value, (size_t)(slot & 255)}};
}

// pages.rs:552-554
struct pages_mark node_marks_mark(const struct node_marks *self, size_t index) {
    return self->chunks.at[index / MARKS_PER_CHUNK].at[index % MARKS_PER_CHUNK];
}

// pages.rs:556-558
static void node_marks_write_mark(struct node_marks *self, size_t index, struct pages_mark mark) {
    self->chunks.at[index / MARKS_PER_CHUNK].at[index % MARKS_PER_CHUNK] = mark;
}

// pages.rs:560-569
static size_t node_marks_push_mark(struct node_marks *self, struct pages_mark mark) {
    size_t index = self->entries;
    if (self->chunks.count == index / MARKS_PER_CHUNK)
        PUSH(&self->chunks, (struct pages_mark_list){});
    struct pages_mark_list *chunk = LAST(self->chunks);
    PUSH(chunk, mark);
    self->entries++;
    return index;
}

// pages.rs:571-579
struct size_u64_u64_triple node_marks_leaf(const struct node_marks *self, uint64_t word) {
    size_t index = 0;
    for (;;) {
        struct pages_mark mark = node_marks_mark(self, index);
        if (mark.kind == PAGES_MARK_LEAF)
            return (struct size_u64_u64_triple){index, mark.leaf.word, mark.leaf.bits};
        index = mark.branch.children.at[(word & mark.branch.bit) != 0];
    }
}

// pages.rs:583-591
static void node_marks_spill_inline(struct node_marks *self) {
    size_t len = self->inline_len;
    self->inline_len = INLINE_SPILLED;
    self->count = 0;
    for (size_t i = 0; i < len; i++)
        node_marks_insert_spilled(self, self->inline_.at[i]);
}

// pages.rs:594-611
bool node_marks_insert(struct node_marks *self, struct node_key key) {
    if (self->inline_len != INLINE_SPILLED) {
        size_t len = self->inline_len;
        for (size_t i = 0; i < len; i++)
            if (node_key_equal(self->inline_.at[i], key))
                return false;
        if (len < INLINE_MARKS) {
            self->inline_.at[len] = key;
            self->inline_len = (uint8_t)(len + 1);
            self->count++;
            return true;
        }
        node_marks_spill_inline(self);
    }
    return node_marks_insert_spilled(self, key);
}

// pages.rs:614-643
static bool node_marks_insert_spilled(struct node_marks *self, struct node_key key) {
    size_t p = key.index >> 8;
    if (p < DENSE_MARK_PAGES) {
        while (self->dense.count <= p)
            PUSH(&self->dense, nullptr);
        if (!self->dense.at[p])
            self->dense.at[p] = NEW(struct mark_page);
        struct mark_page *page = self->dense.at[p];
        size_t at = key.index & 255;
        size_t w = at >> 6;
        uint64_t b = (uint64_t)1 << (at & 63);
        if ((page->bits.at[w] & b) == 0) {
            bool empty = !(page->bits.at[0] | page->bits.at[1] | page->bits.at[2] | page->bits.at[3]);
            if (empty)
                PUSH(&self->touched, (uint8_t)p);
            page->bits.at[w] |= b;
            page->gens.at[at] = key.generation;
            self->count++;
            return true;
        }
        if (page->gens.at[at] == key.generation)
            return false;
    }
    return node_marks_insert_sparse(self, key);
}

// pages.rs:646-671
static bool node_marks_insert_sparse(struct node_marks *self, struct node_key key) {
    uint64_t slot = (uint64_t)node_key_slot(key);
    uint64_t word = slot / 64, bit = (uint64_t)1 << (slot % 64);
    struct pages_mark mark = {.kind = PAGES_MARK_LEAF, .leaf = {word, bit}};
    if (self->entries == 0) {
        node_marks_push_mark(self, mark);
    } else {
        struct size_u64_u64_triple found = node_marks_leaf(self, word);
        if (found.second == word) {
            if ((found.third & bit) != 0)
                return false;
            node_marks_write_mark(
                self, found.first,
                (struct pages_mark){.kind = PAGES_MARK_LEAF, .leaf = {word, found.third | bit}});
        } else {
            node_marks_split(self, word, found.second, mark);
        }
    }
    self->count++;
    return true;
}

// pages.rs:674-698
void node_marks_split(struct node_marks *self, uint64_t word, uint64_t found, struct pages_mark mark) {
    // The highest differing bit splits above each less significant branch.
    uint64_t split = (uint64_t)1 << (63 - __builtin_clzll(found ^ word));
    size_t index = 0;
    for (;;) {
        struct pages_mark cur = node_marks_mark(self, index);
        if (cur.kind != PAGES_MARK_BRANCH || cur.branch.bit <= split)
            break;
        index = cur.branch.children.at[(word & cur.branch.bit) != 0];
    }
    size_t old = node_marks_push_mark(self, node_marks_mark(self, index));
    size_t added = node_marks_push_mark(self, mark);
    struct size_x2 children =
        (word & split) == 0 ? (struct size_x2){{added, old}} : (struct size_x2){{old, added}};
    node_marks_write_mark(self, index,
                          (struct pages_mark){.kind = PAGES_MARK_BRANCH, .branch = {split, children}});
}

// pages.rs:701-718
bool node_marks_contains(const struct node_marks *self, struct node_key key) {
    if (self->inline_len != INLINE_SPILLED) {
        for (size_t i = 0; i < self->inline_len; i++)
            if (node_key_equal(self->inline_.at[i], key))
                return true;
        return false;
    }
    size_t p = key.index >> 8;
    if (p < self->dense.count && self->dense.at[p]) {
        const struct mark_page *page = self->dense.at[p];
        size_t at = key.index & 255;
        if ((page->bits.at[at >> 6] & ((uint64_t)1 << (at & 63))) != 0 && page->gens.at[at] == key.generation)
            return true;
    }
    if (self->entries == 0)
        return false;
    uint64_t slot = (uint64_t)node_key_slot(key);
    struct size_u64_u64_triple found = node_marks_leaf(self, slot / 64);
    return found.second == slot / 64 && (found.third & ((uint64_t)1 << (slot % 64))) != 0;
}

// pages.rs:723-725
bool node_marks_is_empty(const struct node_marks *self) {
    return self->count == 0;
}

// pages.rs:740-757
static void node_marks_clear_spilled(struct node_marks *self) {
    self->entries = 0;
    EACH (p, self->touched) {
        if (*p < self->dense.count && self->dense.at[*p])
            self->dense.at[*p]->bits = (struct u64_x4){};
    }
    self->touched.count = 0;
    if (self->dense.count > 8)
        self->dense.count = 8;
    if (self->chunks.count) {
        self->chunks.at[0].count = 0;
        self->chunks.count = 1;
    }
}

// pages.rs:760-768
void node_marks_reclaim(struct node_marks *self, const struct fragment_arena *arena) {
    bool spilled = self->inline_len == INLINE_SPILLED;
    self->inline_len = 0;
    self->count = 0;
    if (!spilled)
        return;
    node_marks_reclaim_spilled(self, arena);
}

// pages.rs:772-781
static void node_marks_reclaim_spilled(struct node_marks *self, const struct fragment_arena *arena) {
    if (self->dense.count > 8) {
        self->touched.count = 0;
        fragment_arena_retire_values_mark_page_box(arena, TAKE(&self->dense));
    }
    if (self->chunks.count > 8)
        fragment_arena_retire_list_pages_mark_list(arena, TAKE(&self->chunks));
    node_marks_clear_spilled(self);
}

// pages.rs:871-878
struct size_option page_index_get(const struct page_index *self, unsigned __int128 number) {
    struct size_option i = page_index_dense_position(self, number);
    if (!i.some) {
        if (!self->sparse)
            return (struct size_option){};
        return sparse_index_get(self->sparse, number);
    }
    const struct dense_chunk *chunk = &self->dense.at[i.value / PAGES_PER_CHUNK];
    size_t k = i.value % PAGES_PER_CHUNK;
    if (k >= chunk->slots.count)
        return (struct size_option){};
    uint32_t slot = chunk->slots.at[k];
    if (slot == PAGES_ABSENT)
        return (struct size_option){};
    return (struct size_option){true, slot};
}

// pages.rs:882-886
struct size_option page_index_dense_position(const struct page_index *self, unsigned __int128 number) {
    unsigned __int128 first = (unsigned __int128)self->dense_base * PAGES_PER_CHUNK;
    bool held = first <= number && number < (unsigned __int128)self->dense_len;
    if (!held)
        return (struct size_option){};
    return (struct size_option){true, (size_t)(number - first)};
}

// pages.rs:889-935
void page_index_insert(struct page_index *self, unsigned __int128 number, size_t slot) {
    if (slot > UINT32_MAX)
        UNREACHABLE("page index fits in u32");
    uint32_t value = (uint32_t)slot;
    struct size_option at = page_index_dense_position(self, number);
    if (at.some) {
        struct dense_chunk *chunk = &self->dense.at[at.value / PAGES_PER_CHUNK];
        size_t k = at.value % PAGES_PER_CHUNK;
        if (!chunk->slots.count)
            for (size_t n = 0; n < PAGES_PER_CHUNK; n++)
                PUSH(&chunk->slots, PAGES_ABSENT);
        chunk->live += chunk->slots.at[k] == PAGES_ABSENT;
        chunk->slots.at[k] = value;
        return;
    }
    unsigned __int128 end = (unsigned __int128)self->dense_len;
    if (number == end || (number > end && number <= end + 16 && self->dense.count < DENSE_CHUNKS)) {
        while ((unsigned __int128)self->dense_len <= number) {
            size_t i = self->dense_len - self->dense_base * PAGES_PER_CHUNK;
            if (self->dense.count == i / PAGES_PER_CHUNK) {
                if (self->dense.count == DENSE_CHUNKS)
                    page_index_demote_first(self);
                PUSH(&self->dense, (struct dense_chunk){});
            }
            unsigned __int128 n = (unsigned __int128)self->dense_len;
            uint32_t entry = n == number ? value : page_index_take_sparse(self, n);
            struct dense_chunk *chunk = LAST(self->dense);
            PUSH(&chunk->slots, entry);
            chunk->live += entry != PAGES_ABSENT;
            self->dense_len++;
        }
        return;
    }
    if (!self->sparse)
        self->sparse = BOX(sparse_index_default());
    sparse_index_insert(self->sparse, number, value);
}

// pages.rs:938-948
void page_index_update(struct page_index *self, unsigned __int128 number, size_t slot) {
    if (slot > UINT32_MAX)
        UNREACHABLE("page index fits in u32");
    uint32_t value = (uint32_t)slot;
    struct size_option at = page_index_dense_position(self, number);
    if (at.some) {
        self->dense.at[at.value / PAGES_PER_CHUNK].slots.at[at.value % PAGES_PER_CHUNK] = value;
        return;
    }
    if (!self->sparse)
        UNREACHABLE("page in sparse index");
    sparse_index_update(self->sparse, number, value);
}
