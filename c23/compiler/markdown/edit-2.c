// markdown/src/edit.rs
#include "markdown.h"

static struct slice edit_encode_target(struct slice target, bool escape_syntax);
static struct slice edit_newline_gap(struct slice s, bool at_end);

// Defined in edit.c, which is not declared in markdown.h.
struct edit_prefix edit_prefix_in(struct slice source, struct size_range line,
                                  struct block_block_list blocks);
size_t edit_content_end(struct slice source, size_t end);
struct slice_slice_pair edit_code_span(struct slice content, size_t ticks, bool padded);
void edit_part_tildes(struct slice source, const struct style_analysis *analysis, struct size_range range,
                      struct size_range_slice_pair_list *reps);
void edit_in_order(struct size_range_slice_pair_list *reps);

// A callback that ignores every marker.
static void edit_ignore_marker(void *context, struct size_range marker) {
    (void)context;
    (void)marker;
}

// A callback that keeps the first marker it sees.
static void edit_first_marker(void *context, struct size_range marker) {
    struct size_range_option *first = context;
    if (!first->some)
        *first = (struct size_range_option){true, marker};
}

// edit.rs:511-518
struct size_range edit_around(struct block_block_list blocks, struct size_range extent) {
    struct size_range around = extent;
    EACH (b, blocks) {
        if (b->range.start < extent.end && extent.start < b->range.end) {
            around.start = around.start < b->range.start ? around.start : b->range.start;
            around.end = around.end > b->range.end ? around.end : b->range.end;
        }
    }
    return around;
}

// edit.rs:520-528
struct u8_list edit_visible(struct slice source, struct size_range range, struct size_range_list hidden) {
    struct u8_list out = {};
    size_t next = 0;
    for (size_t at = range.start; at < range.end; at++) {
        while (next < hidden.count && hidden.at[next].end <= at)
            next++;
        if (next == hidden.count || at < hidden.at[next].start)
            PUSH(&out, (uint8_t)source.at[at]);
    }
    return out;
}

// edit.rs:531-537
struct u8_list edit_shown(struct slice source, struct size_range scope,
                          struct size_range_slice_pair_list reps) {
    struct slice edited = edit_replace(source, scope, reps);
    struct size_range all = {0, edited.length};
    struct style_analysis after = style_analyze_selection(edited, all);
    return edit_visible(edited, all, after.hidden);
}

// edit.rs:540-542
// Compare with the original analysis, including any delimiters that were literal text.
bool edit_preserves_inline_text(struct slice source, struct size_range scope, struct size_range_list hidden,
                                struct size_range_slice_pair_list reps) {
    return u8_list_equal(edit_visible(source, scope, hidden), edit_shown(source, scope, reps));
}

// Orders ranges by their start.
static int edit_by_start(const void *a, const void *b) {
    const struct size_range *x = a, *y = b;
    return x->start < y->start ? -1 : x->start > y->start;
}

// edit.rs:544-583
struct size_range_slice_pair_list_size_range_option_pair edit_wrap_inline(
    struct slice source, const struct style_analysis *analysis, struct size_range_list runs,
    struct slice marker, uint8_t kind, struct construct_ref_list joined) {
    struct size_range_slice_pair_list reps = {};
    EACH (ref, joined) {
        const struct construct *c = *ref;
        PUSH(&runs, c->outer);
        PUSH(&reps, {{c->outer.start, c->inner.start}, TEXT("")});
        PUSH(&reps, {{c->inner.end, c->outer.end}, TEXT("")});
    }
    // A format that spans a soft break joins both lines. Splitting it could
    // insert literal markers in a code span or link across the break.
    if (joined.count)
        SORT(&runs, edit_by_start);
    bool any = false;
    size_t first = 0, last = 0;
    for (uint32_t i = 0; i < runs.count;) {
        struct size_range run = runs.at[i++];
        while (i < runs.count && runs.at[i].start <= run.end) {
            run.end = run.end > runs.at[i].end ? run.end : runs.at[i].end;
            i++;
        }
        struct slice open = marker, close = marker;
        if (kind == CODE) {
            struct slice_slice_pair span =
                edit_code_span(slice_range(source, run.start, run.end), marker.length, false);
            open = span.first;
            close = span.second;
        }
        if (kind == STRIKE)
            edit_part_tildes(source, analysis, run, &reps);
        PUSH(&reps, {{run.start, run.start}, open});
        PUSH(&reps, {{run.end, run.end}, close});
        if (!any)
            first = run.start;
        last = run.end;
        any = true;
    }
    edit_in_order(&reps);
    struct size_range_option ends = {};
    if (any)
        ends = (struct size_range_option){true, {first, last}};
    return (struct size_range_slice_pair_list_size_range_option_pair){reps, ends};
}

