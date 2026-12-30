// sdui/wire/src/math_layout.rs and sdui/host/src/leaf_scene.rs (LLP 1210.000 D6.1)
#include "../base/flags.h"
#if EXACT_SDUI
#include "math-layout.h"
#include "vector.h"

enum { MATH_DEPTH = 12, MATH_NODES = 256, MATH_BYTES = 16384, MATRIX_DIM = 32 };
enum { ROW, IDENT, NUMBER, OP, TEXT_RUN, FRAC, SQRT, SUP, SUB, SUBSUP, DELIMITED, MATRIX };

struct rule {
    float thickness;
    uint8_t count;
    struct point_xy {
        float x, y;
    } points[4];
};
LIST(math_rules, struct rule);

struct layout {
    float width, height, baseline;
    struct sdui_text_runs runs;
    struct math_rules rules;
};
LIST(layout_list, struct layout);

struct math_reader {
    struct leaf_reader wire;
    float root;
    bool bold;
    unsigned nodes;
};

static float units(uint32_t ch) {
    if (is_whitespace(ch))
        return 0.30f;
    switch (ch) {
    case 'i': case 'l': case '1': case '|': case '.': case ',': case ':': case ';':
    case '(': case ')': case '[': case ']':
        return 0.36f;
    case 'm': case 'w': case 'M': case 'W': case 0x2211: case 0x222b: case 0xb1: case 0xd7:
        return 0.82f;
    case '+': case '-': case 0x2212: case '=': case '<': case '>': case 0x2264:
    case 0x2265: case 0x2260: case '/':
        return 0.62f;
    default:
        return is_ascii_upper(ch) ? 0.68f : 0.56f;
    }
}

static struct layout glyphs(struct slice text, float font, bool bold, bool op) {
    float advance = 0;
    for (uint32_t i = 0; i < text.length;)
        advance += units(next_code_point(text, &i));
    float width = fmaxf(advance * font * (bold ? 1.08f : 1.0f), font * 0.30f);
    float ascent = font * 0.82f;
    float height = ascent + font * 0.24f;
    float pad = op ? font * 0.12f : 0;
    struct layout result = {.width = width + 2 * pad, .height = height, .baseline = ascent};
    PUSH(&result.runs, (struct sdui_text_run){pad, 0, width, height, font, bold ? SDUI_LEAF_BOLD : 0, text});
    return result;
}

static void shift(struct layout *layout, float x, float y) {
    EACH (run, layout->runs) {
        run->x += x;
        run->y += y;
    }
    EACH (rule, layout->rules) {
        for (uint8_t i = 0; i < rule->count; i++) {
            rule->points[i].x += x;
            rule->points[i].y += y;
        }
    }
}

static void place(struct layout *out, struct layout child, float x, float y) {
    shift(&child, x, y);
    EXTEND(&out->runs, child.runs);
    EXTEND(&out->rules, child.rules);
}

static void row(struct layout *out, struct layout_list parts, float font, float gap) {
    if (!parts.count) {
        out->height = font;
        out->baseline = font * 0.8f;
        return;
    }
    float descent = 0;
    EACH (part, parts) {
        out->baseline = fmaxf(out->baseline, part->baseline);
        descent = fmaxf(descent, part->height - part->baseline);
    }
    out->height = out->baseline + descent;
    EACH (part, parts) {
        if (part != parts.at)
            out->width += gap * 0.5f;
        place(out, *part, out->width, out->baseline - part->baseline);
        out->width += part->width;
    }
}

static int32_t read_box(struct math_reader *m, unsigned depth, float font, struct layout *out);

static int32_t matrix(struct math_reader *m, unsigned depth, float font, struct layout *out) {
    uint16_t count = leaf_word(&m->wire);
    if (count > MATRIX_DIM)
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    struct layout_list rows[MATRIX_DIM] = {};
    float widths[MATRIX_DIM] = {}, heights[MATRIX_DIM] = {};
    uint16_t cols = 0;
    for (unsigned i = 0; i < count; i++) {
        uint16_t n = leaf_word(&m->wire);
        if (n > MATRIX_DIM)
            return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
        if (n > cols)
            cols = n;
        for (unsigned j = 0; j < n; j++) {
            struct layout child = {};
            int32_t code = read_box(m, depth + 1, font, &child);
            if (code)
                return code;
            widths[j] = fmaxf(widths[j], child.width);
            heights[i] = fmaxf(heights[i], child.height);
            PUSH(&rows[i], child);
        }
    }
    if (m->wire.failed)
        return EXACT_SDUI_ERR_INVALID_DATA;
    float col_gap = font * 0.5f, row_gap = font * 0.35f;
    float y = 0;
    for (unsigned i = 0; i < count; i++) {
        float x = 0;
        for (uint32_t j = 0; j < rows[i].count; j++) {
            struct layout child = rows[i].at[j];
            place(out, child, x + (widths[j] - child.width) * 0.5f,
                  y + (heights[i] - child.height) * 0.5f);
            x += widths[j] + col_gap;
        }
        y += heights[i] + row_gap;
        out->height += heights[i];
    }
    for (unsigned j = 0; j < cols; j++)
        out->width += widths[j];
    if (cols)
        out->width += col_gap * (cols - 1);
    if (count)
        out->height += row_gap * (count - 1);
    out->baseline = out->height * 0.5f;
    return EXACT_SDUI_OK;
}

