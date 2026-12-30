// markdown/src/pieces.rs
#include "markdown.h"

static bool pieces_can_merge(const struct markdown_pieces_piece *last, float scale, uint16_t weight,
                             bool italic, bool mono, bool strike, struct slice href, enum pieces_role role,
                             float indent, bool hang, struct range_option source);

// pieces.rs:103-105
struct markdown_pieces_piece markdown_pieces_piece_glyph(struct slice text, enum pieces_role role) {
    return markdown_pieces_piece_glyph_owned(text, role);
}

// pieces.rs:107-122
struct markdown_pieces_piece markdown_pieces_piece_glyph_owned(struct slice text, enum pieces_role role) {
    return (struct markdown_pieces_piece){
        .text = text,
        .scale = 1.0f,
        .role = role,
    };
}

// pieces.rs:126-156
static bool pieces_can_merge(const struct markdown_pieces_piece *last, float scale, uint16_t weight,
                             bool italic, bool mono, bool strike, struct slice href, enum pieces_role role,
                             float indent, bool hang, struct range_option source) {
    return last->scale == scale && last->weight == weight && last->italic == italic && last->mono == mono
           && last->strike == strike && slice_equal(last->href, href) && last->role == role
           && last->indent == indent && !last->hang && !hang && !last->atom
           && last->source.some == source.some
           && (!last->source.some || !source.some || last->source.value.end == source.value.start);
}

// pieces.rs:158-183
void pieces_push_piece(struct markdown_pieces_piece_list *out, struct markdown_pieces_piece p) {
    if (!p.atom && out->count) {
        struct markdown_pieces_piece *last = &out->at[out->count - 1];
        if (pieces_can_merge(last, p.scale, p.weight, p.italic, p.mono, p.strike, p.href, p.role, p.indent,
                             p.hang, p.source)) {
            last->text = format("{}{}", last->text, p.text);
            if (last->source.some && p.source.some)
                last->source.value.end = p.source.value.end;
            return;
        }
    }
    PUSH(out, p);
}

// pieces.rs:185-208
void pieces_push_newline(struct markdown_pieces_piece_list *out, float indent, float scale) {
    if (out->count) {
        struct markdown_pieces_piece *last = &out->at[out->count - 1];
        if (pieces_can_merge(last, scale, 0, false, false, false, (struct slice){}, PIECES_ROLE_INK, indent,
                             false, (struct range_option){})) {
            last->text = format("{}\n", last->text);
            return;
        }
    }
    struct markdown_pieces_piece p = markdown_pieces_piece_glyph(TEXT("\n"), PIECES_ROLE_INK);
    p.scale = scale;
    p.indent = indent;
    PUSH(out, p);
}

// pieces.rs:212-304
void pieces_push_text_run(struct markdown_pieces_piece_list *out, struct slice raw, struct slice bars,
                          bool list, bool mono, float scale, uint16_t weight, enum pieces_role role,
                          float indent, const struct size_range_u8_slice_triple *span,
                          struct range source_range, bool apart) {
    uint8_t flags = span ? span->second : 0;
    float p_scale = scale * (flags & CODE ? 0.92f : 1.0f);
    uint16_t p_weight = flags & BOLD ? 700 : weight;
    bool p_italic = flags & ITALIC;
    bool p_mono = mono || flags & CODE;
    bool p_strike = flags & STRIKE;
    struct slice p_href = flags & MARKDOWN_LINK && span ? span->third : (struct slice){};
    enum pieces_role p_role = flags & MARKDOWN_LINK ? PIECES_ROLE_LINK
                              : flags & CODE        ? PIECES_ROLE_CODE
                              : flags & MARKER      ? PIECES_ROLE_MARKER
                                                    : role;
    bool needs_join = !mono && slice_contains(raw, TEXT("\n"));
    if (!needs_join && !apart && out->count) {
        struct markdown_pieces_piece *last = &out->at[out->count - 1];
        if (pieces_can_merge(last, p_scale, p_weight, p_italic, p_mono, p_strike, p_href, p_role, indent,
                             false, (struct range_option){true, source_range})) {
            last->text = format("{}{}", last->text, raw);
            if (last->source.some)
                last->source.value.end = source_range.end;
            return;
        }
    }
    struct slice text = raw;
    if (needs_join) {
        struct slice lead = list ? (struct slice){} : bars;
        struct slice_list lines = slice_split(raw, TEXT("\n"));
        struct builder b = {};
        put(&b, lines.at[0]);
        for (uint32_t i = 1; i < lines.count; i++) {
            put(&b, TEXT("\n"));
            put(&b, lead);
            put(&b, slice_trim_start(lines.at[i]));
        }
        text = built(&b);
    }
    struct markdown_pieces_piece piece = {
        .text = text,
        .scale = p_scale,
        .weight = p_weight,
        .italic = p_italic,
        .mono = p_mono,
        .strike = p_strike,
        .href = p_href,
        .role = p_role,
        .source = {true, source_range},
        .indent = indent,
    };
    if (apart)
        PUSH(out, piece);
    else
        pieces_push_piece(out, piece);
}

// pieces.rs:310-316
// A nested list's marker is the browser's UA sheet choice: disc, circle, then square. No system face
// has the square, so it is drawn at three quarters.
struct slice_f32_pair pieces_bullet(size_t depth) {
    if (depth == 0)
        return (struct slice_f32_pair){TEXT("• "), 1.0f};
    if (depth == 1)
        return (struct slice_f32_pair){TEXT("◦ "), 1.0f};
    return (struct slice_f32_pair){TEXT("▪ "), 0.75f};
}

