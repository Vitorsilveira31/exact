// markdown/src/edit.rs
#include "markdown.h"

static struct size_range_slice_pair_list edit_unwrap_inline(struct slice source,
                                                            struct block_block_list blocks, uint8_t kind,
                                                            struct size_range_slice_pair_list plain);
static bool edit_between_markers(struct slice source, size_t at);
static struct size_range_slice_pair_list_size_range_option_pair edit_wrap_group(
    struct slice source, struct size_range_list runs, struct slice marker, uint8_t kind,
    struct construct_ref_list joined, struct size_range extent, const struct style_analysis *analysis);
// Defined in edit-2.c; not declared in markdown.h.
bool edit_preserves_inline_text(struct slice source, struct size_range scope, struct size_range_list hidden,
                                struct size_range_slice_pair_list reps);
struct size_range_slice_pair_list_size_range_option_pair edit_wrap_inline(
    struct slice source, const struct style_analysis *analysis, struct size_range_list runs,
    struct slice marker, uint8_t kind, struct construct_ref_list joined);

LIST(edit_group_list, struct edit_group);

static void edit_no_marker(void *context, struct size_range range);
static bool edit_is_marker(char c);
static bool edit_literal_tilde(struct slice source, const struct style_analysis *analysis, size_t at);
static bool edit_protected(const struct style_analysis *analysis, size_t at);
static int edit_rep_order(void *context, const void *a, const void *b);
static int edit_same_rep(const void *a, const void *b);
static struct construct_ref_list edit_formats(const struct style_analysis *analysis, uint8_t kind);
static bool edit_listed(struct construct_ref_list list, const struct construct *c);
static bool edit_touches(struct slice source, size_t at, size_t outer, size_t inner);
static bool edit_trim_line(struct slice source, struct size_range sel, struct block_block_list blocks,
                           struct size_range *line);

// edit.rs:78-88
struct slice edit_replace(struct slice source, struct size_range scope,
                          struct size_range_slice_pair_list reps) {
    struct builder out = {};
    size_t at = scope.start;
    EACH (rep, reps) {
        put(&out, slice_range(source, (uint32_t)at, (uint32_t)rep->first.start));
        put(&out, rep->second);
        at = rep->first.end;
    }
    put(&out, slice_range(source, (uint32_t)at, (uint32_t)scope.end));
    return built(&out);
}

// edit.rs:99-109
size_t edit_shift(struct size_range_slice_pair_list reps, size_t pos, bool after) {
    int64_t delta = 0;
    EACH (rep, reps) {
        if (rep->first.start > pos || (pos == rep->first.start && !after))
            break;
        delta += (int64_t)rep->second.length - (int64_t)(rep->first.end - rep->first.start);
        pos = pos > rep->first.end ? pos : rep->first.end;
    }
    return (size_t)((int64_t)pos + delta);
}

// edit.rs:116-121
size_t edit_lines_start(const struct edit_lines *self, size_t at) {
    if (at == self->source.length && slice_ends(self->source, TEXT("\r")))
        return at;
    uint32_t i = slice_rfind(slice_to(self->source, (uint32_t)at), TEXT("\n"));
    return i == NONE ? 0 : (size_t)i + 1;
}

// edit.rs:124-131
size_t edit_lines_end(const struct edit_lines *self, size_t at) {
    struct slice rest = slice_from(self->source, (uint32_t)at);
    uint32_t i = slice_find(rest, TEXT("\n"), 0);
    if (i != NONE)
        return at + i;
    if (slice_ends(rest, TEXT("\r")))
        return self->source.length - 1;
    return self->source.length;
}

// edit.rs:135-153
struct size_range_list edit_lines_touched(const struct edit_lines *self, struct size_range sel) {
    size_t first = edit_lines_start(self, sel.start);
    size_t last = sel.end > sel.start && sel.end == edit_lines_start(self, sel.end) ? sel.end - 1 : sel.end;
    last = edit_lines_end(self, last > first ? last : first);
    struct size_range_list out = {};
    size_t at = first;
    for (;;) {
        size_t end = edit_lines_end(self, at);
        PUSH(&out, {at, end});
        if (end >= last)
            return out;
        at = end + 1;
    }
}

// edit.rs:168-170
size_t edit_content_end(struct slice source, size_t end) {
    bool cr = end > 0 && source.at[end - 1] == '\r';
    bool lf = end < source.length && source.at[end] == '\n';
    return end - (size_t)(cr && lf);
}

// The quote markers are not reported to anyone here.
static void edit_no_marker(void *context, struct size_range range) {
    (void)context;
    (void)range;
}

