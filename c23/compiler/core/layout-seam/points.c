// engine/core/src/layout_seam/points.rs
#include "../core.h"

static bool points_without_system_border(const struct computed_style *style);
static bool points_usize_i32(size_t n, int32_t *out, struct core_fault *error);
static int32_t points_f32_to_i32(float n);
static int32_t points_saturating_add(int32_t a, int32_t b);

// points.rs:6-11
bool points_point_units(float v, int32_t *out, struct core_fault *error) {
    double scaled = (double)v * 64. + 0.5;
    if (v >= 0. && scaled < (double)INT32_MAX + 1.) {
        *out = (int32_t)scaled;
        return true;
    }
    *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
    return false;
}

// points.rs:14-39
struct font_size points_font_size(enum layout_kind kind, const struct computed_style *style) {
    float points = text_presentation_size(style->text, style->font_size);
    struct font_start start = style->text.start;
    bool field = kind == LAYOUT_KIND_FIELD || kind == LAYOUT_KIND_TEXT_AREA;
    uint8_t ws = computed_style_white_space(style);
    uint8_t to = computed_style_text_overflow(style);
    ws = ws < 4 ? ws : 4;
    to = to < 1 ? to : 1;
    bool bare = field && points_without_system_border(style);
    uint16_t weight = style->text.weight;
    if (!weight)
        weight = start.weight ? start.weight : 400;
    struct f32_option leading = font_start_line_height(start, points);
    return (struct font_size){
        .units = style->font_size,
        .point_bits = float_bits(points),
        .weight = weight,
        .direction = style->direction,
        .alignment = style->text.alignment,
        .flags = (uint8_t)(field | (ws << 1) | (to << 4) | ((kind == LAYOUT_KIND_FIELD && !bare) << 5)
                           | (bare << 7)),
        .leading_bits = leading.some ? float_bits(leading.value) : UINT32_MAX,
        .face = style->text.face,
    };
}

// points.rs:43-46
// AppKit draws its border around a field and a text area. An author's own look replaces it, and
// an editor that grows with its text has none.
static bool points_without_system_border(const struct computed_style *style) {
    constexpr uint8_t PLAIN = 2;
    return EXACT_HOST_APPKIT && (style->appearance == PLAIN || computed_style_content_sized_field(style));
}

// points.rs:92-100
struct owned_text_run owned_text_run_shrunk(const struct owned_text_run *self, int32_t to, int32_t from) {
    int32_t units = self->own.first;
    struct font_start start = self->own.second;
    float size = (float)points_shrunk_size(units, to, from) / 64.f;
    struct owned_text_run out = owned_text_run_clone(self);
    out.size = size;
    out.leading = font_start_line_height(start, size);
    return out;
}

// points.rs:105-107
int32_t points_shrunk_size(int32_t units, int32_t to, int32_t from) {
    int64_t divisor = from > 1 ? from : 1;
    return (int32_t)((int64_t)units * to / divisor);
}

// points.rs:137-139
bool platform_text_min_content(const struct platform_text *self, struct slice text, struct measure_font font,
                               struct measurement *out, struct core_fault *error) {
    struct measurement_f32_x3_option_pair measured;
    if (!platform_text_read(self, text, font, 0.f, true, &measured, error))
        return false;
    *out = measured.first;
    return true;
}

// points.rs:140-142
bool platform_text_point_geometry(const struct platform_text *self) {
    (void)self;
    return true;
}

// points.rs:143-150
bool platform_text_receipt(const struct platform_text *self, struct slice text, struct measure_font font,
                           int32_t width, struct measurement_f32_x3_option_pair *out,
                           struct core_fault *error) {
    return platform_text_read(self, text, font, points(width), false, out, error);
}

// points.rs:151-158
bool platform_text_unwrapped(const struct platform_text *self, struct slice text, struct measure_font font,
                             int32_t arg3, struct measurement_f32_x3_option_pair *out,
                             struct core_fault *error) {
    (void)arg3;
    return platform_text_read(self, text, font, INFINITY, false, out, error);
}

// points.rs:159-166
bool platform_text_field_receipt(const struct platform_text *self, bool multiline, struct measure_font font,
                                 int32_t width, struct measurement_f32_x3_option_pair *out,
                                 struct core_fault *error) {
    return platform_text_unwrapped(self, FIELD_SAMPLES.at[multiline ? 1 : 0], font, width, out, error);
}