static void fraction(struct layout *out, struct layout a, struct layout b, float font, float gap, float t) {
    out->width = fmaxf(a.width, b.width) + 2 * (font * 0.14f);
    float bar = a.height + gap;
    float y = bar + t + gap;
    out->height = y + b.height;
    out->baseline = bar + font * 0.25f;
    place(out, a, (out->width - a.width) * 0.5f, 0);
    place(out, b, (out->width - b.width) * 0.5f, y);
    float mid = bar + t * 0.5f;
    PUSH(&out->rules, (struct rule){t, 2, {{0, mid}, {out->width, mid}}});
}

static void radical(struct layout *out, struct layout body, const struct layout *index,
                    float font, float gap, float t) {
    float hook = fmaxf(font * 0.55f, 8);
    float before = index ? index->width + gap * 0.5f : 0;
    float x = before + hook + gap * 0.5f;
    float top = t + gap;
    out->width = x + body.width + gap * 0.5f;
    out->height = top + body.height;
    out->baseline = top + body.baseline;
    if (index)
        place(out, *index, 0, 0);
    place(out, body, x, top);
    PUSH(&out->rules, (struct rule){
        t, 4, {{before, out->height * 0.55f}, {before + hook * 0.45f, out->height - t},
               {before + hook, t * 0.5f}, {out->width, t * 0.5f}}});
}

static void scripts(struct layout *out, uint8_t tag, struct layout base, struct layout first,
                    struct layout second, float gap) {
    float x = base.width + gap * 0.35f;
    if (tag == SUBSUP) {
        // The wire carries the subscript first. Text overlays are emitted from the top down.
        float below = second.height + gap;
        float h = below + first.height;
        float y = fmaxf((h - base.height) * 0.5f, 0);
        out->width = x + fmaxf(second.width, first.width);
        out->height = fmaxf(h, y + base.height);
        out->baseline = y + base.baseline;
        place(out, base, 0, y);
        place(out, second, x, 0);
        place(out, first, x, below);
    } else {
        float lift = tag == SUP ? fmaxf(first.height * 0.55f, gap) : 0;
        float drop = tag == SUB ? fmaxf(base.baseline * 0.65f, 0) : 0;
        out->width = x + first.width;
        out->height = fmaxf(lift + base.height, drop + first.height);
        out->baseline = lift + base.baseline;
        place(out, base, 0, lift);
        place(out, first, x, drop);
    }
}

