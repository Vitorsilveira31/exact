// contract/lower/src/controls/native_rows.rs
#include "../lower.h"

static const enum generated_style_id NATIVE_ROWS_1[] = {
    GENERATED_STYLE_ID_CONTROL_SIZE,
    GENERATED_STYLE_ID_CONTROL_CORNER_STYLE,
    GENERATED_STYLE_ID_FLEX_DIRECTION,
    GENERATED_STYLE_ID_ROW_GAP,
    GENERATED_STYLE_ID_COLUMN_GAP,
    GENERATED_STYLE_ID_ALIGN_ITEMS,
    GENERATED_STYLE_ID_JUSTIFY_CONTENT,
    GENERATED_STYLE_ID_FONT_SIZE,
    GENERATED_STYLE_ID_FONT_WEIGHT,
    GENERATED_STYLE_ID_FONT_FAMILY,
    GENERATED_STYLE_ID_WHITE_SPACE,
    GENERATED_STYLE_ID_LINE_CLAMP,
    GENERATED_STYLE_ID_TEXT_ALIGN,
    GENERATED_STYLE_ID_TEXT_COLOR,
    GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT,
    GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT,
    GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT,
    GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT,
    GENERATED_STYLE_ID_PADDING_TOP,
    GENERATED_STYLE_ID_PADDING_RIGHT,
    GENERATED_STYLE_ID_PADDING_BOTTOM,
    GENERATED_STYLE_ID_PADDING_LEFT,
    GENERATED_STYLE_ID_PADDING_INLINE_START,
    GENERATED_STYLE_ID_PADDING_INLINE_END,
    GENERATED_STYLE_ID_POINTER_EVENTS,
    GENERATED_STYLE_ID_WIDTH,
    GENERATED_STYLE_ID_HEIGHT,
    GENERATED_STYLE_ID_MIN_WIDTH,
    GENERATED_STYLE_ID_MIN_HEIGHT,
    GENERATED_STYLE_ID_MAX_WIDTH,
    GENERATED_STYLE_ID_MAX_HEIGHT,
    GENERATED_STYLE_ID_MARGIN_TOP,
    GENERATED_STYLE_ID_MARGIN_RIGHT,
    GENERATED_STYLE_ID_MARGIN_BOTTOM,
    GENERATED_STYLE_ID_MARGIN_LEFT,
    GENERATED_STYLE_ID_MARGIN_INLINE_START,
    GENERATED_STYLE_ID_MARGIN_INLINE_END,
    GENERATED_STYLE_ID_ALIGN_SELF,
    GENERATED_STYLE_ID_FLEX_GROW,
    GENERATED_STYLE_ID_FLEX_SHRINK,
    GENERATED_STYLE_ID_FLEX_BASIS,
    GENERATED_STYLE_ID_POSITION_TYPE,
    GENERATED_STYLE_ID_TOP,
    GENERATED_STYLE_ID_RIGHT,
    GENERATED_STYLE_ID_BOTTOM,
    GENERATED_STYLE_ID_LEFT,
    GENERATED_STYLE_ID_INSET_BLOCK_START,
    GENERATED_STYLE_ID_INSET_BLOCK_END,
    GENERATED_STYLE_ID_INSET_INLINE_START,
    GENERATED_STYLE_ID_INSET_INLINE_END,
    GENERATED_STYLE_ID_ASPECT_RATIO,
    GENERATED_STYLE_ID_DISPLAY,
    GENERATED_STYLE_ID_Z_INDEX,
    GENERATED_STYLE_ID_GRID_COLUMN,
    GENERATED_STYLE_ID_GRID_ROW,
    GENERATED_STYLE_ID_OPACITY,
    GENERATED_STYLE_ID_VISIBILITY,
    GENERATED_STYLE_ID_TRANSLATE,
    GENERATED_STYLE_ID_TRANSLATE_VELOCITY,
    GENERATED_STYLE_ID_TRANSLATE_PERCENT,
    GENERATED_STYLE_ID_TRANSLATE_Z,
    GENERATED_STYLE_ID_SCALE,
    GENERATED_STYLE_ID_ROTATE,
    GENERATED_STYLE_ID_ROTATE_AXIS,
    GENERATED_STYLE_ID_TRANSFORM,
    GENERATED_STYLE_ID_TRANSFORM_ORIGIN,
    GENERATED_STYLE_ID_CLIP_PATH,
    GENERATED_STYLE_ID_ACCENT_COLOR,
    GENERATED_STYLE_ID_OUTLINE_STYLE,
    GENERATED_STYLE_ID_APPEARANCE,
    GENERATED_STYLE_ID_TRANSITION,
    GENERATED_STYLE_ID_ANIMATION,
    GENERATED_STYLE_ID_EXIT_ANIMATION,
    GENERATED_STYLE_ID_PRESS_HAPTIC,
    GENERATED_STYLE_ID_PRESS_SCALE,
    GENERATED_STYLE_ID_PRESS_OPACITY,
    GENERATED_STYLE_ID_PRESS_OPACITY_TO,
    GENERATED_STYLE_ID_PRESS_BACKGROUND_COLOR,
    GENERATED_STYLE_ID_PRESS_COLOR,
    GENERATED_STYLE_ID_HIT_SLOP_TOP,
    GENERATED_STYLE_ID_HIT_SLOP_RIGHT,
    GENERATED_STYLE_ID_HIT_SLOP_BOTTOM,
    GENERATED_STYLE_ID_HIT_SLOP_LEFT,
};
const struct generated_style_id_list NATIVE_ROWS = {(void *)NATIVE_ROWS_1, 83, 0};

