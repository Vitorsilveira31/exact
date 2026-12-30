// markdown/src/edit.rs
#include "markdown.h"

// Defined in edit.c and edit-2.c of this module, which markdown.h does not declare.
struct edit_prefix edit_prefix_in(struct slice source, struct size_range line,
                                  struct block_block_list blocks);
const struct block_kind *edit_continued(struct block_block_list blocks, size_t at);
size_t edit_content_end(struct slice source, size_t end);
struct slice_slice_pair edit_code_span(struct slice content, size_t ticks, bool padded);
struct draft edit_toggle_task(struct slice source, struct size_range sel);
struct draft edit_code_block(struct slice source, struct size_range sel);

static struct slice edit_link_label(struct slice text);
static struct slice_slice_pair edit_code_half(struct slice source, const struct construct *c,
                                              struct slice content);
static struct draft edit_split_inline(struct slice source, struct size_range sel, struct slice text,
                                      struct construct_ref_list active);
static uint32_t edit_to16_after(const struct offsets *offsets, struct size_range_slice_pair_list reps,
                                size_t remaining);
static struct size_range_slice_pair_list_size_range_list_pair_option edit_inline_command(
    struct slice source, struct size_range_list sels, const struct edit_command *command);
static bool edit_link_special(uint32_t c);
static struct slice_option edit_autolink(struct slice source, const struct construct *c);
static void edit_snap_edge(const struct construct *c, size_t *edge);
static int edit_by_outer_start(void *context, const void *a, const void *b);
static int edit_rep_order(const void *a, const void *b);
static int edit_size_range_order(const void *a, const void *b);
static bool edit_prose(struct slice source, const struct style_analysis *analysis, size_t at);
static struct draft edit_plain(struct slice source, struct size_range sel, struct construct_ref_list active,
                               struct slice text);
static bool edit_ascii(struct slice text);
static size_t edit_floor_boundary(struct slice text, size_t at);

// edit.rs:887-896
static struct slice edit_link_label(struct slice text) {
    struct builder out = {};
    for (uint32_t i = 0; i < text.length;) {
        uint32_t c = next_code_point(text, &i);
        if (edit_link_special(c))
            put_byte(&out, '\\');
        put_code_point(&out, c);
    }
    return built(&out);
}

// Characters that the label of an autolink must escape.
static bool edit_link_special(uint32_t c) {
    const struct slice special = TEXT("\\`*_~[]<>:");
    if (c >= 0x80)
        return false;
    for (uint32_t i = 0; i < special.length; i++)
        if ((uint32_t)(unsigned char)special.at[i] == c)
            return true;
    return false;
}

// The closing of an autolink, `](destination)`, when the construct is one.
static struct slice_option edit_autolink(struct slice source, const struct construct *c) {
    if (c->kind != MARKDOWN_LINK || !slice_is(slice_range(source, c->outer.start, c->inner.start), "<"))
        return (struct slice_option){};
    struct slice href = c->href.some ? c->href.value : (struct slice){};
    return (struct slice_option){true, format("]({})", edit_destination(href))};
}

// edit.rs:900-904
// One half of a code span cut by a block break. Cutting only shortens the backtick runs inside,
// so the span's own delimiter still closes each half.
static struct slice_slice_pair edit_code_half(struct slice source, const struct construct *c,
                                              struct slice content) {
    struct slice open = slice_range(source, c->outer.start, c->inner.start);
    size_t ticks = open.length;
    while (ticks && open.at[ticks - 1] == ' ')
        ticks--;
    return edit_code_span(content, ticks, open.length > ticks);
}

// Order of constructs by where their markers start, stable for equal starts.
static int edit_by_outer_start(void *context, const void *a, const void *b) {
    (void)context;
    const struct construct *x = *(const struct construct *const *)a;
    const struct construct *y = *(const struct construct *const *)b;
    return (x->outer.start > y->outer.start) - (x->outer.start < y->outer.start);
}

// Replacements sorted by their range: start, then end.
static int edit_rep_order(const void *a, const void *b) {
    return size_range_compare(((const struct size_range_slice_pair *)a)->first,
                              ((const struct size_range_slice_pair *)b)->first);
}

static int edit_size_range_order(const void *a, const void *b) {
    return size_range_compare(*(const struct size_range *)a, *(const struct size_range *)b);
}