// edit.rs:585-605
static struct slice edit_encode_target(struct slice target, bool escape_syntax) {
    static const char HEX[] = "0123456789ABCDEF";
    struct builder out = {};
    for (uint32_t at = 0; at < target.length;) {
        uint32_t start = at;
        uint32_t c = next_code_point(target, &at);
        if (c == '&' && reference(slice_from(target, start)).some) {
            put(&out, TEXT("&amp;"));
        } else if (escape_syntax && (c == '\\' || c == '(' || c == ')' || c == '<' || c == '>')) {
            put_byte(&out, '\\');
            put_code_point(&out, c);
        } else if (c == '\\' || c == '(' || c == ')' || c == '<' || c == '>' || is_whitespace(c)
                   || is_control(c)) {
            for (uint32_t k = start; k < at; k++) {
                uint8_t b = target.at[k];
                put_byte(&out, '%');
                put_byte(&out, HEX[b >> 4]);
                put_byte(&out, HEX[b & 0xf]);
            }
        } else {
            put_code_point(&out, c);
        }
    }
    return built(&out);
}

// edit.rs:607-609
struct slice edit_destination(struct slice target) {
    return edit_encode_target(target, true);
}

// edit.rs:611-652
struct draft edit_link(struct slice source, struct size_range sel, struct slice target) {
    target = edit_destination(target);
    struct style_analysis analysis = style_analyze_selection(source, sel);
    EACH (c, analysis.constructs) {
        if (c->kind == MARKDOWN_LINK && c->outer.start <= sel.start && sel.end <= c->outer.end) {
            struct slice open = TEXT(""), close = TEXT("");
            struct size_range_option selection = {};
            if (target.length) {
                open = TEXT("[");
                close = format("]({})", target);
                size_t caret = c->outer.start + 1;
                selection =
                    (struct size_range_option){true, {caret, caret + (c->inner.end - c->inner.start)}};
            }
            struct draft out = {};
            PUSH(&out.reps, {{c->outer.start, c->inner.start}, open});
            PUSH(&out.reps, {{c->inner.end, c->outer.end}, close});
            out.selection = selection;
            return out;
        }
    }
    struct draft out = {};
    PUSH(&out.reps, {{sel.start, sel.start}, TEXT("[")});
    PUSH(&out.reps, {{sel.end, sel.end}, format("]({})", target)});
    // The caret goes where something is missing: the label, else the target.
    size_t from, to;
    if (sel.start >= sel.end) {
        from = sel.start + 1;
        to = sel.start + 1;
    } else if (!target.length) {
        from = sel.end + 3;
        to = sel.end + 3;
    } else {
        from = sel.start + 1;
        to = sel.end + 1;
    }
    out.selection = (struct size_range_option){true, {from, to}};
    return out;
}

// The prefix of a line that a command finds already in place: the kind it would toggle.
static bool edit_same_kind(const struct edit_command *command, const struct edit_prefix *p) {
    if (!p->kind.some)
        return false;
    switch (command->kind) {
    case EDIT_COMMAND_HEADING:
        return p->kind.value.kind == BLOCK_KIND_HEADING && command->heading == p->kind.value.heading;
    case EDIT_COMMAND_BULLET:
        return p->kind.value.kind == BLOCK_KIND_BULLET;
    case EDIT_COMMAND_ORDERED:
        return p->kind.value.kind == BLOCK_KIND_ORDERED;
    case EDIT_COMMAND_TASK:
        return p->kind.value.kind == BLOCK_KIND_TASK;
    default:
        return false;
    }
}

// edit.rs:654-692
struct draft edit_blocks(struct slice source, struct size_range sel, const struct edit_command *command) {
    struct edit_lines lines = {source};
    struct size_range_list touched = edit_lines_touched(&lines, sel);
    bool single = touched.count == 1;
    struct block_block_list scanned =
        block_scan_with_selection(source, (struct size_range_option){true, sel});
    bool remove = true;
    for (uint32_t i = 0; i < touched.count; i++) {
        struct size_range l = touched.at[i];
        if (!single && !slice_trim(slice_range(source, l.start, l.end)).length)
            continue;
        struct edit_prefix p = edit_prefix_in(source, l, scanned);
        if (!edit_same_kind(command, &p)) {
            remove = false;
            break;
        }
    }
    struct draft out = {};
    size_t n = 0;
    for (uint32_t i = 0; i < touched.count; i++) {
        struct size_range l = touched.at[i];
        if (!single && !slice_trim(slice_range(source, l.start, l.end)).length)
            continue;
        struct edit_prefix p = edit_prefix_in(source, l, scanned);
        struct slice marker = TEXT("- ");
        if (remove) {
            marker = TEXT("");
        } else if (command->kind == EDIT_COMMAND_HEADING) {
            static const struct slice HEADINGS[] = {TEXT("# "),    TEXT("## "),    TEXT("### "),
                                                    TEXT("#### "), TEXT("##### "), TEXT("###### ")};
            uint8_t level = command->heading < 1 ? 1 : command->heading > 6 ? 6 : command->heading;
            marker = HEADINGS[level - 1];
        } else if (command->kind == EDIT_COMMAND_ORDERED) {
            marker = format("{}. ", n + 1);
        } else if (command->kind == EDIT_COMMAND_TASK) {
            marker = TEXT("- [ ] ");
        }
        PUSH(&out.reps, {{p.marker, p.content}, marker});
        n++;
    }
    return out;
}

