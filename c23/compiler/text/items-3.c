// text/engine/src/items.rs
#include "text.h"

enum : uint32_t { TAG_TEXT = 0 };
enum : uint32_t { TAG_FORCED_BREAK = 1 };
enum : uint32_t { TAG_TAB = 2 };
enum : uint32_t { TAG_SOFT_HYPHEN = 3 };
enum : uint32_t { TAG_BIDI_CONTROL = 6 };
enum : uint32_t { TAG_ATOMIC_PLACE = 8 };
enum : uint32_t { TAG_CLOSING_EDGE = 9 };
enum : uint32_t { TAG_LEADING_PLACE = 10 };
enum : uint32_t { COLLAPSED_WRAP = 2097152 };
enum : uint32_t { BEFORE_SPACE = 4194304 };
enum : uint32_t { BEFORE_BREAK = 8388608 };

// items.rs:104-112
bool items_item_kind_place(const struct items_item_kind *self) {
    return self->kind == ITEMS_ITEM_KIND_ATOMIC_INLINE && self->atomic_inline.out_of_flow;
}

// items.rs:143-147
struct items_items items_items_with_releases(struct fragment_arena releases) {
    struct items_items items = items_items_default();
    items_items_attach_releases(&items, releases);
    return items;
}

// items.rs:148-150
void items_items_attach_releases(struct items_items *self, struct fragment_arena releases) {
    self->releases = (struct fragment_arena_option){true, releases};
}

// items.rs:151-155
struct items_items items_items_plain(struct slice text) {
    struct items_items items = items_items_default();
    items_items_push_text(&items, text, 0, 0);
    return items;
}

// items.rs:156-158
struct slice items_items_text(struct items_items *self) {
    return self->text;
}

// items.rs:163-165
struct items_item_ref_list items_items_iter(struct items_items *self) {
    return work_parts_items_item_iter(&self->items);
}

// The kind of a character that `push_text` takes out of the text, or false for a character that
// stays text.
static bool items_text_kind(uint32_t ch, struct items_item_kind *kind) {
    switch (ch) {
    case '\r':
    case '\n':
    case 0xb:
    case 0xc:
    case 0x85:
    case 0x2028:
    case 0x2029:
        *kind = (struct items_item_kind){.kind = ITEMS_ITEM_KIND_FORCED_BREAK};
        return true;
    case '\t':
        *kind = (struct items_item_kind){.kind = ITEMS_ITEM_KIND_TAB};
        return true;
    case 0xad:
        *kind = (struct items_item_kind){.kind = ITEMS_ITEM_KIND_SOFT_HYPHEN};
        return true;
    }
    if ((ch >= 0x202a && ch <= 0x202e) || (ch >= 0x2066 && ch <= 0x2069) || ch == 0x200e || ch == 0x200f
        || ch == 0x61c) {
        *kind = (struct items_item_kind){.kind = ITEMS_ITEM_KIND_BIDI_CONTROL, .bidi_control = ch};
        return true;
    }
    return false;
}

// items.rs:185-215
void items_items_push_text(struct items_items *self, struct slice s, size_t source, size_t style) {
    uint32_t run = 0;
    for (uint32_t i = 0; i < s.length;) {
        uint32_t at = i;
        uint32_t ch = next_code_point(s, &i);
        struct items_item_kind kind = {};
        if (!items_text_kind(ch, &kind))
            continue;
        if (at > run)
            items_items_append(self, (struct items_item_kind){.kind = ITEMS_ITEM_KIND_TEXT},
                               slice_range(s, run, at), (struct size_range){source + run, source + at},
                               style);
        run = at + character_length(ch);
        items_items_append(self, kind, slice_range(s, at, run),
                           (struct size_range){source + at, source + run}, style);
    }
    if (run < s.length)
        items_items_append(self, (struct items_item_kind){.kind = ITEMS_ITEM_KIND_TEXT},
                           slice_range(s, run, s.length),
                           (struct size_range){source + run, source + s.length}, style);
}

