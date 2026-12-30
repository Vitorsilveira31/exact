// engine/core/src/layout_seam/output.rs
#include "../core.h"

enum : uint8_t { IGNORES_BOTTOM = 64 };
enum : uint8_t { EXTRA_EDGES = 204 };
static const uint8_t LAYOUT_OUTPUT_STICKY = (1 << 4);
static const uint8_t LAYOUT_OUTPUT_STICKY_FIELD_TOP = (1 << 5);
static const uint8_t LAYOUT_OUTPUT_STICKY_BOX_TOP = (LAYOUT_OUTPUT_STICKY | LAYOUT_OUTPUT_STICKY_FIELD_TOP);
static const uint8_t LAYOUT_OUTPUT_PINNED_BOTTOM = (1 << 6);
const uint8_t LAYOUT_OUTPUT_IMAGE_SIZE = (1 << 7);

// Whether one of the first `n` values is not zero.
static bool any_nonzero(const int32_t *at, size_t n) {
    for (size_t i = 0; i < n; i++)
        if (at[i] != 0)
            return true;
    return false;
}

#if EXACT_NATIVE
// A top inset that is zero for a field: a length, a percentage, a point value or a calc of zero.
static bool inset_is_field_top(struct value_style_value v) {
    switch (v.kind) {
    case VALUE_STYLE_VALUE_LENGTH:
        return v.length == 0;
    case VALUE_STYLE_VALUE_PERCENT:
        return v.percent == 0;
    case VALUE_STYLE_VALUE_POINTS:
        return bits_float(v.points) == 0.0f;
    case VALUE_STYLE_VALUE_CALC:
        return v.calc.length == 0 && v.calc.basis_points == 0;
    default:
        return false;
    }
}
#endif

static bool value_is_length_zero(struct value_style_value v) {
    return v.kind == VALUE_STYLE_VALUE_LENGTH && v.length == 0;
}

// The size of an image's side that its run room carries: the length, or zero.
static int32_t layout_row_room_side(const struct layout_row *self, struct value_style_value side) {
    return self->kind == LAYOUT_KIND_IMAGE && side.kind == VALUE_STYLE_VALUE_LENGTH ? side.length : 0;
}

#if EXACT_NATIVE
// output.rs:80-82
bool extended_ignores_bottom(const struct extended *self) {
    return (self->edge_flags & IGNORES_BOTTOM) != 0;
}
#endif

// output.rs:85-94
bool extended_has_extra(const struct extended *self) {
#if EXACT_TYPOGRAPHY
    if (self->decoration != 0)
        return true;
#endif
    struct i32_x2 margin = extended_field_margin_units(self);
    return self->snap != 0 || (self->edge_flags & EXTRA_EDGES) != 0 || any_nonzero(self->bounds.padding.at, 4)
           || any_nonzero(margin.at, 2);
}

// output.rs:97-103
uint8_t extended_bits(const struct extended *self) {
    return (uint8_t)(border_paint_painted(&self->border) | (self->edge_flags & (uint8_t)~EXTRA_EDGES)
                     | (!typography_rows_equal(self->typography, (struct typography_rows){}) << 2)
                     | (self->interactive.some << 3) | ((self->paint_body != 0) << 6));
}

// output.rs:105-112
size_t extended_wire_size(uint8_t bits) {
    return (size_t)(bits != 0) + (size_t)(bits & 1) * 49 + (size_t)((bits >> 1) & 1) * 28
           + (size_t)((bits >> 2) & 1) * 11 + (size_t)((bits >> 3) & 1) + (size_t)((bits >> 6) & 1) * 4;
}

// output.rs:120-125
bool layout_output_dialled(const struct layout_output *self) {
    return self->dial != 0;
}

#if EXACT_NATIVE
// output.rs:137-139
bool layout_output_pinned_bottom(const struct layout_output *self) {
    return (self->appearance & LAYOUT_OUTPUT_PINNED_BOTTOM) != 0;
}
#endif