// Moves an edge of a selection that falls inside the construct to its outer marker.
static void edit_snap_edge(const struct construct *c, size_t *edge) {
    if (c->outer.start < *edge && *edge <= c->inner.start)
        *edge = c->outer.start;
    else if (c->inner.end <= *edge && *edge < c->outer.end)
        *edge = c->outer.end;
}

static bool edit_ascii(struct slice text) {
    for (uint32_t i = 0; i < text.length; i++)
        if ((unsigned char)text.at[i] >= 0x80)
            return false;
    return true;
}

// The largest character boundary of `text` that is at most `at` bytes into it.
static size_t edit_floor_boundary(struct slice text, size_t at) {
    if (at >= text.length)
        return text.length;
    while (at > 0 && ((unsigned char)text.at[at] & 0xC0) == 0x80)
        at--;
    return at;
}

// Whether `at` is in prose: a body paragraph outside lists and quotes, or the end of the source.
static bool edit_prose(struct slice source, const struct style_analysis *analysis, size_t at) {
    const struct block_block *found = nullptr;
    EACH (b, analysis->blocks) {
        if (b->range.start <= at && at <= b->range.end) {
            found = b;
            break;
        }
    }
    if (found)
        return found->kind.kind == BLOCK_KIND_BODY && found->depth == 0 && found->quote == 0;
    if (at != source.length)
        return true;
    const struct block_block *last = LAST(analysis->blocks);
    if (!last)
        return true;
    switch (last->kind.kind) {
    case BLOCK_KIND_CODE:
        return false;
    case BLOCK_KIND_FENCE:
        return last->range.start != last->group.start;
    default:
        return true;
    }
}

// The replacement of a plain edit: the text in the selection, with the caret after it.
static struct draft edit_plain(struct slice source, struct size_range sel, struct construct_ref_list active,
                               struct slice text) {
    if (active.count)
        return edit_split_inline(source, sel, text, active);
    size_t caret = sel.start + text.length;
    return (struct draft){LIST_OF(struct size_range_slice_pair_list, {sel, text}), {true, {caret, caret}}};
}

// edit.rs:907-988
// Close and reopen the constructs that the break would cut apart.
static struct draft edit_split_inline(struct slice source, struct size_range sel, struct slice text,
                                      struct construct_ref_list active) {
    struct size_range_slice_pair_list reps = {};
    size_t left_at = 0;
    // Trimming an outer format must keep its delimiter outside nested ones.
    EACH_BACK (cp, active) {
        const struct construct *c = *cp;
        if (!(c->inner.start < sel.start && sel.start < c->inner.end))
            continue;
        struct slice left = slice_range(source, c->inner.start, sel.start);
        struct slice_option autolink = edit_autolink(source, c);
        if (autolink.some) {
            PUSH(&reps,
                 {{c->outer.start, sel.start}, format("[{}{}", edit_link_label(left), autolink.value)});
            continue;
        }
        size_t trim = c->kind == CODE ? 0 : left.length - slice_trim_end(left).length;
        size_t at = sel.start - trim;
        if (at < left_at)
            at = left_at;
        left_at = at;
        struct slice closing;
        if (c->kind == CODE) {
            struct slice_slice_pair half = edit_code_half(source, c, left);
            if (!slice_equal(half.first, slice_range(source, c->outer.start, c->inner.start)))
                PUSH(&reps, {{c->outer.start, c->inner.start}, half.first});
            closing = half.second;
        } else {
            closing = slice_range(source, c->inner.end, c->outer.end);
        }
        PUSH(&reps, {{at, at}, closing});
    }
    PUSH(&reps, {sel, text});
    struct size_range_slice_pair_list openers = {};
    size_t right_at = source.length;
    EACH_BACK (cp, active) {
        const struct construct *c = *cp;
        if (!(c->inner.start < sel.end && sel.end < c->inner.end))
            continue;
        struct slice right = slice_range(source, sel.end, c->inner.end);
        struct slice_option autolink = edit_autolink(source, c);
        if (autolink.some) {
            PUSH(&openers, {{sel.end, sel.end}, TEXT("[")});
            PUSH(&openers, {{sel.end, c->outer.end}, format("{}{}", edit_link_label(right), autolink.value)});
            continue;
        }
        size_t trim = c->kind == CODE ? 0 : right.length - slice_trim_start(right).length;
        size_t at = sel.end + trim;
        if (at > right_at)
            at = right_at;
        right_at = at;
        struct slice opening;
        if (c->kind == CODE) {
            struct slice_slice_pair half = edit_code_half(source, c, right);
            if (!slice_equal(half.second, slice_range(source, c->inner.end, c->outer.end)))
                PUSH(&reps, {{c->inner.end, c->outer.end}, half.second});
            opening = half.first;
        } else {
            opening = slice_range(source, c->outer.start, c->inner.start);
        }
        PUSH(&openers, {{at, at}, opening});
    }
    EACH_BACK (opener, openers)
        PUSH(&reps, *opener);
    SORT(&reps, edit_rep_order);
    // A rewritten right-hand label starts at the caret but stays after it.
    int64_t delta = 0;
    EACH (rep, reps) {
        if (rep->first.end <= sel.end)
            delta += (int64_t)rep->second.length - (int64_t)(rep->first.end - rep->first.start);
    }
    size_t caret = (size_t)((int64_t)sel.end + delta);
    return (struct draft){reps, {true, {caret, caret}}};
}