// items.rs:216-260
void items_items_push(struct items_items *self, struct items_item_kind kind, struct size_range source,
                      size_t style) {
    if (kind.kind == ITEMS_ITEM_KIND_INLINE_BOX_START) {
        bool outer = self->open.count && self->open.at[self->open.count - 1].second;
        PUSH(&self->open, {kind.inline_box_start.node, outer || !kind.inline_box_start.paint_only});
    } else if (kind.kind == ITEMS_ITEM_KIND_INLINE_BOX_END) {
        struct node_key node = kind.inline_box_end.node;
        struct bool_option decorated = {};
        for (uint32_t i = self->open.count; i-- > 0;) {
            if (!node_key_equal(self->open.at[i].first, node))
                continue;
            decorated = (struct bool_option){true, self->open.at[i].second};
            REMOVE(&self->open, i, self->open.count - i);
            break;
        }
        const struct items_item *last = work_parts_items_item_last(&self->items);
        bool empty = last && last->kind.kind == ITEMS_ITEM_KIND_INLINE_BOX_START
                     && node_key_equal(last->kind.inline_box_start.node, node);
        if (empty && decorated.some)
            items_items_push(self,
                             (struct items_item_kind){.kind = ITEMS_ITEM_KIND_EMPTY_INLINE,
                                                      .empty_inline = {decorated.value}},
                             (struct size_range){source.start, source.start}, style);
    }
    struct slice s = {};
    switch (kind.kind) {
    case ITEMS_ITEM_KIND_ATOMIC_INLINE:
        s = TEXT("\xEF\xBF\xBC");
        break;
    // A paint position that is no character of the paragraph: a word joiner is removed by the bidi
    // algorithm (UAX #9 X9), is not white space and has no script; line breaking projects it out.
    case ITEMS_ITEM_KIND_EMPTY_INLINE:
        s = TEXT("\xE2\x81\xA0");
        break;
    case ITEMS_ITEM_KIND_FORCED_BREAK:
        s = TEXT("\xE2\x80\xA8");
        break;
    case ITEMS_ITEM_KIND_TAB:
        s = TEXT("\t");
        break;
    case ITEMS_ITEM_KIND_SOFT_HYPHEN:
        s = TEXT("\xC2\xAD");
        break;
    case ITEMS_ITEM_KIND_BIDI_CONTROL: {
        struct builder text = {};
        put_code_point(&text, kind.bidi_control);
        s = built(&text);
        break;
    }
    case ITEMS_ITEM_KIND_INLINE_BOX_START:
    case ITEMS_ITEM_KIND_INLINE_BOX_END:
        break;
    case ITEMS_ITEM_KIND_TEXT:
        UNREACHABLE("use push_text for text");
    }
    items_items_append(self, kind, s, source, style);
}

// items.rs:263-275
void items_items_push_bidi_edge(struct items_items *self, enum unicode_bidi mode,
                                enum types_direction direction, bool opening, size_t source, size_t style) {
    struct slice_slice_pair controls = bidi_controls(mode, direction);
    struct slice text = opening ? controls.first : controls.second;
    for (uint32_t i = 0; i < text.length;) {
        uint32_t ch = next_code_point(text, &i);
        items_items_push(self,
                         (struct items_item_kind){.kind = ITEMS_ITEM_KIND_BIDI_CONTROL, .bidi_control = ch},
                         (struct size_range){source, source}, style);
    }
}

// items.rs:276-290
void items_items_append(struct items_items *self, struct items_item_kind kind, struct slice s,
                        struct size_range source, size_t style) {
    (void)TAKE(&self->utf16);
    size_t start = self->text.length;
    struct builder text = {};
    put(&text, self->text);
    put(&text, s);
    self->text = built(&text);
    struct items_item item = {kind, {start, self->text.length}, source, style};
    if (self->contiguous.some)
        PUSH(&self->contiguous.value, item);
    work_parts_items_item_push(&self->items, item);
}

// items.rs:293-297
void items_items_drop(struct items_items *self) {
    if (self->releases.some)
        work_parts_items_item_retire(TAKE(&self->items), &self->releases.value);
}

// items.rs:363-365
void items_cell_allow_collapsed_wrap(struct items_cell *self) {
    self->ch_and_tag |= COLLAPSED_WRAP;
}

