// markdown/src/block.rs
#include "markdown.h"

static struct slice_size_pair_option block_footnote_def(struct slice s);
static bool block_table_rule(struct slice s);

// Each quote marker of a line becomes a Hide marker of the block that holds the line.
struct block_quote_hide {
    struct size_range_marker_kind_pair_list *markers;
    size_t start;
};

static size_t block_advance(size_t column, char c) {
    return c == '\t' ? (column / 4 + 1) * 4 : column + 1;
}

static void block_no_marker(void *context, struct size_range range) {
    (void)context;
    (void)range;
}

static void block_hide_quote(void *context, struct size_range quote) {
    struct block_quote_hide *hide = context;
    struct size_range_marker_kind_pair pair = {{hide->start + quote.start, hide->start + quote.end},
                                               {.kind = MARKER_KIND_HIDE}};
    PUSH(hide->markers, pair);
}

static void block_mark_quotes(struct size_range_marker_kind_pair_list *markers, struct slice text,
                              size_t start, uint8_t quote) {
    if (quote > 0) {
        struct block_quote_hide hide = {markers, start};
        block_scan_quotes(text, block_hide_quote, &hide);
    }
}

static void block_put_marker(struct size_range_marker_kind_pair_list *markers, struct slice text,
                             size_t start, uint8_t quote, struct size_range_marker_kind_pair item) {
    block_mark_quotes(markers, text, start, quote);
    PUSH(markers, item);
}

static bool block_may_start_marked(uint8_t c) {
    return c == '`' || c == '~' || c == '#' || c == '-' || c == '*' || c == '_' || c == '+' || c == '['
           || (c >= '0' && c <= '9');
}

// block.rs:63-75
struct block_block block_block_new(struct block_kind kind, struct size_range range) {
    return (struct block_block){.kind = kind, .range = range, .group = range};
}

// block.rs:78-87
bool block_block_continues(const struct block_block *self) {
    return self->kind.kind == BLOCK_KIND_BODY || self->kind.kind == BLOCK_KIND_BULLET
           || self->kind.kind == BLOCK_KIND_ORDERED || self->kind.kind == BLOCK_KIND_TASK
           || self->kind.kind == BLOCK_KIND_FOOTNOTE_DEF;
}

// block.rs:104-123
struct u8_size_pair block_scan_quotes(struct slice line, void (*marker)(void *context, struct size_range),
                                      void *context) {
    uint8_t depth = 0;
    size_t i = 0;
    for (;;) {
        size_t j = i;
        while (j < line.length && line.at[j] == ' ' && j - i < 3)
            j++;
        if (j >= line.length || line.at[j] != '>' || depth == UINT8_MAX)
            return (struct u8_size_pair){depth, i};
        size_t end = j + 1;
        if (end < line.length && line.at[end] == ' ')
            end++;
        marker(context, (struct size_range){j, end});
        depth++;
        i = end;
    }
}

// The `#` run and the spaces or tabs after it, shared by the text and the byte forms of heading.
static struct u8_size_pair_option block_heading_at(const uint8_t *b, size_t n) {
    size_t at = 0;
    while (at < n && b[at] == ' ')
        at++;
    size_t indent = at;
    if (indent > 3)
        return (struct u8_size_pair_option){};
    while (at < n && b[at] == '#')
        at++;
    size_t level = at - indent;
    if (level == 0 || level > 6)
        return (struct u8_size_pair_option){};
    if (at < n && b[at] != ' ' && b[at] != '\t')
        return (struct u8_size_pair_option){};
    size_t spaces_at = at;
    while (at < n && (b[at] == ' ' || b[at] == '\t'))
        at++;
    return (struct u8_size_pair_option){true, {(uint8_t)level, indent + level + (at - spaces_at)}};
}

// block.rs:128-130
struct u8_size_pair_option block_heading(struct slice s) {
    return block_heading_at((const uint8_t *)s.at, s.length);
}

// block.rs:134-153
struct u8_size_pair_option block_heading_bytes(struct u8_list line) {
    return block_heading_at(line.at, line.count);
}