// A box owns its children, so they can be laid out as the bounded AST is read.
static int32_t read_box(struct math_reader *m, unsigned depth, float font, struct layout *out) {
    if (depth > MATH_DEPTH)
        return EXACT_SDUI_ERR_INVALID_DATA;
    if (++m->nodes > MATH_NODES)
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    uint8_t tag = leaf_byte(&m->wire);
    if (m->wire.failed || tag > MATRIX)
        return EXACT_SDUI_ERR_INVALID_DATA;
    float gap = fmaxf(font * 0.14f, 1.5f);
    float t = fmaxf(1, fminf(font * 0.06f, 8));
    float script = fmaxf(font * 0.72f, m->root * 0.5f);
    if (tag >= IDENT && tag <= TEXT_RUN) {
        struct slice text = leaf_label(&m->wire);
        if (m->wire.failed)
            return EXACT_SDUI_ERR_INVALID_DATA;
        *out = glyphs(text, font, m->bold, tag == OP);
    } else if (tag == MATRIX) {
        return matrix(m, depth, font, out);
    } else if (tag == ROW || tag == DELIMITED) {
        struct layout_list parts = {};
        struct slice close = {};
        uint16_t count = 1;
        if (tag == DELIMITED) {
            struct slice open = leaf_label(&m->wire);
            close = leaf_label(&m->wire);
            if (m->wire.failed)
                return EXACT_SDUI_ERR_INVALID_DATA;
            PUSH(&parts, glyphs(open, font, m->bold, true));
        } else {
            count = leaf_word(&m->wire);
            if (count > MATH_NODES)
                return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
        }
        for (uint16_t i = 0; i < count; i++) {
            struct layout part = {};
            int32_t code = read_box(m, depth + 1, font, &part);
            if (code)
                return code;
            PUSH(&parts, part);
        }
        if (tag == DELIMITED)
            PUSH(&parts, glyphs(close, font, m->bold, true));
        row(out, parts, font, gap);
    } else {
        bool index = tag == SQRT && leaf_byte(&m->wire) != 0;
        float size = tag == FRAC ? fmaxf(font * 0.88f, m->root * 0.55f) : font;
        struct layout a = {}, b = {}, c = {};
        int32_t code = read_box(m, depth + 1, size, &a);
        if (!code && (tag != SQRT || index))
            code = read_box(m, depth + 1, tag == FRAC ? size : script, &b);
        if (!code && tag == SUBSUP)
            code = read_box(m, depth + 1, script, &c);
        if (code)
            return code;
        if (tag == FRAC)
            fraction(out, a, b, font, gap, t);
        else if (tag == SQRT)
            radical(out, a, index ? &b : nullptr, font, gap, t);
        else
            scripts(out, tag, a, b, c, gap);
    }
    return m->wire.failed ? EXACT_SDUI_ERR_INVALID_DATA : EXACT_SDUI_OK;
}

int32_t sdui_layout_math(struct slice ast, float font, bool bold, struct sdui_leaf *scene) {
    if (!isfinite(font) || font <= 0)
        return EXACT_SDUI_ERR_INVALID_DATA;
    if (ast.length > MATH_BYTES)
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    font = fmaxf(10, fminf(106, font));
    struct math_reader reader = {.wire.rest = ast, .root = font, .bold = bold};
    struct layout layout = {};
    int32_t code = read_box(&reader, 0, font, &layout);
    if (code)
        return code;
    if (reader.wire.rest.length)
        return EXACT_SDUI_ERR_INVALID_DATA;
    shift(&layout, 8, 8);
    float width = fmaxf(layout.width + 16, 24), height = fmaxf(layout.height + 16, 24);
    struct leaf_vector record = {};
    EACH (rule, layout.rules) {
        struct record_geometry path = {.kind = RECORD_GEOMETRY_PATH};
        for (unsigned i = 0; i < rule->count; i++)
            leaf_line(&path.path, rule->points[i].x, rule->points[i].y);
        sdui_vector_shape(&record, path, 0x0f172aff, 0xf8fafcff, fmaxf(1, rule->thickness));
    }
    struct u8_list wire;
    if (!sdui_vector_encode(&record, width, height, TEXT("Math expression"), &wire))
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    *scene = (struct sdui_leaf){width, height, text_of_bytes(wire), layout.runs};
    return EXACT_SDUI_OK;
}

int32_t sdui_diagram_labels(struct slice bytes, struct sdui_leaf *scene) {
    if (bytes.length > MATH_BYTES)
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    if (bytes.length < 14 || !slice_starts(bytes, TEXT("DGL1")))
        return EXACT_SDUI_ERR_INVALID_DATA;
    struct leaf_reader r = {.rest = slice_from(bytes, 4)};
    scene->width = leaf_float(&r);
    scene->height = leaf_float(&r);
    if (r.failed || scene->width <= 0 || scene->height <= 0)
        return EXACT_SDUI_ERR_INVALID_DATA;
    uint16_t count = leaf_word(&r);
    if (count > 256)
        return EXACT_SDUI_ERR_BUDGET_EXCEEDED;
    for (unsigned i = 0; i < count; i++) {
        struct sdui_text_run label = {.font = 12, .flags = SDUI_LEAF_CENTERED};
        label.x = leaf_float(&r);
        label.y = leaf_float(&r);
        label.width = leaf_float(&r);
        label.height = leaf_float(&r);
        label.text = leaf_label(&r);
        if (r.failed || label.width < 0 || label.height < 0)
            return EXACT_SDUI_ERR_INVALID_DATA;
        PUSH(&scene->runs, label);
    }
    return r.rest.length ? EXACT_SDUI_ERR_INVALID_DATA : EXACT_SDUI_OK;
}
#endif
