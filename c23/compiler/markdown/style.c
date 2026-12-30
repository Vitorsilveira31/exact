// markdown/src/style.rs
#include "markdown.h"

static void style_scan_content(struct slice source, const struct block_block *block,
                               struct inline_scratch *scratch, struct out *out, bool need_constructs,
                               bool need_construct_href);
bool style_in_atom(struct atoms_found_list found, struct size_range r);

// A block's inline scan, kept until the pass that styles the block.
struct style_scanned {
    size_t first;
    struct out second;
};
LIST(style_scanned_list, struct style_scanned);

// `Range::is_empty` and `Range::len`.
static bool style_is_empty(struct size_range r) {
    return !(r.start < r.end);
}

static size_t style_len(struct size_range r) {
    return r.start < r.end ? r.end - r.start : 0;
}

// A mark that only draws its syntax dimmed.
static struct inline_mark style_dim(struct size_range range) {
    return (struct inline_mark){.range = range, .flags = MARKER};
}

// The target of a mark's link, or the empty text.
static struct slice style_href(const struct inline_mark *m, struct slice source) {
    return m->href.some ? inline_href_as_str(&m->href.value, source) : (struct slice){};
}

// The target of the innermost open link: the shortest of them, the first on a tie.
static struct slice style_innermost_href(struct size_list links, struct inline_mark_list marks,
                                         struct slice source) {
    const struct inline_mark *best = nullptr;
    EACH (link, links) {
        const struct inline_mark *m = &marks.at[*link];
        if (!best || style_len(m->range) < style_len(best->range))
            best = m;
    }
    return best ? style_href(best, source) : (struct slice){};
}

static int style_event_order(const void *a, const void *b) {
    return size_i8_size_triple_compare(*(const struct size_i8_size_triple *)a,
                                       *(const struct size_i8_size_triple *)b);
}

static int style_range_order(const void *a, const void *b) {
    return size_range_compare(*(const struct size_range *)a, *(const struct size_range *)b);
}

// Orders by the start of the range, and so keeps the order of equal starts.
static int style_hidden_by_start(const void *a, const void *b) {
    size_t x = ((const struct size_range_size_range_pair *)a)->first.start;
    size_t y = ((const struct size_range_size_range_pair *)b)->first.start;
    return (x > y) - (x < y);
}

static int style_replaced_by_start(const void *a, const void *b) {
    size_t x = ((const struct size_range_replacement_pair *)a)->first.start;
    size_t y = ((const struct size_range_replacement_pair *)b)->first.start;
    return (x > y) - (x < y);
}

// The first block that does not end before `at`.
static size_t style_first_block_not_ending_before(struct block_block_list blocks, size_t at) {
    size_t low = 0, high = blocks.count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (blocks.at[mid].range.end < at)
            low = mid + 1;
        else
            high = mid;
    }
    return low;
}

// The first block that starts after `at`.
static size_t style_first_block_starting_after(struct block_block_list blocks, size_t at) {
    size_t low = 0, high = blocks.count;
    while (low < high) {
        size_t mid = low + (high - low) / 2;
        if (blocks.at[mid].range.start <= at)
            low = mid + 1;
        else
            high = mid;
    }
    return low;
}

static bool style_is_figure(struct block_kind kind) {
    return kind.kind == BLOCK_KIND_EMBED || kind.kind == BLOCK_KIND_IMAGE || kind.kind == BLOCK_KIND_VIDEO;
}

// Whether a content range has a footnote reference opener.
static bool style_opens_footnote(struct slice source, struct size_range_list content) {
    EACH (range, content) {
        if (slice_contains(slice_range(source, range->start, range->end), TEXT("[^")))
            return true;
    }
    return false;
}

// The index of a footnote label, which is added at the end when the label is new.
static size_t style_footnote_index(struct slice_size_range_list_size_range_option_triple_list *footnotes,
                                   struct slice_size_map *ordinals, struct slice label) {
    size_t *known = slice_size_map_get(*ordinals, label);
    if (known)
        return *known;
    size_t at = footnotes->count;
    PUSH(footnotes, {label, {}, {}});
    slice_size_map_put(ordinals, label, at);
    return at;
}

// The number drawn for a footnote label, or `?` for a label that has none.
static struct slice style_ordinal(struct slice_size_map ordinals, struct slice label) {
    size_t *at = slice_size_map_get(ordinals, label);
    return at ? format("{}", *at + 1) : TEXT("?");
}

// The bytes of a table cell, which borrows its text from `source`.
static struct size_range style_cell_range(struct slice source, struct slice cell) {
    size_t start = (size_t)(cell.at - source.at);
    return (struct size_range){start, start + cell.length};
}

