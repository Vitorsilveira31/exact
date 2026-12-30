// text/engine/src/whitespace.rs
#include "text.h"

LIST(raw_cell_list, struct raw_cell);

// whitespace.rs:6-11
bool whitespace_collapses(enum style_white_space mode) {
    return mode == STYLE_WHITE_SPACE_NORMAL || mode == STYLE_WHITE_SPACE_NOWRAP
           || mode == STYLE_WHITE_SPACE_PRE_LINE;
}

// whitespace.rs:12-14
bool whitespace_wraps(enum style_white_space mode) {
    return !(mode == STYLE_WHITE_SPACE_PRE || mode == STYLE_WHITE_SPACE_NOWRAP);
}

// whitespace.rs:15-21
enum style_white_space whitespace_wrapping_mode(const struct style_text_style *style) {
    if (style->text_wrap == TEXT_WRAP_NOWRAP)
        return STYLE_WHITE_SPACE_NOWRAP;
    return style->white_space;
}

// whitespace.rs:88-90 (closure `skipped`)
static bool whitespace_skipped(bool places, const struct items_item_kind *kind) {
    return (places && items_item_kind_place(kind)) || kind->kind == ITEMS_ITEM_KIND_EMPTY_INLINE
           || kind->kind == ITEMS_ITEM_KIND_BIDI_CONTROL;
}

// whitespace.rs:103-107 (closure `blank`)
static bool whitespace_blank(struct style_text_style_list styles, const struct raw_cell *c) {
    enum style_white_space mode = styles.at[c->style].white_space;
    return whitespace_collapses(mode)
           && (c->ch == ' ' || c->ch == '\t' || (c->ch == '\n' && mode != STYLE_WHITE_SPACE_PRE_LINE));
}

// whitespace.rs:153 (closure `wraps_at`)
static bool whitespace_wraps_at(struct style_text_style_list styles, size_t i) {
    return whitespace_wraps(whitespace_wrapping_mode(&styles.at[i]));
}

// whitespace.rs:217 (the first cell from `from` that is not skipped)
static const struct raw_cell *whitespace_next_visible(struct raw_cell_list raw, size_t from, bool places) {
    for (size_t k = from; k < raw.count; k++)
        if (!whitespace_skipped(places, raw.at[k].kind))
            return &raw.at[k];
    return nullptr;
}

