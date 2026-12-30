// markdown/src/block_move.rs
#include "markdown.h"

// The first top-level block that holds `sel`.
static struct size_option block_move_holding(struct size_range_list blocks, struct size_range sel) {
    for (uint32_t i = 0; i < blocks.count; i++)
        if (blocks.at[i].start <= sel.start && sel.end <= blocks.at[i].end)
            return (struct size_option){true, i};
    return (struct size_option){};
}

// The blank text between two blocks, as the source writes it.
static struct slice block_move_gap(struct slice source, size_t at) {
    return slice_starts(slice_from(source, at), TEXT("\r\n")) ? TEXT("\r\n\r\n") : TEXT("\n\n");
}

// The next line of `text` from `*at`, with its line end.
static struct slice block_move_line(struct slice text, uint32_t *at) {
    uint32_t start = *at;
    while (*at < text.length && text.at[*at] != '\n')
        (*at)++;
    if (*at < text.length)
        (*at)++;
    return slice_range(text, start, *at);
}

// Whether byte `at` lies in none of the hidden ranges.
static bool block_move_shown(const struct size_range_list *hidden, size_t at) {
    for (uint32_t i = 0; i < hidden->count; i++)
        if (hidden->at[i].start <= at && at < hidden->at[i].end)
            return false;
    return true;
}

// block_move.rs:31-100
// Keep this body out of unused Wasm modules. Inlining on native
// would export the offset constructor even for ordinary edits.
#if EXACT_WASM
inline
#endif
    struct edit_edit_option block_move_edit(struct block_move self, struct slice source,
                                            struct range selection) {
    struct offsets offsets = offsets_new(source);
    struct size_range sel = offsets_range8(&offsets, selection);
    struct range back = offsets_range16(&offsets, sel);
    if (back.start != selection.start || back.end != selection.end)
        return (struct edit_edit_option){};
    struct size_range_list_bool_pair top = block_move_top_level(source);
    struct size_range_list blocks = top.first;
    bool unclosed = top.second;
    struct size_option found = block_move_holding(blocks, sel);
    if (!found.some)
        return (struct edit_edit_option){};
    size_t index = found.value;
    struct size_option up = index > 0 ? (struct size_option){true, index - 1} : (struct size_option){};
    // Swap the block and the entire intervening span. Its internal joins stay intact.
    size_t first, split, last;
    switch (self.kind) {
    case BLOCK_MOVE_UP:
        if (!up.some)
            return (struct edit_edit_option){};
        first = up.value;
        split = up.value;
        last = index;
        break;
    case BLOCK_MOVE_DOWN:
        first = index;
        split = index;
        last = index + 1;
        break;
    case BLOCK_MOVE_TO_GAP:
        if (self.to_gap < index) {
            if (!up.some)
                return (struct edit_edit_option){};
            first = self.to_gap;
            split = up.value;
            last = index;
        } else if (self.to_gap > index + 1) {
            first = index;
            split = index;
            last = self.to_gap - 1;
        } else {
            return (struct edit_edit_option){};
        }
        break;
    }
    if (last >= blocks.count)
        return (struct edit_edit_option){};
    size_t end = blocks.at[last].end;
    struct size_range left = {blocks.at[first].start, blocks.at[split].end};
    struct size_range right = {blocks.at[split + 1].start, end};
    // An open fence would swallow the block placed after it.
    if (unclosed && last + 1 == blocks.count)
        return (struct edit_edit_option){};
    struct size_range span = {left.start, right.end};
    struct builder text = {};
    if (first > 0) {
        size_t prev_end = blocks.at[first - 1].end;
        if (!slice_equal(slice_range(source, prev_end, left.start), block_move_gap(source, prev_end))) {
            span.start = prev_end;
            put(&text, block_move_gap(source, prev_end));
        }
    }
    size_t right_start = text.length;
    put(&text, slice_range(source, right.start, right.end));
    put(&text, block_move_gap(source, left.end));
    size_t left_start = text.length;
    put(&text, slice_range(source, left.start, left.end));
    if (last + 1 < blocks.count) {
        struct size_range next = blocks.at[last + 1];
        if (!slice_equal(slice_range(source, right.end, next.start), block_move_gap(source, right.end))) {
            span.end = next.start;
            put(&text, block_move_gap(source, right.end));
        }
    }
    if (slice_equal(built(&text), slice_range(source, span.start, span.end)))
        return (struct edit_edit_option){};
    size_t new_start = index == last ? right_start : left_start;
    struct range range = offsets_range16(&offsets, span);
    uint32_t base = range.start + utf16_length(slice_to(built(&text), new_start));
    uint32_t block_at = offsets_to16(&offsets, blocks.at[index].start);
    struct edit_edit edit = {};
    PUSH(&edit.replacements, ((struct range_slice_pair){range, built(&text)}));
    edit.selection = range_new(base + (selection.start - block_at), base + (selection.end - block_at));
    return (struct edit_edit_option){true, edit};
}