// block.rs:174-179
bool block_rule(struct slice s) {
    struct slice b = slice_trim(s);
    if (!b.length || (b.at[0] != '-' && b.at[0] != '*' && b.at[0] != '_'))
        return false;
    char c = b.at[0];
    uint32_t same = 0;
    for (uint32_t i = 0; i < b.length; i++) {
        if (b.at[i] == c)
            same++;
        else if (b.at[i] != ' ' && b.at[i] != '\t')
            return false;
    }
    return same >= 3;
}

// block.rs:261-326
struct list_marker_option block_list_marker(struct slice s, size_t quote_columns) {
    size_t i = 0, indent = 0, column = quote_columns;
    while (i < s.length && (s.at[i] == ' ' || s.at[i] == '\t')) {
        indent += s.at[i] == '\t' ? 2 : 1;
        column = block_advance(column, s.at[i]);
        i++;
    }
    size_t start = i;
    struct u64_option number = {};
    if (i < s.length && (s.at[i] == '-' || s.at[i] == '*' || s.at[i] == '+')) {
        i++;
    } else {
        uint64_t value = 0;
        while (i < s.length && s.at[i] >= '0' && s.at[i] <= '9' && i - start < 9) {
            value = value * 10 + (uint64_t)(s.at[i] - '0');
            i++;
        }
        if (i == start || i >= s.length || (s.at[i] != '.' && s.at[i] != ')'))
            return (struct list_marker_option){};
        number = (struct u64_option){true, value};
        i++;
    }
    struct size_range symbol = {start, i};
    if (i < s.length && s.at[i] != ' ' && s.at[i] != '\t')
        return (struct list_marker_option){};
    // CommonMark 0.31.2 §5.2 allows up to four columns after the symbol.
    // For wider gaps, leave all but the first space or tab in the source text.
    column += symbol.end - symbol.start;
    size_t after = column;
    size_t content = i;
    while (content < s.length && (s.at[content] == ' ' || s.at[content] == '\t')) {
        column = block_advance(column, s.at[content]);
        if (column - after > 4) {
            content = i + 1;
            break;
        }
        content++;
    }
    struct list_marker marker = {.columns = indent, .symbol = symbol, .number = number, .content = content};
    struct slice rest = slice_from(s, (uint32_t)content);
    if (!number.some && rest.length >= 3 && rest.at[0] == '[' && rest.at[2] == ']') {
        char mark = rest.at[1];
        bool after_ok = rest.length == 3 || rest.at[3] == ' ' || rest.at[3] == '\t';
        if ((mark == ' ' || mark == 'x' || mark == 'X') && after_ok) {
            marker.task = (struct size_range_bool_pair_option){true, {{content, content + 3}, mark != ' '}};
            marker.content = content + 4 < s.length ? content + 4 : s.length;
        }
    }
    return (struct list_marker_option){true, marker};
}

// block.rs:336-338
bool block_continues_table(struct slice line) {
    return slice_contains(line, TEXT("|"));
}

// block.rs:434-446
struct u8_size_slice_triple_option block_fence(struct slice s) {
    uint32_t lead = 0;
    while (lead < s.length && s.at[lead] == ' ')
        lead++;
    if (lead > 3)
        return (struct u8_size_slice_triple_option){};
    struct slice t = slice_from(s, lead);
    if (!t.length)
        return (struct u8_size_slice_triple_option){};
    char ch = t.at[0];
    if (ch != '`' && ch != '~')
        return (struct u8_size_slice_triple_option){};
    size_t len = 0;
    while (len < t.length && t.at[len] == ch)
        len++;
    struct slice info = slice_trim(slice_from(t, (uint32_t)len));
    if (len < 3 || (ch == '`' && slice_contains(info, TEXT("`"))))
        return (struct u8_size_slice_triple_option){};
    return (struct u8_size_slice_triple_option){true, {(uint8_t)ch, len, info}};
}

