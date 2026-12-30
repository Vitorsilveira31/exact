// markdown/src/style.rs
#include "markdown.h"

// style.rs:295-305
struct style_analysis style_analyze_selection(struct slice source, struct size_range sel) {
    return style_analyze(source, sel, (struct size_range_option){}, &(struct atoms){},
                         block_scan_with_selection(source, (struct size_range_option){true, sel}), true,
                         true);
}

// style.rs:307-317
struct style_analysis style_analyze_with(struct slice source, struct size_range_option reveal,
                                         const struct atoms *atoms) {
    return style_analyze(source, (struct size_range){0, source.length}, reveal, atoms, block_scan(source),
                         true, !atoms_is_empty(atoms));
}

// style.rs:581-583
struct styled style(struct slice source, struct range_option reveal) {
    return style_with(source, reveal, &(struct atoms){});
}

// style.rs:592-596
struct styled style_with(struct slice source, struct range_option reveal, const struct atoms *atoms) {
    struct offsets offsets = offsets_new(source);
    struct size_range_option revealed = {};
    if (reveal.some)
        revealed = (struct size_range_option){true, offsets_range8(&offsets, reveal.value)};
    struct style_analysis analysis = style_analyze_with(source, revealed, atoms);
    return style_styled(source, &offsets, analysis, atoms);
}

// Orders links by the start of their opener.
static int style_link_opens_first(void *context, const void *a, const void *b) {
    (void)context;
    const struct link_syntax *x = a, *y = b;
    if (x->open.start == y->open.start)
        return 0;
    return x->open.start < y->open.start ? -1 : 1;
}

// The paragraph style of a block: its `BlockKind` as the host draws it.
static struct paragraph_kind style_paragraph_kind(const struct block_block *b) {
    switch (b->kind.kind) {
    case BLOCK_KIND_BODY:
        return (struct paragraph_kind){.kind = PARAGRAPH_KIND_BODY};
    case BLOCK_KIND_HEADING:
        return (struct paragraph_kind){.kind = PARAGRAPH_KIND_HEADING, .heading = b->kind.heading};
    case BLOCK_KIND_BULLET:
        return (struct paragraph_kind){.kind = PARAGRAPH_KIND_BULLET};
    case BLOCK_KIND_ORDERED:
        return (struct paragraph_kind){.kind = PARAGRAPH_KIND_ORDERED};
    case BLOCK_KIND_TASK:
        return (struct paragraph_kind){.kind = PARAGRAPH_KIND_TASK, .task = b->kind.task};
    case BLOCK_KIND_RULE:
        return (struct paragraph_kind){.kind = PARAGRAPH_KIND_RULE};
    case BLOCK_KIND_FENCE:
        return (struct paragraph_kind){.kind = PARAGRAPH_KIND_FENCE};
    case BLOCK_KIND_CODE:
        return (struct paragraph_kind){.kind = PARAGRAPH_KIND_CODE, .code = b->lang};
    case BLOCK_KIND_FOOTNOTE_DEF:
        return (struct paragraph_kind){.kind = PARAGRAPH_KIND_FOOTNOTE};
    case BLOCK_KIND_TABLE:
        return (struct paragraph_kind){.kind = PARAGRAPH_KIND_TABLE};
    case BLOCK_KIND_EMBED:
        return (struct paragraph_kind){.kind = PARAGRAPH_KIND_EMBED};
    case BLOCK_KIND_IMAGE:
        return (struct paragraph_kind){.kind = PARAGRAPH_KIND_IMAGE};
    case BLOCK_KIND_VIDEO:
        return (struct paragraph_kind){.kind = PARAGRAPH_KIND_VIDEO};
    }
    UNREACHABLE("block kind");
}

// style.rs:617-711
struct styled style_styled(struct slice source, const struct offsets *offsets, struct style_analysis analysis,
                           const struct atoms *atoms) {
    // An editor shows a reference as written, so `analysis.references` is not drawn.
    // A link's label is scanned before the link, so an image in it comes first.
    struct link_syntax_list links = {};
    struct range_range_pair_list delimiters = {};
    bool has_atoms = analysis.atoms.count > 0;
    for (uint32_t i = 0; i < analysis.constructs.count; i++) {
        const struct construct *c = &analysis.constructs.at[i];
        if ((c->kind & (MARKDOWN_LINK | MARKDOWN_IMAGE)) != 0
            && slice_starts(slice_from(source, c->inner.end), TEXT("]("))
            && (!has_atoms || !style_in_atom(analysis.atoms, c->outer))) {
            PUSH(&links,
                 ((struct link_syntax){
                     .open = offsets_range16(offsets, (struct size_range){c->outer.start, c->inner.start}),
                     .close = offsets_range16(offsets, (struct size_range){c->inner.end, c->outer.end}),
                 }));
        }
        if ((c->kind & (BOLD | ITALIC | CODE | STRIKE)) != 0
            && (!has_atoms || !style_in_atom(analysis.atoms, c->outer))) {
            PUSH(&delimiters,
                 ((struct range_range_pair){
                     .first = offsets_range16(offsets, (struct size_range){c->outer.start, c->inner.start}),
                     .second = offsets_range16(offsets, (struct size_range){c->inner.end, c->outer.end}),
                 }));
        }
    }
    SORT_WITH(&links, style_link_opens_first, nullptr);
    struct style_paragraph_list paragraphs = {};
    EACH (b, analysis.blocks)
        PUSH(&paragraphs,
             ((struct style_paragraph){
                 .range = offsets_range16(offsets, b->range),
                 .content = offsets_to16(offsets, b->content.count ? b->content.at[0].start : b->range.end),
                 .kind = style_paragraph_kind(b),
                 .depth = b->depth,
                 .quote = b->quote,
             }));
    struct style_span_list spans = {};
    EACH (s, analysis.spans)
        PUSH(&spans, ((struct style_span){
                         .range = offsets_range16(offsets, s->first),
                         .style = s->second,
                         .href = s->third,
                     }));
    struct range_list hidden = {};
    EACH (r, analysis.hidden)
        PUSH(&hidden, offsets_range16(offsets, *r));
    struct style_replaced_list replaced = {};
    EACH (r, analysis.replaced)
        PUSH(&replaced, ((struct style_replaced){
                            .range = offsets_range16(offsets, r->first),
                            .with = r->second,
                        }));
    struct footnote_list footnotes = {};
    for (uint32_t n = 0; n < analysis.footnotes.count; n++) {
        const struct slice_size_range_list_size_range_option_triple *f = &analysis.footnotes.at[n];
        struct range_list references = {};
        EACH (r, f->second)
            PUSH(&references, offsets_range16(offsets, *r));
        struct range_option definition = {};
        if (f->third.some)
            definition = (struct range_option){true, offsets_range16(offsets, f->third.value)};
        PUSH(&footnotes, ((struct footnote){
                             .label = f->first,
                             .ordinal = n + 1,
                             .references = references,
                             .definition = definition,
                         }));
    }
    struct atoms_atom_list named = {};
    EACH (a, analysis.atoms)
        PUSH(&named, atoms_named(atoms, source, offsets, *a));
    return (struct styled){
        .paragraphs = paragraphs,
        .spans = spans,
        .hidden = hidden,
        .replaced = replaced,
        .footnotes = footnotes,
        .links = links,
        .delimiters = delimiters,
        .atoms = named,
    };
}