// edit.rs:172-201
struct edit_prefix edit_prefix(struct slice source, struct size_range line) {
    struct slice text =
        slice_range(source, (uint32_t)line.start, (uint32_t)edit_content_end(source, line.end));
    struct u8_size_pair scanned = block_scan_quotes(text, edit_no_marker, nullptr);
    size_t offset = scanned.second;
    struct slice rest = slice_from(text, (uint32_t)offset);
    size_t base = line.start + offset;
    struct edit_prefix p = {
        .marker = base + (rest.length - slice_trim_start(rest).length),
        .content = base,
        .quoted = scanned.first > 0,
    };
    p.content = p.marker;
    struct u8_size_pair_option heading = block_heading(rest);
    if (heading.some) {
        p.kind =
            (struct block_kind_option){true, {.kind = BLOCK_KIND_HEADING, .heading = heading.value.first}};
        p.content = base + heading.value.second;
    } else if (block_rule(rest)) {
        return p;
    } else {
        struct list_marker_option m = block_list_marker(rest, offset);
        if (m.some) {
            p.marker = base + m.value.symbol.start;
            p.content = base + m.value.content;
            p.number = m.value.number.some ? m.value.number.value : 0;
            if (m.value.task.some)
                p.kind = (struct block_kind_option){
                    true, {.kind = BLOCK_KIND_TASK, .task = m.value.task.value.second}};
            else if (m.value.number.some)
                p.kind = (struct block_kind_option){true, {.kind = BLOCK_KIND_ORDERED}};
            else
                p.kind = (struct block_kind_option){true, {.kind = BLOCK_KIND_BULLET}};
        }
    }
    return p;
}

// edit.rs:204-208
const struct block_kind *edit_continued(struct block_block_list blocks, size_t at) {
    // The blocks that start before `at` are a prefix of the sorted list.
    uint32_t lo = 0, hi = blocks.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (blocks.at[mid].range.start < at)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (!lo)
        return nullptr;
    const struct block_block *b = &blocks.at[lo - 1];
    return at <= b->range.end ? &b->kind : nullptr;
}

// edit.rs:213-222
struct edit_prefix edit_prefix_in(struct slice source, struct size_range line,
                                  struct block_block_list blocks) {
    struct edit_prefix p = edit_prefix(source, line);
    const struct block_kind *continuing = edit_continued(blocks, line.start);
    if (p.kind.some && p.kind.value.kind == BLOCK_KIND_ORDERED && p.number != 1 && continuing
        && continuing->kind == BLOCK_KIND_BODY) {
        p.kind = (struct block_kind_option){};
        p.content = p.marker;
    }
    return p;
}

// edit.rs:230-244
struct slice_slice_pair edit_code_span(struct slice content, size_t ticks, bool padded) {
    uint32_t longest = 0, run = 0;
    for (uint32_t i = 0; i < content.length; i++) {
        run = content.at[i] == '`' ? run + 1 : 0;
        longest = run > longest ? run : longest;
    }
    size_t count = ticks > longest + 1 ? ticks : longest + 1;
    struct slice fence = slice_repeat(TEXT("`"), (uint32_t)count);
    bool spaces = true;
    for (uint32_t i = 0; i < content.length && spaces; i++)
        spaces = content.at[i] == ' ';
    bool pad = !spaces
               && (padded || slice_starts(content, TEXT("`")) || slice_ends(content, TEXT("`"))
                   || (slice_starts(content, TEXT(" ")) && slice_ends(content, TEXT(" "))));
    if (pad)
        return (struct slice_slice_pair){format("{} ", fence), format(" {}", fence)};
    return (struct slice_slice_pair){fence, fence};
}

static bool edit_is_marker(char c) {
    return c == '*' || c == '_' || c == '~';
}

// Whether `at` is inside a protected stretch: a hidden marker, or code content.
static bool edit_protected(const struct style_analysis *analysis, size_t at) {
    // partition_point(|r| r.end <= at) over the hidden ranges, then over the spans.
    uint32_t lo = 0, hi = analysis->hidden.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (analysis->hidden.at[mid].end <= at)
            lo = mid + 1;
        else
            hi = mid;
    }
    if (lo < analysis->hidden.count && analysis->hidden.at[lo].start <= at)
        return true;
    lo = 0;
    hi = analysis->spans.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (analysis->spans.at[mid].first.end <= at)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < analysis->spans.count && analysis->spans.at[lo].first.start <= at
           && (analysis->spans.at[lo].second & CODE) != 0;
}

static bool edit_literal_tilde(struct slice source, const struct style_analysis *analysis, size_t at) {
    return source.at[at] == '~' && !edit_protected(analysis, at)
           && !(at > 0 && source.at[at - 1] == '\\' && edit_protected(analysis, at - 1));
}