// block.rs:449-459
// `[^label]: ` as (label, marker length).
static struct slice_size_pair_option block_footnote_def(struct slice s) {
    struct slice label, tail, rest;
    if (!slice_strip_prefix(s, TEXT("[^"), &tail) || !slice_split_once(tail, TEXT("]"), &label, &tail))
        return (struct slice_size_pair_option){};
    if (!slice_strip_prefix(tail, TEXT(":"), &rest))
        return (struct slice_size_pair_option){};
    if (!label.length)
        return (struct slice_size_pair_option){};
    for (uint32_t i = 0; i < label.length;)
        if (is_whitespace(next_code_point(label, &i)))
            return (struct slice_size_pair_option){};
    size_t spaces = 0;
    while (spaces < rest.length && rest.at[spaces] == ' ')
        spaces++;
    return (struct slice_size_pair_option){true, {label, 4 + (size_t)label.length + spaces}};
}

// block.rs:461-466
static bool block_table_rule(struct slice s) {
    struct slice b = slice_trim(s);
    bool dash = false, pipe = false;
    for (uint32_t i = 0; i < b.length; i++) {
        char c = b.at[i];
        if (c == '-')
            dash = true;
        else if (c == '|')
            pipe = true;
        else if (c != ':' && c != ' ')
            return false;
    }
    return dash && pipe;
}

// block.rs:473-475
struct block_block_list block_scan(struct slice source) {
    return block_scan_with_selection(source, (struct size_range_option){});
}

// block.rs:477-497
struct block_block_list block_scan_with_selection(struct slice source, struct size_range_option selection) {
    struct block_line_list lines = {};
    size_t at = 0;
    for (size_t p = 0; p < source.length;) {
        size_t end = p;
        while (end < source.length && source.at[end] != '\n')
            end++;
        if (end < source.length)
            end++;
        struct slice raw = slice_range(source, (uint32_t)p, (uint32_t)end);
        struct slice text = raw;
        if (text.length && text.at[text.length - 1] == '\n')
            text = slice_to(text, text.length - 1);
        if (text.length && text.at[text.length - 1] == '\r')
            text = slice_to(text, text.length - 1);
        // An empty line ends both a paragraph and the list Return may
        // renumber. Once a fence could be open, keep the remaining lines.
        if (selection.some) {
            struct size_range sel = selection.value;
            if (!text.length && at > sel.end)
                break;
            if (!text.length && at < sel.start)
                lines.count = 0;
            else if (text.length && (text.at[0] == ' ' || text.at[0] == '`' || text.at[0] == '~')
                     && block_fence(text).some)
                selection.some = false;
        }
        PUSH(&lines, {at, text});
        at += raw.length;
        p = end;
    }
    return block_blocks(source, lines);
}