// native_rows.rs:100-102
bool native_rows_native_row(enum generated_style_id id) {
    for (uint32_t i = 0; i < NATIVE_ROWS.count; i++)
        if (NATIVE_ROWS.at[i] == id)
            return true;
    return false;
}

// native_rows.rs:105-108
bool native_rows_native_motion(enum property_property p) {
    return p == PROPERTY_PROPERTY_OPACITY || p == PROPERTY_PROPERTY_TRANSLATE || p == PROPERTY_PROPERTY_SCALE
           || p == PROPERTY_PROPERTY_ROTATE;
}

// native_rows.rs:112-120
bool native_rows_may_be_empty(const struct expr *e) {
    switch (e->kind) {
    case EXPR_STR:
        return slice_trim(e->str.text).length == 0;
    case EXPR_NONE:
        return true;
    case EXPR_TERNARY:
        return native_rows_may_be_empty(e->ternary.yes) || native_rows_may_be_empty(e->ternary.no);
    case EXPR_TYPED:
        return native_rows_may_be_empty(e->typed.value);
    case EXPR_LET:
        return native_rows_may_be_empty(e->let.body);
    default:
        return false;
    }
}

// native_rows.rs:123-131
bool native_rows_always_empty(const struct expr *e) {
    switch (e->kind) {
    case EXPR_STR:
        return slice_trim(e->str.text).length == 0;
    case EXPR_NONE:
        return true;
    case EXPR_TERNARY:
        return native_rows_always_empty(e->ternary.yes) && native_rows_always_empty(e->ternary.no);
    case EXPR_TYPED:
        return native_rows_always_empty(e->typed.value);
    case EXPR_LET:
        return native_rows_always_empty(e->let.body);
    default:
        return false;
    }
}

// native_rows.rs:134-145
struct slice_list_option native_rows_literals(const struct expr *e) {
    switch (e->kind) {
    case EXPR_STR: {
        struct slice_list out = {};
        PUSH(&out, e->str.text);
        return (struct slice_list_option){true, out};
    }
    case EXPR_TERNARY: {
        struct slice_list_option yes = native_rows_literals(e->ternary.yes);
        if (!yes.some)
            return (struct slice_list_option){};
        struct slice_list_option no = native_rows_literals(e->ternary.no);
        if (!no.some)
            return (struct slice_list_option){};
        EXTEND(&yes.value, no.value);
        return yes;
    }
    case EXPR_LET:
        return native_rows_literals(e->let.body);
    default:
        return (struct slice_list_option){};
    }
}

// native_rows.rs:147-156
bool native_rows_button_line_clamp_ok(const struct expr *e) {
    switch (e->kind) {
    case EXPR_NUMBER:
        return e->number.value == 0.0 || e->number.value == 1.0;
    case EXPR_NONE:
        return true;
    case EXPR_STR:
        return slice_in(slice_trim(e->str.text), "none", "0", "1");
    case EXPR_TERNARY:
        return native_rows_button_line_clamp_ok(e->ternary.yes)
               && native_rows_button_line_clamp_ok(e->ternary.no);
    case EXPR_LET:
        return native_rows_button_line_clamp_ok(e->let.body);
    case EXPR_TYPED:
        return native_rows_button_line_clamp_ok(e->typed.value);
    default:
        return false;
    }
}