// style.rs:151-160
bool style_touches(struct size_range_option reveal, struct size_range construct) {
    if (!reveal.some)
        return false;
    struct size_range r = reveal.value;
    return r.start <= construct.end
           && (style_is_empty(r) ? construct.start <= r.end : construct.start < r.end);
}

// style.rs:173-255
void style_flatten(struct slice source, struct inline_mark_list marks, struct size_range_list hidden,
                   struct flatten_scratch *scratch, struct size_range_u8_slice_triple_list *spans) {
    if (!marks.count)
        return;
    if (marks.count == 1 && !hidden.count) {
        const struct inline_mark *m = &marks.at[0];
        if (!style_is_empty(m->range)) {
            struct slice href = style_href(m, source);
            struct size_range_u8_slice_triple *last = LAST(*spans);
            if (last && last->first.end == m->range.start && last->second == m->flags
                && slice_equal(last->third, href))
                last->first.end = m->range.end;
            else
                PUSH(spans, ((struct size_range_u8_slice_triple){m->range, m->flags, href}));
        }
        return;
    }
    // (position, +1 opens / -1 closes, mark index; hidden marks use usize::MAX)
    scratch->events.count = 0;
    for (size_t n = 0; n < marks.count; n++) {
        const struct inline_mark *m = &marks.at[n];
        if (style_is_empty(m->range))
            continue;
        PUSH(&scratch->events, ((struct size_i8_size_triple){m->range.start, 1, n}));
        PUSH(&scratch->events, ((struct size_i8_size_triple){m->range.end, -1, n}));
    }
    for (size_t h = 0; h < hidden.count; h++) {
        PUSH(&scratch->events, ((struct size_i8_size_triple){hidden.at[h].start, 1, SIZE_MAX}));
        PUSH(&scratch->events, ((struct size_i8_size_triple){hidden.at[h].end, -1, SIZE_MAX}));
    }
    SORT(&scratch->events, style_event_order);
    scratch->links.count = 0;
    // How many open marks carry each flag bit, and the bits any of them carries.
    size_t counts[8] = {};
    uint8_t flags = 0;
    size_t covered = 0, at = 0;
    EACH (event, scratch->events) {
        if (event->first > at && flags != 0 && covered == 0) {
            struct slice href = style_innermost_href(scratch->links, marks, source);
            struct size_range_u8_slice_triple *last = LAST(*spans);
            if (last && last->first.end == at && last->second == flags && slice_equal(last->third, href))
                last->first.end = event->first;
            else
                PUSH(spans, ((struct size_range_u8_slice_triple){{at, event->first}, flags, href}));
        }
        at = event->first > at ? event->first : at;
        if (event->third == SIZE_MAX) {
            covered += (size_t)(intptr_t)event->second;
            continue;
        }
        const struct inline_mark *m = &marks.at[event->third];
        uint8_t bits = m->flags;
        while (bits) {
            unsigned bit = (unsigned)__builtin_ctz(bits);
            bits &= bits - 1;
            counts[bit] += (size_t)(intptr_t)event->second;
            flags = (uint8_t)((flags & ~(1u << bit)) | ((counts[bit] > 0) << bit));
        }
        if (m->href.some) {
            if (event->second > 0)
                PUSH(&scratch->links, event->third);
            else
                RETAIN(open, &scratch->links, *open != event->third);
        }
    }
}

// style.rs:257-292
static void style_scan_content(struct slice source, const struct block_block *block,
                               struct inline_scratch *scratch, struct out *out, bool need_constructs,
                               bool need_construct_href) {
    if (block->kind.kind == BLOCK_KIND_TABLE) {
        // Delimiters in one cell cannot pair with delimiters in another.
        struct slice_list_list rows = segment_table_rows(source, block);
        EACH (row, rows) {
            EACH (cell, *row) {
                struct size_range range = style_cell_range(source, *cell);
                inline_scan_with(source, LIST_OF(struct size_range_list, range), scratch, out,
                                 need_constructs, need_construct_href, true);
            }
        }
    } else {
        inline_scan_with(source, block->content, scratch, out, need_constructs, need_construct_href,
                         block->cell);
    }
}

// style.rs:320-335
struct style_analysis style_analyze_for_pieces(struct slice source, const struct atoms *atoms, bool cell) {
    bool has_atoms = !atoms_is_empty(atoms);
    struct block_block_list blocks = block_scan(source);
    EACH (block, blocks)
        block->cell = cell;
    return style_analyze(source, (struct size_range){0, source.length}, (struct size_range_option){}, atoms,
                         blocks, has_atoms, has_atoms);
}