// runs.rs: `displayed.get(i).unwrap_or(&r.text)` with the other fields of the run as they are.
static struct text_run_span points_run_span(const struct owned_text_run *r, struct slice_list displayed,
                                            uint32_t i) {
    return (struct text_run_span){
        .text = i < displayed.count ? displayed.at[i] : r->text,
        .size = r->size,
        .weight = r->weight,
        .face = r->face,
        .leading = r->leading,
        .letter_spacing = r->letter_spacing,
        .color_rgba = r->color_rgba,
        .decorations = r->decorations,
        .language = r->language,
    };
}

// points.rs:169-255
bool platform_text_read(const struct platform_text *self, struct slice text, struct measure_font font,
                        float offer, bool min_content, struct measurement_f32_x3_option_pair *out,
                        struct core_fault *error) {
    struct typography_rows typography =
        font.typography.some ? font.typography.value : (struct typography_rows){};
    struct owned_text_run_list runs = font.runs.some ? font.runs.value : (struct owned_text_run_list){};
    struct slice_list displayed = {};
#if EXACT_HOST_APPKIT
    struct typography_rows_slice_list_pair measured = runs_mac_measure_text(runs, typography);
    typography = measured.first;
    displayed = measured.second;
#endif
    bool room = false;
    EACH (run, runs)
        room = room || run->room.at[0] != 0 || run->room.at[1] != 0;
    if (room) {
        struct slice_list shown = {};
        for (uint32_t i = 0; i < runs.count; i++) {
            const struct owned_text_run *run = &runs.at[i];
            struct slice run_text = i < displayed.count ? displayed.at[i] : run->text;
            bool no_room = run->room.at[0] == 0 && run->room.at[1] == 0;
            PUSH(&shown, no_room || !run_text.length ? run_text : runs_with_room(run->room, run_text));
        }
        displayed = shown;
    }
    struct text_run_span_list spans = {};
    for (uint32_t i = 0; i < runs.count; i++)
        PUSH(&spans, points_run_span(&runs.at[i], displayed, i));
    struct text_request request = {
        .text = text,
        .runs = spans,
        .size = font_size_points(font.size),
        .weight = font.size.weight,
        .direction = font.size.direction,
        .alignment = font.size.alignment,
        .field = font_size_field(font.size),
        .single_line_field = (font.size.flags & 32) != 0,
        .bare_field = font_size_is_bare_field(font.size),
        .markdown = font_size_is_markdown(font.size),
        .white_space = font_size_white_space(font.size),
        .text_overflow = font_size_text_overflow(font.size),
        .leading = font_size_leading(font.size),
        .face = font.size.face,
        .typography = typography,
        .width = offer,
        .min_content = min_content,
    };
    struct f32_x3 p = self->value(self->value_context, &request);
    if (p.at[2] > p.at[1]) {
        *error = (struct core_fault){.kind = CORE_FAULT_OUT_OF_BOUNDS};
        return false;
    }
    int32_t width, height, baseline;
    if (!points_point_units(p.at[0], &width, error) || !points_point_units(p.at[1], &height, error)
        || !points_point_units(p.at[2], &baseline, error))
        return false;
    *out = (struct measurement_f32_x3_option_pair){
        .first = {.width = width, .height = height, .baseline = baseline},
        .second = {true, p},
    };
    return true;
}

// points.rs:258-260
float points(int32_t n) {
    return (float)n / 64.f;
}

// points.rs:269-272
struct u32_x5 point_frame_bits(struct point_frame self) {
    return (struct u32_x5){
        .at = {self.first.at[0], self.first.at[1], self.first.at[2], self.first.at[3], ~self.second}};
}

// points.rs:273-275
struct f32_x5 point_frame_fixed(struct layout_seam_rect rect, int32_t baseline) {
    return (struct f32_x5){
        .at = {points(rect.x), points(rect.y), points(rect.width), points(rect.height), points(baseline)}};
}

// points.rs:276-281
struct f32_x5 point_frame_unpack(struct point_frame_option precise, struct layout_seam_rect rect,
                                 int32_t baseline) {
    if (!precise.some)
        return point_frame_fixed(rect, baseline);
    struct u32_x5 bits = point_frame_bits(precise.value);
    struct f32_x5 out;
    for (size_t i = 0; i < 5; i++)
        out.at[i] = bits_float(bits.at[i]);
    return out;
}

// points.rs:284-286
struct f32_x5 layout_output_points(const struct layout_output *self) {
    return point_frame_unpack(self->precise, self->rect, self->baseline);
}