// edit.rs:694-722
struct draft edit_quote(struct slice source, struct size_range sel) {
    struct edit_lines lines = {source};
    struct size_range_list touched = edit_lines_touched(&lines, sel);
    bool single = touched.count == 1;
    struct size_range_list kept = {};
    EACH (l, touched) {
        if (single || slice_trim(slice_range(source, l->start, l->end)).length)
            PUSH(&kept, *l);
    }
    bool quoted = true;
    EACH (l, kept) {
        struct slice line = slice_range(source, l->start, edit_content_end(source, l->end));
        if (!(block_scan_quotes(line, edit_ignore_marker, nullptr).first > 0)) {
            quoted = false;
            break;
        }
    }
    struct draft out = {};
    EACH (l, kept) {
        if (!quoted) {
            PUSH(&out.reps, {{l->start, l->start}, TEXT("> ")});
            continue;
        }
        struct size_range_option first = {};
        block_scan_quotes(slice_range(source, l->start, l->end), edit_first_marker, &first);
        struct size_range m = first.value;
        PUSH(&out.reps, {{l->start + m.start, l->start + m.end}, TEXT("")});
    }
    return out;
}

// The bytes of the line break after a block (`end` false) or before it (`end` true): 2 for `\r\n`, else 1 or 0.
static size_t edit_line_break(struct slice s, bool end) {
    if ((end && slice_ends(s, TEXT("\r\n"))) || (!end && slice_starts(s, TEXT("\r\n"))))
        return 2;
    bool newline = (end && slice_ends(s, TEXT("\n"))) || (!end && slice_starts(s, TEXT("\n")));
    return newline ? 1 : 0;
}

// edit.rs:724-768
struct draft edit_code_block(struct slice source, struct size_range sel) {
    struct block_block_list blocks = block_scan(source);
    struct size_range_slice_pair_list reps = {};
    EACH (b, blocks) {
        if (b->kind.kind != BLOCK_KIND_FENCE || b->group.start > sel.start || sel.end > b->group.end)
            continue;
        size_t after = edit_line_break(slice_from(source, b->range.end), false);
        struct size_range range = {b->range.start, b->range.end};
        if (after > 0)
            range.end = b->range.end + after;
        else
            range.start = b->range.start - edit_line_break(slice_to(source, b->range.start), true);
        PUSH(&reps, {range, TEXT("")});
    }
    // Two fences with nothing between share a newline: one removal.
    if (reps.count == 2 && reps.at[1].first.start < reps.at[0].first.end)
        reps.at[1].first.start = reps.at[0].first.end;
    if (reps.count)
        return (struct draft){.reps = reps};
    struct edit_lines lines = {source};
    struct size_range_list touched = edit_lines_touched(&lines, sel);
    size_t start = touched.at[0].start;
    size_t end = touched.at[touched.count - 1].end;
    struct draft out = {};
    PUSH(&out.reps, {{start, start}, TEXT("```\n")});
    PUSH(&out.reps, {{end, end}, TEXT("\n```")});
    out.selection = (struct size_range_option){true, {sel.start + 4, sel.end + 4}};
    return out;
}

// edit.rs:770-794
struct draft edit_indent(struct slice source, struct size_range sel, bool out) {
    struct edit_lines lines = {source};
    struct size_range_list touched = edit_lines_touched(&lines, sel);
    struct draft result = {};
    EACH (l, touched) {
        // A quoted line's indent is counted after its `>` markers.
        struct u8_size_pair quote =
            block_scan_quotes(slice_range(source, l->start, l->end), edit_ignore_marker, nullptr);
        size_t at = l->start + quote.second;
        if (!out) {
            PUSH(&result.reps, {{at, at}, TEXT("  ")});
            continue;
        }
        struct slice text = slice_range(source, at, l->end);
        size_t lead = 0;
        if (slice_starts(text, TEXT("\t"))) {
            lead = 1;
        } else {
            while (lead < 2 && lead < text.length && text.at[lead] == ' ')
                lead++;
        }
        if (lead > 0)
            PUSH(&result.reps, {{at, at + lead}, TEXT("")});
    }
    return result;
}

