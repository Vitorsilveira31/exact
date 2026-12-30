// markdown/src/pieces.rs
#include "markdown.h"

#define LIST_INDENT 40.0f

static struct markdown_pieces_piece pieces_atom_piece(struct slice source, const struct offsets *offsets,
                                                      const struct atoms *atoms, const struct atoms_found *a,
                                                      struct size_range_u8_slice_triple_list spans,
                                                      float scale, uint16_t weight, float indent);

// The range of each element, for the `pieces_block_ranges_*` and `pieces_advance_ranges_*` functions.
static struct size_range identity_range(struct size_range r) {
    return r;
}
static struct size_range span_range(const struct size_range_u8_slice_triple *s) {
    return s->first;
}
static struct size_range replacement_range(const struct size_range_replacement_pair *r) {
    return r->first;
}
static struct size_range atom_range(const struct atoms_found *a) {
    return a->range;
}
static struct size_range reference_range(struct size_range_scalar_pair r) {
    return r.first;
}

// A bullet, an ordered item or a task: the kinds whose lines are indented as items.
static bool block_is_list(struct block_kind kind) {
    return kind.kind == BLOCK_KIND_BULLET || kind.kind == BLOCK_KIND_ORDERED || kind.kind == BLOCK_KIND_TASK;
}

// Whether the source from `from` to `to` holds a blank line. A range the source does not hold has none.
static bool has_blank_line(struct slice source, size_t from, size_t to) {
    if (from > to || to > source.length)
        return false;
    uint32_t newlines = 0;
    for (size_t i = from; i < to; i++)
        newlines += source.at[i] == '\n';
    return newlines > 1;
}

