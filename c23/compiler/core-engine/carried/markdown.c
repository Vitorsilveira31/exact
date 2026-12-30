// engine/core-engine/src/carried/markdown.rs
#include "../core-engine.h"

#if EXACT_MARKDOWN_RUNS && EXACT_INLINE_ATOMS
// markdown.rs:5-25
struct owned_text_run_list markdown_runs(struct markdown_pieces_piece_list pieces,
                                         const struct computed_style *style) {
    struct owned_text_run_list runs = markdown_styled(pieces, style);
    // Clearing the runs restores the source. A lone opening fence displays nothing.
    if (!runs.count) {
        struct font_size font = points_font_size(LAYOUT_KIND_TEXT, style);
        struct owned_text_run run = {
            .size = fmaxf(font_size_points(font), 1.0f),
            .weight = font.weight,
            .leading = font_size_leading(font),
        };
        PUSH(&runs, run);
    }
    return runs;
}
#endif

#if EXACT_MARKDOWN_RUNS && !EXACT_INLINE_ATOMS
// markdown.rs:5-25
struct owned_text_run_list markdown_runs(struct slice text, const struct computed_style *style) {
    struct owned_text_run_list runs = markdown_styled(pieces(text), style);
    // Clearing the runs restores the source. A lone opening fence displays nothing.
    if (!runs.count) {
        struct font_size font = points_font_size(LAYOUT_KIND_TEXT, style);
        struct owned_text_run run = {
            .size = fmaxf(font_size_points(font), 1.0f),
            .weight = font.weight,
            .leading = font_size_leading(font),
        };
        PUSH(&runs, run);
    }
    return runs;
}
#endif

#if EXACT_MARKDOWN_RUNS
// markdown.rs:27-64
struct owned_text_run_list markdown_styled(struct markdown_pieces_piece_list pieces,
                                           const struct computed_style *style) {
    struct font_size font = points_font_size(LAYOUT_KIND_TEXT, style);
    struct typography_rows typography = computed_style_typography(style);
    struct white_space_option authored = white_space_from_wire(typography.whitespace);
    uint8_t whitespace =
        viewport_text_white_space(false, true, authored.some ? authored.value : WHITE_SPACE_NORMAL);
    uint8_t decorations = runs_run_decorations(style);
    struct owned_text_run_list runs = {};
    EACH (piece, pieces) {
        struct text_face face = font.face;
        if (piece->mono)
            face.family = 6;
        if (piece->italic)
            face.slant = 1;
        struct owned_text_run run = {
            .text = piece->text,
            // Match the minimum point size in resolveMacFont.
            .size = fmaxf(font_size_points(font) * piece->scale, 1.0f),
            .weight = piece->weight == 0 ? font.weight : piece->weight,
            .face = face,
            .leading = font_size_leading(font),
            .whitespace = whitespace,
            .letter_spacing = bits_float(typography.spacing),
            .overflow_wrap = typography.overflow_wrap,
            .decorations = (uint8_t)(decorations | (piece->strike ? 2 : 0)),
            .color_rgba = 0,
            .language = typography.language,
        };
        PUSH(&runs, run);
    }
    return runs;
}
#endif

#if EXACT_MARKDOWN_RUNS && EXACT_MARKDOWN_LABELS
static const struct side *markdown_runs_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_MARKDOWN_RUNS)
            return side;
    }
    UNREACHABLE("no side table holds Markdown runs");
}

// The little-endian bytes of a `u32` field of a run's wire layout.
static void markdown_put_u32(uint8_t *bytes, size_t offset, uint32_t value) {
    for (size_t i = 0; i < 4; i++)
        bytes[offset + i] = (uint8_t)(value >> (8 * i));
}
#endif