// style.rs:337-576
struct style_analysis style_analyze(struct slice source, struct size_range scope,
                                    struct size_range_option reveal, const struct atoms *atoms,
                                    struct block_block_list blocks, bool need_constructs,
                                    bool need_construct_href) {
    struct style_analysis analysis = {};
    analysis.blocks = blocks;
    size_t first = style_first_block_not_ending_before(analysis.blocks, scope.start);
    size_t last = style_first_block_starting_after(analysis.blocks, scope.end);
    struct block_block_list scoped = SUBLIST(analysis.blocks, first, last);
    // Footnotes number by first reference in document order, whatever their
    // labels say, and never by what the selection reveals. A definition with
    // no reference numbers after every referenced one.
    struct slice_size_range_list_size_range_option_triple_list footnotes = {};
    struct slice_size_map ordinals = {};
    struct inline_scratch inline_scratch = {};
    struct flatten_scratch flatten_scratch = {};
    // Reuse inline scans from blocks that contain `[^` so they are never scanned twice.
    struct style_scanned_list scanned = {};
    for (uint32_t bi = 0; bi < scoped.count; bi++) {
        const struct block_block *block = &scoped.at[bi];
        if (block->kind.kind == BLOCK_KIND_FENCE || block->kind.kind == BLOCK_KIND_CODE
            || block->kind.kind == BLOCK_KIND_RULE)
            continue;
        // Content ranges join with newlines, so a reference's `[^` opener
        // must occur within one range. Skip parsing blocks that cannot have one.
        if (!style_opens_footnote(source, block->content))
            continue;
        struct out out = {};
        style_scan_content(source, block, &inline_scratch, &out, need_constructs, need_construct_href);
        EACH (f, out.footnotes) {
            size_t at = style_footnote_index(&footnotes, &ordinals, f->second);
            PUSH(&footnotes.at[at].second, f->first);
        }
        // A figure can use a single link span instead of its inline marks.
        if (!style_is_figure(block->kind))
            PUSH(&scanned, ((struct style_scanned){bi, out}));
    }
    for (uint32_t bi = 0; bi < scoped.count; bi++) {
        struct block_block *block = &scoped.at[bi];
        EACH (marker, block->markers) {
            if (marker->second.kind == MARKER_KIND_FOOTNOTE_LABEL) {
                size_t at = style_footnote_index(&footnotes, &ordinals, marker->second.footnote_label);
                if (!footnotes.at[at].third.some)
                    footnotes.at[at].third = (struct size_range_option){true, block->range};
            }
        }
    }
    struct out reusable_out = {};
    size_t next_scanned = 0;
    for (uint32_t bi = 0; bi < scoped.count; bi++) {
        struct block_block *block = &scoped.at[bi];
        struct style_scanned *cached = nullptr;
        if (next_scanned < scanned.count && scanned.at[next_scanned].first == bi)
            cached = &scanned.at[next_scanned++];
        out_clear(&reusable_out);
        bool is_cached = cached != nullptr;
        struct out *out = is_cached ? &cached->second : &reusable_out;
        bool revealed = style_touches(reveal, block->group);
        size_t first_hidden = analysis.hidden.count;
        EACH (marker, block->markers) {
            struct size_range range = marker->first;
            const struct marker_kind *kind = &marker->second;
            if (revealed) {
                PUSH(&out->marks, style_dim(range));
                continue;
            }
            switch (kind->kind) {
            case MARKER_KIND_HIDE:
                PUSH(&analysis.hidden, range);
                break;
            case MARKER_KIND_BULLET:
                PUSH(&analysis.replaced,
                     ((struct size_range_replacement_pair){range, {.kind = REPLACEMENT_BULLET}}));
                break;
            case MARKER_KIND_TASK_BOX:
                PUSH(&analysis.replaced,
                     ((struct size_range_replacement_pair){
                         range, {.kind = REPLACEMENT_TASK_BOX, .task_box = kind->task_box}}));
                break;
            case MARKER_KIND_ORDERED:
                PUSH(&out->marks, style_dim(range));
                break;
            case MARKER_KIND_RULE:
                PUSH(&analysis.replaced,
                     ((struct size_range_replacement_pair){range, {.kind = REPLACEMENT_RULE}}));
                break;
            case MARKER_KIND_FOOTNOTE_LABEL:
                PUSH(&analysis.replaced, ((struct size_range_replacement_pair){
                                             range,
                                             {.kind = REPLACEMENT_FOOTNOTE,
                                              .footnote = style_ordinal(ordinals, kind->footnote_label)}}));
                break;
            }
        }
        if (!is_cached) {
            switch (block->kind.kind) {
            case BLOCK_KIND_FENCE:
            case BLOCK_KIND_CODE:
            case BLOCK_KIND_RULE:
                break;
            // A figure is one link or image span over its caption, or over
            // the bare URL; the syntax around a caption hides as usual. A
            // table draws no figure, so its cell's URL is an ordinary link.
            case BLOCK_KIND_EMBED:
            case BLOCK_KIND_IMAGE:
            case BLOCK_KIND_VIDEO: {
                struct size_range range = block->content.at[0];
                struct slice text = slice_range(source, range.start, range.end);
                struct slice_slice_bool_triple_option figure = segment_figure(text);
                if (figure.some && !figure.value.first.length && !figure.value.third && !block->cell
                    && !slice_starts(slice_trim_start(text), TEXT("<"))) {
                    PUSH(&out->marks,
                         ((struct inline_mark){
                             .range = range,
                             .flags = MARKDOWN_LINK,
                             .href = {true, {.kind = INLINE_HREF_OWNED, .owned = figure.value.second}}}));
                } else {
                    style_scan_content(source, block, &inline_scratch, out, need_constructs,
                                       need_construct_href);
                }
                break;
            }
            default:
                style_scan_content(source, block, &inline_scratch, out, need_constructs, need_construct_href);
                break;
            }
        }
        if (!atoms_is_empty(atoms)) {
            // Nested markup emits markers out of order. A link atom searches them in source order.
            SORT(&out->hidden, style_hidden_by_start);
            struct atoms_found_list found = atoms_recognize(source, block->content, out, atoms);
            if (found.count) {
                // A lone image or link that is an atom is a pill in a line of
                // text, not a figure.
                if (style_is_figure(block->kind))
                    block->kind = (struct block_kind){.kind = BLOCK_KIND_BODY};
                RETAIN(h, &out->hidden, !style_in_atom(found, h->first));
                RETAIN(r, &out->references, !style_in_atom(found, r->first));
                RETAIN(f, &out->footnotes, !style_in_atom(found, f->first));
                RETAIN(m, &out->marks, (m->flags & MARKER) == 0 || !style_in_atom(found, m->range));
                EXTEND(&analysis.atoms, found);
            }
        }
        EACH (hidden, out->hidden) {
            if (style_is_empty(hidden->first))
                continue;
            if (revealed)
                PUSH(&out->marks, style_dim(hidden->first));
            else
                PUSH(&analysis.hidden, hidden->first);
        }
        out->hidden.count = 0;
        EXTEND(&analysis.references, out->references);
        out->references.count = 0;
        EACH (f, out->footnotes) {
            if (revealed)
                PUSH(&out->marks, style_dim(f->first));
            else
                PUSH(&analysis.replaced,
                     ((struct size_range_replacement_pair){
                         f->first,
                         {.kind = REPLACEMENT_FOOTNOTE, .footnote = style_ordinal(ordinals, f->second)}}));
        }
        out->footnotes.count = 0;
        style_flatten(source, out->marks, SUBLIST(analysis.hidden, first_hidden, analysis.hidden.count),
                      &flatten_scratch, &analysis.spans);
        if (need_constructs) {
            EXTEND(&analysis.constructs, out->constructs);
            out->constructs.count = 0;
        }
    }

    SORT(&analysis.hidden, style_range_order);
    if (analysis.hidden.count) {
        uint32_t write = 0;
        for (uint32_t read = 1; read < analysis.hidden.count; read++) {
            struct size_range next = analysis.hidden.at[read];
            if (next.start <= analysis.hidden.at[write].end) {
                if (next.end > analysis.hidden.at[write].end)
                    analysis.hidden.at[write].end = next.end;
            } else {
                analysis.hidden.at[++write] = next;
            }
        }
        analysis.hidden.count = write + 1;
    }
    SORT(&analysis.replaced, style_replaced_by_start);
    analysis.footnotes = footnotes;
    return analysis;
}

// style.rs:586-589
// Disjoint atoms end in source order. Only the first to reach r.end can contain r.
bool style_in_atom(struct atoms_found_list found, struct size_range r) {
    uint32_t low = 0, high = found.count;
    while (low < high) {
        uint32_t mid = low + (high - low) / 2;
        if (found.at[mid].range.end < r.end)
            low = mid + 1;
        else
            high = mid;
    }
    return low < found.count && found.at[low].range.start <= r.start;
}
