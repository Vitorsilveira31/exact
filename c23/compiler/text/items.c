// text/engine/src/items.rs
#include "text.h"

enum : uint32_t { TAG_TEXT = 0 };
enum : uint32_t { TAG_FORCED_BREAK = 1 };
enum : uint32_t { TAG_TAB = 2 };
enum : uint32_t { TAG_EMPTY_PLAIN = 4 };
enum : uint32_t { TAG_EMPTY_DECORATED = 5 };
enum : uint32_t { TAG_BIDI_CONTROL = 6 };
enum : uint32_t { TAG_ATOMIC_INLINE = 7 };
enum : uint32_t { TAG_ATOMIC_PLACE = 8 };
enum : uint32_t { TAG_CLOSING_EDGE = 9 };
enum : uint32_t { TAG_LEADING_PLACE = 10 };
enum : uint32_t { ITEMS_TAG_SHIFT = 24 };
enum : uint32_t { CHAR_MASK = 2097151 };

// items.rs:345-350
struct items_cell items_cell_new(size_t byte, uint32_t ch, uint32_t tag) {
    if (byte > UINT32_MAX)
        UNREACHABLE("paragraph exceeds u32 byte range");
    return (struct items_cell){(uint32_t)byte, ch | (tag << ITEMS_TAG_SHIFT)};
}

// items.rs:352-354
uint32_t items_cell_tag(struct items_cell self) {
    return (self.ch_and_tag >> ITEMS_TAG_SHIFT) & 0xF;
}

// items.rs:356-358
size_t items_cell_byte(struct items_cell self) {
    return self.byte;
}

// items.rs:360-362
uint32_t items_cell_ch(struct items_cell self) {
    uint32_t ch = self.ch_and_tag & CHAR_MASK;
    if (ch > 0x10FFFF || (ch >= 0xD800 && ch <= 0xDFFF))
        UNREACHABLE("valid cell scalar");
    return ch;
}

// items.rs:384-386
bool items_cell_is_text(struct items_cell self) {
    return items_cell_tag(self) == TAG_TEXT;
}

// items.rs:388-390
bool items_cell_is_forced_break(struct items_cell self) {
    return items_cell_tag(self) == TAG_FORCED_BREAK;
}

// items.rs:392-394
bool items_cell_is_tab(struct items_cell self) {
    return items_cell_tag(self) == TAG_TAB;
}

// items.rs:400-405
bool items_cell_is_empty_inline(struct items_cell self) {
    uint32_t tag = items_cell_tag(self);
    return tag == TAG_EMPTY_PLAIN || tag == TAG_EMPTY_DECORATED || tag == TAG_CLOSING_EDGE;
}

// items.rs:411-413
bool items_cell_is_undecorated_empty(struct items_cell self) {
    return items_cell_tag(self) == TAG_EMPTY_PLAIN;
}

// items.rs:415-417
bool items_cell_is_bidi_control(struct items_cell self) {
    return items_cell_tag(self) == TAG_BIDI_CONTROL;
}

// items.rs:419-424
bool items_cell_is_atomic(struct items_cell self) {
    uint32_t tag = items_cell_tag(self);
    return tag == TAG_ATOMIC_INLINE || tag == TAG_ATOMIC_PLACE || tag == TAG_LEADING_PLACE;
}

// items.rs:679-685
size_t items_flow_source_start(const struct items_flow *self, size_t i) {
    if (!self->sources.count)
        return items_cell_byte(self->cells.at[i]);
    return self->sources.at[i].first;
}

// items.rs:688-695
size_t items_flow_source_end(const struct items_flow *self, size_t i) {
    if (!self->sources.count) {
        struct items_cell c = self->cells.at[i];
        return items_cell_byte(c) + character_length(items_cell_ch(c));
    }
    return self->sources.at[i].second;
}

// items.rs:698-700
struct size_range items_flow_source(const struct items_flow *self, size_t i) {
    return (struct size_range){items_flow_source_start(self, i), items_flow_source_end(self, i)};
}

// items.rs:703-709
size_t items_flow_style(const struct items_flow *self, size_t i) {
    if (!self->cell_styles.count)
        return 0;
    return self->cell_styles.at[i];
}