// edit.rs:990-1122
struct draft edit_newline(struct slice source, struct size_range sel, bool paragraph) {
    struct edit_lines lines = {source};
    struct size_range line = {edit_lines_start(&lines, sel.start), edit_lines_end(&lines, sel.start)};
    struct style_analysis analysis = style_analyze_selection(source, sel);
    // Return in a fence keeps the indent alone.
    bool coded = false;
    EACH (b, analysis.blocks) {
        if ((b->kind.kind == BLOCK_KIND_CODE || b->kind.kind == BLOCK_KIND_FENCE)
            && b->range.start <= sel.start && sel.start <= b->range.end)
            coded = true;
    }
    struct edit_prefix p = edit_prefix_in(source, line, analysis.blocks);
    bool block = p.kind.some || p.quoted;
    bool spaced = paragraph && !coded && !block && edit_prose(source, &analysis, sel.start)
                  && edit_prose(source, &analysis, sel.end);
    struct construct_ref_list active = {};
    if (!coded) {
        bool split = block || spaced;
        // The parser visits nested delimiters from the inside out.
        EACH (c, analysis.constructs) {
            bool emphasis = c->kind == BOLD || c->kind == ITALIC || c->kind == STRIKE;
            if (!split && !emphasis)
                continue;
            edit_snap_edge(c, &sel.start);
            edit_snap_edge(c, &sel.end);
            // A soft break within the same emphasis needs no new delimiters.
            bool left = c->inner.start < sel.start && sel.start < c->inner.end;
            bool right = c->inner.start < sel.end && sel.end < c->inner.end;
            if ((emphasis || c->kind == CODE || c->kind == MARKDOWN_LINK)
                && (left != right || (split && left)))
                PUSH(&active, c);
        }
        SORT_WITH(&active, edit_by_outer_start, nullptr);
    }
    size_t end = edit_content_end(source, line.end);
    if (coded) {
        struct slice text = slice_range(source, line.start, end);
        struct slice lead = slice_to(text, text.length - slice_trim_start(text).length);
        return edit_plain(source, sel, active, format("\n{}", lead));
    }
    bool listed = p.kind.some
                  && (p.kind.value.kind == BLOCK_KIND_BULLET || p.kind.value.kind == BLOCK_KIND_ORDERED
                      || p.kind.value.kind == BLOCK_KIND_TASK);
    if ((!listed && !p.quoted) || sel.start < p.content)
        return edit_plain(source, sel, active, spaced ? TEXT("\n\n") : TEXT("\n"));
    if (slice_trim(slice_range(source, p.content, end)).length == 0) {
        // End the list. Keep both bytes of CRLF unless the selection spans the break.
        size_t through = sel.end > line.end ? sel.end : end;
        return (struct draft){LIST_OF(struct size_range_slice_pair_list, {{line.start, through}, TEXT("")}),
                              {true, {line.start, line.start}}};
    }
    struct slice lead = slice_range(source, line.start, p.marker);
    struct slice marker = {};
    if (p.kind.some && p.kind.value.kind == BLOCK_KIND_ORDERED) {
        // The delimiter follows the authored digits, which may be `01`.
        struct slice authored = slice_range(source, p.marker, p.content);
        uint32_t digits = 0;
        while (digits < authored.length && is_ascii_digit((unsigned char)authored.at[digits]))
            digits++;
        marker = format("{}{}", p.number + 1, slice_from(authored, digits));
    } else if (p.kind.some && p.kind.value.kind == BLOCK_KIND_TASK) {
        marker = TEXT("- [ ] ");
    } else if (p.kind.some && p.kind.value.kind == BLOCK_KIND_BULLET) {
        marker = slice_range(source, p.marker, p.content);
    }
    struct draft draft = edit_plain(source, sel, active, format("\n{}{}", lead, marker));
    if (p.kind.some && p.kind.value.kind == BLOCK_KIND_ORDERED) {
        size_t at = edit_lines_end(&lines, sel.end);
        uint64_t number = p.number + 2;
        while (at < source.length) {
            struct size_range next = {at + 1, edit_lines_end(&lines, at + 1)};
            const struct block_kind *continued = edit_continued(analysis.blocks, next.start);
            if (continued
                && (continued->kind == BLOCK_KIND_BULLET || continued->kind == BLOCK_KIND_ORDERED
                    || continued->kind == BLOCK_KIND_TASK)) {
                at = next.end;
                continue;
            }
            struct edit_prefix q = edit_prefix_in(source, next, analysis.blocks);
            if (slice_trim(slice_range(source, next.start, next.end)).length == 0
                || q.marker - next.start < p.marker - line.start)
                break;
            if (q.marker - next.start == p.marker - line.start) {
                if (!(q.kind.some && q.kind.value.kind == BLOCK_KIND_ORDERED))
                    break;
                size_t digits = 0;
                while (q.marker + digits < source.length
                       && is_ascii_digit((unsigned char)source.at[q.marker + digits]))
                    digits++;
                PUSH(&draft.reps, {{q.marker, q.marker + digits}, format("{}", number)});
                number += 1;
            }
            at = next.end;
        }
    }
    return draft;
}

