// Canvas 2D for exact2 (LLP 1056): Core Graphics' model by the web's name.
#ifndef COMPILER_CANVAS_H
#define COMPILER_CANVAS_H
#include "../num/num.h"
#include "../color/color.h"
#include "../motion/motion.h"

enum context_paint_kind : uint8_t {
    CONTEXT_PAINT_COLOR,
    CONTEXT_PAINT_GRADIENT,
    CONTEXT_PAINT_PATTERN,
};
struct context_paint {
    enum context_paint_kind kind;
    union {
        // A colour, and a wide colour's own serialisation.
        struct {
            struct rgba first;
            struct slice_option second;
        } color;
        uint32_t gradient;
        uint32_t pattern;
    };
};

// What the runner tells a context about where it draws (LLP 1056 D4, D8, D9): the host's text
// engine, the image handles it can draw, and the canvas node's `color` and `direction`.
struct env {
    // The canvas's lifetime id, which an image a draw asked for names.
    uint64_t canvas;
    // The host's text engine, callable on this thread.
    struct text_engine *text;
    // The runner's image table, made by the first image call.
    struct images *images;
    // The canvas node's CSS `color`: what `currentColor` resolves to.
    struct rgba_option current_color;
    // The canvas node's CSS `direction` is `rtl`: what `direction = "inherit"` resolves to.
    bool rtl;
    // The canvas is `display-p3` (LLP 1100 D12a): its lists carry Display P3 bytes.
    bool p3;
};

// A 2D affine matrix, as `DOMMatrix` names it: `x' = a x + c y + e`, `y' = b x + d y + f`.
struct matrix {
    // Scale x.
    double a;
    // Skew y.
    double b;
    // Skew x.
    double c;
    // Scale y.
    double d;
    // Translate x.
    double e;
    // Translate y.
    double f;
};

struct context_state {
    struct matrix transform;
    bool transform_invertible;
    struct context_paint fill;
    struct context_paint stroke;
    double line_width;
    uint8_t cap;
    uint8_t join;
    double miter;
    struct f64_list_option dash;
    double dash_offset;
    double alpha;
    uint8_t composite;
    struct rgba_slice_option_pair shadow_color;
    double shadow_blur;
    struct f64_f64_pair shadow_offset;
    struct bool_u8_pair smoothing;
    struct text_state *text;
    // The `Font` record the replayer's state holds, which save and restore carry as the
    // replayer's stack does.
    struct f64_list_option font_sent;
    // True whenever a text attribute feeding `Op::Font` changed since `font_sent` was
    // checked.
    bool font_dirty;
};

struct context_state_list {
    struct context_state *at;
    uint32_t count, room;
};

// Appends records to a list.
struct list_writer {
    struct u8_list bytes;
    size_t ops;
};

enum outline_outline_kind : uint8_t {
    OUTLINE_OUTLINE_EMPTY,
    OUTLINE_OUTLINE_LINES,
    OUTLINE_OUTLINE_OTHER,
};
// A path, as far as the question needs it.
struct outline_outline {
    enum outline_outline_kind kind;
    union {
        // One subpath of lines: its points, how many, and whether it is closed.
        struct {
            struct f32_x2_x5 points;
            uint8_t count;
            bool closed;
        } lines;
    };
};

struct slice_font_font_shared_pair_list {
    struct slice_font_font_shared_pair *at;
    uint32_t count, room;
};

