// engine/core-layout/src/leaf/button.rs
#include "../core-layout.h"
#include <stdckdint.h>

static int32_t button_max(int32_t a, int32_t b) {
    return a > b ? a : b;
}

static int32_t button_min(int32_t a, int32_t b) {
    return a < b ? a : b;
}

static int32_t button_clamp(int32_t x, int32_t low, int32_t high) {
    return x < low ? low : x > high ? high : x;
}

// `i32::saturating_add`
static int32_t button_saturating_add(int32_t a, int32_t b) {
    int32_t sum;
    if (ckd_add(&sum, a, b))
        return b > 0 ? INT32_MAX : INT32_MIN;
    return sum;
}

// `point_units(v).unwrap_or_default()`
static int32_t button_point_units(float v) {
    int32_t units = 0;
    struct core_fault error = {};
    if (!points_point_units(v, &units, &error))
        return 0;
    return units;
}

#if EXACT_BUTTON_METRICS
// button.rs:4-20
bool button_has_custom_caption_style(const struct computed_style *style) {
    return computed_style_written(style, STYLE_PROP_ID_FONT_SIZE)
           || computed_style_written(style, STYLE_PROP_ID_WEIGHT)
           || computed_style_written(style, STYLE_PROP_ID_LINE_HEIGHT)
           || computed_style_written(style, STYLE_PROP_ID_FONT_STYLE)
           || computed_style_written(style, STYLE_PROP_ID_FONT_VARIANT_NUMERIC)
           || computed_style_written(style, STYLE_PROP_ID_FONT_FAMILY)
           || computed_style_written(style, STYLE_PROP_ID_LETTER_SPACING)
           || computed_style_written(style, STYLE_PROP_ID_WHITE_SPACE)
           || computed_style_written(style, STYLE_PROP_ID_LINE_CLAMP)
           || computed_style_written(style, STYLE_PROP_ID_TEXT_ALIGN);
}

// button.rs:22-51
struct u32_x2_button_metrics_shared_pair_option button_configured(const struct computed_style *style,
                                                                  const struct text_source *source) {
    struct u32_x2 configuration = computed_style_button_configuration(style);
    uint32_t btn_style = configuration.at[0], size = configuration.at[1];
    if (size == 0 || style->flex_direction != VALUE_FLEX_DIRECTION_ROW
        || computed_style_control_corner_style(style) != 0
        || button_has_custom_caption_style(style)
        // UIKit measured the captions in the system's language.
        || !language_equal(computed_style_typography(style).language, (struct language){})
        || computed_style_written(style, STYLE_PROP_ID_PADDING)
        || computed_style_written(style, STYLE_PROP_ID_PAD_TOP)
        || computed_style_written(style, STYLE_PROP_ID_PAD_RIGHT)
        || computed_style_written(style, STYLE_PROP_ID_PAD_BOTTOM)
        || computed_style_written(style, STYLE_PROP_ID_PAD_LEFT)
        || computed_style_written(style, STYLE_PROP_ID_GAP)
        || computed_style_written(style, STYLE_PROP_ID_ROW_GAP)
        || computed_style_written(style, STYLE_PROP_ID_COLUMN_GAP))
        return (struct u32_x2_button_metrics_shared_pair_option){};
    struct u32_option ordinal = kind_measured_button_ordinal(btn_style);
    if (!ordinal.some || !source->buttons)
        return (struct u32_x2_button_metrics_shared_pair_option){};
    return (struct u32_x2_button_metrics_shared_pair_option){true,
                                                             {{ordinal.value, size}, SHARE(source->buttons)}};
}

// button.rs:67-83
struct button_leaf button_leaf_new(struct u32_x2 configuration, struct button_metrics *metrics,
                                   struct slice title, struct slice_option titles,
                                   struct f32_f32_pair_option symbol) {
    struct f32_f32_pair points = symbol.some ? symbol.value : (struct f32_f32_pair){};
    struct button_leaf leaf = {
        .metrics = metrics,
        .configuration = configuration,
        .title = title,
        .symbol = {{button_point_units(points.first), button_point_units(points.second)}},
    };
    for (size_t i = 0; i < sizeof leaf.titles.at / sizeof leaf.titles.at[0]; i++)
        leaf.titles.at[i] = titles;
    return leaf;
}