// block.rs:499-660
struct block_block_list block_blocks(struct slice source, struct block_line_list lines) {
    struct block_block_list blocks = {};
    bool open = false; // whether the last block takes continuation lines
    size_t i = 0;
    while (i < lines.count) {
        size_t start = lines.at[i].start;
        struct slice text = lines.at[i].text;
        size_t end = start + text.length;
        struct u8_size_pair quoted = {0, 0};
        if (text.length && (text.at[0] == ' ' || text.at[0] == '>'))
            quoted = block_scan_quotes(text, block_no_marker, nullptr);
        uint8_t quote = quoted.first;
        size_t offset = quoted.second;
        struct slice rest = slice_from(text, (uint32_t)offset);
        size_t base = start + offset;
        // A rule accepts any leading whitespace. Each parser still sees the full line.
        struct slice trimmed = slice_trim_start(rest);
        if (!trimmed.length) {
            open = false;
            i++;
            continue;
        }
        bool maybe_marked = block_may_start_marked((uint8_t)trimmed.at[0]);
        if (quote == 0 && maybe_marked) {
            struct u8_size_slice_triple_option fence = block_fence(rest);
            if (fence.some) {
                i = block_fenced(lines, i, fence.value, &blocks);
                open = false;
                continue;
            }
        }
        struct block_block block =
            block_block_new((struct block_kind){.kind = BLOCK_KIND_BODY}, (struct size_range){start, end});
        block.quote = quote;
        struct u8_size_pair_option heading =
            maybe_marked ? block_heading(rest) : (struct u8_size_pair_option){};
        struct slice_size_pair_option footnote =
            maybe_marked ? block_footnote_def(rest) : (struct slice_size_pair_option){};
        struct list_marker_option list =
            maybe_marked ? block_list_marker(rest, offset) : (struct list_marker_option){};
        // On a paragraph's later line, a bare marker or a number other than
        // 1 is text (CommonMark 0.31.2 §5.2). So is an empty item there, but
        // a marker with a space after it is one that an editor is filling in.
        bool list_kept = false;
        if (list.some) {
            struct block_block *last = LAST(blocks);
            struct block_block *paragraph = open && last && last->quote == quote ? last : nullptr;
            list_kept = !(paragraph && paragraph->kind.kind == BLOCK_KIND_BODY)
                        || ((!list.value.number.some || list.value.number.value == 1)
                            && list.value.symbol.end < rest.length);
        }
        if (heading.some) {
            block.kind = (struct block_kind){.kind = BLOCK_KIND_HEADING, .heading = heading.value.first};
            block_put_marker(&block.markers, text, start, quote,
                             (struct size_range_marker_kind_pair){{base, base + heading.value.second},
                                                                  {.kind = MARKER_KIND_HIDE}});
            PUSH(&block.content, ((struct size_range){base + heading.value.second, end}));
            open = false;
        } else if (maybe_marked && block_rule(rest)) {
            block.kind = (struct block_kind){.kind = BLOCK_KIND_RULE};
            block_put_marker(&block.markers, text, start, quote,
                             (struct size_range_marker_kind_pair){{base, end}, {.kind = MARKER_KIND_RULE}});
            open = false;
        } else if (footnote.some) {
            size_t marker = footnote.value.second;
            block.kind = (struct block_kind){.kind = BLOCK_KIND_FOOTNOTE_DEF};
            block_put_marker(&block.markers, text, start, quote,
                             (struct size_range_marker_kind_pair){{base, base + marker},
                                                                  {.kind = MARKER_KIND_FOOTNOTE_LABEL,
                                                                   .footnote_label = footnote.value.first}});
            PUSH(&block.content, ((struct size_range){base + marker, end}));
            open = true;
        } else if (list_kept) {
            struct list_marker m = list.value;
            size_t depth = m.columns / 2;
            block.depth = (uint8_t)(depth < UINT8_MAX ? depth : UINT8_MAX);
            if (m.task.some) {
                struct size_range task = m.task.value.first;
                bool checked = m.task.value.second;
                block_mark_quotes(&block.markers, text, start, quote);
                block.kind = (struct block_kind){.kind = BLOCK_KIND_TASK, .task = checked};
                PUSH(&block.markers,
                     ((struct size_range_marker_kind_pair){{base + m.symbol.start, base + task.start},
                                                           {.kind = MARKER_KIND_HIDE}}));
                PUSH(&block.markers, ((struct size_range_marker_kind_pair){
                                         {base + task.start, base + task.end},
                                         {.kind = MARKER_KIND_TASK_BOX, .task_box = checked}}));
            } else {
                bool ordered = m.number.some;
                block.kind = (struct block_kind){.kind = ordered ? BLOCK_KIND_ORDERED : BLOCK_KIND_BULLET};
                block_put_marker(&block.markers, text, start, quote,
                                 (struct size_range_marker_kind_pair){
                                     {base + m.symbol.start, base + m.symbol.end},
                                     {.kind = ordered ? MARKER_KIND_ORDERED : MARKER_KIND_BULLET}});
            }
            PUSH(&block.content, ((struct size_range){base + m.content, end}));
            open = true;
        } else if (quote == 0 && i + 1 < lines.count && block_table_rule(lines.at[i + 1].text)
                   && slice_contains(rest, TEXT("|"))) {
            block.kind = (struct block_kind){.kind = BLOCK_KIND_TABLE};
            size_t last = i + 1;
            while (last + 1 < lines.count && block_continues_table(lines.at[last + 1].text))
                last++;
            block.range = (struct size_range){start, lines.at[last].start + lines.at[last].text.length};
            block.group = block.range;
            for (size_t j = i; j <= last; j++)
                PUSH(&block.content,
                     ((struct size_range){lines.at[j].start, lines.at[j].start + lines.at[j].text.length}));
            PUSH(&blocks, block);
            open = false;
            i = last + 1;
            continue;
        } else {
            // A plain line continues an open paragraph, item or definition.
            struct block_block *previous = LAST(blocks);
            if (open && previous && block_block_continues(previous)
                && (quote == 0 || quote == previous->quote)) {
                previous->range.end = end;
                previous->group.end = end;
                block_mark_quotes(&previous->markers, text, start, quote);
                size_t indent = rest.length - trimmed.length;
                PUSH(&previous->content, ((struct size_range){base + indent, end}));
                i++;
                continue;
            }
            block_mark_quotes(&block.markers, text, start, quote);
            PUSH(&block.content, ((struct size_range){base, end}));
            open = true;
        }
        PUSH(&blocks, block);
        i++;
    }