// edit.rs:248-271
void edit_part_tildes(struct slice source, const struct style_analysis *analysis, struct size_range range,
                      struct size_range_slice_pair_list *reps) {
    for (int side = 0; side < 2; side++) {
        size_t end = side == 0 ? range.start : range.end;
        for (size_t at = end; at > 0 && edit_literal_tilde(source, analysis, at - 1); at--)
            PUSH(reps, {{at - 1, at - 1}, TEXT("\\")});
        for (size_t at = end; at < source.length && edit_literal_tilde(source, analysis, at); at++)
            PUSH(reps, {{at, at}, TEXT("\\")});
    }
}

static int edit_rep_order(void *context, const void *a, const void *b) {
    (void)context;
    const struct size_range_slice_pair *x = a, *y = b;
    if (x->first.start != y->first.start)
        return x->first.start < y->first.start ? -1 : 1;
    if (x->first.end != y->first.end)
        return x->first.end < y->first.end ? -1 : 1;
    // A backslash that parts a tilde sorts after the other replacements at its place.
    return (int)slice_is(x->second, "\\") - (int)slice_is(y->second, "\\");
}

static int edit_same_rep(const void *a, const void *b) {
    const struct size_range_slice_pair *x = a, *y = b;
    bool same =
        x->first.start == y->first.start && x->first.end == y->first.end && slice_equal(x->second, y->second);
    return same ? 0 : 1;
}

// edit.rs:275-278
void edit_in_order(struct size_range_slice_pair_list *reps) {
    SORT_WITH(reps, edit_rep_order, nullptr);
    DEDUP(reps, edit_same_rep);
}

// edit.rs:281-310
// Removes markers, and the backslashes that parted literal tildes from them if the text stays.
static struct size_range_slice_pair_list edit_unwrap_inline(struct slice source,
                                                            struct block_block_list blocks, uint8_t kind,
                                                            struct size_range_slice_pair_list plain) {
    edit_in_order(&plain);
    if (kind != STRIKE || !plain.count)
        return plain;
    struct size_range_slice_pair_list bare = size_range_slice_pair_list_clone(plain);
    for (uint32_t i = 0; i < plain.count; i++) {
        size_t left = plain.at[i].first.start, right = plain.at[i].first.end;
        while (slice_ends(slice_to(source, (uint32_t)left), TEXT("\\~"))) {
            left -= 2;
            PUSH(&bare, {{left, left + 1}, {}});
        }
        while (slice_starts(slice_from(source, (uint32_t)right), TEXT("\\~"))) {
            PUSH(&bare, {{right, right + 1}, {}});
            right += 2;
        }
    }
    edit_in_order(&bare);
    struct size_range scope =
        edit_around(blocks, (struct size_range){bare.at[0].first.start, bare.at[bare.count - 1].first.end});
    bool same = u8_list_equal(edit_shown(source, scope, bare), edit_shown(source, scope, plain));
    return same ? bare : plain;
}

// edit.rs:313-316
// A run such as `***` can belong to more than one format.
static bool edit_between_markers(struct slice source, size_t at) {
    return at > 0 && at < source.length && edit_is_marker(source.at[at - 1]) && edit_is_marker(source.at[at]);
}

static struct construct_ref_list edit_formats(const struct style_analysis *analysis, uint8_t kind) {
    struct construct_ref_list out = {};
    for (uint32_t i = 0; i < analysis->constructs.count; i++)
        if (analysis->constructs.at[i].kind == kind)
            PUSH(&out, &analysis->constructs.at[i]);
    return out;
}

static bool edit_listed(struct construct_ref_list list, const struct construct *c) {
    for (uint32_t i = 0; i < list.count; i++)
        if (list.at[i] == c)
            return true;
    return false;
}

static bool edit_touches(struct slice source, size_t at, size_t outer, size_t inner) {
    return at == outer && !edit_between_markers(source, at) && !edit_between_markers(source, inner);
}

// Trims one line of a selection to its text; false when no text is left.
static bool edit_trim_line(struct slice source, struct size_range sel, struct block_block_list blocks,
                           struct size_range *line) {
    size_t content = edit_prefix_in(source, *line, blocks).content;
    size_t at = sel.start > content ? sel.start : content;
    size_t end = sel.end < line->end ? sel.end : line->end;
    if (at >= end)
        return false;
    struct slice piece = slice_trim_start(slice_range(source, (uint32_t)at, (uint32_t)end));
    line->start = end - piece.length;
    line->end = line->start + slice_trim_end(piece).length;
    return line->start < line->end;
}

