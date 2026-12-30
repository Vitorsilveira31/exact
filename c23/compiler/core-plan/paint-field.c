// engine/core-plan/src/paint_field.rs
#include "core-plan.h"

struct paint_field_entry {
    struct slice name;
    struct paint_field field;
};

// The style names of the fields, with the vector metrics, which are on in this program.
static const struct paint_field_entry PAINT_FIELDS[] = {
    {TEXT("background_color"), {PAINT_FIELD_BACKGROUND}},
    {TEXT("object_fit"), {PAINT_FIELD_OBJECT_FIT}},
    {TEXT("symbol_rendering"), {PAINT_FIELD_SYMBOL_RENDERING}},
    {TEXT("symbol_palette"), {PAINT_FIELD_SYMBOL_PALETTE}},
    {TEXT("tint_color"), {PAINT_FIELD_TINT}},
    {TEXT("box_shadow"), {PAINT_FIELD_SHADOWS}},
    {TEXT("text_shadow"), {PAINT_FIELD_SHADOWS}},
    {TEXT("background_image"), {PAINT_FIELD_GRADIENT}},
    {TEXT("z_index"), {PAINT_FIELD_Z_INDEX}},
    {TEXT("opacity"), {PAINT_FIELD_OPACITY}},
    {TEXT("press_haptic"), {PAINT_FIELD_PRESS_HAPTIC}},
    {TEXT("position_area"), {PAINT_FIELD_POSITION_AREA}},
    {TEXT("filter"), {PAINT_FIELD_FOREGROUND_BLUR}},
    {TEXT("fill"), {PAINT_FIELD_FILL}},
    {TEXT("stroke"), {PAINT_FIELD_STROKE}},
    {TEXT("translate"), {PAINT_FIELD_TRANSLATE}},
    {TEXT("translate_percent"), {PAINT_FIELD_TRANSLATE_PERCENT}},
    {TEXT("translate_z"), {PAINT_FIELD_TRANSLATE_Z}},
    {TEXT("scale"), {PAINT_FIELD_SCALE}},
    {TEXT("rotate"), {PAINT_FIELD_ROTATE}},
    {TEXT("transition"), {PAINT_FIELD_TRANSITION}},
    {TEXT("layout_transition"), {PAINT_FIELD_TRANSITION}},
    {TEXT("transform_origin"), {PAINT_FIELD_TRANSFORM_ORIGIN}},
    {TEXT("color_scheme"), {PAINT_FIELD_COLOR_SCHEME}},
    {TEXT("accent_color"), {PAINT_FIELD_ACCENT_COLOR}},
    {TEXT("caret_color"), {PAINT_FIELD_CARET_COLOR}},
    {TEXT("font_smoothing"), {PAINT_FIELD_FONT_SMOOTHING}},
    {TEXT("glass_tint"), {PAINT_FIELD_GLASS_TINT}},
    {TEXT("scroll_edge_effect"), {PAINT_FIELD_SCROLL_EDGE_EFFECT}},
    {TEXT("press_opacity"), {PAINT_FIELD_PRESS_OPACITY}},
    {TEXT("press_opacity_to"), {PAINT_FIELD_PRESS_OPACITY_TO}},
    {TEXT("press_scale"), {PAINT_FIELD_PRESS_SCALE}},
    {TEXT("press_background_color"), {PAINT_FIELD_PRESS_BACKGROUND_COLOR}},
    {TEXT("animation"), {PAINT_FIELD_ANIMATION}},
    {TEXT("exit_animation"), {PAINT_FIELD_EXIT_ANIMATION}},
    {TEXT("animation_timeline"), {PAINT_FIELD_ANIMATION_TIMELINE}},
    {TEXT("animation_range"), {PAINT_FIELD_ANIMATION_RANGE}},
    {TEXT("timeline_scope"), {PAINT_FIELD_TIMELINE_SCOPE}},
    {TEXT("scroll_timeline_name"), {PAINT_FIELD_SCROLL_TIMELINE_NAME}},
    {TEXT("scroll_timeline_axis"), {PAINT_FIELD_SCROLL_TIMELINE_AXIS}},
    {TEXT("drag_timeline"), {PAINT_FIELD_DRAG_TIMELINE}},
    {TEXT("scroll_edge_effect_hidden"), {PAINT_FIELD_SCROLL_EDGE_HIDDEN}},
    {TEXT("cursor"), {PAINT_FIELD_CURSOR}},
    {TEXT("r"), {PAINT_FIELD_VECTOR_METRIC, .vector_metric = 0}},
    {TEXT("stroke_width"), {PAINT_FIELD_VECTOR_METRIC, .vector_metric = 1}},
    {TEXT("stroke_opacity"), {PAINT_FIELD_VECTOR_METRIC, .vector_metric = 2}},
    {TEXT("cx"), {PAINT_FIELD_VECTOR_METRIC, .vector_metric = 3}},
    {TEXT("cy"), {PAINT_FIELD_VECTOR_METRIC, .vector_metric = 4}},
    {TEXT("x"), {PAINT_FIELD_VECTOR_METRIC, .vector_metric = 5}},
    {TEXT("y"), {PAINT_FIELD_VECTOR_METRIC, .vector_metric = 6}},
    {TEXT("rx"), {PAINT_FIELD_VECTOR_METRIC, .vector_metric = 7}},
    {TEXT("ry"), {PAINT_FIELD_VECTOR_METRIC, .vector_metric = 8}},
    {TEXT("stroke_dashoffset"), {PAINT_FIELD_VECTOR_METRIC, .vector_metric = 9}},
    {TEXT("stroke_dasharray"), {PAINT_FIELD_STROKE_DASHARRAY}},
    {TEXT("border_color_top"), {PAINT_FIELD_BORDER, .border = 0}},
    {TEXT("border_color_right"), {PAINT_FIELD_BORDER, .border = 1}},
    {TEXT("border_color_bottom"), {PAINT_FIELD_BORDER, .border = 2}},
    {TEXT("border_color_left"), {PAINT_FIELD_BORDER, .border = 3}},
    {TEXT("border_radius_top_left"), {PAINT_FIELD_CORNER, .corner = 0}},
    {TEXT("border_radius_top_right"), {PAINT_FIELD_CORNER, .corner = 1}},
    {TEXT("border_radius_bottom_right"), {PAINT_FIELD_CORNER, .corner = 2}},
    {TEXT("border_radius_bottom_left"), {PAINT_FIELD_CORNER, .corner = 3}},
};

// paint_field.rs:56-98
struct paint_field_option paint_field_field(struct slice name) {
    for (size_t i = 0; i < sizeof PAINT_FIELDS / sizeof *PAINT_FIELDS; i++)
        if (slice_equal(name, PAINT_FIELDS[i].name))
            return (struct paint_field_option){true, PAINT_FIELDS[i].field};
    return (struct paint_field_option){};
}

// paint_field.rs:101-111
bool paint_field_is_timeline(struct paint_field self) {
    switch (self.kind) {
    case PAINT_FIELD_ANIMATION_TIMELINE:
    case PAINT_FIELD_ANIMATION_RANGE:
    case PAINT_FIELD_SCROLL_TIMELINE_NAME:
    case PAINT_FIELD_SCROLL_TIMELINE_AXIS:
    case PAINT_FIELD_DRAG_TIMELINE:
    case PAINT_FIELD_TIMELINE_SCOPE:
        return true;
    default:
        return false;
    }
}