#if EXACT_MARKDOWN_RUNS && EXACT_MARKDOWN_LABELS && EXACT_INLINE_ATOMS
// markdown.rs:67-114
bool markdown_publish(struct markdown_pieces_piece_list pieces, const struct core_session *core,
                      struct slot_id id, uint32_t node, struct scene_sides *sides, struct pills pills,
                      struct slice *out, struct slice *error) {
    const struct computed_style *style = core_session_computed_style(core, id);
    if (!style) {
        *error = TEXT("missing Markdown text style");
        return false;
    }
    enum hyphens hyphens = viewport_paragraph_hyphens(computed_style_typography(style).hyphens);
    struct builder text = {};
    struct u8_list wire = {};
    struct owned_text_run_list runs = markdown_styled(pieces, style);
    EACH (run, runs) {
        struct slice shown = hyphens_shown(hyphens, run->text);
        pills_run(&pills, run->size, shown);
        if (!shown.length)
            continue;
        uint32_t length = utf16_length(shown);
        uint8_t bytes[MARKDOWN_RUN_LAYOUT_SIZE] = {};
        markdown_put_u32(bytes, MARKDOWN_RUN_OFFSET_LENGTH, length);
        markdown_put_u32(bytes, MARKDOWN_RUN_OFFSET_SIZE, float_bits(run->size));
        markdown_put_u32(bytes, MARKDOWN_RUN_OFFSET_WEIGHT, run->weight);
        markdown_put_u32(bytes, MARKDOWN_RUN_OFFSET_FAMILY, run->face.family);
        markdown_put_u32(bytes, MARKDOWN_RUN_OFFSET_SLANT, run->face.slant);
        markdown_put_u32(bytes, MARKDOWN_RUN_OFFSET_NUMERIC, run->face.numeric);
        markdown_put_u32(bytes, MARKDOWN_RUN_OFFSET_DECORATION, run->decorations);
        for (size_t i = 0; i < sizeof bytes; i++)
            PUSH(&wire, bytes[i]);
        put(&text, shown);
    }
    if (wire.count) {
        struct slice encoded = pills_finish(pills, exgl_encode_base64(wire));
        struct scene_markdown_runs row = scene_markdown_runs_new(node);
        publication_insert(markdown_runs_side(), sides, &row, encoded);
    }
    *out = built(&text);
    return true;
}
#endif

#if EXACT_MARKDOWN_RUNS && EXACT_MARKDOWN_LABELS && !EXACT_INLINE_ATOMS
// markdown.rs:67-114
bool markdown_publish(struct markdown_pieces_piece_list pieces, const struct core_session *core,
                      struct slot_id id, uint32_t node, struct scene_sides *sides, struct slice *out,
                      struct slice *error) {
    const struct computed_style *style = core_session_computed_style(core, id);
    if (!style) {
        *error = TEXT("missing Markdown text style");
        return false;
    }
    enum hyphens hyphens = viewport_paragraph_hyphens(computed_style_typography(style).hyphens);
    struct builder text = {};
    struct u8_list wire = {};
    struct owned_text_run_list runs = markdown_styled(pieces, style);
    EACH (run, runs) {
        struct slice shown = hyphens_shown(hyphens, run->text);
        if (!shown.length)
            continue;
        uint32_t length = utf16_length(shown);
        uint8_t bytes[MARKDOWN_RUN_LAYOUT_SIZE] = {};
        markdown_put_u32(bytes, MARKDOWN_RUN_OFFSET_LENGTH, length);
        markdown_put_u32(bytes, MARKDOWN_RUN_OFFSET_SIZE, float_bits(run->size));
        markdown_put_u32(bytes, MARKDOWN_RUN_OFFSET_WEIGHT, run->weight);
        markdown_put_u32(bytes, MARKDOWN_RUN_OFFSET_FAMILY, run->face.family);
        markdown_put_u32(bytes, MARKDOWN_RUN_OFFSET_SLANT, run->face.slant);
        markdown_put_u32(bytes, MARKDOWN_RUN_OFFSET_NUMERIC, run->face.numeric);
        markdown_put_u32(bytes, MARKDOWN_RUN_OFFSET_DECORATION, run->decorations);
        for (size_t i = 0; i < sizeof bytes; i++)
            PUSH(&wire, bytes[i]);
        put(&text, shown);
    }
    if (wire.count) {
        struct slice encoded = exgl_encode_base64(wire);
        struct scene_markdown_runs row = scene_markdown_runs_new(node);
        publication_insert(markdown_runs_side(), sides, &row, encoded);
    }
    *out = built(&text);
    return true;
}
#endif