// edit.rs:333-466
struct size_range_slice_pair_list_size_range_list_pair edit_inline(struct slice source,
                                                                   struct size_range_list sels, uint8_t kind,
                                                                   struct slice marker) {
    if (!sels.count)
        return (struct size_range_slice_pair_list_size_range_list_pair){};
    size_t end = 0;
    for (uint32_t i = 0; i < sels.count; i++)
        end = sels.at[i].end > end ? sels.at[i].end : end;
    struct style_analysis analysis =
        style_analyze_selection(source, (struct size_range){sels.at[0].start, end});
    struct construct_ref_list formats = edit_formats(&analysis, kind);
    struct construct_ref_list remove = {};
    struct edit_group_list groups = {};
    struct size_range_list kept = size_range_list_clone(sels);
    for (uint32_t n = 0; n < sels.count; n++) {
        struct size_range sel = sels.at[n];
        bool empty = sel.start >= sel.end;
        if (sels.count > 1
            && slice_trim(slice_range(source, (uint32_t)sel.start, (uint32_t)sel.end)).length == 0)
            continue;
        // A caret toggles the innermost format. A range can include its delimiters.
        const struct construct *inside = nullptr;
        for (uint32_t i = 0; i < formats.count; i++) {
            const struct construct *c = formats.at[i];
            struct size_range r = empty ? c->inner : c->outer;
            if (r.start <= sel.start && sel.end <= r.end
                && (!inside || c->outer.end - c->outer.start < inside->outer.end - inside->outer.start))
                inside = c;
        }
        struct construct_ref_list formatted = {};
        if (inside)
            PUSH(&formatted, inside);
        if (!formatted.count && !empty && formats.count) {
            struct u8_slice_block_block_ref_triple_list samples =
                selection_samples(source, sel, &analysis, true);
            bool all = true;
            for (uint32_t i = 0; i < samples.count && all; i++)
                all = (samples.at[i].first & kind) != 0;
            if (all) {
                for (uint32_t i = 0; i < formats.count; i++) {
                    const struct construct *c = formats.at[i];
                    if (c->inner.start < sel.end && sel.start < c->inner.end)
                        PUSH(&formatted, c);
                }
            }
        }
        if (formatted.count) {
            // Two selections can share a format.
            RETAIN(c, &formatted, !edit_listed(remove, *c));
            EXTEND(&remove, formatted);
            continue;
        }
        if (empty) {
            size_t m = marker.length;
            // A pair just made and left empty is taken back.
            if (slice_ends(slice_to(source, (uint32_t)sel.start), marker)
                && slice_starts(slice_from(source, (uint32_t)sel.start), marker)) {
                size_t at = sel.start - m;
                struct size_range_slice_pair_list pair =
                    LIST_OF(struct size_range_slice_pair_list, {{at, sel.start + m}, {}});
                struct size_range_slice_pair_list taken =
                    edit_unwrap_inline(source, analysis.blocks, kind, pair);
                at = edit_shift(taken, at, false);
                return (struct size_range_slice_pair_list_size_range_list_pair){
                    taken, LIST_OF(struct size_range_list, {at, at})};
            }
            struct size_range_slice_pair_list reps =
                LIST_OF(struct size_range_slice_pair_list, {sel, format("{}{}", marker, marker)});
            if (kind == STRIKE) {
                edit_part_tildes(source, &analysis, sel, &reps);
                edit_in_order(&reps);
            }
            size_t at = edit_shift(reps, sel.start, false) + m;
            return (struct size_range_slice_pair_list_size_range_list_pair){
                reps, LIST_OF(struct size_range_list, {at, at})};
        }
        // Trim each selected line before joining so block prefixes stay outside.
        struct edit_lines lines = {source};
        struct size_range_list runs = edit_lines_touched(&lines, sel);
        RETAIN(line, &runs, edit_trim_line(source, sel, analysis.blocks, line));
        if (!runs.count)
            continue;
        struct size_range first = runs.at[0];
        struct size_range last = runs.at[runs.count - 1];
        kept.at[n] = (struct size_range){first.start, last.end};
        struct size_range extent = kept.at[n];
        // Join overlapping formats and lone delimiters that would collide with
        // the new pair. In code, the original backticks are part of the text.
        if (kind != CODE) {
            for (uint32_t i = 0; i < formats.count; i++) {
                const struct construct *c = formats.at[i];
                if ((c->outer.start < last.end && first.start < c->outer.end)
                    || edit_touches(source, last.end, c->outer.start, c->inner.start)
                    || edit_touches(source, first.start, c->outer.end, c->inner.end)) {
                    extent.start = c->outer.start < extent.start ? c->outer.start : extent.start;
                    extent.end = c->outer.end > extent.end ? c->outer.end : extent.end;
                }
            }
        }
        struct edit_group group = {LIST_OF(struct size_list, n), runs, extent};
        // Selections that would change the same source share its delimiters.
        while (groups.count && groups.at[groups.count - 1].extent.end >= group.extent.start) {
            struct edit_group before = *POP(&groups);
            EXTEND(&before.sels, group.sels);
            EXTEND(&before.runs, group.runs);
            before.extent.start =
                before.extent.start < group.extent.start ? before.extent.start : group.extent.start;
            before.extent.end = before.extent.end > group.extent.end ? before.extent.end : group.extent.end;
            group = before;
        }
        PUSH(&groups, group);
    }
    struct size_range_slice_pair_list reps = {};
    if (!groups.count) {
        for (uint32_t i = 0; i < remove.count; i++) {
            const struct construct *c = remove.at[i];
            PUSH(&reps, {{c->outer.start, c->inner.start}, {}});
            PUSH(&reps, {{c->inner.end, c->outer.end}, {}});
        }
        reps = edit_unwrap_inline(source, analysis.blocks, kind, reps);
    }
    for (uint32_t gi = 0; gi < groups.count; gi++) {
        struct edit_group *g = &groups.at[gi];
        struct construct_ref_list joined = {};
        for (uint32_t i = 0; i < formats.count; i++) {
            const struct construct *c = formats.at[i];
            if (kind != CODE && g->extent.start <= c->outer.start && c->outer.end <= g->extent.end)
                PUSH(&joined, c);
        }
        struct size_range_slice_pair_list_size_range_option_pair wrapped =
            edit_wrap_group(source, g->runs, marker, kind, joined, g->extent, &analysis);
        EXTEND(&reps, wrapped.first);
        // Text joined to a lone selection becomes part of it, unless another one is there.
        if (g->sels.count == 1 && wrapped.second.some) {
            size_t n_sel = g->sels.at[0];
            struct size_range ends = wrapped.second.value;
            uint32_t near = 0;
            for (uint32_t i = 0; i < kept.count; i++)
                near += kept.at[i].start < ends.end && ends.start < kept.at[i].end;
            if (near == 1)
                kept.at[n_sel] = ends;
        }
    }
    edit_in_order(&reps);
    for (uint32_t i = 0; i < kept.count; i++) {
        size_t start = edit_shift(reps, kept.at[i].start, true);
        size_t stop = edit_shift(reps, kept.at[i].end, false);
        kept.at[i] = (struct size_range){start, stop > start ? stop : start};
    }
    return (struct size_range_slice_pair_list_size_range_list_pair){reps, kept};
}

