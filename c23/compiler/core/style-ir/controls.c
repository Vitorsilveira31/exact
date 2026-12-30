// engine/core/src/style_ir/controls.rs
#include "../core.h"

const struct style_prop_id STYLE_PROP_ID_CONTROL_SIZE = {.value = 88};
const struct style_prop_id STYLE_PROP_ID_BUTTON_STYLE = {.value = 89};
const struct style_prop_id STYLE_PROP_ID_CONTROL_CORNER_STYLE = {.value = 91};

static uint32_t computed_style_control_keyword(const struct computed_style *self,
                                               struct style_prop_id property);

static bool u16_x4_is_zero(struct u16_x4 edges) {
    return !edges.at[0] && !edges.at[1] && !edges.at[2] && !edges.at[3];
}

static bool i16_x4_is_zero(struct i16_x4 edges) {
    return !edges.at[0] && !edges.at[1] && !edges.at[2] && !edges.at[3];
}

// controls.rs:9-13
bool style_prop_id_paints_edge(struct style_prop_id self) {
    return style_prop_id_equal(self, STYLE_PROP_ID_CONTROL_CORNER_STYLE)
           || style_prop_id_border_width_side(self).some || style_prop_id_border_style_side(self).some;
}

// controls.rs:18-26
struct u16_u16_x4_option_i16_x4_triple computed_style_safe_area_policy(const struct computed_style *self) {
    struct value_style_value_option value = computed_style_extension(self, STYLE_PROP_ID_SAFE_AREA);
    if (!value.some)
        return (struct u16_u16_x4_option_i16_x4_triple){};
    struct value_style_value v = value.value;
    if (v.kind == VALUE_STYLE_VALUE_KEYWORD)
        return (struct u16_u16_x4_option_i16_x4_triple){.first = v.keyword};
    if (v.kind == VALUE_STYLE_VALUE_SAFE_ADJUSTMENT)
        return (struct u16_u16_x4_option_i16_x4_triple){.first = v.safe_adjustment.first};
    if (v.kind == VALUE_STYLE_VALUE_CONTROLLER_ADJUSTMENT)
        return (struct u16_u16_x4_option_i16_x4_triple){.first = v.controller_adjustment.first,
                                                        .third = v.controller_adjustment.second};
    if (v.kind == VALUE_STYLE_VALUE_SAFE_PADDING && !u16_x4_is_zero(v.safe_padding))
        return (struct u16_u16_x4_option_i16_x4_triple){.second = {true, v.safe_padding}};
    return (struct u16_u16_x4_option_i16_x4_triple){};
}

// controls.rs:28-34
struct i32_x4_option computed_style_safe_area_reservation(const struct computed_style *self) {
    struct value_style_value_option value = computed_style_extension(self, STYLE_PROP_ID_SAFE_AREA);
    if (!value.some)
        return (struct i32_x4_option){};
    struct value_style_value v = value.value;
    if (v.kind == VALUE_STYLE_VALUE_SAFE_PADDING && !u16_x4_is_zero(v.safe_padding)) {
        struct i32_x4 edges = {
            .at = {v.safe_padding.at[0], v.safe_padding.at[1], v.safe_padding.at[2], v.safe_padding.at[3]}};
        return (struct i32_x4_option){true, edges};
    }
    if (v.kind == VALUE_STYLE_VALUE_SAFE_ADJUSTMENT && !i16_x4_is_zero(v.safe_adjustment.second)) {
        struct i16_x4 adjustment = v.safe_adjustment.second;
        struct i32_x4 edges = {
            .at = {adjustment.at[0], adjustment.at[1], adjustment.at[2], adjustment.at[3]}};
        return (struct i32_x4_option){true, edges};
    }
    return (struct i32_x4_option){};
}

// controls.rs:36-41
static uint32_t computed_style_control_keyword(const struct computed_style *self,
                                               struct style_prop_id property) {
    struct value_style_value_option value = computed_style_extension(self, property);
    if (value.some && value.value.kind == VALUE_STYLE_VALUE_KEYWORD)
        return value.value.keyword;
    return 0;
}

// controls.rs:44-46
struct u32_x2 computed_style_button_configuration(const struct computed_style *self) {
    return (struct u32_x2){.at = {computed_style_control_keyword(self, STYLE_PROP_ID_BUTTON_STYLE),
                                  computed_style_control_keyword(self, STYLE_PROP_ID_CONTROL_SIZE)}};
}

// controls.rs:48-52
struct bool_value_style_value_pair computed_style_caption_axis(const struct computed_style *self) {
    bool column = self->flex_direction == VALUE_FLEX_DIRECTION_COLUMN
                  || self->flex_direction == VALUE_FLEX_DIRECTION_COLUMN_REVERSE;
    return (struct bool_value_style_value_pair){column, self->gap.at[column ? 0 : 1]};
}

// The style that writes `property` first, the title's `text` before the button's, or null.
static const struct computed_style *title_nearest(const struct computed_style *caption,
                                                  const struct computed_style *button,
                                                  struct style_prop_id property) {
    if (caption && computed_style_written(caption, property))
        return caption;
    if (button && computed_style_written(button, property))
        return button;
    return nullptr;
}

// controls.rs:56-71
uint32_t computed_style_title_line_break(const struct computed_style *caption,
                                         const struct computed_style *button) {
    const struct computed_style *clamp = title_nearest(caption, button, STYLE_PROP_ID_LINE_CLAMP);
    if (clamp && computed_style_typography(clamp).clamp == 1)
        return 1;
    const struct computed_style *space = title_nearest(caption, button, STYLE_PROP_ID_WHITE_SPACE);
    if (!space)
        return 0;
    // `nowrap` and `pre` do not break a line.
    uint8_t white_space = computed_style_white_space(space);
    return white_space == 1 || white_space == 2 ? 1 : 2;
}

// controls.rs:72-74
uint32_t computed_style_control_corner_style(const struct computed_style *self) {
    return computed_style_control_keyword(self, STYLE_PROP_ID_CONTROL_CORNER_STYLE);
}

// controls.rs:75-80
struct bool_option computed_style_interactive(const struct computed_style *self) {
    struct value_style_value_option value = computed_style_extension(self, STYLE_PROP_ID_POINTER_EVENTS);
    if (value.some && value.value.kind == VALUE_STYLE_VALUE_KEYWORD)
        return (struct bool_option){true, value.value.keyword != 0};
    return (struct bool_option){};
}

// controls.rs:82-85
bool computed_style_content_sized_field(const struct computed_style *self) {
    struct value_style_value_option value = computed_style_extension(self, STYLE_PROP_ID_FIELD_SIZING);
    return EXACT_NATIVE && value.some && value.value.kind == VALUE_STYLE_VALUE_KEYWORD
           && value.value.keyword == 1;
}