// edit.rs:796-817
struct draft edit_toggle_task(struct slice source, struct size_range sel) {
    struct edit_lines lines = {source};
    struct size_range line = {edit_lines_start(&lines, sel.start), edit_lines_end(&lines, sel.start)};
    struct edit_prefix p = edit_prefix(source, line);
    struct draft out = {};
    if (p.kind.some && p.kind.value.kind == BLOCK_KIND_TASK) {
        // `- [ ] `: the mark is three bytes before the text, or two at a line's end.
        uint32_t found = slice_find(slice_range(source, p.marker, line.end), TEXT("["), 0);
        size_t open = found == NONE ? p.marker : p.marker + found;
        PUSH(&out.reps, {{open + 1, open + 2}, p.kind.value.task ? TEXT(" ") : TEXT("x")});
    }
    out.selection = (struct size_range_option){true, sel};
    return out;
}

// edit.rs:819-827
static struct slice edit_newline_gap(struct slice s, bool at_end) {
    if (s.length == 0 || (at_end && slice_ends(s, TEXT("\n\n")))
        || (!at_end && slice_starts(s, TEXT("\n\n"))))
        return TEXT("");
    if ((at_end && slice_ends(s, TEXT("\n"))) || (!at_end && slice_starts(s, TEXT("\n"))))
        return TEXT("\n");
    return TEXT("\n\n");
}

// edit.rs:829-842
struct draft edit_figure(struct slice source, struct size_range sel, struct slice src) {
    struct slice lead = edit_newline_gap(slice_to(source, sel.start), true);
    struct slice trail = edit_newline_gap(slice_from(source, sel.end), false);
    // Figures are also consumed by the block reader, whose URL is borrowed
    // directly from source. URL-encode syntax rather than Markdown-escaping it.
    struct slice target = edit_encode_target(src, false);
    size_t caret = sel.start + lead.length + 2;
    struct draft out = {};
    PUSH(&out.reps, {sel, format("{}![]({}){}", lead, target, trail)});
    out.selection = (struct size_range_option){true, {caret, caret}};
    return out;
}

// Calls `f` with the number of each `[^n]` label in `rest`.
static void edit_scan_labels(struct slice rest, void (*f)(void *context, uint64_t n), void *context) {
    for (;;) {
        uint32_t at = slice_find(rest, TEXT("[^"), 0);
        if (at == NONE)
            break;
        rest = slice_from(rest, at + 2);
        uint32_t digits = 0;
        while (digits < rest.length && is_ascii_digit(rest.at[digits]))
            digits++;
        uint64_t n = 0;
        if (digits > 0 && slice_starts(slice_from(rest, digits), TEXT("]"))
            && slice_u64(slice_to(rest, digits), &n))
            f(context, n);
    }
}

static void edit_note_max(void *context, uint64_t n) {
    struct u64_option *max = context;
    if (!max->some || n > max->value)
        *max = (struct u64_option){true, n};
}

static void edit_note_used(void *context, uint64_t n) {
    struct u64_set *used = context;
    u64_set_add(used, n);
}

// edit.rs:844-884
struct draft edit_footnote(struct slice source, struct size_range sel) {
    struct u64_option max = {};
    edit_scan_labels(source, edit_note_max, &max);
    uint64_t next = 1;
    if (max.some && max.value < UINT64_MAX) {
        next = max.value + 1;
    } else if (max.some) {
        struct u64_set used = {};
        edit_scan_labels(source, edit_note_used, &used);
        // The first number in 1..=UINT64_MAX that no label uses; 1 when every number is used.
        while (next < UINT64_MAX && u64_set_has(used, next))
            next++;
        if (u64_set_has(used, next))
            next = 1;
    }
    // At the end the definition follows the new reference.
    struct slice gap = sel.end == source.length ? TEXT("\n\n") : edit_newline_gap(source, true);
    struct slice label = format("[^{}]", next);
    struct slice definition = format("{}[^{}]: ", gap, next);
    struct draft out = {};
    PUSH(&out.reps, {{sel.end, sel.end}, label});
    PUSH(&out.reps, {{source.length, source.length}, definition});
    size_t end = source.length + label.length + definition.length;
    out.selection = (struct size_range_option){true, {end, end}};
    return out;
}