// pieces.rs:398-655
struct markdown_pieces_piece_list pieces_flatten(struct slice source, const struct atoms *atoms,
                                                 const struct style_analysis *analysis, bool mapped) {
    struct offsets offsets = offsets_new(source);
    struct markdown_pieces_piece_list out = {};
    struct size_list cuts = {};
    struct block_kind previous = {};
    struct block_block_list blocks = analysis->blocks;
    struct size_range_u8_slice_triple_list remaining_spans = analysis->spans;
    struct size_range_list remaining_hidden = analysis->hidden;
    struct size_range_replacement_pair_list remaining_replaced = analysis->replaced;
    struct atoms_found_list remaining_atoms = analysis->atoms;
    struct size_range_scalar_pair_list remaining_references = analysis->references;
    for (uint32_t n = 0; n < blocks.count; n++) {
        const struct block_block *block = &blocks.at[n];
        struct block_kind kind = block->kind;
        size_t depth = block->depth, quote = block->quote;
        // Spacing: none inside a run of list items or code lines, a short line otherwise. A blank line
        // between items ends the list or makes it loose, and either way the browser puts the items'
        // margins between. It may hold spaces, quote markers or a carriage return.
        bool adjacent = n > 0 && !has_blank_line(source, blocks.at[n - 1].range.end, block->range.start);
        bool code_lines = (previous.kind == BLOCK_KIND_FENCE || previous.kind == BLOCK_KIND_CODE)
                          && (kind.kind == BLOCK_KIND_CODE || kind.kind == BLOCK_KIND_FENCE);
        bool table_rows = previous.kind == BLOCK_KIND_TABLE && kind.kind == BLOCK_KIND_TABLE;
        bool tight = (block_is_list(previous) && block_is_list(kind) && adjacent) || code_lines || table_rows;
        if (n > 0 && !tight)
            pieces_push_newline(&out, 0.0f, PIECES_GAP);
        previous = kind;
        if (kind.kind == BLOCK_KIND_FENCE)
            continue;
        bool list = block_is_list(kind);
        // A list item's lines all start at its indent; quote bars and the marker hang before it.
        // Elsewhere the quote bars lead the line.
        float indent = list ? LIST_INDENT * (float)(depth + 1) : 0.0f;
        struct builder bars = {};
        for (size_t i = 0; i < quote; i++)
            put(&bars, TEXT("▎ "));
        struct slice bar_text = built(&bars);
        struct slice_option static_marker = {};
        switch (kind.kind) {
        case BLOCK_KIND_BULLET:
            static_marker = (struct slice_option){true, pieces_bullet(depth).first};
            break;
        case BLOCK_KIND_TASK:
            static_marker = (struct slice_option){true, kind.task ? TEXT("☑ ") : TEXT("☐ ")};
            break;
        case BLOCK_KIND_RULE:
            static_marker = (struct slice_option){true, TEXT("──────────")};
            break;
        default:
            break;
        }
        struct slice_option ordered_slice = {};
        if (kind.kind == BLOCK_KIND_ORDERED) {
            EACH (marker, block->markers) {
                if (marker->second.kind == MARKER_KIND_ORDERED) {
                    ordered_slice = (struct slice_option){
                        true, slice_range(source, marker->first.start, marker->first.end)};
                    break;
                }
            }
        }
        if (bar_text.length > 0 || static_marker.some || ordered_slice.some) {
            struct builder prefix_text = {};
            put(&prefix_text, bar_text);
            if (static_marker.some) {
                put(&prefix_text, static_marker.value);
            } else if (ordered_slice.some) {
                put(&prefix_text, ordered_slice.value);
                put_byte(&prefix_text, ' ');
            }
            struct markdown_pieces_piece prefix =
                markdown_pieces_piece_glyph_owned(built(&prefix_text), PIECES_ROLE_MARKER);
            prefix.indent = indent;
            prefix.hang = list;
            if (kind.kind == BLOCK_KIND_BULLET)
                prefix.scale = pieces_bullet(depth).second;
            pieces_push_piece(&out, prefix);
        }
        float scale = 1.0f;
        uint16_t weight = 0;
        if (kind.kind == BLOCK_KIND_HEADING) {
            scale = pieces_heading_scale(kind.heading);
            weight = 700;
        }
        bool mono = kind.kind == BLOCK_KIND_CODE || kind.kind == BLOCK_KIND_TABLE;
        enum pieces_role role = mono ? PIECES_ROLE_CODE : quote > 0 ? PIECES_ROLE_QUOTE : PIECES_ROLE_INK;
        if (kind.kind == BLOCK_KIND_RULE) {
            pieces_push_newline(&out, 0.0f, 1.0f);
            continue;
        }
        // The block's text, cut at every span, hidden range and replacement; the markers are hidden or
        // replaced, so the block's whole range serves.
        struct size_range range = block->range;
        if (list)
            range.start = block->content.count ? block->content.at[0].start : range.end;
        struct size_range_u8_slice_triple_list spans =
            pieces_block_ranges_size_range_u8_slice_triple(&remaining_spans, range, span_range);
        struct size_range_list hidden =
            pieces_block_ranges_size_range(&remaining_hidden, range, identity_range);
        struct size_range_replacement_pair_list replaced =
            pieces_block_ranges_size_range_replacement_pair(&remaining_replaced, range, replacement_range);
        struct atoms_found_list found = pieces_block_ranges_atoms_found(&remaining_atoms, range, atom_range);
        struct size_range_scalar_pair_list references =
            pieces_block_ranges_size_range_scalar_pair(&remaining_references, range, reference_range);
        if (spans.count == 0 && hidden.count == 0 && replaced.count == 0 && found.count == 0
            && references.count == 0) {
            if (range.start < range.end)
                pieces_push_text_run(&out, slice_range(source, range.start, range.end), bar_text, list, mono,
                                     scale, weight, role, indent, nullptr, offsets_range16(&offsets, range),
                                     false);
            pieces_push_newline(&out, indent, 1.0f);
            continue;
        }
        cuts.count = 0;
        PUSH(&cuts, range.start);
        PUSH(&cuts, range.end);
        EACH (a, found) {
            PUSH(&cuts, a->range.start);
            PUSH(&cuts, a->range.end);
        }
        EACH (s, spans) {
            PUSH(&cuts, s->first.start);
            PUSH(&cuts, s->first.end);
        }
        EACH (r, hidden) {
            PUSH(&cuts, r->start);
            PUSH(&cuts, r->end);
        }
        EACH (r, replaced) {
            PUSH(&cuts, r->first.start);
            PUSH(&cuts, r->first.end);
        }
        EACH (r, references) {
            PUSH(&cuts, r->first.start);
            PUSH(&cuts, r->first.end);
        }
        RETAIN(c, &cuts, *c >= range.start && *c <= range.end);
        SORT(&cuts, size_order);
        DEDUP(&cuts, size_order);
        bool apart = false;
        for (size_t k = 0; k + 1 < cuts.count; k++) {
            size_t start = cuts.at[k], end = cuts.at[k + 1];
            // All range endpoints are cuts. The first unexpired range is therefore the first covering
            // range, even if ranges overlap.
            pieces_advance_ranges_size_range(&hidden, start, identity_range);
            pieces_advance_ranges_size_range_replacement_pair(&replaced, start, replacement_range);
            pieces_advance_ranges_size_range_u8_slice_triple(&spans, start, span_range);
            pieces_advance_ranges_atoms_found(&found, start, atom_range);
            pieces_advance_ranges_size_range_scalar_pair(&references, start, reference_range);
            const struct atoms_found *atom = FIRST(found);
            if (atom && atom->range.start <= start && end <= atom->range.end) {
                if (start == atom->range.start)
                    pieces_push_piece(
                        &out, pieces_atom_piece(source, &offsets, atoms, atom, spans, scale, weight, indent));
                continue;
            }
            const struct size_range *hide = FIRST(hidden);
            if (hide && hide->start <= start && end <= hide->end)
                continue;
            const struct size_range_replacement_pair *replacement = FIRST(replaced);
            if (replacement && replacement->first.start <= start && end <= replacement->first.end) {
                if (start == replacement->first.start) {
                    // A definition's label keeps its trailing space.
                    bool spaced = slice_ends(slice_range(source, start, end), TEXT(" "));
                    if (replacement->second.kind == REPLACEMENT_FOOTNOTE) {
                        struct builder mark_text = {};
                        put_byte(&mark_text, '[');
                        put(&mark_text, replacement->second.footnote);
                        put_byte(&mark_text, ']');
                        if (spaced)
                            put_byte(&mark_text, ' ');
                        struct markdown_pieces_piece mark =
                            markdown_pieces_piece_glyph_owned(built(&mark_text), PIECES_ROLE_MARKER);
                        mark.scale = 0.75f;
                        mark.indent = indent;
                        pieces_push_piece(&out, mark);
                    }
                }
                continue;
            }
            const struct size_range_u8_slice_triple *span = FIRST(spans);
            if (span && !(span->first.start <= start && end <= span->first.end))
                span = nullptr;
            const struct size_range_scalar_pair *read_ref = FIRST(references);
            if (read_ref && read_ref->first.start != start)
                read_ref = nullptr;
            struct slice text = slice_range(source, start, end);
            struct builder utf8 = {};
            if (read_ref) {
                put_code_point(&utf8, read_ref->second);
                text = built(&utf8);
            }
            pieces_push_text_run(&out, text, bar_text, list, mono, scale, weight, role, indent, span,
                                 offsets_range16(&offsets, (struct size_range){start, end}),
                                 mapped && (apart || read_ref != nullptr));
            apart = read_ref != nullptr;
        }
        pieces_push_newline(&out, indent, 1.0f);
    }
    struct markdown_pieces_piece *last = LAST(out);
    if (last && slice_ends(last->text, TEXT("\n"))) {
        last->text = slice_to(last->text, last->text.length - 1);
        if (last->text.length == 0)
            POP(&out);
    }
    return out;
}