// output.rs:141-147
size_t layout_output_wire_size(struct layout_output self) {
    return 38 + (size_t)self.precise.some * 20 + (size_t)layout_output_has_presentation(self) * 5
           + (size_t)!font_start_equal(self.text.start, (struct font_start){}) * 7
#if EXACT_TYPOGRAPHY
           + 4
#endif
           + text_face_wire_size(self.text.face, text_presentation_ink_flags(self.text));
}

// output.rs:155-160
int32_t layout_output_order(struct layout_output self) {
    return self.order;
}

// output.rs:163-182
struct scroll_port layout_output_scroll_port(struct layout_output self, struct extended_option extended) {
    struct scroll_bounds_option scroll =
        extended.some ? extended_scroll(&extended.value) : (struct scroll_bounds_option){};
    struct scroll_bounds s = scroll.some ? scroll.value
                                         : (struct scroll_bounds){
                                               .width = self.rect.width,
                                               .height = self.rect.height,
                                               .overflow_width = self.rect.width,
                                               .overflow_height = self.rect.height,
                                               .overflow_bottom = self.rect.height,
                                           };
    struct f64_f64_pair travel = scroll_bounds_travel(s);
    struct scroll_port out = {
        .left = points(s.left),
        .top = points(s.top),
        .width = points(s.width),
        .height = points(s.height),
        .horizontal_maximum = travel.first,
        .maximum = travel.second,
    };
    for (int i = 0; i < 4; i++)
        out.padding.at[i] = points(s.padding.at[i]);
    return out;
}

// output.rs:183-185
bool layout_output_has_presentation(struct layout_output self) {
    return !text_presentation_equal(self.text, (struct text_presentation){}) || self.relative
           || self.appearance != 0;
}

// output.rs:187-189
bool layout_output_sticky_top_edge(struct layout_output self) {
    return (self.appearance & LAYOUT_OUTPUT_STICKY_BOX_TOP) == LAYOUT_OUTPUT_STICKY_BOX_TOP;
}

#if EXACT_NATIVE
// output.rs:191-193
bool layout_output_sticky_field_top(struct layout_output self) {
    return (self.appearance & LAYOUT_OUTPUT_STICKY_FIELD_TOP) != 0;
}
#endif

// output.rs:195-197
bool layout_output_sticky(struct layout_output self) {
    return (self.appearance & LAYOUT_OUTPUT_STICKY_BOX_TOP) != 0;
}

// output.rs:205-226
uint8_t layout_row_sticky_flags(const struct layout_row *self, const struct computed_style *style) {
#if !EXACT_NATIVE
    (void)self;
#endif
    const struct value_style_value *inset = style->insets.at;
    const struct value_style_value *margin = style->margin.at;
    if (style->position != 3)
        return 0;
    if (value_is_length_zero(inset[0]) && inset[1].kind == VALUE_STYLE_VALUE_AUTO
        && inset[2].kind == VALUE_STYLE_VALUE_AUTO && inset[3].kind == VALUE_STYLE_VALUE_AUTO
        && value_is_length_zero(margin[0]) && value_is_length_zero(margin[2]))
        return LAYOUT_OUTPUT_STICKY_BOX_TOP;
#if EXACT_NATIVE
    if (self->kind == LAYOUT_KIND_FIELD && inset_is_field_top(inset[0]))
        return LAYOUT_OUTPUT_STICKY_FIELD_TOP;
#endif
    return LAYOUT_OUTPUT_STICKY;
}