// button.rs:85-98
bool button_leaf_try_new(struct u32_x2 configuration, struct button_metrics *metrics, struct slice title,
                         struct slice_option titles, struct f32_f32_pair_option symbol,
                         struct button_leaf *out, struct slice *error) {
    struct button_leaf leaf = button_leaf_new(configuration, metrics, title, titles, symbol);
    struct measurement face;
    enum leaf_failure failure;
    if (!button_leaf_face(&leaf, (struct i32_option){}, &face, &failure)) {
        *error = leaf.title;
        return false;
    }
    *out = leaf;
    return true;
}

// button.rs:102-120
bool button_leaf_face(struct button_leaf *self, struct i32_option width, struct measurement *out,
                      enum leaf_failure *error) {
    struct measurement face;
    TRY(button_leaf_receipt(self, self->title, width, &face, error));
    if (!SIZING_TITLES) {
        *out = face;
        return true;
    }
    int32_t own = face.height;
    for (size_t i = 0; i < sizeof self->titles.at / sizeof self->titles.at[0]; i++) {
        if (!self->titles.at[i].some)
            continue;
        EACH (title, reservation_titles(self->titles.at[i].value)) {
            struct measurement other;
            TRY(button_leaf_receipt(self, *title, width, &other, error));
            face.width = button_max(face.width, other.width);
            face.height = button_max(face.height, other.height);
        }
    }
    face.baseline += (face.height - own) / 2;
    *out = face;
    return true;
}

// button.rs:122-131
bool button_leaf_receipt(struct button_leaf *self, struct slice title, struct i32_option width,
                         struct measurement *out, enum leaf_failure *error) {
    struct button_request request = {self->configuration, title, self->symbol, width};
    struct core_fault fault = {};
    if (!button_metrics_button_receipt(self->metrics, request, out, &fault)) {
        *error = LEAF_FAILURE_INVALID_REPLY;
        return false;
    }
    return true;
}

// button.rs:139-141
int32_t button_leaf_first_line(struct button_leaf *self) {
    return self->first_line;
}

// button.rs:143-145
bool button_leaf_natural_block_is_final(struct button_leaf *self) {
    (void)self;
    return true;
}

// button.rs:147-173
bool button_leaf_measure(struct button_leaf *self, struct layout_unit_option_x2 known,
                         struct leaf_metrics *out, enum leaf_failure *error) {
    struct measurement natural, minimum, offered;
    TRY(button_leaf_face(self, (struct i32_option){}, &natural, error));
    TRY(button_leaf_face(self, (struct i32_option){true, 0}, &minimum, error));
    offered = natural;
    if (known.at[0].some && layout_unit_raw(known.at[0].value) < natural.width)
        TRY(button_leaf_face(self, (struct i32_option){true, layout_unit_raw(known.at[0].value)}, &offered,
                             error));
    struct layout_unit width = known.at[0].some ? known.at[0].value : layout_unit_from_raw(natural.width);
    struct layout_unit height = known.at[1].some ? known.at[1].value : layout_unit_from_raw(offered.height);
    struct leaf_metrics result = leaf_metrics_fixed((struct layout_unit_x2){{width, height}});
    result.contributions.at[0] = (struct min_max_sizes){
        layout_unit_from_raw(button_min(minimum.width, natural.width)),
        layout_unit_from_raw(natural.width),
    };
    result.contributions.at[1] = (struct min_max_sizes){
        layout_unit_from_raw(offered.height),
        layout_unit_from_raw(offered.height),
    };
    // A constrained face centres the same title in the remaining block space.
    int32_t baseline =
        button_clamp(button_saturating_add(offered.baseline, (layout_unit_raw(height) - offered.height) / 2),
                     0, layout_unit_raw(height));
    self->first_line = baseline;
    result.baseline = (struct layout_unit_option){true, layout_unit_from_raw(baseline)};
    *out = result;
    return true;
}
#endif