// pieces.rs:319-327
float pieces_heading_scale(uint8_t level) {
    switch (level) {
    case 1:
        return 1.6f;
    case 2:
        return 1.4f;
    case 3:
        return 1.2f;
    case 4:
        return 1.1f;
    default:
        return 1.0f;
    }
}

// pieces.rs:332-336
void pieces_advance_ranges_atoms_found(struct atoms_found_list *ranges, size_t at,
                                       struct size_range (*bounds)(const struct atoms_found *)) {
    while (ranges->count && bounds(&ranges->at[0]).end <= at)
        *ranges = SUBLIST(*ranges, 1, ranges->count);
}

// pieces.rs:332-336
void pieces_advance_ranges_size_range(struct size_range_list *ranges, size_t at,
                                      struct size_range (*bounds)(struct size_range)) {
    while (ranges->count && bounds(ranges->at[0]).end <= at)
        *ranges = SUBLIST(*ranges, 1, ranges->count);
}

// pieces.rs:332-336
void pieces_advance_ranges_size_range_replacement_pair(
    struct size_range_replacement_pair_list *ranges, size_t at,
    struct size_range (*bounds)(const struct size_range_replacement_pair *)) {
    while (ranges->count && bounds(&ranges->at[0]).end <= at)
        *ranges = SUBLIST(*ranges, 1, ranges->count);
}

// pieces.rs:332-336
void pieces_advance_ranges_size_range_scalar_pair(
    struct size_range_scalar_pair_list *ranges, size_t at,
    struct size_range (*bounds)(struct size_range_scalar_pair)) {
    while (ranges->count && bounds(ranges->at[0]).end <= at)
        *ranges = SUBLIST(*ranges, 1, ranges->count);
}

// pieces.rs:332-336
void pieces_advance_ranges_size_range_u8_slice_triple(
    struct size_range_u8_slice_triple_list *ranges, size_t at,
    struct size_range (*bounds)(const struct size_range_u8_slice_triple *)) {
    while (ranges->count && bounds(&ranges->at[0]).end <= at)
        *ranges = SUBLIST(*ranges, 1, ranges->count);
}

// pieces.rs:338-342
struct atoms_found_list pieces_block_ranges_atoms_found(
    struct atoms_found_list *pending, struct size_range block,
    struct size_range (*bounds)(const struct atoms_found *)) {
    pieces_advance_ranges_atoms_found(pending, block.start, bounds);
    struct atoms_found_list remaining = *pending;
    uint32_t n = 0;
    while (n < remaining.count && bounds(&remaining.at[n]).start < block.end)
        n++;
    return SUBLIST(remaining, 0, n);
}

// pieces.rs:338-342
struct size_range_list pieces_block_ranges_size_range(struct size_range_list *pending,
                                                      struct size_range block,
                                                      struct size_range (*bounds)(struct size_range)) {
    pieces_advance_ranges_size_range(pending, block.start, bounds);
    struct size_range_list remaining = *pending;
    uint32_t n = 0;
    while (n < remaining.count && bounds(remaining.at[n]).start < block.end)
        n++;
    return SUBLIST(remaining, 0, n);
}

// pieces.rs:338-342
struct size_range_replacement_pair_list pieces_block_ranges_size_range_replacement_pair(
    struct size_range_replacement_pair_list *pending, struct size_range block,
    struct size_range (*bounds)(const struct size_range_replacement_pair *)) {
    pieces_advance_ranges_size_range_replacement_pair(pending, block.start, bounds);
    struct size_range_replacement_pair_list remaining = *pending;
    uint32_t n = 0;
    while (n < remaining.count && bounds(&remaining.at[n]).start < block.end)
        n++;
    return SUBLIST(remaining, 0, n);
}

// pieces.rs:338-342
struct size_range_scalar_pair_list pieces_block_ranges_size_range_scalar_pair(
    struct size_range_scalar_pair_list *pending, struct size_range block,
    struct size_range (*bounds)(struct size_range_scalar_pair)) {
    pieces_advance_ranges_size_range_scalar_pair(pending, block.start, bounds);
    struct size_range_scalar_pair_list remaining = *pending;
    uint32_t n = 0;
    while (n < remaining.count && bounds(remaining.at[n]).start < block.end)
        n++;
    return SUBLIST(remaining, 0, n);
}

// pieces.rs:338-342
struct size_range_u8_slice_triple_list pieces_block_ranges_size_range_u8_slice_triple(
    struct size_range_u8_slice_triple_list *pending, struct size_range block,
    struct size_range (*bounds)(const struct size_range_u8_slice_triple *)) {
    pieces_advance_ranges_size_range_u8_slice_triple(pending, block.start, bounds);
    struct size_range_u8_slice_triple_list remaining = *pending;
    uint32_t n = 0;
    while (n < remaining.count && bounds(&remaining.at[n]).start < block.end)
        n++;
    return SUBLIST(remaining, 0, n);
}

// pieces.rs:348-361
struct slice pieces_spoken(struct markdown_pieces_piece_list pieces) {
    struct builder b = {};
    EACH (piece, pieces) {
        if (piece->atom && piece->atom->aria_label.length)
            put(&b, piece->atom->aria_label);
        else
            put(&b, piece->text);
    }
    return built(&b);
}

// pieces.rs:364-366
struct markdown_pieces_piece_list pieces(struct slice source) {
    return pieces_with(source, &(struct atoms){});
}

// pieces.rs:370-377
struct markdown_pieces_piece_list pieces_with(struct slice source, const struct atoms *atoms) {
    struct style_analysis analysis = style_analyze_for_pieces(source, atoms, false);
    return pieces_flatten(source, atoms, &analysis, false);
}
