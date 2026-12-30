// markdown/src/selection.rs
#include "markdown.h"

#define ONE_RANGE                                                                                            \
    TEXT("link heading bullet ordered task quote codeblock footnote figure indent outdent toggleTask")

static struct slice_option selection_block_kind_name(const struct block_kind *kind);

// selection.rs:26-38
static struct slice_option selection_block_kind_name(const struct block_kind *kind) {
    static const struct slice HEADINGS[] = {
        TEXT("heading1"), TEXT("heading2"), TEXT("heading3"),
        TEXT("heading4"), TEXT("heading5"), TEXT("heading6"),
    };
    switch (kind->kind) {
    case BLOCK_KIND_HEADING:
        if (kind->heading >= 1 && kind->heading <= 6)
            return (struct slice_option){true, HEADINGS[kind->heading - 1]};
        return (struct slice_option){};
    case BLOCK_KIND_BULLET:
        return (struct slice_option){true, TEXT("bullet")};
    case BLOCK_KIND_ORDERED:
        return (struct slice_option){true, TEXT("ordered")};
    case BLOCK_KIND_TASK:
        return (struct slice_option){true, TEXT("task")};
    case BLOCK_KIND_CODE:
    case BLOCK_KIND_FENCE:
        return (struct slice_option){true, TEXT("codeblock")};
    default:
        return (struct slice_option){};
    }
}

// The style and target that one inline run gives the position `at`: the flags of every run that
// covers it, and the target of a link.
static void selection_cover(size_t at, struct size_range r, uint8_t style, struct slice target,
                            uint8_t *flags, struct slice *href) {
    if (r.start <= at && at <= r.end) {
        *flags |= style;
        if (style & MARKDOWN_LINK)
            *href = target;
    }
}

// selection.rs:48-105
struct u8_slice_block_block_ref_triple_list selection_samples(struct slice source, struct size_range sel,
                                                              const struct style_analysis *a, bool blank) {
    struct u8_slice_block_block_ref_triple_list samples = {};
    // The first block that does not end before the selection, by binary search over the sorted blocks.
    uint32_t lo = 0, hi = a->blocks.count;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        if (a->blocks.at[mid].range.end < sel.start)
            lo = mid + 1;
        else
            hi = mid;
    }
    // The hidden ranges and spans are read once, in order, across all the blocks.
    uint32_t hidden_next = 0, span_next = 0;
    for (uint32_t bi = lo; bi < a->blocks.count; bi++) {
        const struct block_block *b = &a->blocks.at[bi];
        if (b->range.start > sel.end)
            break;
        if (sel.start >= sel.end) {
            uint8_t flags = 0;
            struct slice href = {};
            for (uint32_t i = 0; i < a->constructs.count; i++) {
                const struct construct *c = &a->constructs.at[i];
                selection_cover(sel.start, c->inner, c->kind, c->href.some ? c->href.value : (struct slice){},
                                &flags, &href);
            }
            for (uint32_t i = 0; i < a->spans.count; i++) {
                const struct size_range_u8_slice_triple *run = &a->spans.at[i];
                selection_cover(sel.start, run->first, run->second, run->third, &flags, &href);
            }
            PUSH(&samples, {flags, href, b});
            continue;
        }
        uint32_t count = samples.count;
        // Match inline edits: sample the content, skipping line breaks and block prefixes.
        size_t at = sel.start;
        for (uint32_t li = 0; li < b->content.count; li++) {
            struct size_range line = b->content.at[li];
            struct slice text = slice_range(source, line.start, line.end);
            size_t content_start = line.end - slice_trim_start(text).length;
            if (content_start > at)
                at = content_start;
            size_t end = sel.end;
            size_t content_end = line.start + slice_trim_end(text).length;
            if (content_end < end)
                end = content_end;
            while (at < end) {
                if (hidden_next < a->hidden.count && a->hidden.at[hidden_next].start <= at) {
                    if (a->hidden.at[hidden_next].end > at)
                        at = a->hidden.at[hidden_next].end;
                    hidden_next++;
                    continue;
                }
                while (span_next < a->spans.count && a->spans.at[span_next].first.end <= at)
                    span_next++;
                const struct size_range_u8_slice_triple *next =
                    span_next < a->spans.count ? &a->spans.at[span_next] : nullptr;
                if (next && next->first.start <= at) {
                    PUSH(&samples, {next->second, next->third, b});
                    at = next->first.end;
                } else {
                    PUSH(&samples, {0, {}, b});
                    at = next ? next->first.start : end;
                }
            }
        }
        bool counted = blank || b->kind.kind == BLOCK_KIND_CODE || b->kind.kind == BLOCK_KIND_FENCE;
        if (counted && samples.count == count && b->range.start < sel.end && sel.start < b->range.end)
            PUSH(&samples, {0, {}, b});
    }
    return samples;
}