struct inner {
    struct context_state state;
    struct context_state_list stack;
    struct list_writer writer;
    struct u8_list_list sealed;
    // The current subpath's start and last point, in canvas coordinates.
    struct f64_f64_pair_f64_f64_pair_pair_option subpath;
    // The current path as its author wrote it, for the one question a dashed stroke asks of
    // it.
    struct outline_outline outline;
    // Gradients, patterns and images share one id space.
    uint32_t next_id;
    // Image handles given an id in this generation.
    struct slice_u32_pair_list image_ids;
    struct env env;
    struct slice_list notes;
    // The last few colour strings a style was set to, parsed: a draw that cycles through a
    // palette parses each string once (F2 sets one of six colours 3,000 times a frame). A
    // change in the node's colour expires any expression that used `currentColor`.
    struct slice_rgba_slice_option_triple_list colors;
    // The last few parsed font strings, so repeated `font = ...` assignments reuse
    // `Arc<Font>`.
    struct slice_font_font_shared_pair_list fonts;
    // Recently emitted `Op::Font` operand buffers, reused when alternating across a font
    // palette.
    struct f64_list_list font_records;
    // Keep one small pattern while dashes are off.
    struct f64_list_option last_dash;
    // Whether `writer` holds pre-allocated capacity beyond an empty header.
    bool writer_warm;
};

// A `CanvasGradient`: an id in its context's list. Stops added after it is assigned affect later
// paints, not earlier ones, as on the web.
struct canvas_gradient {
    uint32_t id;
    struct inner *inner;
};

// The decoded image handles a context can draw. `ImageTable` is the one the runner keeps; a test
// may put its own in an `ImageSlot`.
struct images {
    void *self;
    // The natural size of `src`, in image pixels, when it is decoded and drawable; `None`
    // while it is not (not yet decoded, broken, or zero-sized). Asking for one the host has
    // not seen requests it for canvas `canvas`, which is drawn again when it decodes.
    struct u32_u32_pair_option (*size)(void *, uint64_t, struct slice);
    // The handles asked for since the last take, for the host to decode.
    struct slice_list (*take_requests)(void *);
    // Whether a requested handle is unanswered.
    bool (*pending)(void *);
    // The host's answer for `src`; returns the canvases (lifetimes) that asked for it, with
    // `also`.
    struct u64_list (*answer)(void *, struct slice, struct u32_u32_pair_slice_result, struct u64_list);
    // `src: why` for each broken handle canvas `canvas` asked for.
    struct slice_list (*broken)(void *, uint64_t);
    // The host let the decoded `src` go: its next use requests it again, and draws nothing
    // until it is answered.
    void (*release)(void *, struct slice);
};

// A `CanvasPattern`: an id in its context's list.
struct canvas_pattern {
    uint32_t id;
    struct inner *inner;
};

// A `letterSpacing` or `wordSpacing`: the authored text, and its length as `px` plus `em` of the
// font in force when text is measured or drawn, as Chrome resolves a font-relative spacing again
// when the font changes.
struct text_spacing {
    struct slice text;
    double px;
    double em;
};

// The text attributes (LLP 1056 D8): what shapes a run, and where it goes.
struct text_state {
    struct font_font *font;
    // `letterSpacing` and `wordSpacing`.
    struct text_spacing letter_spacing;
    struct text_spacing word_spacing;
    uint8_t kerning;
    uint8_t rendering;
    uint8_t align;
    uint8_t baseline;
    // 0 ltr, 1 rtl, 2 inherit.
    uint8_t direction;
};

// A canvas font: the `font` shorthand's result, with `fontStretch` and `fontVariantCaps` (which
// the shorthand also sets) folded in.
struct font_font {
    // 0 normal, 1 italic, 2 oblique.
    uint8_t style;
    // 1–1000.
    uint16_t weight;
    // A fraction visible at Chrome's quarter-step precision keeps 400 and 700 numeric when
    // the shorthand is read back.
    bool fractional_weight;
    // A percentage: 100 is normal.
    double stretch;
    // Index into `CAPS`.
    uint8_t caps;
    // CSS px.
    double size;
    // The family list, unquoted, in order.
    struct slice_list families;
    // Indices of named faces spelled like generic keywords, in list order.
    struct size_list quoted_generics;
};

