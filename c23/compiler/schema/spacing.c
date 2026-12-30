// kernel/schema/src/spacing.rs
#include "schema.h"

const struct spacing_face SPACING_IOS = {
    .ascent = 0.95214844f, .descent = 0.24121094f, .capital = 0.70458984f, .whole_points = false};

static float spacing_face_text_height(struct spacing_face self, float size, float scale);
static float spacing_whole_pixels(float points, float scale);
static float spacing_face_apart(struct spacing_face self, float size, float scale);
static bool spacing_edge_rank(struct spacing_edge edge, float *size, struct f32_option *line);
static bool spacing_rank_ge(struct spacing_edge a, struct spacing_edge b);
static int32_t spacing_i32(float x);

// spacing.rs:40-55
struct spacing_edge spacing_edge_beside(struct spacing_edge self, struct spacing_edge other) {
    struct spacing_edge larger = spacing_rank_ge(self, other) ? self : other;
    float size;
    bool ranked = spacing_edge_rank(larger, &size, NULL);
    if ((self.kind == SPACING_EDGE_TEXT && other.kind == SPACING_EDGE_TEXT) || !ranked)
        return larger;
    return (struct spacing_edge){.kind = SPACING_EDGE_MIXED, .mixed = size};
}

// spacing.rs:84-86
float spacing_face_height(struct spacing_face self, float size) {
    return (self.ascent + self.descent) * size;
}

// spacing.rs:90-115
float spacing_face_distance(struct spacing_face self, struct spacing_edge above, struct spacing_edge below,
                            float scale) {
    const struct spacing_edge box = {.kind = SPACING_EDGE_BOX};
    enum spacing_edge_kind a = above.kind, b = below.kind;
    if (a == SPACING_EDGE_BOX && b == SPACING_EDGE_BOX)
        return BETWEEN_BOXES;
    if (a == SPACING_EDGE_BOX && b == SPACING_EDGE_TEXT)
        return spacing_face_apart(self, below.text.size, scale);
    if (a == SPACING_EDGE_TEXT && b == SPACING_EDGE_BOX) {
        float size = above.text.size;
        return spacing_face_apart(self, size, scale) + (self.ascent - self.capital) * size;
    }
    if (a == SPACING_EDGE_TEXT && b == SPACING_EDGE_TEXT) {
        if (!below.text.line.some)
            return 0.0f;
        return spacing_whole_pixels(below.text.line.value - spacing_face_height(self, below.text.size),
                                    scale);
    }
    if (a == SPACING_EDGE_MIXED && b == SPACING_EDGE_MIXED) {
        float up = spacing_face_distance(self, box, below, scale);
        return fmaxf(up, spacing_face_distance(self, above, box, scale));
    }
    if (a == SPACING_EDGE_BOX && b == SPACING_EDGE_MIXED) {
        struct spacing_edge text = {.kind = SPACING_EDGE_TEXT, .text = {.size = below.mixed}};
        return spacing_face_distance(self, box, text, scale);
    }
    if (a == SPACING_EDGE_MIXED && b == SPACING_EDGE_BOX) {
        struct spacing_edge text = {.kind = SPACING_EDGE_TEXT, .text = {.size = above.mixed}};
        return spacing_face_distance(self, text, box, scale);
    }
    if (a == SPACING_EDGE_MIXED && b == SPACING_EDGE_TEXT)
        return spacing_face_distance(self, box, below, scale);
    return spacing_face_distance(self, above, box, scale);
}

// spacing.rs:119-126
// The height that SwiftUI gives a line of text in a text style. On macOS it has at least the
// ascent and the descent, each rounded to whole points.
static float spacing_face_text_height(struct spacing_face self, float size, float scale) {
    float height = spacing_whole_pixels(spacing_face_height(self, size), scale);
    if (!self.whole_points)
        return height;
    float ascent = (float)spacing_i32(self.ascent * size + 0.5f);
    return fmaxf(height, ascent + spacing_whole_pixels(self.descent * size, 1.0f));
}

// spacing.rs:129-142
// What a line of a text style has on each side beyond the height that SwiftUI gives it.
float spacing_face_half_leading(struct spacing_face self, struct spacing_edge edge, float scale) {
    if (edge.kind != SPACING_EDGE_TEXT)
        return 0.0f;
    float size = edge.text.size;
    // The font's own line has a whole number of points on macOS, and of pixels on iOS.
    float grid = self.whole_points ? 1.0f : scale;
    float height;
    if (edge.text.laid.some)
        height = edge.text.laid.value;
    else if (edge.text.line.some)
        height = spacing_whole_pixels(spacing_face_height(self, size), grid);
    else
        // SwiftUI gives text without a text style its font's own line too.
        return 0.0f;
    return (height - spacing_face_text_height(self, size, scale)) / 2.0f;
}

// spacing.rs:147-151
// `points` rounded up to a pixel. A line height arrives as an `f32` ratio of the size, so an
// excess below a thousandth of a pixel is an error of the arithmetic.
static float spacing_whole_pixels(float points, float scale) {
    float pixels = points * scale - 0.001f;
    float whole = (float)spacing_i32(pixels);
    return (whole + (whole < pixels ? 1.0f : 0.0f)) / scale;
}

// The space between a box and the one below it, for text of `size`: the descent and a tenth of
// the line height, in whole pixels.
static float spacing_face_apart(struct spacing_face self, float size, float scale) {
    return self.descent * size + spacing_whole_pixels(0.1f * spacing_face_height(self, size), scale);
}

// The rank that `beside` compares: the size of a text or mixed edge, with its line height, and
// no rank for a box. Returns false for a box.
static bool spacing_edge_rank(struct spacing_edge edge, float *size, struct f32_option *line) {
    if (edge.kind == SPACING_EDGE_BOX)
        return false;
    if (edge.kind == SPACING_EDGE_TEXT) {
        if (size)
            *size = edge.text.size;
        if (line)
            *line = edge.text.line;
        return true;
    }
    if (size)
        *size = edge.mixed;
    if (line)
        *line = (struct f32_option){};
    return true;
}

// `rank(a) >= rank(b)` for the ranks of `spacing_edge_rank`: None is the smallest, and a tuple of
// (size, line) compares its size first.
static bool spacing_rank_ge(struct spacing_edge a, struct spacing_edge b) {
    float a_size, b_size;
    struct f32_option a_line, b_line;
    bool a_some = spacing_edge_rank(a, &a_size, &a_line);
    bool b_some = spacing_edge_rank(b, &b_size, &b_line);
    if (!a_some)
        return !b_some;
    if (!b_some)
        return true;
    if (a_size != b_size)
        return a_size > b_size;
    if (!a_line.some)
        return !b_line.some;
    return !b_line.some || a_line.value >= b_line.value;
}

// `as i32` of Rust: truncated toward zero, saturated at the ends of the range, and NaN is 0.
static int32_t spacing_i32(float x) {
    if (x != x)
        return 0;
    if (x >= 2147483648.0f)
        return INT32_MAX;
    if (x <= -2147483648.0f)
        return INT32_MIN;
    return (int32_t)x;
}