// pieces.rs:658-667
struct slice pieces_one_line(struct slice label) {
    return slice_join(slice_split_whitespace(label), TEXT(" "));
}

// pieces.rs:672-710
// An atom's piece: its label in the formats around it (`**[x](…)**` draws a bold label, LLP
// 1045.000 D4), the link colour, its source range.
static struct markdown_pieces_piece pieces_atom_piece(struct slice source, const struct offsets *offsets,
                                                      const struct atoms *atoms, const struct atoms_found *a,
                                                      struct size_range_u8_slice_triple_list spans,
                                                      float scale, uint16_t weight, float indent) {
    struct slice text = slice_range(source, a->range.start, a->range.end);
    const struct atom_face *face = atoms_face(atoms, text);
    struct slice label = a->default_;
    if (face && face->label.length > 0)
        label = face->label;
    // The formats of the whole atom: those every span inside it shares.
    bool any = false;
    uint8_t flags = 0;
    EACH (s, spans) {
        if (s->first.start < a->range.end && a->range.start < s->first.end) {
            flags = any ? (uint8_t)(flags & s->second) : s->second;
            any = true;
        }
    }
    return (struct markdown_pieces_piece){
        .text = pieces_one_line(label),
        .scale = scale,
        .weight = (flags & BOLD) != 0 ? 700 : weight,
        .italic = (flags & ITALIC) != 0,
        .strike = (flags & STRIKE) != 0,
        .role = PIECES_ROLE_LINK,
        .source = {true, offsets_range16(offsets, a->range)},
        .indent = indent,
        .atom = BOX(atoms_piece(atoms, a->kind, text, a->href)),
    };
}