    EACH (block, blocks) {
        if (block->kind.kind == BLOCK_KIND_BODY && block->quote == 0 && block->content.count == 1) {
            struct size_range first = block->content.at[0];
            struct block_kind_option kind =
                segment_kind(slice_range(source, (uint32_t)first.start, (uint32_t)first.end));
            if (kind.some)
                block->kind = kind.value;
        }
    }
    return blocks;
}

// block.rs:664-703
// A fenced block from line `i`: an opening fence, the code, a closing fence
// if there is one. Returns the next line.
size_t block_fenced(struct block_line_list lines, size_t i, struct u8_size_slice_triple arg2,
                    struct block_block_list *blocks) {
    uint8_t ch = arg2.first;
    size_t len = arg2.second;
    struct slice info = arg2.third;
    struct block_line opener = lines.at[i];
    size_t close_index = lines.count;
    for (size_t j = i + 1; j < lines.count; j++) {
        struct u8_size_slice_triple_option f = block_fence(lines.at[j].text);
        if (f.some && f.value.first == ch && f.value.second >= len && !f.value.third.length) {
            close_index = j;
            break;
        }
    }
    bool has_close = close_index < lines.count;
    size_t last = has_close ? close_index : lines.count - 1;
    struct size_range group = {opener.start, lines.at[last].start + lines.at[last].text.length};
    size_t body_end = has_close ? close_index : lines.count;

    struct block_block opening =
        block_block_new((struct block_kind){.kind = BLOCK_KIND_FENCE},
                        (struct size_range){opener.start, opener.start + opener.text.length});
    opening.lang = info;
    PUSH(&opening.markers, ((struct size_range_marker_kind_pair){opening.range, {.kind = MARKER_KIND_HIDE}}));
    opening.group = group;
    PUSH(blocks, opening);
    if (body_end > i + 1) {
        struct block_line tail = lines.at[body_end - 1];
        struct block_block code =
            block_block_new((struct block_kind){.kind = BLOCK_KIND_CODE},
                            (struct size_range){lines.at[i + 1].start, tail.start + tail.text.length});
        code.lang = info;
        code.group = group;
        PUSH(blocks, code);
    }
    if (has_close) {
        struct block_line closer = lines.at[close_index];
        struct block_block closing =
            block_block_new((struct block_kind){.kind = BLOCK_KIND_FENCE},
                            (struct size_range){closer.start, closer.start + closer.text.length});
        PUSH(&closing.markers,
             ((struct size_range_marker_kind_pair){closing.range, {.kind = MARKER_KIND_HIDE}}));
        closing.group = group;
        PUSH(blocks, closing);
    }
    return last + 1;
}
