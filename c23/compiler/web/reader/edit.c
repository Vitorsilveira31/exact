// web/src/live_reader.rs. A command and its argument share the input arena
// with the source. Only the split points are in bytes. All ranges use UTF-16.
#include "input.h"

static int by_width(const void *a, const void *b) {
    const struct range_range_pair *left = a, *right = b;
    uint32_t x = left->second.end - left->first.start, y = right->second.end - right->first.start;
    return (x > y) - (x < y);
}

static struct slice projection(struct slice source) {
    struct styled markup = style(source, (struct range_option){});
    struct range_range_pair_list pairs = markup.delimiters;
    EACH (link, markup.links)
        PUSH(&pairs, ((struct range_range_pair){link->open, link->close}));
    SORT(&pairs, by_width);
    struct builder out = {};
    put_format(&out, "[{},[", wire_styled(&markup));
    EACH (p, pairs) {
        if (p != pairs.at)
            put_byte(&out, ',');
        put_format(&out, "[{},{},{},{}]", p->first.start, p->first.end, p->second.start, p->second.end);
    }
    put(&out, TEXT("],["));
    EACH (line, markup.paragraphs) {
        if (line != markup.paragraphs.at)
            put_byte(&out, ',');
        wire_push_u32(&out, line->content);
    }
    put(&out, TEXT("]]"));
    return built(&out);
}

__attribute__((export_name("edit"))) const char *reader_edit(char *text, uint32_t start, uint32_t end,
                                                             uint32_t split, uint32_t argument) {
    struct input *input = header(text);
    if (split > argument || argument > input->size)
        return nullptr;
    struct slice source = {text, split}, name = {text + split, argument - split};
    struct slice arg = {text + argument, input->size - argument};
    struct range range = {start, end};
    struct range_list selections = {&range, 1, 1};
    if (!name.length)
        return response(input, wire_selection_ranges(source, selections));
    if (slice_is(name, "projection"))
        return response(input, projection(source));
    if (slice_is(name, "blocks"))
        return response(input, wire_blocks(source));
    struct slice_range_list_pair made;
    struct slice error;
    if (!wire_edited(source, selections, name, arg, &made, &error))
        return response(input, error);
    struct range after = made.second.at[0];
    return response(input, format("{}\"selection\":[{},{}]}}", made.first, after.start, after.end));
}

__attribute__((export_name("runs"))) const char *reader_runs(char *text) {
    struct input *input = header(text);
    struct slice source = {text, input->size};
    struct atoms atoms = {};
    struct style_analysis analysis = style_analyze_for_pieces(source, &atoms, false);
    struct markdown_pieces_piece_list rows = pieces_flatten(source, &atoms, &analysis, true);
    struct reader_wire wire = {.mapped = true, .links = true, .field = true, .press = -1};
    EACH (piece, rows)
        web_reader_run(&wire, piece);
    return response(input, built(&wire.out));
}

const char *tables(char *text) {
    struct input *input = header(text);
    struct slice source = {text, input->size};
    struct block_block_list blocks = block_scan(source);
    struct offsets units = offsets_new(source);
    struct u32_list ranges = {};
    bool prose = false, table = false;
    EACH (block, blocks) {
        if (block->kind.kind != BLOCK_KIND_TABLE) {
            if (!prose) {
                PUSH(&ranges, 0);
                PUSH(&ranges, offsets_to16(&units, block->range.start));
                PUSH(&ranges, 0);
                prose = true;
            }
            ranges.at[ranges.count - 1] = offsets_to16(&units, block->range.end);
            continue;
        }
        prose = false;
        table = true;
        struct slice_list_list rows = segment_table_rows(source, block);
        PUSH(&ranges, rows.count);
        EACH (row, rows) {
            PUSH(&ranges, row->count);
            EACH (cell, *row) {
                uint32_t at = cell->at - source.at;
                PUSH(&ranges, offsets_to16(&units, at));
                PUSH(&ranges, offsets_to16(&units, at + cell->length));
            }
        }
    }
    if (!table)
        return nullptr;
    return response(input, (struct slice){(const char *)ranges.at, ranges.count * sizeof(uint32_t)});
}

const char *move_block(char *text, uint32_t start, uint32_t end, uint32_t target) {
    struct input *input = header(text);
    struct block_move direction = {.kind = target ? BLOCK_MOVE_DOWN : BLOCK_MOVE_UP};
    if (target >= 2)
        direction = (struct block_move){BLOCK_MOVE_TO_GAP, .to_gap = target - 2};
    struct edit_edit_option made =
        block_move_edit(direction, (struct slice){text, input->size}, (struct range){start, end});
    if (!made.some || made.value.replacements.count != 1)
        return nullptr;
    struct range_slice_pair replacement = made.value.replacements.at[0];
    uint32_t positions[] = {replacement.first.start, replacement.first.end, made.value.selection.start,
                            made.value.selection.end};
    struct builder out = {};
    put(&out, (struct slice){(const char *)positions, sizeof positions});
    put(&out, replacement.second);
    return response(input, built(&out));
}
