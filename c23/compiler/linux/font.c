// host/linux/src/font.rs and paint/words.rs, using the strike from host/linux/build.rs.
#include "font.h"
#include "glyphs.h"

static uint32_t pixels(float length) {
    if (!isfinite(length) || length <= 0)
        return 0;
    return length >= (float)UINT32_MAX ? UINT32_MAX : (uint32_t)roundf(length);
}

static uint32_t scale_of(float size) {
    uint32_t scale = pixels(size / LINUX_FONT_SIZE);
    return scale ? scale : 1;
}

struct paragraph_lines {
    uint32_t limit;
    uint64_t count, widest;
    struct linux_label label;
    uint32_t scale;
    void (*ink)(void *, int64_t, int64_t, uint32_t);
    void *context;
};

static void emit_line(struct paragraph_lines *lines, struct slice text, uint64_t width) {
    if (width > lines->widest)
        lines->widest = width;
    if (lines->ink) {
        const struct linux_label *label = &lines->label;
        int64_t left = label->rect.x;
        int64_t top = (int64_t)label->rect.y + (int64_t)lines->count * GLYPH_LINE * lines->scale;
        int64_t spare = (int64_t)label->rect.w - (int64_t)width * lines->scale;
        if (spare > 0)
            left += label->alignment == 2 ? spare / 2 : label->alignment == 3 ? spare : 0;
        for (uint32_t i = 0; i < text.length; ++i) {
            const struct glyph *glyph = &glyphs[text.at[i] - ' '];
            for (int y = 0; y < GLYPH_LINE; ++y) {
                uint16_t row = glyph->rows[y];
                for (int x = 0; row; ++x, row <<= 1)
                    if (row & 0x8000)
                        lines->ink(lines->context, left + (int64_t)x * lines->scale,
                                   top + (int64_t)y * lines->scale, lines->scale);
            }
            left += (int64_t)glyph->advance * lines->scale;
        }
    }
    ++lines->count;
}

// The last glyph's trailing space is outside the measured ink.
static uint64_t span(uint64_t end, uint64_t start) {
    return end > start ? end - start - 1 : 0;
}

static void wrap(struct paragraph_lines *lines, struct slice text, bool preserve) {
    uint32_t start = 0, word = 0;
    uint64_t origin = 0, pen = 0, ink = 0, next = 0, last = 0;
    for (uint32_t i = 0; i < text.length; ++i) {
        if (i && text.at[i - 1] == ' ') {
            word = i;
            next = pen;
            last = ink;
        }
        pen += glyphs[text.at[i] - ' '].advance;
        if (text.at[i] != ' ')
            ink = pen;
        if (word > start && span(ink, origin) > lines->limit) {
            emit_line(lines, slice_range(text, start, preserve ? word : word - 1), span(last, origin));
            start = word;
            origin = next;
        }
    }
    emit_line(lines, slice_from(text, start), span(ink, origin));
}

// ParagraphFacts::lines normalizes spaces before measuring or drawing. A missing glyph measures
// as a question mark, but a headless render must report it instead of painting a substitution.
static bool each_line(struct paragraph_lines *lines, struct slice text, enum white_space space) {
    if (space == WHITE_SPACE_NOWRAP || space == WHITE_SPACE_PRE)
        lines->limit = UINT32_MAX;
    bool preserve = white_space_preserves(space);
    bool breaks = preserve || space == WHITE_SPACE_PRE_LINE;
    bool valid = true, pending_space = false;
    struct builder part = {};
    for (uint32_t at = 0; at < text.length;) {
        uint32_t cp = next_code_point(text, &at);
        if (breaks && cp == '\n') {
            wrap(lines, built(&part), preserve);
            part.length = 0;
            pending_space = false;
            continue;
        }
        if (!preserve && is_ascii_space(cp)) {
            pending_space = part.length != 0;
            continue;
        }
        if (pending_space) {
            put_byte(&part, ' ');
            pending_space = false;
        }
        if (cp < ' ' || cp > '~') {
            valid = false;
            cp = '?';
        }
        put_byte(&part, (char)cp);
    }
    wrap(lines, built(&part), preserve);
    builder_free(&part);
    return valid;
}

struct scene_metrics linux_measure(void *, const struct text_measure_request *request) {
    struct text_run_list runs = request->runs;
    uint32_t scale = runs.count ? scale_of(runs.at[0].style.font_size) : 1;
    struct builder joined = {};
    if (runs.count > 1)
        EACH (run, runs)
            put(&joined, run->text);
    struct slice text = runs.count == 1 ? runs.at[0].text : built(&joined);
    struct paragraph_lines lines = {.limit = UINT32_MAX};
    if (request->width.kind == AXIS_OFFER_DEFINITE)
        lines.limit = pixels(request->width.definite) / scale;
    else if (request->width.kind == AXIS_OFFER_MIN_CONTENT)
        lines.limit = 0;
    each_line(&lines, text, request->paragraph.white_space);
    builder_free(&joined);
    return scene_metrics_new((float)((double)lines.widest * scale),
                             (float)((double)lines.count * GLYPH_LINE * scale),
                             (float)((double)GLYPH_ASCENT * scale));
}

bool linux_label_lines(struct linux_label label,
                       void (*ink)(void *, int64_t, int64_t, uint32_t), void *context) {
    uint32_t scale = scale_of(label.size);
    struct paragraph_lines lines = {
        .limit = label.width / scale, .label = label, .scale = scale, .ink = ink, .context = context};
    return each_line(&lines, label.text, label.space);
}