// whitespace.rs:41-263
struct items_flow whitespace_collapsed(struct items_items *items, struct style_text_style_list styles,
                                       bool places, bool boxes, struct work_work *work) {
    // Plain text without collapsible runs or line endings needs no scratch cells.
    struct items_item_ref_list all = items_items_iter(items);
    if (all.count == 1) {
        const struct items_item *first = all.at[0];
        if (first->kind.kind == ITEMS_ITEM_KIND_TEXT && first->style == 0
            && first->source.start == first->bytes.start && first->source.end == first->bytes.end
            && first->bytes.start == 0) {
            struct slice s = slice_range(items_items_text(items), first->bytes.start, first->bytes.end);
            bool collapse = whitespace_collapses(styles.at[0].white_space);
            bool prev_space = false, has_control = false;
            size_t dropped = 0;
            for (uint32_t k = 0; k < s.length; k++) {
                char b = s.at[k];
                if (b == '\r' || b == '\n' || b == '\t') {
                    has_control = true;
                    break;
                }
                dropped += collapse && prev_space && b == ' ';
                prev_space = b == ' ';
            }
            if (!has_control)
                return dropped == 0 ? items_flow_from_plain_text_steps(s, work)
                                    : items_flow_from_collapsed_spaces_steps(s, s.length - dropped, work);
        }
    }
    struct slice text = items_items_text(items);
    struct raw_cell_list raw = {};
    struct work_parts_size_items_item_pair edges = work_parts_size_items_item_pair_default();
    // The preceding text cell crosses box edges and out-of-flow places.
    // If all the text of a leaf box collapses here, leave its empty paint
    // position at that boundary, as for an authored empty inline.
    struct size_option last_text = {};
    bool open_some = false, open_decorated = false;
    size_t open_at = 0;
    struct size_option open_before = {};
    struct node_key_option decorated_root = {};
    struct items_item_kind empty[2] = {{.kind = ITEMS_ITEM_KIND_EMPTY_INLINE, .empty_inline = {false}},
                                       {.kind = ITEMS_ITEM_KIND_EMPTY_INLINE, .empty_inline = {true}}};
    for (size_t n = 0; n < all.count; n++) {
        const struct items_item *item = all.at[n];
        if (item->bytes.start >= item->bytes.end) {
            if (item->kind.kind == ITEMS_ITEM_KIND_INLINE_BOX_START) {
                if (!item->kind.inline_box_start.paint_only && !decorated_root.some)
                    decorated_root = (struct node_key_option){true, item->kind.inline_box_start.node};
                open_some = true;
                open_at = raw.count;
                open_before = last_text;
                open_decorated = decorated_root.some;
            } else if (open_some) {
                open_some = false;
                size_t at = open_at;
                struct size_option before = open_before;
                bool decorated = open_decorated;
                bool before_ok = !before.some || whitespace_blank(styles, &raw.at[before.value])
                                 || raw.at[before.value].kind->kind == ITEMS_ITEM_KIND_FORCED_BREAK;
                bool rest_blank = true;
                for (size_t k = at; k < raw.count && rest_blank; k++)
                    rest_blank = whitespace_blank(styles, &raw.at[k]);
                if (boxes && at < raw.count && before_ok && rest_blank) {
                    raw.count = at + 1;
                    struct raw_cell *cell = &raw.at[at];
                    cell->ch = 0x2060;
                    cell->kind = &empty[decorated ? 1 : 0];
                    cell->source.end = item->source.end;
                    last_text = before;
                }
            }
            if (item->kind.kind == ITEMS_ITEM_KIND_INLINE_BOX_END && decorated_root.some
                && node_key_equal(item->kind.inline_box_end.node, decorated_root.value))
                decorated_root = (struct node_key_option){};
            work_parts_size_items_item_pair_push(&edges, (struct size_items_item_pair){raw.count, *item});
            continue;
        }
        struct slice piece = slice_range(text, item->bytes.start, item->bytes.end);
        for (uint32_t k = 0; k < piece.length;) {
            uint32_t offset = k;
            uint32_t ch = next_code_point(piece, &k);
            struct size_range source = item->source;
            if (item->kind.kind == ITEMS_ITEM_KIND_TEXT)
                source = (struct size_range){item->source.start + offset, item->source.start + k};
            if (!whitespace_skipped(places, &item->kind))
                last_text = (struct size_option){true, raw.count};
            struct raw_cell cell = {.source = source, .ch = ch, .style = item->style, .kind = &item->kind};
            PUSH(&raw, cell);
        }
    }
    struct items_flow flow = items_flow_with_capacity(text.length, raw.count);
    struct size_items_item_pair_list edge_list = work_parts_size_items_item_pair_into_values(edges);
    size_t edge_next = 0;
    struct size_option adjacent_space = {};
    struct u32_option last_prev = {};
    struct items_item_kind text_kind = {.kind = ITEMS_ITEM_KIND_TEXT};
    bool leading = true;
    size_t i = 0;
    for (;;) {
        // Edges inside a collapsed run follow the first space kept from it.
        while (edge_next < edge_list.count && edge_list.at[edge_next].first <= i) {
            struct items_item edge = edge_list.at[edge_next++].second;
            // Closing padding can wrap separately from a leading kept space.
            // Give the edge a paint position inside its own box.
            bool closing = false;
            if (edge.kind.kind == ITEMS_ITEM_KIND_INLINE_BOX_END) {
                struct layout_unit sum =
                    layout_unit_add_add(layout_unit_add_add(edge.kind.inline_box_end.padding_end,
                                                            edge.kind.inline_box_end.border_end),
                                        edge.kind.inline_box_end.margin_end);
                closing = !layout_unit_equal(sum, LAYOUT_UNIT_ZERO);
            }
            if (leading && closing && flow.cells.count
                && items_cell_ch(flow.cells.at[flow.cells.count - 1]) == ' '
                && styles.at[items_flow_style(&flow, flow.cells.count - 1)].white_space
                       == STYLE_WHITE_SPACE_BREAK_SPACES)
                items_flow_push_raw(&flow, 0x2060, edge.source, edge.style, edge.kind, leading);
            size_t end = shape_paragraph_as_str(&flow.text).length;
            edge.bytes = (struct size_range){end, end};
            PUSH(&flow.edges, edge);
        }
        if (i >= raw.count)
            break;
        struct raw_cell c = raw.at[i];
        enum style_white_space mode = styles.at[c.style].white_space;
        i++;
        if (c.ch == '\r') {
            if (i < raw.count && raw.at[i].ch == '\n') {
                c.source.end = raw.at[i].source.end;
                i++;
            }
            c.ch = '\n';
        }
        bool emit = true;
        if (whitespace_collapses(mode) && (c.ch == ' ' || c.ch == '\n' || c.ch == '\t')) {
            bool segment = c.ch == '\n';
            if (mode != STYLE_WHITE_SPACE_PRE_LINE || !segment) {
                while (i < raw.count) {
                    const struct raw_cell *v = &raw.at[i];
                    if (styles.at[v->style].white_space != mode
                        || styles.at[v->style].text_wrap != styles.at[c.style].text_wrap
                        || !(v->ch == ' ' || v->ch == '\t' || v->ch == '\n' || v->ch == '\r')
                        || (mode == STYLE_WHITE_SPACE_PRE_LINE && (v->ch == '\n' || v->ch == '\r')))
                        break;
                    segment |= v->ch == '\n' || v->ch == '\r';
                    c.source.end = v->source.end;
                    i++;
                }
                // Empty paint positions and directional controls have no
                // character in the segment-break transformation. The captured
                // wide-letter pairs, like Latin letters, retain one space.
                if (segment || mode == STYLE_WHITE_SPACE_PRE_LINE) {
                    const struct raw_cell *next = whitespace_next_visible(raw, i, places);
                    bool before_break = next && (next->ch == '\n' || next->ch == '\r')
                                        && styles.at[next->style].white_space == STYLE_WHITE_SPACE_PRE_LINE;
                    bool zwsp_before = last_prev.some && last_prev.value == 0x200b;
                    bool zwsp_after = next && next->ch == 0x200b;
                    emit = !((segment && (zwsp_before || zwsp_after))
                             || (mode == STYLE_WHITE_SPACE_PRE_LINE
                                 && ((last_prev.some && last_prev.value == '\n') || before_break)));
                }
                c.ch = ' ';
                c.kind = &text_kind;
                // A collapsible space after a collapsible space is removed
                // even across an empty inline's paint position, a bidi
                // control or an out-of-flow box's place, which are not
                // characters of the text (CSS Text 3 §4.1.1).
                if (adjacent_space.some) {
                    size_t at = adjacent_space.value;
                    // The first space supplies the advance. A later space that
                    // permits wrapping also supplies its line metrics.
                    emit &= items_cell_ch(flow.cells.at[at]) == ' '
                            && !whitespace_wraps_at(styles, items_flow_style(&flow, at))
                            && whitespace_wraps_at(styles, c.style);
                    if (emit) {
                        items_cell_allow_collapsed_wrap(&flow.cells.at[at]);
                        c.ch = 0x2060;
                        c.kind = &empty[0];
                    }
                }
            }
        }
        if (emit) {
            if (c.kind->kind == ITEMS_ITEM_KIND_EMPTY_INLINE && c.source.start < c.source.end) {
                adjacent_space = (struct size_option){true, flow.cells.count};
            } else if (!whitespace_skipped(places, c.kind)) {
                last_prev = (struct u32_option){true, c.ch};
                if (c.ch != ' ')
                    leading = c.kind->kind == ITEMS_ITEM_KIND_FORCED_BREAK;
                adjacent_space = c.ch == ' ' && whitespace_collapses(mode)
                                     ? (struct size_option){true, flow.cells.count}
                                     : (struct size_option){};
            }
            items_flow_push_raw(&flow, c.ch, c.source, c.style, *c.kind, leading);
        }
    }
    items_flow_finish_indices(&flow, work);
    return flow;
}

// whitespace.rs:270-276
enum trailing whitespace_phase_two(enum style_white_space mode) {
    switch (mode) {
    case STYLE_WHITE_SPACE_PRE_WRAP:
        return TRAILING_HANG;
    case STYLE_WHITE_SPACE_BREAK_SPACES:
    case STYLE_WHITE_SPACE_PRE:
        return TRAILING_KEEP;
    default:
        return TRAILING_REMOVE;
    }
}