// One run to measure: a font, the text (whitespace already normalised), and the text attributes
// that change its shape.
struct font_text_run {
    // The font.
    const struct font_font *font;
    // The text.
    struct slice text;
    // Right-to-left base direction.
    bool rtl;
    // `letterSpacing` in px.
    double letter_spacing;
    // `wordSpacing` in px.
    double word_spacing;
    // Index into `KERNING`.
    uint8_t kerning;
};

// A run's measurement at `textAlign = "left"`, `textBaseline = "alphabetic"`, in CSS px: what
// each host's engine answers.
struct raw_metrics {
    // The advance.
    double width;
    // `actualBoundingBoxLeft`: the ink's reach left of the start.
    double left;
    // `actualBoundingBoxRight`.
    double right;
    // `actualBoundingBoxAscent`: the ink above the baseline.
    double ascent;
    // `actualBoundingBoxDescent`.
    double descent;
    // The font's ascent (`fontBoundingBoxAscent`).
    double font_ascent;
    // The font's descent.
    double font_descent;
    // The em box's top above the baseline: the typographic ascent normalised to the em
    // (Chrome's `NormalizedTypoAscent`).
    double em_ascent;
    // The em box's bottom below it.
    double em_descent;
    // The hanging baseline above the alphabetic one.
    double hanging;
    // The ideographic baseline above it (negative: below).
    double ideographic;
};

// A host's text engine, callable from the executor's thread (LLP 1056 D8: never a synchronous
// call into the UI thread).
struct text_engine {
    void *self;
    // Measure one run.
    struct raw_metrics (*measure)(void *, const struct font_text_run *);
};

// Why a draw was requested (LLP 1056 D4). Requests coalesce before they run, so one draw can have
// several.
struct causes {
    uint8_t value;
};

enum path_seg_kind : uint8_t {
    PATH_SEG_MOVE,
    PATH_SEG_LINE,
    PATH_SEG_QUAD,
    PATH_SEG_CUBIC,
    PATH_SEG_CLOSE,
};
// One segment, in the path's coordinates.
struct path_seg {
    enum path_seg_kind kind;
    union {
        struct {
            double x;
            double y;
        } move;
        struct {
            double x;
            double y;
        } line;
        struct {
            double first;
            double second;
            double third;
            double fourth;
        } quad;
        struct {
            double x1;
            double y1;
            double x2;
            double y2;
            double x;
            double y;
        } cubic;
    };
};

struct path_seg_list {
    struct path_seg *at;
    uint32_t count, room;
};

struct path_data {
    struct path_seg_list segs;
    // The current subpath's start and last point.
    struct f64_f64_pair_f64_f64_pair_pair_option subpath;
    // The path as its author wrote it, for a dashed stroke's one question.
    struct outline_outline outline;
};

// `Path2D`.
struct path2d {
    struct path_data data;
};

struct slice_font_font_shared_pair {
    struct slice first;
    struct font_font *second;
};

#include "support.h"

// ---- canvas/src/context.rs ---------------------------------------------------------------------

bool canvas_gradient_equal(const struct canvas_gradient *self, const struct canvas_gradient *other);
// ---- canvas/src/context/image.rs ---------------------------------------------------------------

bool canvas_pattern_equal(const struct canvas_pattern *self, const struct canvas_pattern *other);
// ---- canvas/src/geom.rs ------------------------------------------------------------------------

// `self × m`: `m` applied first, as `ctx.transform(m)` post-multiplies.
struct matrix matrix_then(struct matrix self, struct matrix m);
// ---- canvas/src/lib.rs -------------------------------------------------------------------------

// The colour or direction it draws in changed (`currentColor`, `direction = "inherit"`): its
// node's, or the scheme's it resolves in.
extern const struct causes CAUSES_STYLE;
// ---- canvas/src/list.rs ------------------------------------------------------------------------

// Bytes before the first record.
enum : size_t { HEADER = 8 };
// ---- canvas/src/path2d.rs ----------------------------------------------------------------------

struct path2d path2d_clone(struct path2d *self);
#endif