// Appends one format token, space-separated from the tokens before it, when it is on.
static void selection_add_format(struct builder *formats, bool *any, bool on, struct slice token) {
    if (!on)
        return;
    if (*any)
        put_byte(formats, ' ');
    put(formats, token);
    *any = true;
}

// selection.rs:115-188
struct selection_selection selection_ranges(struct slice source, struct range_list selections) {
    struct offsets offsets = offsets_new(source);
    struct size_range_list sels = {};
    EACH (s, selections)
        PUSH(&sels, offsets_range8(&offsets, *s));
    if (!sels.count)
        return (struct selection_selection){};
    size_t start = sels.at[0].start, end = sels.at[0].end;
    EACH (sel, sels) {
        if (sel->start < start)
            start = sel->start;
        if (sel->end > end)
            end = sel->end;
    }
    bool one = sels.count == 1;
    struct style_analysis a = style_analyze_selection(source, (struct size_range){start, end});
    struct u8_slice_block_block_ref_triple_list samples = {};
    EACH (sel, sels) {
        if (!one && slice_trim(slice_range(source, sel->start, sel->end)).length == 0)
            continue;
        EXTEND(&samples, selection_samples(source, *sel, &a, one));
    }
    if (!samples.count)
        return (struct selection_selection){.unavailable = one ? TEXT("") : ONE_RANGE};
    const struct u8_slice_block_block_ref_triple *first = &samples.at[0];
    const struct block_block *first_block = first->third;
    uint8_t flags = first->first;
    struct slice link = first->second;
    struct slice_option block_name = selection_block_kind_name(&first_block->kind);
    bool quoted = first_block->quote > 0;
    bool mixed = false;
    bool fenced = false;
    const uint8_t relevant = BOLD | ITALIC | CODE | STRIKE | MARKDOWN_LINK;
    EACH (sample, samples) {
        const struct block_block *block = sample->third;
        if (!block_kind_equal(&block->kind, &first_block->kind) || block->quote != first_block->quote) {
            struct slice_option name = selection_block_kind_name(&block->kind);
            bool q = block->quote > 0;
            mixed |= !slice_option_equal(block_name, name) || quoted != q;
            if (!slice_option_equal(block_name, name))
                block_name = (struct slice_option){};
            quoted &= q;
        }
        fenced |= block->kind.kind == BLOCK_KIND_CODE || block->kind.kind == BLOCK_KIND_FENCE;
        mixed |= ((flags ^ sample->first) & relevant) != 0 || !slice_equal(sample->second, link);
        flags &= sample->first;
        if (!slice_equal(sample->second, link))
            link = (struct slice){};
    }
    struct builder formats = {};
    bool any = false;
    selection_add_format(&formats, &any, (flags & BOLD) != 0, TEXT("bold"));
    selection_add_format(&formats, &any, (flags & ITALIC) != 0, TEXT("italic"));
    selection_add_format(&formats, &any, (flags & CODE) != 0, TEXT("code"));
    selection_add_format(&formats, &any, (flags & STRIKE) != 0, TEXT("strike"));
    selection_add_format(&formats, &any, (flags & MARKDOWN_LINK) != 0, TEXT("link"));
    selection_add_format(&formats, &any, block_name.some, block_name.value);
    selection_add_format(&formats, &any, quoted, TEXT("quote"));
    struct slice unavailable;
    if (one)
        unavailable = fenced ? UNAVAILABLE_IN_CODE : TEXT("");
    else if (fenced)
        unavailable = format("bold italic code strike {}", ONE_RANGE);
    else
        unavailable = ONE_RANGE;
    return (struct selection_selection){
        .formats = built(&formats),
        .mixed = mixed,
        .link = link,
        .unavailable = unavailable,
    };
}