// edit.rs:1126-1149
// Walk to a byte in the edited text. Unchanged spans use the original offsets, so only the
// inserted text needs a new UTF-16 count.
static uint32_t edit_to16_after(const struct offsets *offsets, struct size_range_slice_pair_list reps,
                                size_t remaining) {
    size_t old = 0;
    uint32_t units = 0;
    EACH (rep, reps) {
        size_t gap = rep->first.start - old;
        if (remaining <= gap)
            break;
        units += offsets_to16(offsets, rep->first.start) - offsets_to16(offsets, old);
        remaining -= gap;
        struct slice inserted = slice_to(rep->second, edit_floor_boundary(rep->second, remaining));
        units += utf16_length(inserted);
        if (remaining <= rep->second.length)
            return units;
        remaining -= rep->second.length;
        old = rep->first.end;
    }
    size_t at = remaining > SIZE_MAX - old ? SIZE_MAX : old + remaining;
    return units + (offsets_to16(offsets, at) - offsets_to16(offsets, old));
}

// edit.rs:1152-1187
struct edit_edit edit(struct slice source, struct range selection, struct edit_command command) {
    struct offsets offsets = offsets_new(source);
    struct size_range sel = offsets_range8(&offsets, selection);
    struct size_range_slice_pair_list reps = {};
    struct size_range_list after = {};
    struct size_range_slice_pair_list_size_range_list_pair_option inlined =
        edit_inline_command(source, LIST_OF(struct size_range_list, sel), &command);
    if (inlined.some) {
        reps = inlined.value.first;
        after = inlined.value.second;
    } else {
        struct draft draft = {};
        switch (command.kind) {
        case EDIT_COMMAND_LINK:
            draft = edit_link(source, sel, command.link);
            break;
        case EDIT_COMMAND_QUOTE:
            draft = edit_quote(source, sel);
            break;
        case EDIT_COMMAND_CODE_BLOCK:
            draft = edit_code_block(source, sel);
            break;
        case EDIT_COMMAND_FOOTNOTE:
            draft = edit_footnote(source, sel);
            break;
        case EDIT_COMMAND_FIGURE:
            draft = edit_figure(source, sel, command.figure);
            break;
        case EDIT_COMMAND_INDENT:
            draft = edit_indent(source, sel, false);
            break;
        case EDIT_COMMAND_OUTDENT:
            draft = edit_indent(source, sel, true);
            break;
        case EDIT_COMMAND_TOGGLE_TASK:
            draft = edit_toggle_task(source, sel);
            break;
        case EDIT_COMMAND_NEWLINE:
            draft = edit_newline(source, sel, false);
            break;
        case EDIT_COMMAND_PARAGRAPH:
            draft = edit_newline(source, sel, true);
            break;
        default:
            draft = edit_blocks(source, sel, &command);
            break;
        }
        SORT(&draft.reps, edit_rep_order);
        struct size_range after_one;
        if (draft.selection.some) {
            after_one = draft.selection.value;
        } else {
            size_t start = edit_shift(draft.reps, sel.start, true);
            size_t end = edit_shift(draft.reps, sel.end, true);
            after_one = (struct size_range){start, end > start ? end : start};
        }
        reps = draft.reps;
        after = LIST_OF(struct size_range_list, after_one);
    }
    struct range_slice_pair_list_range_list_pair converted = edit_to16(source, &offsets, reps, after);
    return (struct edit_edit){converted.first, converted.second.at[0]};
}