// points.rs:291-293
struct f32_x4 core_session_host_frame(const struct core_session *self, const struct text_node *row) {
    (void)self;
    return text_node_frame(row);
}

// points.rs:306-316
void collapsed_push(struct collapsed *self, struct slice part) {
    for (uint32_t i = 0; i < part.length;) {
        uint32_t c = next_code_point(part, &i);
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            self->in_word = false;
        } else {
            self->chars++;
            self->words += !self->in_word;
            self->in_word = true;
        }
    }
}

// points.rs:318-320
size_t collapsed_length(struct collapsed self) {
    return self.chars + (self.words ? self.words - 1 : 0);
}

// points.rs:336-354
struct grid_lines grid_lines_new(struct measure_font font, int32_t width) {
    int32_t font_size = font.size.units;
    struct typography_rows rows = font.typography.some ? font.typography.value : (struct typography_rows){};
    // Letter spacing follows every character, in pixels; the grid is in sixty-fourths.
    int32_t spacing = points_f32_to_i32(bits_float(rows.spacing) * 64.f);
    int32_t advance = points_saturating_add(font_size / 2, spacing);
    if (advance < 1)
        advance = 1;
    // `nowrap` and `pre` have no soft wrap opportunity; `nowrap` also joins its lines.
    bool wraps = rows.whitespace != WHITE_SPACE_NOWRAP && rows.whitespace != WHITE_SPACE_PRE;
    struct size_option wrap = {};
    if (wraps) {
        int32_t per_line = width / advance;
        wrap = (struct size_option){true, (size_t)(per_line < 1 ? 1 : per_line)};
    }
    return (struct grid_lines){
        .font_size = font_size,
        .advance = advance,
        .width = width,
        .wrap = wrap,
        .nowrap = rows.whitespace == WHITE_SPACE_NOWRAP,
        .clamp = rows.clamp,
    };
}

// points.rs:357-365
bool grid_lines_line(struct grid_lines *self, size_t length, size_t count, struct core_fault *error) {
    size_t wrap = self->wrap.some ? self->wrap.value : SIZE_MAX;
    size_t fit = length < wrap ? length : wrap;
    if (fit > self->widest)
        self->widest = fit;
    size_t chars = length > 1 ? length : 1;
    size_t rows = chars / wrap + (chars % wrap != 0);
    size_t added, total;
    if (__builtin_mul_overflow(rows, count, &added) || __builtin_add_overflow(self->lines, added, &total)) {
        *error = (struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW};
        return false;
    }
    self->lines = total;
    return true;
}

// points.rs:367-381
bool grid_lines_finish(struct grid_lines self, struct measurement *out, struct core_fault *error) {
    size_t lines = self.lines;
    if (self.clamp)
        lines = lines < self.clamp ? lines : self.clamp;
    int32_t widest_chars, widest, line_count, height;
    if (!points_usize_i32(self.widest, &widest_chars, error))
        return false;
    if (!layout_seam_mul(widest_chars, self.advance, &widest, error))
        return false;
    int32_t width = widest;
    if (self.wrap.some && self.width < widest)
        width = self.width;
    if (!points_usize_i32(lines, &line_count, error))
        return false;
    if (!layout_seam_mul(line_count, self.font_size, &height, error))
        return false;
    *out = (struct measurement){
        .width = width,
        .height = height,
        .baseline = self.font_size - self.font_size / 4,
    };
    return true;
}

// points.rs:384-386
static bool points_usize_i32(size_t n, int32_t *out, struct core_fault *error) {
    if (n > INT32_MAX) {
        *error = (struct core_fault){.kind = CORE_FAULT_INTEGER_OVERFLOW};
        return false;
    }
    *out = (int32_t)n;
    return true;
}

// Rust's `as i32` from a float: saturating, and NaN gives zero.
static int32_t points_f32_to_i32(float n) {
    if (isnan(n))
        return 0;
    if (n >= 2147483648.f)
        return INT32_MAX;
    if (n <= -2147483648.f)
        return INT32_MIN;
    return (int32_t)n;
}

// Rust's `saturating_add` on `i32`.
static int32_t points_saturating_add(int32_t a, int32_t b) {
    int64_t sum = (int64_t)a + b;
    if (sum > INT32_MAX)
        return INT32_MAX;
    if (sum < INT32_MIN)
        return INT32_MIN;
    return (int32_t)sum;
}