// output.rs:227-269
struct layout_output layout_row_output_with_style(const struct layout_row *self,
                                                  const struct computed_style *style) {
#if EXACT_NATIVE
    const struct value_style_value *inset = style->insets.at;
    bool pinned_bottom = style->position == 2 && inset[0].kind == VALUE_STYLE_VALUE_AUTO
                         && inset[2].kind != VALUE_STYLE_VALUE_AUTO;
#else
    bool pinned_bottom = false;
#endif
    bool measure = ANDROID_IMAGE_SIZES && self->kind == LAYOUT_KIND_IMAGE;
    struct text_presentation text = style->text;
    int32_t font_size = style->font_size;
    if (self->shrunk != 0) {
        text = text_presentation_resized(text);
        font_size = self->shrunk;
    }
    uint8_t written_appearance =
        style->appearance != 0 && computed_style_written(style, STYLE_PROP_ID_APPEARANCE) ? 1 << 3 : 0;
    uint8_t image_size = measure && computed_style_needs_image_size(style) ? LAYOUT_OUTPUT_IMAGE_SIZE : 0;
    return (struct layout_output){
#if EXACT_TYPOGRAPHY
        .content_baseline = self->content_baseline,
#endif
        .order = style->position == 2 || style->position == 4 ? 0 : computed_style_order(style),
        .mode = style->mode,
        .dial = self->dial,
        .text = text,
        .appearance = style->appearance | written_appearance | layout_row_sticky_flags(self, style)
                      | (pinned_bottom ? LAYOUT_OUTPUT_PINNED_BOTTOM : 0) | image_size,
        .relative = style->relative,
        .parent = self->parent,
        .rect = self->rect,
        .baseline = self->baseline,
        .color = style->color,
        .dark = style->dark,
        .font_size = font_size,
        .direction = style->direction,
        .display = style->display,
    };
}

// output.rs:270-276
struct extended_option layout_row_extended(const struct layout_row *self,
                                           struct border_paint (*borders)(const struct computed_style *),
                                           struct body_font body) {
    return layout_row_extended_with_style(self, layout_seam_shared_get(&self->style), borders, body);
}

// output.rs:277-329
struct extended_option layout_row_extended_with_style(
    const struct layout_row *self, const struct computed_style *style,
    struct border_paint (*borders)(const struct computed_style *), struct body_font body) {
#if EXACT_NATIVE
    struct u16_u16_x4_option_i16_x4_triple policy = computed_style_safe_area_policy(style);
#else
    struct u16_u16_x4_option_i16_x4_triple policy = {};
#endif
    struct extended e = {};
    e.paint_body = self->reads_body ? float_bits(body_font_points(body)) : 0;
    e.border = borders ? borders(style) : (struct border_paint){};
    struct scroll_bounds bounds = {};
    const struct layout_interior_x1 *interior = self->interior;
    if (interior && interior->at[0].kind == LAYOUT_INTERIOR_SCROLL) {
        bounds = interior->at[0].scroll;
    } else {
        if (interior && interior->at[0].kind == LAYOUT_INTERIOR_FIELD_INSETS)
            bounds.padding = interior->at[0].field_insets;
        else
            for (int i = 0; i < 4; i++)
                bounds.padding.at[i] = policy.third.at[i];
        if (self->room.at[0] != 0 || self->room.at[1] != 0) {
            // An image in a paragraph has no box, so its size goes with the room.
            int32_t height = layout_row_room_side(self, style->height);
            int32_t width = layout_row_room_side(self, style->width);
            bounds.padding = (struct i32_x4){{height, self->room.at[1], width, self->room.at[0]}};
        }
#if EXACT_NATIVE && EXACT_ANDROID_CANVAS
        if (self->kind == LAYOUT_KIND_FIELD || self->kind == LAYOUT_KIND_TEXT_AREA) {
            struct i32_x4 margins = computed_style_scroll_margins(style);
            bounds.top = margins.at[0];
            bounds.overflow_bottom = margins.at[2];
        }
#endif
    }
    e.bounds = bounds;
    e.typography = computed_style_typography(style);
    e.interactive = computed_style_interactive(style);
#if EXACT_TYPOGRAPHY
    e.decoration = computed_style_effective_decoration(style);
#endif
    e.snap = computed_style_snap(style);
    e.edge_flags =
        layout_row_edge_flags(self, style) | (uint8_t)(((policy.first & 4) != 0) ? IGNORES_BOTTOM : 0);
    if (extended_bits(&e) != 0 || extended_has_extra(&e))
        return (struct extended_option){true, e};
    return (struct extended_option){};
}
