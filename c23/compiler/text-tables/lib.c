// text/tables/src/lib.rs
#include "text-tables.h"

// lib.rs:48-60
size_t packed_get(const struct packed *self, size_t index) {
    size_t bit = index * self->bits;
    size_t byte = bit >> 3;
    size_t offset = bit & 7;
    uint32_t value = self->data.at[byte];
    if (offset + self->bits > 8)
        value |= (uint32_t)self->data.at[byte + 1] << 8;
    if (offset + self->bits > 16)
        value |= (uint32_t)self->data.at[byte + 2] << 16;
    return (value >> offset) & ((1u << self->bits) - 1);
}

// lib.rs:76-93
size_t trie_get(const struct trie *self, uint32_t ch) {
    size_t cp = ch;
    size_t block = cp >> self->leaf_shift;
    size_t page = packed_get(&self->top, block >> self->page_shift);
    size_t page_mask = ((size_t)1 << self->page_shift) - 1;
    size_t leaf = packed_get(&self->middle, (page << self->page_shift) | (block & page_mask));
    size_t position = cp & (((size_t)1 << self->leaf_shift) - 1);
    size_t index;
    if (!self->changes.count) {
        index = (leaf << self->leaf_shift) | position;
    } else {
        uint32_t runs = self->changes.at[leaf];
        uint32_t preceding = runs & ((1u << position) - 1);
        index = (runs >> 16) + __builtin_popcount(preceding);
    }
    return packed_get(&self->leaves, index);
}

// lib.rs:114-116
bool text_tables_is_extended_pictographic(uint32_t ch) {
    return trie_get(&PICTOGRAPHIC, ch) != 0;
}

// lib.rs:134-136
enum indic_conjunct_break text_tables_indic_conjunct_break(uint32_t ch) {
    return INCB_VALUES.at[(trie_get(&GEN_GRAPHEME_GRAPHEME, ch) >> 4) & 0b11];
}

// lib.rs:169-171
enum grapheme_break_class text_tables_grapheme_break_class(uint32_t ch) {
    return GRAPHEME_VALUES.at[trie_get(&GEN_GRAPHEME_GRAPHEME, ch) & 0b1111];
}
