// text/engine/src/items.rs
#include "text.h"

enum : uint32_t { TAG_TEXT = 0 };
enum : uint32_t { TAG_FORCED_BREAK = 1 };
enum : uint32_t { TAG_TAB = 2 };
enum : uint32_t { TAG_SOFT_HYPHEN = 3 };
enum : uint32_t { TAG_EMPTY_PLAIN = 4 };
enum : uint32_t { TAG_EMPTY_DECORATED = 5 };
enum : uint32_t { TAG_BIDI_CONTROL = 6 };
enum : uint32_t { TAG_ATOMIC_INLINE = 7 };
enum : uint32_t { TAG_ATOMIC_PLACE = 8 };
enum : uint32_t { TAG_CLOSING_EDGE = 9 };
enum : uint32_t { TAG_LEADING_PLACE = 10 };

static struct items_item_kind items_flow_cell_kind(const struct items_flow *self, size_t i);
static const struct items_item *items_flow_last_edge(const struct items_flow *self, size_t start, size_t end);

// The number of edges that start before `byte`, or at it when `inclusive`. The edges are sorted by start.
static uint32_t items_flow_edges_before(const struct items_item_list *edges, size_t byte, bool inclusive) {
    uint32_t low = 0, high = edges->count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        size_t start = edges->at[middle].bytes.start;
        if (inclusive ? start <= byte : start < byte)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

// items.rs:524-551
struct items_flow items_flow_from_collapsed_spaces_steps(struct slice s, size_t collapsed_bytes,
                                                         struct work_work *work) {
    struct items_flow flow = items_flow_with_capacity(collapsed_bytes, collapsed_bytes);
    if (s.length > UINT32_MAX)
        UNREACHABLE("source exceeds u32 byte range");
    for (uint32_t i = 0; i < s.length;) {
        uint32_t at = i;
        uint32_t ch = next_code_point(s, &i);
        uint32_t next = i;
        if (ch == ' ' && at > 0 && s.at[at - 1] == ' ') {
            flow.sources.at[flow.sources.count - 1].second = next;
        } else {
            PUSH(&flow.cells, items_cell_new(shape_paragraph_as_str(&flow.text).length, ch, TAG_TEXT));
            shape_paragraph_push(&flow.text, ch);
            PUSH(&flow.sources, ((struct u32_u32_pair){at, next}));
        }
    }
    items_flow_finish_indices(&flow, work);
    return flow;
}

// items.rs:553-555
bool items_flow_is_ascii(const struct items_flow *self) {
    return shape_paragraph_as_str(&self->text).length == self->cells.count;
}

// items.rs:557-641
void items_flow_push_raw(struct items_flow *self, uint32_t ch, struct size_range source, size_t style,
                         struct items_item_kind kind, bool leading) {
    size_t byte = shape_paragraph_as_str(&self->text).length;
    size_t ch_len = character_length(ch);
    uint32_t tag = 0;
    switch (kind.kind) {
    case ITEMS_ITEM_KIND_TEXT:
        tag = TAG_TEXT;
        break;
    case ITEMS_ITEM_KIND_FORCED_BREAK:
        tag = TAG_FORCED_BREAK;
        break;
    case ITEMS_ITEM_KIND_TAB:
        tag = TAG_TAB;
        break;
    case ITEMS_ITEM_KIND_SOFT_HYPHEN:
        tag = TAG_SOFT_HYPHEN;
        break;
    case ITEMS_ITEM_KIND_EMPTY_INLINE:
        tag = kind.empty_inline.decorated ? TAG_EMPTY_DECORATED : TAG_EMPTY_PLAIN;
        break;
    case ITEMS_ITEM_KIND_BIDI_CONTROL:
        tag = TAG_BIDI_CONTROL;
        break;
    case ITEMS_ITEM_KIND_ATOMIC_INLINE: {
        if (self->cells.count > UINT32_MAX)
            UNREACHABLE("paragraph exceeds cluster index range");
        uint32_t cell_idx = self->cells.count;
        struct atomic_cell atomic = {
            .node = kind.atomic_inline.node,
            .width = kind.atomic_inline.width,
            .height = kind.atomic_inline.height,
            .baseline = kind.atomic_inline.baseline,
            .vertical_align = kind.atomic_inline.vertical_align,
            .out_of_flow = kind.atomic_inline.out_of_flow,
        };
        PUSH(&self->atomics, ((struct u32_atomic_cell_pair){cell_idx, atomic}));
        if (!kind.atomic_inline.out_of_flow)
            tag = TAG_ATOMIC_INLINE;
        else if (leading)
            tag = TAG_LEADING_PLACE;
        else
            tag = TAG_ATOMIC_PLACE;
        break;
    }
    case ITEMS_ITEM_KIND_INLINE_BOX_END:
        if (ch != 0x2060)
            UNREACHABLE("inline box edges live in Flow::edges");
        tag = TAG_CLOSING_EDGE;
        break;
    case ITEMS_ITEM_KIND_INLINE_BOX_START:
        UNREACHABLE("inline box edges live in Flow::edges");
    }
    struct items_cell cell = items_cell_new(byte, ch, tag);
    bool identity_source = source.start == byte && source.end == byte + ch_len;
    if (self->sources.count || !identity_source) {
        if (!self->sources.count) {
            EACH (prev, self->cells) {
                uint32_t b = items_cell_byte(*prev);
                PUSH(&self->sources, ((struct u32_u32_pair){b, b + character_length(items_cell_ch(*prev))}));
            }
        }
        if (source.start > UINT32_MAX || source.end > UINT32_MAX)
            UNREACHABLE("source exceeds u32 byte range");
        PUSH(&self->sources, ((struct u32_u32_pair){(uint32_t)source.start, (uint32_t)source.end}));
    }
    if (self->cell_styles.count || style != 0) {
        if (!self->cell_styles.count)
            for (uint32_t i = 0; i < self->cells.count; i++)
                PUSH(&self->cell_styles, 0);
        if (style > UINT32_MAX)
            UNREACHABLE("style index exceeds u32 range");
        PUSH(&self->cell_styles, (uint32_t)style);
    }
    self->has_paint_positions |= items_cell_is_outside_line_breaking(cell);
    self->has_place |= items_cell_is_place(cell);
    shape_paragraph_push(&self->text, ch);
    if (tag == TAG_TAB || tag == TAG_SOFT_HYPHEN) {
        if (self->cells.count > UINT32_MAX)
            UNREACHABLE("paragraph exceeds cluster index range");
        PUSH(&self->space_or_hyphen_shapes, self->cells.count);
    }
    PUSH(&self->cells, cell);
}

// items.rs:643-653
void items_flow_push_copied_cell(struct items_flow *self, const struct items_flow *source, size_t i) {
    struct items_cell cell = source->cells.at[i];
    items_flow_push_raw(self, items_cell_ch(cell), items_flow_source(source, i), items_flow_style(source, i),
                        items_flow_cell_kind(source, i), items_cell_is_leading_place(cell));
    self->cells.at[self->cells.count - 1].ch_and_tag = cell.ch_and_tag;
}

// items.rs:658-676
void items_flow_finish_indices(struct items_flow *self, struct work_work *work) {
    (void)work;
    if (!items_flow_is_ascii(self) && self->cells.count > 1024) {
        struct u32_list indices = {};
        for (uint32_t i = 0; i < self->cells.count; i++) {
            PUSH(&indices, i);
            uint32_t ch_len = character_length(items_cell_ch(self->cells.at[i]));
            for (uint32_t k = 1; k < ch_len; k++)
                PUSH(&indices, i + 1);
        }
        self->indices = indices;
    }
}

// items.rs:712-714
bool items_flow_has_atomics(const struct items_flow *self) {
    return self->atomics.count != 0;
}

// items.rs:728-751
// Reconstructs the full `ItemKind` for cell index `i`.
static struct items_item_kind items_flow_cell_kind(const struct items_flow *self, size_t i) {
    struct items_cell cell = self->cells.at[i];
    switch (items_cell_tag(cell)) {
    case TAG_TEXT:
        return (struct items_item_kind){.kind = ITEMS_ITEM_KIND_TEXT};
    case TAG_FORCED_BREAK:
        return (struct items_item_kind){.kind = ITEMS_ITEM_KIND_FORCED_BREAK};
    case TAG_TAB:
        return (struct items_item_kind){.kind = ITEMS_ITEM_KIND_TAB};
    case TAG_SOFT_HYPHEN:
        return (struct items_item_kind){.kind = ITEMS_ITEM_KIND_SOFT_HYPHEN};
    case TAG_EMPTY_PLAIN:
        return (struct items_item_kind){.kind = ITEMS_ITEM_KIND_EMPTY_INLINE, .empty_inline = {false}};
    case TAG_EMPTY_DECORATED:
    case TAG_CLOSING_EDGE:
        return (struct items_item_kind){.kind = ITEMS_ITEM_KIND_EMPTY_INLINE, .empty_inline = {true}};
    case TAG_BIDI_CONTROL:
        return (struct items_item_kind){.kind = ITEMS_ITEM_KIND_BIDI_CONTROL,
                                        .bidi_control = items_cell_ch(cell)};
    case TAG_ATOMIC_INLINE:
    case TAG_ATOMIC_PLACE:
    case TAG_LEADING_PLACE: {
        struct atomic_cell *a = items_flow_atomic(self, i);
        if (!a)
            UNREACHABLE("atomic cell payload");
        return (struct items_item_kind){
            .kind = ITEMS_ITEM_KIND_ATOMIC_INLINE,
            .atomic_inline = {a->node, a->width, a->height, a->baseline, a->vertical_align, a->out_of_flow}};
    }
    default:
        UNREACHABLE("invalid cell tag");
    }
}

// items.rs:753-758
struct items_item_ref_list items_flow_edges_at(const struct items_flow *self, size_t byte) {
    struct items_item_ref_list out = {};
    for (uint32_t i = items_flow_edges_before(&self->edges, byte, false);
         i < self->edges.count && self->edges.at[i].bytes.start == byte; i++)
        PUSH(&out, &self->edges.at[i]);
    return out;
}

// items.rs:760-765
struct bool_list items_flow_opening_decorations_at(const struct items_flow *self, size_t byte) {
    struct bool_list out = {};
    struct items_item_ref_list edges = items_flow_edges_at(self, byte);
    EACH (edge, edges) {
        if ((*edge)->kind.kind == ITEMS_ITEM_KIND_INLINE_BOX_START)
            PUSH(&out, !(*edge)->kind.inline_box_start.paint_only);
    }
    return out;
}

// items.rs:766-770
static const struct items_item *items_flow_last_edge(const struct items_flow *self, size_t start,
                                                     size_t end) {
    uint32_t past = items_flow_edges_before(&self->edges, end, true);
    if (!past)
        return nullptr;
    const struct items_item *edge = &self->edges.at[past - 1];
    return edge->bytes.start >= start ? edge : nullptr;
}

// items.rs:771-776
bool items_flow_opens_inline_at(const struct items_flow *self, size_t byte) {
    const struct items_item *edge = items_flow_last_edge(self, byte, byte);
    return edge && edge->kind.kind == ITEMS_ITEM_KIND_INLINE_BOX_START;
}

// items.rs:779-781
bool items_flow_resumes_outer_text(const struct items_flow *self, size_t start, size_t end) {
    return items_flow_closing_style(self, start, end).some;
}

// items.rs:782-785
struct size_option items_flow_closing_style(const struct items_flow *self, size_t start, size_t end) {
    const struct items_item *edge = items_flow_last_edge(self, start, end);
    if (!edge || edge->kind.kind != ITEMS_ITEM_KIND_INLINE_BOX_END)
        return (struct size_option){};
    return (struct size_option){true, edge->style};
}

// items.rs:788-796
bool items_flow_same_text_item(const struct items_flow *self, size_t left, size_t right) {
    if (items_flow_style(self, left) != items_flow_style(self, right))
        return false;
    if (items_flow_last_edge(self, items_flow_byte(self, left) + 1, items_flow_byte(self, right)))
        return false;
    // An atomic or a place between them ends the item.
    uint32_t low = 0, high = self->atomics.count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (self->atomics.at[middle].first < left)
            low = middle + 1;
        else
            high = middle;
    }
    return low >= self->atomics.count || self->atomics.at[low].first > right;
}

// items.rs:799-809
size_t items_flow_index(const struct items_flow *self, size_t byte) {
    if (items_flow_is_ascii(self))
        return byte < self->cells.count ? byte : self->cells.count;
    if (self->indices.count)
        return byte < self->indices.count ? self->indices.at[byte] : self->cells.count;
    uint32_t low = 0, high = self->cells.count;
    while (low < high) {
        uint32_t middle = low + (high - low) / 2;
        if (items_cell_byte(self->cells.at[middle]) < byte)
            low = middle + 1;
        else
            high = middle;
    }
    return low;
}

// items.rs:811-813
size_t items_flow_byte(const struct items_flow *self, size_t i) {
    return i < self->cells.count ? items_cell_byte(self->cells.at[i])
                                 : shape_paragraph_as_str(&self->text).length;
}