// edit.rs:1193-1203
struct range_slice_pair_list_range_list_pair_option edit_ranges(struct slice source,
                                                                struct range_list selections,
                                                                const struct edit_command *command) {
    struct offsets offsets = offsets_new(source);
    struct size_range_list sels = {};
    EACH (s, selections)
        PUSH(&sels, offsets_range8(&offsets, *s));
    SORT(&sels, edit_size_range_order);
    struct size_range_slice_pair_list_size_range_list_pair_option inlined =
        edit_inline_command(source, sels, command);
    if (!inlined.some)
        return (struct range_slice_pair_list_range_list_pair_option){};
    return (struct range_slice_pair_list_range_list_pair_option){
        true, edit_to16(source, &offsets, inlined.value.first, inlined.value.second)};
}

// edit.rs:1205-1226
static struct size_range_slice_pair_list_size_range_list_pair_option edit_inline_command(
    struct slice source, struct size_range_list sels, const struct edit_command *command) {
    switch (command->kind) {
    case EDIT_COMMAND_BOLD:
        return (struct size_range_slice_pair_list_size_range_list_pair_option){
            true, edit_inline(source, sels, BOLD, TEXT("**"))};
    case EDIT_COMMAND_ITALIC:
        return (struct size_range_slice_pair_list_size_range_list_pair_option){
            true, edit_inline(source, sels, ITALIC, TEXT("*"))};
    case EDIT_COMMAND_STRIKE:
        return (struct size_range_slice_pair_list_size_range_list_pair_option){
            true, edit_inline(source, sels, STRIKE, TEXT("~~"))};
    case EDIT_COMMAND_CODE: {
        // The longest run of backticks in the selections, so the span's delimiter is longer.
        uint32_t ticks = 0;
        EACH (s, sels) {
            uint32_t run = 0;
            for (size_t i = s->start; i < s->end; i++) {
                run = source.at[i] == '`' ? run + 1 : 0;
                if (run > ticks)
                    ticks = run;
            }
        }
        return (struct size_range_slice_pair_list_size_range_list_pair_option){
            true, edit_inline(source, sels, CODE, slice_repeat(TEXT("`"), ticks + 1))};
    }
    default:
        return (struct size_range_slice_pair_list_size_range_list_pair_option){};
    }
}

// edit.rs:1228-1252
struct range_slice_pair_list_range_list_pair edit_to16(struct slice source, const struct offsets *offsets,
                                                       struct size_range_slice_pair_list reps,
                                                       struct size_range_list after) {
    RETAIN(rep, &reps, rep->first.start != rep->first.end || rep->second.length);
    bool ascii = edit_ascii(source);
    EACH (rep, reps)
        ascii = ascii && edit_ascii(rep->second);
    struct range_list selections = {};
    EACH (s, after) {
        uint32_t start = ascii ? (uint32_t)s->start : edit_to16_after(offsets, reps, s->start);
        uint32_t end = ascii ? (uint32_t)s->end : edit_to16_after(offsets, reps, s->end);
        PUSH(&selections, range_new(start, end));
    }
    struct range_slice_pair_list replacements = {};
    EACH (rep, reps)
        PUSH(&replacements, ((struct range_slice_pair){offsets_range16(offsets, rep->first), rep->second}));
    return (struct range_slice_pair_list_range_list_pair){replacements, selections};
}