// edit.rs:469-508
// Wrap one group, joining its formats unless that would change the text shown.
static struct size_range_slice_pair_list_size_range_option_pair edit_wrap_group(
    struct slice source, struct size_range_list runs, struct slice marker, uint8_t kind,
    struct construct_ref_list joined, struct size_range extent, const struct style_analysis *analysis) {
    if (!joined.count)
        return edit_wrap_inline(source, analysis, runs, marker, kind, joined);
    // Removing a marker beside another or across a format boundary can
    // expose syntax. Removing the stars from `__a__*b*` reveals the
    // underscores. Keep the original pairs if only they preserve the text.
    bool adjacent = false;
    for (uint32_t i = 0; i < joined.count; i++)
        adjacent |= edit_between_markers(source, joined.at[i]->outer.start)
                    || edit_between_markers(source, joined.at[i]->outer.end);
    bool mixed = false;
    for (uint32_t i = 0; i < analysis->constructs.count; i++) {
        const struct construct *c = &analysis->constructs.at[i];
        if (c->kind != kind && c->outer.start < extent.end && extent.start < c->outer.end)
            mixed = true;
    }
    if (!adjacent && !mixed)
        return edit_wrap_inline(source, analysis, runs, marker, kind, joined);
    struct size_range_slice_pair_list_size_range_option_pair both =
        edit_wrap_inline(source, analysis, size_range_list_clone(runs), marker, kind, joined);
    struct size_range scope = edit_around(analysis->blocks, extent);
    if (!edit_preserves_inline_text(source, scope, analysis->hidden, both.first)) {
        struct size_range_slice_pair_list_size_range_option_pair separate =
            edit_wrap_inline(source, analysis, runs, marker, kind, (struct construct_ref_list){});
        if (edit_preserves_inline_text(source, scope, analysis->hidden, separate.first))
            return separate;
    }
    return both;
}