// block_move.rs:103-140
// What a screen reader says about the move: the block it passed, or why nothing moves.
struct slice block_move_announcement(struct block_move self, struct slice source, struct range selection) {
    struct offsets offsets = offsets_new(source);
    struct size_range sel = offsets_range8(&offsets, selection);
    struct size_range_list_bool_pair top = block_move_top_level(source);
    struct size_range_list blocks = top.first;
    bool unclosed = top.second;
    struct size_option found = block_move_holding(blocks, sel);
    if (!found.some)
        return TEXT("Select text in one block to move it");
    size_t index = found.value;
    struct size_option passed;
    bool down;
    switch (self.kind) {
    case BLOCK_MOVE_UP:
        passed = index > 0 ? (struct size_option){true, index - 1} : (struct size_option){};
        down = false;
        break;
    case BLOCK_MOVE_DOWN:
        passed = (struct size_option){true, index + 1};
        down = true;
        break;
    case BLOCK_MOVE_TO_GAP:
        if (self.to_gap > index) {
            // Passing the block before the gap: the gap is after it.
            passed = (struct size_option){self.to_gap > index + 1, self.to_gap - 1};
            down = true;
        } else {
            passed = (struct size_option){self.to_gap < index, self.to_gap};
            down = false;
        }
        break;
    }
    if (!passed.some || passed.value >= blocks.count) {
        if (self.kind == BLOCK_MOVE_UP)
            return TEXT("Block is already first");
        if (self.kind == BLOCK_MOVE_DOWN)
            return TEXT("Block is already last");
        return TEXT("Block stays in place");
    }
    struct size_range passed_block = blocks.at[passed.value];
    if (!block_move_edit(self, source, selection).some) {
        // Two equal blocks trade places without a change.
        return unclosed ? TEXT("Close the code block before moving it") : TEXT("Block stays in place");
    }
    struct slice toward = down ? TEXT("below") : TEXT("above");
    struct slice label = block_move_label(source, passed_block);
    if (!label.length) {
        struct slice direction = down ? TEXT("down") : TEXT("up");
        return format("Block moved {}", direction);
    }
    return format("Moved {} {}", toward, label);
}

// block_move.rs:144-163
// The first line of `block` as the reader draws it, cut to 80 characters.
struct slice block_move_label(struct slice source, struct size_range block) {
    struct slice text = slice_range(source, block.start, block.end);
    struct styled styled = style(text, (struct range_option){});
    struct offsets offsets = offsets_new(text);
    struct size_range_list hidden = {};
    EACH (r, styled.hidden)
        PUSH(&hidden, offsets_range8(&offsets, *r));
    EACH (r, styled.replaced)
        PUSH(&hidden, offsets_range8(&offsets, r->range));
    size_t at = 0;
    for (uint32_t pos = 0; pos < text.length;) {
        struct slice line = block_move_line(text, &pos);
        struct builder words = {};
        for (uint32_t i = 0; i < line.length;) {
            uint32_t offset = i;
            uint32_t code = next_code_point(line, &i);
            if (block_move_shown(&hidden, at + offset))
                put_code_point(&words, code);
        }
        struct slice trimmed = slice_trim(built(&words));
        if (trimmed.length) {
            uint32_t end = 0;
            for (uint32_t n = 0; n < 80 && end < trimmed.length; n++)
                next_code_point(trimmed, &end);
            return slice_to(trimmed, end);
        }
        at += line.length;
    }
    return TEXT("");
}

// block_move.rs:168-219
// The scanner emits one group per fence, one record per list item and
// no record for an empty quoted line. Keep those lines inside their quote.
struct block_move_groups {
    struct size_range_list groups;
    struct bool_option list;
    bool quoted;
};

// Adds a record to the last group when it continues that group, or starts a new group.
static void block_move_group_add(struct block_move_groups *g, struct slice source, struct size_range range,
                                 bool quote, struct bool_option ordered, uint8_t depth) {
    struct size_range *prev = LAST(g->groups);
    bool joins = false;
    if (prev && quote) {
        if (g->quoted) {
            struct slice between = slice_range(source, prev->end, range.start);
            joins = slice_is(between, "\n") || slice_is(between, "\r\n");
        }
    } else if (prev) {
        joins = g->list.some && ordered.some && (depth > 0 || ordered.value == g->list.value);
    }
    if (joins) {
        prev->end = range.end;
    } else {
        PUSH(&g->groups, range);
        g->list = quote ? (struct bool_option){} : ordered;
    }
    g->quoted = quote;
}

struct size_range_list_bool_pair block_move_top_level(struct slice source) {
    struct block_block_list blocks = block_scan(source);
    bool unclosed = false;
    struct block_block *last = LAST(blocks);
    if (last)
        unclosed = last->kind.kind == BLOCK_KIND_CODE
                   || (last->kind.kind == BLOCK_KIND_FENCE && last->range.start == last->group.start
                       && last->range.end == last->group.end);
    struct block_move_groups g = {};
    uint32_t at = 0;
    uint32_t record = 0;
    for (;;) {
        struct block_block *next = record < blocks.count ? &blocks.at[record++] : nullptr;
        uint32_t start = next ? next->group.start : source.length;
        if (start < at)
            continue;
        // Only blank lines and empty quote markers can fall between records.
        struct slice between = slice_range(source, at, start);
        for (uint32_t i = 0; i < between.length;) {
            struct slice line = block_move_line(between, &i);
            if (slice_contains(line, TEXT(">"))) {
                uint32_t end = at + slice_trim_end_of(line, TEXT("\r\n")).length;
                block_move_group_add(&g, source, (struct size_range){at, end}, true, (struct bool_option){},
                                     0);
            }
            at += line.length;
        }
        if (!next)
            break;
        struct bool_option ordered = {};
        switch (next->kind.kind) {
        case BLOCK_KIND_BULLET:
        case BLOCK_KIND_TASK:
            ordered = (struct bool_option){true, false};
            break;
        case BLOCK_KIND_ORDERED:
            ordered = (struct bool_option){true, true};
            break;
        default:
            break;
        }
        at = next->group.end;
        block_move_group_add(&g, source, next->group, next->quote > 0, ordered, next->depth);
    }
    return (struct size_range_list_bool_pair){g.groups, unclosed};
}
