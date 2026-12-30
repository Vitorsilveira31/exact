// engine/core-layout/src/leaf/subtitle.rs
#include "../core-layout.h"

static void core_layout_driver_caption_texts(struct core_layout_driver *self, const struct node_meta *owner,
                                             struct node_meta_ref_list *out);

static int32_t subtitle_saturating_add(int32_t a, int32_t b) {
    int64_t sum = (int64_t)a + b;
    if (sum > INT32_MAX)
        return INT32_MAX;
    if (sum < INT32_MIN)
        return INT32_MIN;
    return (int32_t)sum;
}

static int32_t subtitle_max(int32_t a, int32_t b) {
    return a > b ? a : b;
}

// `as i32` of a float: truncated, saturated at both ends, and 0 for NaN.
static int32_t subtitle_f32_to_i32(float x) {
    if (x >= 2147483648.f)
        return INT32_MAX;
    if (x <= -2147483648.f)
        return INT32_MIN;
    if (!(x > -2147483648.f))
        return 0;
    return (int32_t)x;
}

// `LayoutUnit::from_f64(p, Rounding::Ceil)` as its raw value, or 0 when there is none.
static int32_t subtitle_units(float p) {
    struct layout_unit unit = {};
    enum unit_diagnostic error = {};
    if (!layout_unit_from_f64(p, ROUNDING_CEIL, &unit, &error))
        return 0;
    return layout_unit_raw(unit);
}

// UIKit rounds each line up to a pixel. Whole points are enough at every scale.
static int32_t subtitle_whole(int32_t units) {
    return subtitle_saturating_add(units, 63) / 64 * 64;
}

// subtitle.rs:19-30
struct f32_i32_x2_pair subtitle_metrics(bool appkit, uint32_t control, float body) {
    if (appkit) {
        if (control == 1)
            return (struct f32_i32_x2_pair){9.f, {{-8, -11}}};
        if (control == 2)
            return (struct f32_i32_x2_pair){10.f, {{-4, -5}}};
        if (control == 4)
            return (struct f32_i32_x2_pair){10.f, {{4, 0}}};
        return (struct f32_i32_x2_pair){10.f, {{0, -4}}};
    }
    // The subtitle of a mini or small button does not follow the reader's text size.
    if (control == 1 || control == 2)
        return (struct f32_i32_x2_pair){12.f, {{-4, -2}}};
    if (control == 4)
        return (struct f32_i32_x2_pair){subtitle_points(body), {{16, 18}}};
    return (struct f32_i32_x2_pair){subtitle_points(body), {{0, 2}}};
}

// subtitle.rs:33-47
float subtitle_points(float body) {
    static const float SIZES[9][2] = {
        {17.f, 13.f}, {19.f, 15.f}, {21.f, 17.f}, {23.f, 19.f}, {28.f, 23.f},
        {33.f, 27.f}, {40.f, 33.f}, {47.f, 38.f}, {53.f, 44.f},
    };
    for (size_t i = 9; i-- > 0;)
        if (body >= SIZES[i][0])
            return SIZES[i][1];
    return 12.f;
}

// subtitle.rs:52-83
struct subtitle_option core_layout_driver_split_subtitle(struct core_layout_driver *self,
                                                         const struct node_meta *button,
                                                         struct builder *title,
                                                         struct font_size_option *title_font) {
    if (button->style->flex_direction != VALUE_FLEX_DIRECTION_COLUMN)
        return (struct subtitle_option){};
    struct node_meta_ref_list texts = {};
    core_layout_driver_caption_texts(self, button, &texts);
    if (texts.count != 2)
        return (struct subtitle_option){};
    const struct node_meta *first = texts.at[0];
    const struct node_meta *second = texts.at[1];
    *title = (struct builder){};
    put(title, slice_trim(driver_text_deref(&first->text)));
    struct font_size font = points_font_size(second->kind, second->style);
    struct u32_x2 configuration = computed_style_button_configuration(button->style);
    uint32_t control = configuration.at[1];
    struct f32_i32_x2_pair metrics = subtitle_metrics(EXACT_HOST_APPKIT, control, font_size_points(font));
    // `NSFont.systemFontSize(for:)`, which the Mac host gives a title without a size.
    if (EXACT_HOST_APPKIT && (control == 1 || control == 2) && !text_presentation_font(first->style->text)) {
        int32_t size = control == 1 ? 9 : 11;
        if (title_font->some)
            title_font->value = font_size_resized(title_font->value, size * 64, first->style->text.start);
    }
    if (!text_presentation_font(second->style->text))
        font = font_size_resized(font, subtitle_f32_to_i32(metrics.first * 64.f), second->style->text.start);
    struct i32_x2 insets = metrics.second;
    for (uint32_t i = 0; i < 2; i++)
        insets.at[i] *= 64;
    return (struct subtitle_option){
        true, {.text = slice_trim(driver_text_deref(&second->text)), .font = font, .insets = insets}};
}

// subtitle.rs:85-98
static void core_layout_driver_caption_texts(struct core_layout_driver *self, const struct node_meta *owner,
                                             struct node_meta_ref_list *out) {
    if (!owner->captions)
        return;
    EACH (id, *owner->captions) {
        const struct node_meta *meta =
            layout_pages_pages_node_meta_box_find(&self->nodes, node_key_slot(core_layout_slot_key(*id)));
        if (!meta || meta->style->display == VALUE_DISPLAY_NONE)
            continue;
        if ((meta->kind == LAYOUT_KIND_TEXT || meta->kind == LAYOUT_KIND_ABSENT_TEXT)
            && slice_trim(driver_text_deref(&meta->text)).length)
            PUSH(out, meta);
        core_layout_driver_caption_texts(self, meta, out);
    }
}

// subtitle.rs:102-105
void core_leaf_set_subtitle(struct core_leaf *self, struct subtitle subtitle) {
    if (!self->extras)
        self->extras = NEW(struct leaf_extras);
    self->extras->subtitle = (struct subtitle_option){true, subtitle};
}

// subtitle.rs:109-143
void core_leaf_add_subtitle(struct core_leaf *self, const struct text_source *measurer,
                            struct i32_option room, struct i32_mut_x2 arg3, struct i32_x3 *chrome) {
    if (!self->extras || !self->extras->subtitle.some)
        return;
    const struct subtitle *line = &self->extras->subtitle.value;
    struct measure_font font = {.size = line->font};
    struct measurement_f32_x3_option_pair measured = {};
    struct core_fault error = {};
    if (!core_leaf_title_text(measurer, line->text, font, room, &measured, &error))
        return;
    int32_t w = 0, h = 0;
    if (measured.second.some) {
        w = subtitle_units(measured.second.value.at[0]);
        h = subtitle_units(measured.second.value.at[1]);
    }
    int32_t *width = arg3.at[0];
    int32_t *height = arg3.at[1];
    *width = subtitle_max(subtitle_max(measured.first.width, w), *width);
    *height = subtitle_whole(*height) + 64 + subtitle_whole(subtitle_max(measured.first.height, h));
    for (uint32_t i = 0; i < 2; i++) {
        int32_t *inset = &chrome->at[i];
        if (*inset > 0)
            *inset = subtitle_max(subtitle_saturating_add(*inset, line->insets.at[i]), 0);
    }
    // An `NSButtonCell` with two lines has a height of its own at every control size.
    if (EXACT_HOST_APPKIT)
        chrome->at[2] = 0;
}