// items.rs:366-368
bool items_cell_collapsed_wrap(struct items_cell self) {
    return (self.ch_and_tag & COLLAPSED_WRAP) != 0;
}

// items.rs:370-372
void items_cell_space_letter(struct items_cell *self) {
    self->ch_and_tag |= LETTER_SPACING;
}

// items.rs:374-381
void items_cell_add_spacing(struct items_cell self, double *advance, const struct style_text_style *style) {
    if (self.ch_and_tag & LETTER_SPACING)
        *advance += layout_unit_to_f64(style->letter_spacing);
    uint32_t ch = items_cell_ch(self);
    if (ch == ' ' || ch == 0xa0)
        *advance += layout_unit_to_f64(style->word_spacing);
}

// items.rs:396-398
bool items_cell_is_soft_hyphen(struct items_cell self) {
    return items_cell_tag(self) == TAG_SOFT_HYPHEN;
}

// items.rs:407-409
bool items_cell_is_closing_edge(struct items_cell self) {
    return items_cell_tag(self) == TAG_CLOSING_EDGE;
}

// items.rs:426-428
bool items_cell_is_place(struct items_cell self) {
    uint32_t tag = items_cell_tag(self);
    return tag == TAG_ATOMIC_PLACE || tag == TAG_LEADING_PLACE;
}

// items.rs:430-437
void items_cell_mark_separator(struct items_cell *self, struct items_cell_option next) {
    uint32_t bits = 0;
    if (next.some && (items_cell_ch(next.value) == ' ' || items_cell_ch(next.value) == '\t'))
        bits = BEFORE_SPACE;
    else if (next.some && items_cell_is_forced_break(next.value))
        bits = BEFORE_BREAK;
    self->ch_and_tag |= bits;
}

// items.rs:439-441
bool items_cell_precedes_space(struct items_cell self) {
    return (self.ch_and_tag & BEFORE_SPACE) != 0;
}

// items.rs:443-445
bool items_cell_precedes_break(struct items_cell self) {
    return (self.ch_and_tag & BEFORE_BREAK) != 0;
}

// items.rs:447-449
bool items_cell_is_leading_place(struct items_cell self) {
    return items_cell_tag(self) == TAG_LEADING_PLACE;
}

// items.rs:452-454
bool items_cell_is_outside_line_breaking(struct items_cell self) {
    return items_cell_is_empty_inline(self) || items_cell_is_place(self);
}

// items.rs:457-463
bool items_cell_is_glyphless_interval(struct items_cell self) {
    uint32_t tag = items_cell_tag(self);
    if (tag == TAG_TAB || tag == TAG_FORCED_BREAK)
        return true;
    if (tag == TAG_BIDI_CONTROL) {
        uint32_t ch = items_cell_ch(self);
        return ch == 0x200e || ch == 0x200f || ch == 0x61c;
    }
    return false;
}

// items.rs:484-490
// Only the capacity is reserved in Rust, so the empty flow is the same.
struct items_flow items_flow_with_capacity(size_t bytes, size_t cells) {
    (void)bytes;
    (void)cells;
    return items_flow_default();
}

// The index of the character boundary at or before `index`, as `str::floor_char_boundary`.
static uint32_t items_floor_char_boundary(struct slice text, uint32_t index) {
    if (index >= text.length)
        return text.length;
    while (index > 0 && ((uint8_t)text.at[index] & 0xC0) == 0x80)
        index--;
    return index;
}

// items.rs:494-520
struct items_flow items_flow_from_plain_text_steps(struct slice s, struct work_work *work) {
    struct items_flow flow = items_flow_with_capacity(s.length, s.length);
    uint32_t start = 0;
    while (start < s.length) {
        uint32_t end = items_floor_char_boundary(s, start + 256);
        struct slice chunk = slice_range(s, start, end);
        shape_paragraph_push_str(&flow.text, chunk);
        for (uint32_t i = 0; i < chunk.length;) {
            uint32_t at = i;
            uint32_t ch = next_code_point(chunk, &i);
            PUSH(&flow.cells, items_cell_new(start + at, ch, TAG_TEXT));
        }
        start = end;
    }
    items_flow_finish_indices(&flow, work);
    return flow;
}
