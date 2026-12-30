// exact-schema/out/schema.rs
#include "../schema.h"

// schema.rs:7171-7435
enum style_codec generated_style_id_codec(enum generated_style_id self) {
    static const enum style_codec CODEC_OF[] = {
        [GENERATED_STYLE_ID_WIDTH] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_HEIGHT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_MIN_WIDTH] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_MIN_HEIGHT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_MAX_WIDTH] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_MAX_HEIGHT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_PADDING_TOP] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_PADDING_RIGHT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_PADDING_BOTTOM] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_PADDING_LEFT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_MARGIN_TOP] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_MARGIN_RIGHT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_MARGIN_BOTTOM] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_MARGIN_LEFT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_FLEX_DIRECTION] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_FLEX_WRAP] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_JUSTIFY_CONTENT] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_ALIGN_ITEMS] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_ALIGN_SELF] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_ALIGN_CONTENT] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_FLEX_GROW] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_FLEX_SHRINK] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_FLEX_BASIS] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_POSITION_TYPE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_TOP] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_RIGHT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_BOTTOM] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_LEFT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_ROW_GAP] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_COLUMN_GAP] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_ASPECT_RATIO] = STYLE_CODEC_ASPECT_RATIO,
        [GENERATED_STYLE_ID_DISPLAY] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_BOX_SIZING] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_OVERFLOW_X] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_OVERFLOW_Y] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_Z_INDEX] = STYLE_CODEC_AUTO_I32,
        [GENERATED_STYLE_ID_GRID_AUTO_FLOW] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_GRID_TEMPLATE_COLUMNS] = STYLE_CODEC_TRACKS,
        [GENERATED_STYLE_ID_GRID_TEMPLATE_ROWS] = STYLE_CODEC_TRACKS,
        [GENERATED_STYLE_ID_GRID_COLUMN] = STYLE_CODEC_PLACEMENT,
        [GENERATED_STYLE_ID_GRID_ROW] = STYLE_CODEC_PLACEMENT,
        [GENERATED_STYLE_ID_JUSTIFY_ITEMS] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_DIRECTION] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_BORDER_WIDTH_TOP] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_BORDER_WIDTH_LEFT] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_BACKGROUND_COLOR] = STYLE_CODEC_KEYWORD_COLOR,
        [GENERATED_STYLE_ID_OPACITY] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_BORDER_COLOR_TOP] = STYLE_CODEC_KEYWORD_COLOR,
        [GENERATED_STYLE_ID_BORDER_COLOR_RIGHT] = STYLE_CODEC_KEYWORD_COLOR,
        [GENERATED_STYLE_ID_BORDER_COLOR_BOTTOM] = STYLE_CODEC_KEYWORD_COLOR,
        [GENERATED_STYLE_ID_BORDER_COLOR_LEFT] = STYLE_CODEC_KEYWORD_COLOR,
        [GENERATED_STYLE_ID_BOX_SHADOW] = STYLE_CODEC_BOX_SHADOW,
        [GENERATED_STYLE_ID_CARET_COLOR] = STYLE_CODEC_KEYWORD_COLOR,
        [GENERATED_STYLE_ID_BACKDROP_FILTER] = STYLE_CODEC_BACKDROP_FILTER,
        [GENERATED_STYLE_ID_TRANSLATE] = STYLE_CODEC_VEC2,
        [GENERATED_STYLE_ID_SCALE] = STYLE_CODEC_VEC2,
        [GENERATED_STYLE_ID_ROTATE] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_OBJECT_FIT] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_FONT_SIZE] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_FONT_WEIGHT] = STYLE_CODEC_U16,
        [GENERATED_STYLE_ID_FONT_STYLE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_FONT_FAMILY] = STYLE_CODEC_U16,
        [GENERATED_STYLE_ID_TEXT_ALIGN] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_LINE_HEIGHT] = STYLE_CODEC_LINE_HEIGHT,
        [GENERATED_STYLE_ID_LETTER_SPACING] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_TEXT_DECORATION_LINE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC] = STYLE_CODEC_U8,
        [GENERATED_STYLE_ID_LINE_CLAMP] = STYLE_CODEC_U32,
        [GENERATED_STYLE_ID_TEXT_OVERFLOW] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_TEXT_COLOR] = STYLE_CODEC_COLOR_VALUE,
        [GENERATED_STYLE_ID_TRANSITION] = STYLE_CODEC_TRANSITIONS,
        [GENERATED_STYLE_ID_WHITE_SPACE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_OVERSCROLL_BEHAVIOR_X] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_OVERSCROLL_BEHAVIOR_Y] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_FIELD_SIZING] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_SCROLL_SNAP_TYPE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_SCROLL_SNAP_ALIGN] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_TOUCH_ACTION] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_CLIP_PATH] = STYLE_CODEC_CLIP_PATH,
        [GENERATED_STYLE_ID_SCROLLBAR_WIDTH] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_TINT_COLOR] = STYLE_CODEC_KEYWORD_COLOR,
        [GENERATED_STYLE_ID_OVERFLOW_WRAP] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_BORDER_STYLE_TOP] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_BORDER_STYLE_RIGHT] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_BORDER_STYLE_LEFT] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_WRAP_FLOW] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_SHAPE_OUTSIDE] = STYLE_CODEC_SHAPE_OUTSIDE,
        [GENERATED_STYLE_ID_SHAPE_MARGIN] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_INTERPOLATE_SIZE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_SCROLL_BEHAVIOR] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_FILL] = STYLE_CODEC_PAINT,
        [GENERATED_STYLE_ID_STROKE] = STYLE_CODEC_PAINT,
        [GENERATED_STYLE_ID_STROKE_WIDTH] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_STROKE_LINECAP] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_STROKE_LINEJOIN] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_STROKE_MITERLIMIT] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_STROKE_DASHARRAY] = STYLE_CODEC_DASH_ARRAY,
        [GENERATED_STYLE_ID_STROKE_DASHOFFSET] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_FILL_OPACITY] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_STROKE_OPACITY] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_FILL_RULE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_CX] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_CY] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_R] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_ANIMATION] = STYLE_CODEC_ANIMATIONS,
        [GENERATED_STYLE_ID_X] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_Y] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_RX] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_RY] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_TRANSFORM] = STYLE_CODEC_TRANSFORM,
        [GENERATED_STYLE_ID_TRANSFORM_ORIGIN] = STYLE_CODEC_TRANSFORM_ORIGIN,
        [GENERATED_STYLE_ID_TRANSFORM_BOX] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_VECTOR_EFFECT] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_VISIBILITY] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_STOP_COLOR] = STYLE_CODEC_PAINT,
        [GENERATED_STYLE_ID_STOP_OPACITY] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_PAINT_ORDER] = STYLE_CODEC_PAINT_ORDER,
        [GENERATED_STYLE_ID_CLIP_RULE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_TEXT_ANCHOR] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_DOMINANT_BASELINE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_POINTER_EVENTS] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_MARKER_START] = STYLE_CODEC_MARKER,
        [GENERATED_STYLE_ID_MARKER_MID] = STYLE_CODEC_MARKER,
        [GENERATED_STYLE_ID_MARKER_END] = STYLE_CODEC_MARKER,
        [GENERATED_STYLE_ID_SVG_MASK] = STYLE_CODEC_MARKER,
        [GENERATED_STYLE_ID_MASK_TYPE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_FILTER] = STYLE_CODEC_FILTER,
        [GENERATED_STYLE_ID_FLOOD_COLOR] = STYLE_CODEC_PAINT,
        [GENERATED_STYLE_ID_FLOOD_OPACITY] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_LIGHTING_COLOR] = STYLE_CODEC_PAINT,
        [GENERATED_STYLE_ID_COLOR_INTERPOLATION_FILTERS] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_MIX_BLEND_MODE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_ISOLATION] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_TEXT_TRANSFORM] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_BACKGROUND_IMAGE] = STYLE_CODEC_BACKGROUND_IMAGE,
        [GENERATED_STYLE_ID_EXIT_ANIMATION] = STYLE_CODEC_ANIMATIONS,
        [GENERATED_STYLE_ID_LAYOUT_TRANSITION] = STYLE_CODEC_TRANSITIONS,
        [GENERATED_STYLE_ID_PRESS_SCALE] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_ACCENT_COLOR] = STYLE_CODEC_KEYWORD_COLOR,
        [GENERATED_STYLE_ID_APPEARANCE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_DRAG_TIMELINE] = STYLE_CODEC_DRAG_TIMELINE,
        [GENERATED_STYLE_ID_ANIMATION_TIMELINE] = STYLE_CODEC_ANIMATION_TIMELINE,
        [GENERATED_STYLE_ID_ANIMATION_RANGE] = STYLE_CODEC_ANIMATION_RANGE,
        [GENERATED_STYLE_ID_TIMELINE_SCOPE] = STYLE_CODEC_TIMELINE_SCOPE,
        [GENERATED_STYLE_ID_TEXT_SHADOW] = STYLE_CODEC_TEXT_SHADOW,
        [GENERATED_STYLE_ID_MASK_IMAGE] = STYLE_CODEC_MASK_IMAGE,
        [GENERATED_STYLE_ID_CORNER_SHAPE] = STYLE_CODEC_CORNER_SHAPE,
        [GENERATED_STYLE_ID_TEXT_STROKE_WIDTH] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_TEXT_STROKE_COLOR] = STYLE_CODEC_KEYWORD_COLOR,
        [GENERATED_STYLE_ID_BACKGROUND_CLIP] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_ROTATE_AXIS] = STYLE_CODEC_ROTATE_AXIS,
        [GENERATED_STYLE_ID_TRANSLATE_Z] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_PERSPECTIVE] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_PERSPECTIVE_ORIGIN] = STYLE_CODEC_TRANSFORM_ORIGIN,
        [GENERATED_STYLE_ID_BACKFACE_VISIBILITY] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_SYMBOL_RENDERING] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_SYMBOL_PALETTE] = STYLE_CODEC_SYMBOL_PALETTE,
        [GENERATED_STYLE_ID_SYMBOL_VALUE] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_SYMBOL_EFFECT] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_PRESS_HAPTIC] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_CONTENT_TRANSITION] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_SCROLL_EDGE_EFFECT] = STYLE_CODEC_U16,
        [GENERATED_STYLE_ID_HOVER_EFFECT] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_SMART_INVERT] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_BACKGROUND_ATTACHMENT] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_CURSOR] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_RESIZE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_USER_SELECT] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_ORDER] = STYLE_CODEC_I32,
        [GENERATED_STYLE_ID_POSITION_AREA] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_TEXT_INDENT] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_HYPHENS] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_TRANSLATE_PERCENT] = STYLE_CODEC_VEC2,
        [GENERATED_STYLE_ID_COLUMN_COUNT] = STYLE_CODEC_U16,
        [GENERATED_STYLE_ID_COLUMN_WIDTH] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_COLUMN_FILL] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_COLUMN_RULE_WIDTH] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_COLUMN_RULE_STYLE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_COLUMN_RULE_COLOR] = STYLE_CODEC_KEYWORD_COLOR,
        [GENERATED_STYLE_ID_WIDOWS] = STYLE_CODEC_U16,
        [GENERATED_STYLE_ID_ORPHANS] = STYLE_CODEC_U16,
        [GENERATED_STYLE_ID_BREAK_BEFORE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_BREAK_AFTER] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_BREAK_INSIDE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_DYNAMIC_RANGE_LIMIT] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_COLOR_SCHEME] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_ANIMATION_TRIGGER] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_SCROLL_PADDING_TOP] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_SCROLL_PADDING_RIGHT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_SCROLL_PADDING_BOTTOM] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_SCROLL_PADDING_LEFT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_CONTROL_SIZE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_CONTROL_CORNER_STYLE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_FIT] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_TEXT_BOX_TRIM] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_TEXT_BOX_EDGE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_OUTLINE_STYLE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_TEXT_WRAP_STYLE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_PLACEHOLDER_COLOR] = STYLE_CODEC_COLOR_VALUE,
        [GENERATED_STYLE_ID_POSITION_TRY_FALLBACKS] = STYLE_CODEC_POSITION_TRY_FALLBACKS,
        [GENERATED_STYLE_ID_SCROLL_MARGIN_TOP] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_SCROLL_MARGIN_RIGHT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_SCROLL_MARGIN_BOTTOM] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_SCROLL_MARGIN_LEFT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_MODE] = STYLE_CODEC_U32,
        [GENERATED_STYLE_ID_PRESS_OPACITY] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_PRESS_BACKGROUND_COLOR] = STYLE_CODEC_COLOR_VALUE,
        [GENERATED_STYLE_ID_PRESS_COLOR] = STYLE_CODEC_COLOR_VALUE,
        [GENERATED_STYLE_ID_PRESS_OPACITY_TO] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_FONT_STRETCH] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_FONT_VARIATION_SETTINGS] = STYLE_CODEC_FONT_VARIATIONS,
        [GENERATED_STYLE_ID_FONT_OPTICAL_SIZING] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_ZOOM] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_VERTICAL_ALIGN] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_BASELINE_SHIFT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_FONT_SMOOTHING] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_BORDER_SPACING] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_FONT_VARIANT_LIGATURES] = STYLE_CODEC_U8,
        [GENERATED_STYLE_ID_OUTLINE_WIDTH] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_OUTLINE_COLOR] = STYLE_CODEC_KEYWORD_COLOR,
        [GENERATED_STYLE_ID_OUTLINE_OFFSET] = STYLE_CODEC_F32,
        [GENERATED_STYLE_ID_TINT_ADJUSTMENT] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_HIT_SLOP_TOP] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_HIT_SLOP_RIGHT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_HIT_SLOP_BOTTOM] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_HIT_SLOP_LEFT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_FONT_FEATURE_SETTINGS] = STYLE_CODEC_FONT_FEATURES,
        [GENERATED_STYLE_ID_GLASS_TINT] = STYLE_CODEC_COLOR_VALUE,
        [GENERATED_STYLE_ID_TRANSLATE_VELOCITY] = STYLE_CODEC_VEC2,
        [GENERATED_STYLE_ID_SCROLL_TIMELINE_NAME] = STYLE_CODEC_TIMELINE_NAME,
        [GENERATED_STYLE_ID_SCROLL_TIMELINE_AXIS] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_VIEW_TIMELINE_NAME] = STYLE_CODEC_TIMELINE_NAME,
        [GENERATED_STYLE_ID_VIEW_TIMELINE_AXIS] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_VIEW_TIMELINE_INSET] = STYLE_CODEC_VIEW_TIMELINE_INSET,
        [GENERATED_STYLE_ID_SCROLL_SNAP_STOP] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_SAFE_AREA] = STYLE_CODEC_U8,
        [GENERATED_STYLE_ID_LOCAL_INSET_TOP] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_LOCAL_INSET_RIGHT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_LOCAL_INSET_BOTTOM] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_LOCAL_INSET_LEFT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_IMAGE_RENDERING] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_INSET_BLOCK_START] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_INSET_BLOCK_END] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_INSET_INLINE_START] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_INSET_INLINE_END] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_CONTENT_VISIBILITY] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_CONTAIN_INTRINSIC_HEIGHT] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_PRESS_CURSOR] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_SCROLL_EDGE_EFFECT_HIDDEN] = STYLE_CODEC_U8,
        [GENERATED_STYLE_ID_WRITING_MODE] = STYLE_CODEC_ENUM,
        [GENERATED_STYLE_ID_PADDING_INLINE_START] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_PADDING_INLINE_END] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_MARGIN_INLINE_START] = STYLE_CODEC_DIMENSION,
        [GENERATED_STYLE_ID_MARGIN_INLINE_END] = STYLE_CODEC_DIMENSION,
    };
    return CODEC_OF[self];
}

static const struct slice SPELLINGS_FLEX_DIRECTION[] = {TEXT("row"), TEXT("column"), TEXT("row-reverse"),
                                                        TEXT("column-reverse")};
static const struct slice SPELLINGS_FLEX_WRAP[] = {TEXT("nowrap"), TEXT("wrap"), TEXT("wrap-reverse")};
static const struct slice SPELLINGS_JUSTIFY_CONTENT[] = {
    TEXT("flex-start"),    TEXT("flex-end"),     TEXT("center"),
    TEXT("space-between"), TEXT("space-around"), TEXT("space-evenly"),
    TEXT("normal"),        TEXT("start"),        TEXT("end")};
static const struct slice SPELLINGS_ALIGN_ITEMS[] = {
    TEXT("flex-start"), TEXT("flex-end"), TEXT("center"), TEXT("baseline"),   TEXT("stretch"),
    TEXT("normal"),     TEXT("start"),    TEXT("end"),    TEXT("self-start"), TEXT("self-end")};
static const struct slice SPELLINGS_ALIGN_SELF[] = {
    TEXT("auto"),    TEXT("flex-start"), TEXT("flex-end"), TEXT("center"),     TEXT("baseline"),
    TEXT("stretch"), TEXT("start"),      TEXT("end"),      TEXT("self-start"), TEXT("self-end")};
static const struct slice SPELLINGS_ALIGN_CONTENT[] = {
    TEXT("flex-start"),   TEXT("flex-end"),     TEXT("center"), TEXT("stretch"), TEXT("space-between"),
    TEXT("space-around"), TEXT("space-evenly"), TEXT("normal"), TEXT("start"),   TEXT("end")};
static const struct slice SPELLINGS_POSITION_TYPE[] = {TEXT("relative"), TEXT("absolute"), TEXT("static"),
                                                       TEXT("sticky"), TEXT("fixed")};
static const struct slice SPELLINGS_DISPLAY[] = {TEXT("block"), TEXT("flex"), TEXT("grid"), TEXT("none")};
static const struct slice SPELLINGS_BOX_SIZING[] = {TEXT("content-box"), TEXT("border-box")};
static const struct slice SPELLINGS_OVERFLOW_X[] = {TEXT("visible"), TEXT("hidden"), TEXT("scroll"),
                                                    TEXT("auto"), TEXT("clip")};
static const struct slice SPELLINGS_GRID_AUTO_FLOW[] = {TEXT("row"), TEXT("column"), TEXT("dense"),
                                                        TEXT("row dense"), TEXT("column dense")};
static const struct slice SPELLINGS_JUSTIFY_ITEMS[] = {TEXT("normal"),
                                                       TEXT("stretch"),
                                                       TEXT("center"),
                                                       TEXT("start"),
                                                       TEXT("end"),
                                                       TEXT("self-start"),
                                                       TEXT("self-end"),
                                                       TEXT("flex-start"),
                                                       TEXT("flex-end"),
                                                       TEXT("left"),
                                                       TEXT("right"),
                                                       TEXT("baseline"),
                                                       TEXT("safe start"),
                                                       TEXT("safe end"),
                                                       TEXT("safe self-start"),
                                                       TEXT("safe self-end"),
                                                       TEXT("safe flex-start"),
                                                       TEXT("safe flex-end"),
                                                       TEXT("safe center"),
                                                       TEXT("safe left"),
                                                       TEXT("safe right"),
                                                       TEXT("unsafe start"),
                                                       TEXT("unsafe end"),
                                                       TEXT("unsafe self-start"),
                                                       TEXT("unsafe self-end"),
                                                       TEXT("unsafe flex-start"),
                                                       TEXT("unsafe flex-end"),
                                                       TEXT("unsafe center"),
                                                       TEXT("unsafe left"),
                                                       TEXT("unsafe right")};
static const struct slice SPELLINGS_DIRECTION[] = {TEXT("ltr"), TEXT("rtl")};
static const struct slice SPELLINGS_OBJECT_FIT[] = {TEXT("fill"), TEXT("contain"), TEXT("cover"),
                                                    TEXT("none"), TEXT("scale-down")};
static const struct slice SPELLINGS_FONT_STYLE[] = {TEXT("normal"), TEXT("italic")};
static const struct slice SPELLINGS_TEXT_ALIGN[] = {TEXT("left"),    TEXT("center"), TEXT("right"),
                                                    TEXT("justify"), TEXT("start"),  TEXT("end")};
static const struct slice SPELLINGS_TEXT_DECORATION_LINE[] = {
    TEXT("none"), TEXT("underline"), TEXT("line-through"), TEXT("underline line-through")};
static const struct slice SPELLINGS_FONT_VARIANT_NUMERIC[] = {TEXT("normal"), TEXT("tabular-nums")};
static const struct slice SPELLINGS_TEXT_OVERFLOW[] = {TEXT("clip"), TEXT("ellipsis"), TEXT("-exact-middle")};
static const struct slice SPELLINGS_WHITE_SPACE[] = {TEXT("normal"), TEXT("pre-wrap"), TEXT("nowrap"),
                                                     TEXT("pre-line"), TEXT("pre")};
static const struct slice SPELLINGS_OVERSCROLL_BEHAVIOR_X[] = {TEXT("auto"), TEXT("contain"), TEXT("none")};
static const struct slice SPELLINGS_FIELD_SIZING[] = {TEXT("fixed"), TEXT("content")};
static const struct slice SPELLINGS_SCROLL_SNAP_TYPE[] = {
    TEXT("none"), TEXT("x mandatory"), TEXT("y mandatory"), TEXT("both mandatory"),
    TEXT("x"),    TEXT("y"),           TEXT("both")};
static const struct slice SPELLINGS_SCROLL_SNAP_ALIGN[] = {
    TEXT("none"),       TEXT("start"),        TEXT("end"),          TEXT("center"),
    TEXT("none start"), TEXT("none end"),     TEXT("none center"),  TEXT("start none"),
    TEXT("start end"),  TEXT("start center"), TEXT("end none"),     TEXT("end start"),
    TEXT("end center"), TEXT("center none"),  TEXT("center start"), TEXT("center end")};
static const struct slice SPELLINGS_TOUCH_ACTION[] = {TEXT("auto"),
                                                      TEXT("none"),
                                                      TEXT("pan-x"),
                                                      TEXT("pan-y"),
                                                      TEXT("pan-left"),
                                                      TEXT("pan-right"),
                                                      TEXT("pan-up"),
                                                      TEXT("pan-down"),
                                                      TEXT("pan-left pan-y"),
                                                      TEXT("pan-right pan-y"),
                                                      TEXT("pan-x pan-up"),
                                                      TEXT("pan-x pan-down"),
                                                      TEXT("manipulation"),
                                                      TEXT("pan-x pan-y"),
                                                      TEXT("pan-left pan-up"),
                                                      TEXT("pan-left pan-down"),
                                                      TEXT("pan-right pan-up"),
                                                      TEXT("pan-right pan-down"),
                                                      TEXT("pinch-zoom"),
                                                      TEXT("pan-y pinch-zoom"),
                                                      TEXT("pan-up pinch-zoom"),
                                                      TEXT("pan-down pinch-zoom"),
                                                      TEXT("pan-x pinch-zoom"),
                                                      TEXT("pan-x pan-y pinch-zoom"),
                                                      TEXT("pan-x pan-up pinch-zoom"),
                                                      TEXT("pan-x pan-down pinch-zoom"),
                                                      TEXT("pan-left pinch-zoom"),
                                                      TEXT("pan-left pan-y pinch-zoom"),
                                                      TEXT("pan-left pan-up pinch-zoom"),
                                                      TEXT("pan-left pan-down pinch-zoom"),
                                                      TEXT("pan-right pinch-zoom"),
                                                      TEXT("pan-right pan-y pinch-zoom"),
                                                      TEXT("pan-right pan-up pinch-zoom"),
                                                      TEXT("pan-right pan-down pinch-zoom")};
static const struct slice SPELLINGS_SCROLLBAR_WIDTH[] = {TEXT("auto"), TEXT("thin"), TEXT("none")};
static const struct slice SPELLINGS_OVERFLOW_WRAP[] = {TEXT("normal"), TEXT("break-word"), TEXT("anywhere")};
static const struct slice SPELLINGS_BORDER_STYLE_TOP[] = {TEXT("none"),  TEXT("hidden"), TEXT("solid"),
                                                          TEXT("inset"), TEXT("dotted"), TEXT("dashed")};
static const struct slice SPELLINGS_WRAP_FLOW[] = {
    TEXT("auto"), TEXT("both"), TEXT("start"), TEXT("end"), TEXT("minimum"), TEXT("maximum"), TEXT("clear")};
static const struct slice SPELLINGS_INTERPOLATE_SIZE[] = {TEXT("numeric-only"), TEXT("allow-keywords")};
static const struct slice SPELLINGS_SCROLL_BEHAVIOR[] = {TEXT("auto"), TEXT("smooth")};
static const struct slice SPELLINGS_STROKE_LINECAP[] = {TEXT("butt"), TEXT("round"), TEXT("square")};
static const struct slice SPELLINGS_STROKE_LINEJOIN[] = {TEXT("miter"), TEXT("round"), TEXT("bevel")};
static const struct slice SPELLINGS_FILL_RULE[] = {TEXT("nonzero"), TEXT("evenodd")};
static const struct slice SPELLINGS_TRANSFORM_BOX[] = {TEXT("view-box"), TEXT("fill-box"), TEXT("stroke-box"),
                                                       TEXT("content-box"), TEXT("border-box")};
static const struct slice SPELLINGS_VECTOR_EFFECT[] = {TEXT("none"), TEXT("non-scaling-stroke")};
static const struct slice SPELLINGS_VISIBILITY[] = {TEXT("visible"), TEXT("hidden"), TEXT("collapse")};
static const struct slice SPELLINGS_TEXT_ANCHOR[] = {TEXT("start"), TEXT("middle"), TEXT("end")};
static const struct slice SPELLINGS_DOMINANT_BASELINE[] = {
    TEXT("auto"),     TEXT("alphabetic"),  TEXT("middle"),      TEXT("central"),     TEXT("hanging"),
    TEXT("text-top"), TEXT("text-bottom"), TEXT("ideographic"), TEXT("mathematical")};
static const struct slice SPELLINGS_POINTER_EVENTS[] = {
    TEXT("auto"),          TEXT("none"),    TEXT("visiblePainted"), TEXT("visibleFill"),
    TEXT("visibleStroke"), TEXT("visible"), TEXT("painted"),        TEXT("fill"),
    TEXT("stroke"),        TEXT("all"),     TEXT("bounding-box")};
static const struct slice SPELLINGS_MASK_TYPE[] = {TEXT("luminance"), TEXT("alpha")};
static const struct slice SPELLINGS_COLOR_INTERPOLATION_FILTERS[] = {TEXT("auto"), TEXT("sRGB"),
                                                                     TEXT("linearRGB")};
static const struct slice SPELLINGS_MIX_BLEND_MODE[] = {
    TEXT("normal"),     TEXT("multiply"),   TEXT("screen"),      TEXT("overlay"),
    TEXT("darken"),     TEXT("lighten"),    TEXT("color-dodge"), TEXT("color-burn"),
    TEXT("hard-light"), TEXT("soft-light"), TEXT("difference"),  TEXT("exclusion"),
    TEXT("hue"),        TEXT("saturation"), TEXT("color"),       TEXT("luminosity")};
static const struct slice SPELLINGS_ISOLATION[] = {TEXT("auto"), TEXT("isolate")};
static const struct slice SPELLINGS_TEXT_TRANSFORM[] = {TEXT("none"), TEXT("uppercase"), TEXT("lowercase"),
                                                        TEXT("capitalize")};
static const struct slice SPELLINGS_APPEARANCE[] = {TEXT("auto"), TEXT("none"), TEXT("textfield")};
static const struct slice SPELLINGS_BACKGROUND_CLIP[] = {TEXT("border-box"), TEXT("padding-box"),
                                                         TEXT("content-box"), TEXT("text")};
static const struct slice SPELLINGS_BACKFACE_VISIBILITY[] = {TEXT("visible"), TEXT("hidden")};
static const struct slice SPELLINGS_SYMBOL_RENDERING[] = {TEXT("monochrome"), TEXT("hierarchical"),
                                                          TEXT("palette"), TEXT("multicolor")};
static const struct slice SPELLINGS_SYMBOL_EFFECT[] = {
    TEXT("none"),   TEXT("bounce"),         TEXT("pulse"), TEXT("wiggle"), TEXT("breathe"),
    TEXT("rotate"), TEXT("variable-color"), TEXT("scale"), TEXT("replace")};
static const struct slice SPELLINGS_PRESS_HAPTIC[] = {
    TEXT("none"),         TEXT("selection"),   TEXT("impact-light"), TEXT("impact-medium"),
    TEXT("impact-heavy"), TEXT("impact-soft"), TEXT("impact-rigid")};
static const struct slice SPELLINGS_CONTENT_TRANSITION[] = {TEXT("none"), TEXT("numeric"),
                                                            TEXT("numeric-countdown")};
static const struct slice SPELLINGS_HOVER_EFFECT[] = {TEXT("auto"), TEXT("highlight"), TEXT("lift"),
                                                      TEXT("hover"), TEXT("none")};
static const struct slice SPELLINGS_SMART_INVERT[] = {TEXT("auto"), TEXT("ignore")};
static const struct slice SPELLINGS_BACKGROUND_ATTACHMENT[] = {TEXT("scroll"), TEXT("fixed")};
static const struct slice SPELLINGS_CURSOR[] = {
    TEXT("auto"),        TEXT("default"),       TEXT("none"),       TEXT("context-menu"), TEXT("help"),
    TEXT("pointer"),     TEXT("progress"),      TEXT("wait"),       TEXT("cell"),         TEXT("crosshair"),
    TEXT("text"),        TEXT("vertical-text"), TEXT("alias"),      TEXT("copy"),         TEXT("move"),
    TEXT("no-drop"),     TEXT("not-allowed"),   TEXT("grab"),       TEXT("grabbing"),     TEXT("e-resize"),
    TEXT("n-resize"),    TEXT("ne-resize"),     TEXT("nw-resize"),  TEXT("s-resize"),     TEXT("se-resize"),
    TEXT("sw-resize"),   TEXT("w-resize"),      TEXT("ew-resize"),  TEXT("ns-resize"),    TEXT("nesw-resize"),
    TEXT("nwse-resize"), TEXT("col-resize"),    TEXT("row-resize"), TEXT("all-scroll"),   TEXT("zoom-in"),
    TEXT("zoom-out")};
static const struct slice SPELLINGS_RESIZE[] = {TEXT("none"),     TEXT("both"),  TEXT("horizontal"),
                                                TEXT("vertical"), TEXT("block"), TEXT("inline")};
static const struct slice SPELLINGS_USER_SELECT[] = {TEXT("auto"), TEXT("none"), TEXT("text"), TEXT("all"),
                                                     TEXT("contain")};
static const struct slice SPELLINGS_POSITION_AREA[] = {TEXT("none"),
                                                       TEXT("bottom span-right"),
                                                       TEXT("bottom"),
                                                       TEXT("bottom span-all"),
                                                       TEXT("top span-right"),
                                                       TEXT("top"),
                                                       TEXT("top span-all"),
                                                       TEXT("center"),
                                                       TEXT("right span-bottom"),
                                                       TEXT("bottom span-left"),
                                                       TEXT("top span-left"),
                                                       TEXT("left"),
                                                       TEXT("right"),
                                                       TEXT("left span-top"),
                                                       TEXT("left span-bottom"),
                                                       TEXT("left span-all"),
                                                       TEXT("right span-top"),
                                                       TEXT("right span-all"),
                                                       TEXT("top left"),
                                                       TEXT("top right"),
                                                       TEXT("bottom left"),
                                                       TEXT("bottom right"),
                                                       TEXT("block-end span-inline-end"),
                                                       TEXT("block-end"),
                                                       TEXT("block-end span-all"),
                                                       TEXT("block-start span-inline-end"),
                                                       TEXT("block-start"),
                                                       TEXT("block-start span-all"),
                                                       TEXT("inline-end span-block-end"),
                                                       TEXT("block-end span-inline-start"),
                                                       TEXT("block-start span-inline-start"),
                                                       TEXT("inline-start"),
                                                       TEXT("inline-end"),
                                                       TEXT("inline-start span-block-start"),
                                                       TEXT("inline-start span-block-end"),
                                                       TEXT("inline-start span-all"),
                                                       TEXT("inline-end span-block-start"),
                                                       TEXT("inline-end span-all"),
                                                       TEXT("block-start inline-start"),
                                                       TEXT("block-start inline-end"),
                                                       TEXT("block-end inline-start"),
                                                       TEXT("block-end inline-end")};
static const struct slice SPELLINGS_HYPHENS[] = {TEXT("none"), TEXT("manual"), TEXT("auto")};
static const struct slice SPELLINGS_COLUMN_FILL[] = {TEXT("balance"), TEXT("auto")};
static const struct slice SPELLINGS_COLUMN_RULE_STYLE[] = {TEXT("none"), TEXT("hidden"), TEXT("solid")};
static const struct slice SPELLINGS_BREAK_BEFORE[] = {TEXT("auto"), TEXT("avoid"), TEXT("column"),
                                                      TEXT("avoid-column")};
static const struct slice SPELLINGS_BREAK_INSIDE[] = {TEXT("auto"), TEXT("avoid"), TEXT("avoid-column")};
static const struct slice SPELLINGS_DYNAMIC_RANGE_LIMIT[] = {TEXT("standard"), TEXT("constrained"),
                                                             TEXT("no-limit")};
static const struct slice SPELLINGS_COLOR_SCHEME[] = {TEXT("normal"), TEXT("light"), TEXT("dark")};
static const struct slice SPELLINGS_ANIMATION_TRIGGER[] = {TEXT("view"), TEXT("none")};
static const struct slice SPELLINGS_CONTROL_SIZE[] = {TEXT("mini"), TEXT("small"), TEXT("medium"),
                                                      TEXT("large")};
static const struct slice SPELLINGS_CONTROL_CORNER_STYLE[] = {TEXT("dynamic"), TEXT("small"), TEXT("medium"),
                                                              TEXT("large"), TEXT("capsule")};
static const struct slice SPELLINGS_TEXT_BOX_TRIM[] = {TEXT("none"), TEXT("trim-start"), TEXT("trim-end"),
                                                       TEXT("trim-both")};
static const struct slice SPELLINGS_TEXT_BOX_EDGE[] = {
    TEXT("auto"),           TEXT("text"),         TEXT("cap"), TEXT("ex"), TEXT("text-alphabetic"),
    TEXT("cap-alphabetic"), TEXT("ex-alphabetic")};
static const struct slice SPELLINGS_OUTLINE_STYLE[] = {TEXT("none"), TEXT("solid")};
static const struct slice SPELLINGS_TEXT_WRAP_STYLE[] = {TEXT("auto"), TEXT("balance")};
static const struct slice SPELLINGS_FONT_OPTICAL_SIZING[] = {TEXT("auto"), TEXT("none")};
static const struct slice SPELLINGS_VERTICAL_ALIGN[] = {TEXT("baseline"), TEXT("middle"), TEXT("text-top"),
                                                        TEXT("text-bottom")};
static const struct slice SPELLINGS_FONT_SMOOTHING[] = {TEXT("auto"), TEXT("antialiased")};
static const struct slice SPELLINGS_FONT_VARIANT_LIGATURES[] = {TEXT("normal"),
                                                                TEXT("none"),
                                                                TEXT("common-ligatures"),
                                                                TEXT("no-common-ligatures"),
                                                                TEXT("discretionary-ligatures"),
                                                                TEXT("no-discretionary-ligatures"),
                                                                TEXT("historical-ligatures"),
                                                                TEXT("no-historical-ligatures"),
                                                                TEXT("contextual"),
                                                                TEXT("no-contextual")};
static const struct slice SPELLINGS_TINT_ADJUSTMENT[] = {TEXT("auto"), TEXT("normal"), TEXT("dimmed")};
static const struct slice SPELLINGS_SCROLL_TIMELINE_AXIS[] = {TEXT("block"), TEXT("inline"), TEXT("x"),
                                                              TEXT("y")};
static const struct slice SPELLINGS_SCROLL_SNAP_STOP[] = {TEXT("normal"), TEXT("always")};
static const struct slice SPELLINGS_SAFE_AREA[] = {TEXT("auto"),  TEXT("none"),   TEXT("top"),
                                                   TEXT("right"), TEXT("bottom"), TEXT("left")};
static const struct slice SPELLINGS_IMAGE_RENDERING[] = {TEXT("auto"), TEXT("crisp-edges"),
                                                         TEXT("pixelated")};
static const struct slice SPELLINGS_CONTENT_VISIBILITY[] = {TEXT("visible"), TEXT("auto"), TEXT("hidden")};
static const struct slice SPELLINGS_SCROLL_EDGE_EFFECT_HIDDEN[] = {
    TEXT("none"), TEXT("top"), TEXT("right"), TEXT("bottom"), TEXT("left"), TEXT("start"), TEXT("end")};
static const struct slice SPELLINGS_WRITING_MODE[] = {TEXT("horizontal-tb"), TEXT("vertical-rl")};

// schema.rs:7533-7631
struct slice_list generated_style_id_enum_names(enum generated_style_id self) {
    switch (self) {
    case GENERATED_STYLE_ID_FLEX_DIRECTION:
        return LIST_AT(struct slice_list, SPELLINGS_FLEX_DIRECTION);
    case GENERATED_STYLE_ID_FLEX_WRAP:
        return LIST_AT(struct slice_list, SPELLINGS_FLEX_WRAP);
    case GENERATED_STYLE_ID_JUSTIFY_CONTENT:
        return LIST_AT(struct slice_list, SPELLINGS_JUSTIFY_CONTENT);
    case GENERATED_STYLE_ID_ALIGN_ITEMS:
        return LIST_AT(struct slice_list, SPELLINGS_ALIGN_ITEMS);
    case GENERATED_STYLE_ID_ALIGN_SELF:
        return LIST_AT(struct slice_list, SPELLINGS_ALIGN_SELF);
    case GENERATED_STYLE_ID_ALIGN_CONTENT:
        return LIST_AT(struct slice_list, SPELLINGS_ALIGN_CONTENT);
    case GENERATED_STYLE_ID_POSITION_TYPE:
        return LIST_AT(struct slice_list, SPELLINGS_POSITION_TYPE);
    case GENERATED_STYLE_ID_DISPLAY:
        return LIST_AT(struct slice_list, SPELLINGS_DISPLAY);
    case GENERATED_STYLE_ID_BOX_SIZING:
        return LIST_AT(struct slice_list, SPELLINGS_BOX_SIZING);
    case GENERATED_STYLE_ID_OVERFLOW_X:
    case GENERATED_STYLE_ID_OVERFLOW_Y:
        return LIST_AT(struct slice_list, SPELLINGS_OVERFLOW_X);
    case GENERATED_STYLE_ID_GRID_AUTO_FLOW:
        return LIST_AT(struct slice_list, SPELLINGS_GRID_AUTO_FLOW);
    case GENERATED_STYLE_ID_JUSTIFY_ITEMS:
        return LIST_AT(struct slice_list, SPELLINGS_JUSTIFY_ITEMS);
    case GENERATED_STYLE_ID_DIRECTION:
        return LIST_AT(struct slice_list, SPELLINGS_DIRECTION);
    case GENERATED_STYLE_ID_OBJECT_FIT:
        return LIST_AT(struct slice_list, SPELLINGS_OBJECT_FIT);
    case GENERATED_STYLE_ID_FONT_STYLE:
        return LIST_AT(struct slice_list, SPELLINGS_FONT_STYLE);
    case GENERATED_STYLE_ID_TEXT_ALIGN:
        return LIST_AT(struct slice_list, SPELLINGS_TEXT_ALIGN);
    case GENERATED_STYLE_ID_TEXT_DECORATION_LINE:
        return LIST_AT(struct slice_list, SPELLINGS_TEXT_DECORATION_LINE);
    case GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC:
        return LIST_AT(struct slice_list, SPELLINGS_FONT_VARIANT_NUMERIC);
    case GENERATED_STYLE_ID_TEXT_OVERFLOW:
        return LIST_AT(struct slice_list, SPELLINGS_TEXT_OVERFLOW);
    case GENERATED_STYLE_ID_WHITE_SPACE:
        return LIST_AT(struct slice_list, SPELLINGS_WHITE_SPACE);
    case GENERATED_STYLE_ID_OVERSCROLL_BEHAVIOR_X:
    case GENERATED_STYLE_ID_OVERSCROLL_BEHAVIOR_Y:
        return LIST_AT(struct slice_list, SPELLINGS_OVERSCROLL_BEHAVIOR_X);
    case GENERATED_STYLE_ID_FIELD_SIZING:
        return LIST_AT(struct slice_list, SPELLINGS_FIELD_SIZING);
    case GENERATED_STYLE_ID_SCROLL_SNAP_TYPE:
        return LIST_AT(struct slice_list, SPELLINGS_SCROLL_SNAP_TYPE);
    case GENERATED_STYLE_ID_SCROLL_SNAP_ALIGN:
        return LIST_AT(struct slice_list, SPELLINGS_SCROLL_SNAP_ALIGN);
    case GENERATED_STYLE_ID_TOUCH_ACTION:
        return LIST_AT(struct slice_list, SPELLINGS_TOUCH_ACTION);
    case GENERATED_STYLE_ID_SCROLLBAR_WIDTH:
        return LIST_AT(struct slice_list, SPELLINGS_SCROLLBAR_WIDTH);
    case GENERATED_STYLE_ID_OVERFLOW_WRAP:
        return LIST_AT(struct slice_list, SPELLINGS_OVERFLOW_WRAP);
    case GENERATED_STYLE_ID_BORDER_STYLE_TOP:
    case GENERATED_STYLE_ID_BORDER_STYLE_RIGHT:
    case GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_STYLE_LEFT:
        return LIST_AT(struct slice_list, SPELLINGS_BORDER_STYLE_TOP);
    case GENERATED_STYLE_ID_WRAP_FLOW:
        return LIST_AT(struct slice_list, SPELLINGS_WRAP_FLOW);
    case GENERATED_STYLE_ID_INTERPOLATE_SIZE:
        return LIST_AT(struct slice_list, SPELLINGS_INTERPOLATE_SIZE);
    case GENERATED_STYLE_ID_SCROLL_BEHAVIOR:
        return LIST_AT(struct slice_list, SPELLINGS_SCROLL_BEHAVIOR);
    case GENERATED_STYLE_ID_STROKE_LINECAP:
        return LIST_AT(struct slice_list, SPELLINGS_STROKE_LINECAP);
    case GENERATED_STYLE_ID_STROKE_LINEJOIN:
        return LIST_AT(struct slice_list, SPELLINGS_STROKE_LINEJOIN);
    case GENERATED_STYLE_ID_FILL_RULE:
    case GENERATED_STYLE_ID_CLIP_RULE:
        return LIST_AT(struct slice_list, SPELLINGS_FILL_RULE);
    case GENERATED_STYLE_ID_TRANSFORM_BOX:
        return LIST_AT(struct slice_list, SPELLINGS_TRANSFORM_BOX);
    case GENERATED_STYLE_ID_VECTOR_EFFECT:
        return LIST_AT(struct slice_list, SPELLINGS_VECTOR_EFFECT);
    case GENERATED_STYLE_ID_VISIBILITY:
        return LIST_AT(struct slice_list, SPELLINGS_VISIBILITY);
    case GENERATED_STYLE_ID_TEXT_ANCHOR:
        return LIST_AT(struct slice_list, SPELLINGS_TEXT_ANCHOR);
    case GENERATED_STYLE_ID_DOMINANT_BASELINE:
        return LIST_AT(struct slice_list, SPELLINGS_DOMINANT_BASELINE);
    case GENERATED_STYLE_ID_POINTER_EVENTS:
        return LIST_AT(struct slice_list, SPELLINGS_POINTER_EVENTS);
    case GENERATED_STYLE_ID_MASK_TYPE:
        return LIST_AT(struct slice_list, SPELLINGS_MASK_TYPE);
    case GENERATED_STYLE_ID_COLOR_INTERPOLATION_FILTERS:
        return LIST_AT(struct slice_list, SPELLINGS_COLOR_INTERPOLATION_FILTERS);
    case GENERATED_STYLE_ID_MIX_BLEND_MODE:
        return LIST_AT(struct slice_list, SPELLINGS_MIX_BLEND_MODE);
    case GENERATED_STYLE_ID_ISOLATION:
        return LIST_AT(struct slice_list, SPELLINGS_ISOLATION);
    case GENERATED_STYLE_ID_TEXT_TRANSFORM:
        return LIST_AT(struct slice_list, SPELLINGS_TEXT_TRANSFORM);
    case GENERATED_STYLE_ID_APPEARANCE:
        return LIST_AT(struct slice_list, SPELLINGS_APPEARANCE);
    case GENERATED_STYLE_ID_BACKGROUND_CLIP:
        return LIST_AT(struct slice_list, SPELLINGS_BACKGROUND_CLIP);
    case GENERATED_STYLE_ID_BACKFACE_VISIBILITY:
        return LIST_AT(struct slice_list, SPELLINGS_BACKFACE_VISIBILITY);
    case GENERATED_STYLE_ID_SYMBOL_RENDERING:
        return LIST_AT(struct slice_list, SPELLINGS_SYMBOL_RENDERING);
    case GENERATED_STYLE_ID_SYMBOL_EFFECT:
        return LIST_AT(struct slice_list, SPELLINGS_SYMBOL_EFFECT);
    case GENERATED_STYLE_ID_PRESS_HAPTIC:
        return LIST_AT(struct slice_list, SPELLINGS_PRESS_HAPTIC);
    case GENERATED_STYLE_ID_CONTENT_TRANSITION:
        return LIST_AT(struct slice_list, SPELLINGS_CONTENT_TRANSITION);
    case GENERATED_STYLE_ID_HOVER_EFFECT:
        return LIST_AT(struct slice_list, SPELLINGS_HOVER_EFFECT);
    case GENERATED_STYLE_ID_SMART_INVERT:
        return LIST_AT(struct slice_list, SPELLINGS_SMART_INVERT);
    case GENERATED_STYLE_ID_BACKGROUND_ATTACHMENT:
        return LIST_AT(struct slice_list, SPELLINGS_BACKGROUND_ATTACHMENT);
    case GENERATED_STYLE_ID_CURSOR:
    case GENERATED_STYLE_ID_PRESS_CURSOR:
        return LIST_AT(struct slice_list, SPELLINGS_CURSOR);
    case GENERATED_STYLE_ID_RESIZE:
        return LIST_AT(struct slice_list, SPELLINGS_RESIZE);
    case GENERATED_STYLE_ID_USER_SELECT:
        return LIST_AT(struct slice_list, SPELLINGS_USER_SELECT);
    case GENERATED_STYLE_ID_POSITION_AREA:
        return LIST_AT(struct slice_list, SPELLINGS_POSITION_AREA);
    case GENERATED_STYLE_ID_HYPHENS:
        return LIST_AT(struct slice_list, SPELLINGS_HYPHENS);
    case GENERATED_STYLE_ID_COLUMN_FILL:
        return LIST_AT(struct slice_list, SPELLINGS_COLUMN_FILL);
    case GENERATED_STYLE_ID_COLUMN_RULE_STYLE:
        return LIST_AT(struct slice_list, SPELLINGS_COLUMN_RULE_STYLE);
    case GENERATED_STYLE_ID_BREAK_BEFORE:
    case GENERATED_STYLE_ID_BREAK_AFTER:
        return LIST_AT(struct slice_list, SPELLINGS_BREAK_BEFORE);
    case GENERATED_STYLE_ID_BREAK_INSIDE:
        return LIST_AT(struct slice_list, SPELLINGS_BREAK_INSIDE);
    case GENERATED_STYLE_ID_DYNAMIC_RANGE_LIMIT:
        return LIST_AT(struct slice_list, SPELLINGS_DYNAMIC_RANGE_LIMIT);
    case GENERATED_STYLE_ID_COLOR_SCHEME:
        return LIST_AT(struct slice_list, SPELLINGS_COLOR_SCHEME);
    case GENERATED_STYLE_ID_ANIMATION_TRIGGER:
        return LIST_AT(struct slice_list, SPELLINGS_ANIMATION_TRIGGER);
    case GENERATED_STYLE_ID_CONTROL_SIZE:
        return LIST_AT(struct slice_list, SPELLINGS_CONTROL_SIZE);
    case GENERATED_STYLE_ID_CONTROL_CORNER_STYLE:
        return LIST_AT(struct slice_list, SPELLINGS_CONTROL_CORNER_STYLE);
    case GENERATED_STYLE_ID_TEXT_BOX_TRIM:
        return LIST_AT(struct slice_list, SPELLINGS_TEXT_BOX_TRIM);
    case GENERATED_STYLE_ID_TEXT_BOX_EDGE:
        return LIST_AT(struct slice_list, SPELLINGS_TEXT_BOX_EDGE);
    case GENERATED_STYLE_ID_OUTLINE_STYLE:
        return LIST_AT(struct slice_list, SPELLINGS_OUTLINE_STYLE);
    case GENERATED_STYLE_ID_TEXT_WRAP_STYLE:
        return LIST_AT(struct slice_list, SPELLINGS_TEXT_WRAP_STYLE);
    case GENERATED_STYLE_ID_FONT_OPTICAL_SIZING:
        return LIST_AT(struct slice_list, SPELLINGS_FONT_OPTICAL_SIZING);
    case GENERATED_STYLE_ID_VERTICAL_ALIGN:
        return LIST_AT(struct slice_list, SPELLINGS_VERTICAL_ALIGN);
    case GENERATED_STYLE_ID_FONT_SMOOTHING:
        return LIST_AT(struct slice_list, SPELLINGS_FONT_SMOOTHING);
    case GENERATED_STYLE_ID_FONT_VARIANT_LIGATURES:
        return LIST_AT(struct slice_list, SPELLINGS_FONT_VARIANT_LIGATURES);
    case GENERATED_STYLE_ID_TINT_ADJUSTMENT:
        return LIST_AT(struct slice_list, SPELLINGS_TINT_ADJUSTMENT);
    case GENERATED_STYLE_ID_SCROLL_TIMELINE_AXIS:
    case GENERATED_STYLE_ID_VIEW_TIMELINE_AXIS:
        return LIST_AT(struct slice_list, SPELLINGS_SCROLL_TIMELINE_AXIS);
    case GENERATED_STYLE_ID_SCROLL_SNAP_STOP:
        return LIST_AT(struct slice_list, SPELLINGS_SCROLL_SNAP_STOP);
    case GENERATED_STYLE_ID_SAFE_AREA:
        return LIST_AT(struct slice_list, SPELLINGS_SAFE_AREA);
    case GENERATED_STYLE_ID_IMAGE_RENDERING:
        return LIST_AT(struct slice_list, SPELLINGS_IMAGE_RENDERING);
    case GENERATED_STYLE_ID_CONTENT_VISIBILITY:
        return LIST_AT(struct slice_list, SPELLINGS_CONTENT_VISIBILITY);
    case GENERATED_STYLE_ID_SCROLL_EDGE_EFFECT_HIDDEN:
        return LIST_AT(struct slice_list, SPELLINGS_SCROLL_EDGE_EFFECT_HIDDEN);
    case GENERATED_STYLE_ID_WRITING_MODE:
        return LIST_AT(struct slice_list, SPELLINGS_WRITING_MODE);
    default:
        return (struct slice_list){};
    }
}

static const struct slice REFUSED_WRAP_FLOW[] = {TEXT("start"), TEXT("end"), TEXT("minimum"), TEXT("maximum"),
                                                 TEXT("clear")};
static const struct slice REFUSED_USER_SELECT[] = {TEXT("contain")};
static const struct slice REFUSED_CONTENT_VISIBILITY[] = {TEXT("hidden")};

// schema.rs:7633-7640
struct slice_list generated_style_id_refused_enum_names(enum generated_style_id self) {
    switch (self) {
    case GENERATED_STYLE_ID_WRAP_FLOW:
        return LIST_AT(struct slice_list, REFUSED_WRAP_FLOW);
    case GENERATED_STYLE_ID_USER_SELECT:
        return LIST_AT(struct slice_list, REFUSED_USER_SELECT);
    case GENERATED_STYLE_ID_CONTENT_VISIBILITY:
        return LIST_AT(struct slice_list, REFUSED_CONTENT_VISIBILITY);
    default:
        return (struct slice_list){};
    }
}

// schema.rs:7646-7648
bool generated_style_id_refuses_percent(enum generated_style_id self) {
    switch (self) {
    case GENERATED_STYLE_ID_COLUMN_WIDTH:
    case GENERATED_STYLE_ID_SCROLL_MARGIN_TOP:
    case GENERATED_STYLE_ID_SCROLL_MARGIN_RIGHT:
    case GENERATED_STYLE_ID_SCROLL_MARGIN_BOTTOM:
    case GENERATED_STYLE_ID_SCROLL_MARGIN_LEFT:
    case GENERATED_STYLE_ID_BASELINE_SHIFT:
    case GENERATED_STYLE_ID_HIT_SLOP_TOP:
    case GENERATED_STYLE_ID_HIT_SLOP_RIGHT:
    case GENERATED_STYLE_ID_HIT_SLOP_BOTTOM:
    case GENERATED_STYLE_ID_HIT_SLOP_LEFT:
    case GENERATED_STYLE_ID_LOCAL_INSET_TOP:
    case GENERATED_STYLE_ID_LOCAL_INSET_RIGHT:
    case GENERATED_STYLE_ID_LOCAL_INSET_BOTTOM:
    case GENERATED_STYLE_ID_LOCAL_INSET_LEFT:
    case GENERATED_STYLE_ID_CONTAIN_INTRINSIC_HEIGHT:
        return true;
    default:
        return false;
    }
}

// schema.rs:7650-7652
bool generated_style_id_affects_layout(enum generated_style_id self) {
    switch (self) {
    case GENERATED_STYLE_ID_WIDTH:
    case GENERATED_STYLE_ID_HEIGHT:
    case GENERATED_STYLE_ID_MIN_WIDTH:
    case GENERATED_STYLE_ID_MIN_HEIGHT:
    case GENERATED_STYLE_ID_MAX_WIDTH:
    case GENERATED_STYLE_ID_MAX_HEIGHT:
    case GENERATED_STYLE_ID_PADDING_TOP:
    case GENERATED_STYLE_ID_PADDING_RIGHT:
    case GENERATED_STYLE_ID_PADDING_BOTTOM:
    case GENERATED_STYLE_ID_PADDING_LEFT:
    case GENERATED_STYLE_ID_MARGIN_TOP:
    case GENERATED_STYLE_ID_MARGIN_RIGHT:
    case GENERATED_STYLE_ID_MARGIN_BOTTOM:
    case GENERATED_STYLE_ID_MARGIN_LEFT:
    case GENERATED_STYLE_ID_FLEX_DIRECTION:
    case GENERATED_STYLE_ID_FLEX_WRAP:
    case GENERATED_STYLE_ID_JUSTIFY_CONTENT:
    case GENERATED_STYLE_ID_ALIGN_ITEMS:
    case GENERATED_STYLE_ID_ALIGN_SELF:
    case GENERATED_STYLE_ID_ALIGN_CONTENT:
    case GENERATED_STYLE_ID_FLEX_GROW:
    case GENERATED_STYLE_ID_FLEX_SHRINK:
    case GENERATED_STYLE_ID_FLEX_BASIS:
    case GENERATED_STYLE_ID_POSITION_TYPE:
    case GENERATED_STYLE_ID_TOP:
    case GENERATED_STYLE_ID_RIGHT:
    case GENERATED_STYLE_ID_BOTTOM:
    case GENERATED_STYLE_ID_LEFT:
    case GENERATED_STYLE_ID_ROW_GAP:
    case GENERATED_STYLE_ID_COLUMN_GAP:
    case GENERATED_STYLE_ID_ASPECT_RATIO:
    case GENERATED_STYLE_ID_DISPLAY:
    case GENERATED_STYLE_ID_BOX_SIZING:
    case GENERATED_STYLE_ID_OVERFLOW_X:
    case GENERATED_STYLE_ID_OVERFLOW_Y:
    case GENERATED_STYLE_ID_GRID_AUTO_FLOW:
    case GENERATED_STYLE_ID_GRID_TEMPLATE_COLUMNS:
    case GENERATED_STYLE_ID_GRID_TEMPLATE_ROWS:
    case GENERATED_STYLE_ID_GRID_COLUMN:
    case GENERATED_STYLE_ID_GRID_ROW:
    case GENERATED_STYLE_ID_JUSTIFY_ITEMS:
    case GENERATED_STYLE_ID_DIRECTION:
    case GENERATED_STYLE_ID_BORDER_WIDTH_TOP:
    case GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT:
    case GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_WIDTH_LEFT:
    case GENERATED_STYLE_ID_FONT_SIZE:
    case GENERATED_STYLE_ID_FONT_WEIGHT:
    case GENERATED_STYLE_ID_FONT_STYLE:
    case GENERATED_STYLE_ID_FONT_FAMILY:
    case GENERATED_STYLE_ID_LINE_HEIGHT:
    case GENERATED_STYLE_ID_LETTER_SPACING:
    case GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC:
    case GENERATED_STYLE_ID_LINE_CLAMP:
    case GENERATED_STYLE_ID_WHITE_SPACE:
    case GENERATED_STYLE_ID_FIELD_SIZING:
    case GENERATED_STYLE_ID_OVERFLOW_WRAP:
    case GENERATED_STYLE_ID_BORDER_STYLE_TOP:
    case GENERATED_STYLE_ID_BORDER_STYLE_RIGHT:
    case GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_STYLE_LEFT:
    case GENERATED_STYLE_ID_WRAP_FLOW:
    case GENERATED_STYLE_ID_SHAPE_OUTSIDE:
    case GENERATED_STYLE_ID_SHAPE_MARGIN:
    case GENERATED_STYLE_ID_TEXT_TRANSFORM:
    case GENERATED_STYLE_ID_APPEARANCE:
    case GENERATED_STYLE_ID_ORDER:
    case GENERATED_STYLE_ID_TEXT_INDENT:
    case GENERATED_STYLE_ID_HYPHENS:
    case GENERATED_STYLE_ID_COLUMN_COUNT:
    case GENERATED_STYLE_ID_COLUMN_WIDTH:
    case GENERATED_STYLE_ID_COLUMN_FILL:
    case GENERATED_STYLE_ID_WIDOWS:
    case GENERATED_STYLE_ID_ORPHANS:
    case GENERATED_STYLE_ID_BREAK_BEFORE:
    case GENERATED_STYLE_ID_BREAK_AFTER:
    case GENERATED_STYLE_ID_BREAK_INSIDE:
    case GENERATED_STYLE_ID_CONTROL_SIZE:
    case GENERATED_STYLE_ID_FIT:
    case GENERATED_STYLE_ID_TEXT_BOX_TRIM:
    case GENERATED_STYLE_ID_TEXT_BOX_EDGE:
    case GENERATED_STYLE_ID_TEXT_WRAP_STYLE:
    case GENERATED_STYLE_ID_FONT_STRETCH:
    case GENERATED_STYLE_ID_FONT_VARIATION_SETTINGS:
    case GENERATED_STYLE_ID_FONT_OPTICAL_SIZING:
    case GENERATED_STYLE_ID_ZOOM:
    case GENERATED_STYLE_ID_VERTICAL_ALIGN:
    case GENERATED_STYLE_ID_BASELINE_SHIFT:
    case GENERATED_STYLE_ID_BORDER_SPACING:
    case GENERATED_STYLE_ID_FONT_VARIANT_LIGATURES:
    case GENERATED_STYLE_ID_FONT_FEATURE_SETTINGS:
    case GENERATED_STYLE_ID_SAFE_AREA:
    case GENERATED_STYLE_ID_LOCAL_INSET_TOP:
    case GENERATED_STYLE_ID_LOCAL_INSET_RIGHT:
    case GENERATED_STYLE_ID_LOCAL_INSET_BOTTOM:
    case GENERATED_STYLE_ID_LOCAL_INSET_LEFT:
    case GENERATED_STYLE_ID_INSET_BLOCK_START:
    case GENERATED_STYLE_ID_INSET_BLOCK_END:
    case GENERATED_STYLE_ID_INSET_INLINE_START:
    case GENERATED_STYLE_ID_INSET_INLINE_END:
    case GENERATED_STYLE_ID_WRITING_MODE:
    case GENERATED_STYLE_ID_PADDING_INLINE_START:
    case GENERATED_STYLE_ID_PADDING_INLINE_END:
    case GENERATED_STYLE_ID_MARGIN_INLINE_START:
    case GENERATED_STYLE_ID_MARGIN_INLINE_END:
        return true;
    default:
        return false;
    }
}

// schema.rs:7654-7656
bool generated_style_id_affects_text(enum generated_style_id self) {
    switch (self) {
    case GENERATED_STYLE_ID_DIRECTION:
    case GENERATED_STYLE_ID_FONT_SIZE:
    case GENERATED_STYLE_ID_FONT_WEIGHT:
    case GENERATED_STYLE_ID_FONT_STYLE:
    case GENERATED_STYLE_ID_FONT_FAMILY:
    case GENERATED_STYLE_ID_TEXT_ALIGN:
    case GENERATED_STYLE_ID_LINE_HEIGHT:
    case GENERATED_STYLE_ID_LETTER_SPACING:
    case GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC:
    case GENERATED_STYLE_ID_LINE_CLAMP:
    case GENERATED_STYLE_ID_TEXT_OVERFLOW:
    case GENERATED_STYLE_ID_WHITE_SPACE:
    case GENERATED_STYLE_ID_FIELD_SIZING:
    case GENERATED_STYLE_ID_OVERFLOW_WRAP:
    case GENERATED_STYLE_ID_TEXT_TRANSFORM:
    case GENERATED_STYLE_ID_TEXT_INDENT:
    case GENERATED_STYLE_ID_HYPHENS:
    case GENERATED_STYLE_ID_FIT:
    case GENERATED_STYLE_ID_TEXT_BOX_TRIM:
    case GENERATED_STYLE_ID_TEXT_BOX_EDGE:
    case GENERATED_STYLE_ID_TEXT_WRAP_STYLE:
    case GENERATED_STYLE_ID_FONT_STRETCH:
    case GENERATED_STYLE_ID_FONT_VARIATION_SETTINGS:
    case GENERATED_STYLE_ID_FONT_OPTICAL_SIZING:
    case GENERATED_STYLE_ID_VERTICAL_ALIGN:
    case GENERATED_STYLE_ID_BASELINE_SHIFT:
    case GENERATED_STYLE_ID_FONT_VARIANT_LIGATURES:
    case GENERATED_STYLE_ID_FONT_FEATURE_SETTINGS:
    case GENERATED_STYLE_ID_WRITING_MODE:
        return true;
    default:
        return false;
    }
}

// schema.rs:7658-7660
bool generated_style_id_inherited(enum generated_style_id self) {
    switch (self) {
    case GENERATED_STYLE_ID_DIRECTION:
    case GENERATED_STYLE_ID_CARET_COLOR:
    case GENERATED_STYLE_ID_FONT_SIZE:
    case GENERATED_STYLE_ID_FONT_WEIGHT:
    case GENERATED_STYLE_ID_FONT_STYLE:
    case GENERATED_STYLE_ID_FONT_FAMILY:
    case GENERATED_STYLE_ID_TEXT_ALIGN:
    case GENERATED_STYLE_ID_LINE_HEIGHT:
    case GENERATED_STYLE_ID_LETTER_SPACING:
    case GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC:
    case GENERATED_STYLE_ID_TEXT_COLOR:
    case GENERATED_STYLE_ID_WHITE_SPACE:
    case GENERATED_STYLE_ID_OVERFLOW_WRAP:
    case GENERATED_STYLE_ID_INTERPOLATE_SIZE:
    case GENERATED_STYLE_ID_FILL:
    case GENERATED_STYLE_ID_STROKE:
    case GENERATED_STYLE_ID_STROKE_WIDTH:
    case GENERATED_STYLE_ID_STROKE_LINECAP:
    case GENERATED_STYLE_ID_STROKE_LINEJOIN:
    case GENERATED_STYLE_ID_STROKE_MITERLIMIT:
    case GENERATED_STYLE_ID_STROKE_DASHARRAY:
    case GENERATED_STYLE_ID_STROKE_DASHOFFSET:
    case GENERATED_STYLE_ID_FILL_OPACITY:
    case GENERATED_STYLE_ID_STROKE_OPACITY:
    case GENERATED_STYLE_ID_FILL_RULE:
    case GENERATED_STYLE_ID_VISIBILITY:
    case GENERATED_STYLE_ID_PAINT_ORDER:
    case GENERATED_STYLE_ID_CLIP_RULE:
    case GENERATED_STYLE_ID_TEXT_ANCHOR:
    case GENERATED_STYLE_ID_DOMINANT_BASELINE:
    case GENERATED_STYLE_ID_POINTER_EVENTS:
    case GENERATED_STYLE_ID_MARKER_START:
    case GENERATED_STYLE_ID_MARKER_MID:
    case GENERATED_STYLE_ID_MARKER_END:
    case GENERATED_STYLE_ID_COLOR_INTERPOLATION_FILTERS:
    case GENERATED_STYLE_ID_TEXT_TRANSFORM:
    case GENERATED_STYLE_ID_ACCENT_COLOR:
    case GENERATED_STYLE_ID_TEXT_SHADOW:
    case GENERATED_STYLE_ID_TEXT_STROKE_WIDTH:
    case GENERATED_STYLE_ID_TEXT_STROKE_COLOR:
    case GENERATED_STYLE_ID_SYMBOL_RENDERING:
    case GENERATED_STYLE_ID_SYMBOL_PALETTE:
    case GENERATED_STYLE_ID_CURSOR:
    case GENERATED_STYLE_ID_TEXT_INDENT:
    case GENERATED_STYLE_ID_HYPHENS:
    case GENERATED_STYLE_ID_WIDOWS:
    case GENERATED_STYLE_ID_ORPHANS:
    case GENERATED_STYLE_ID_DYNAMIC_RANGE_LIMIT:
    case GENERATED_STYLE_ID_COLOR_SCHEME:
    case GENERATED_STYLE_ID_FIT:
    case GENERATED_STYLE_ID_TEXT_BOX_EDGE:
    case GENERATED_STYLE_ID_TEXT_WRAP_STYLE:
    case GENERATED_STYLE_ID_MODE:
    case GENERATED_STYLE_ID_FONT_STRETCH:
    case GENERATED_STYLE_ID_FONT_VARIATION_SETTINGS:
    case GENERATED_STYLE_ID_FONT_OPTICAL_SIZING:
    case GENERATED_STYLE_ID_FONT_SMOOTHING:
    case GENERATED_STYLE_ID_FONT_VARIANT_LIGATURES:
    case GENERATED_STYLE_ID_FONT_FEATURE_SETTINGS:
    case GENERATED_STYLE_ID_LOCAL_INSET_TOP:
    case GENERATED_STYLE_ID_LOCAL_INSET_RIGHT:
    case GENERATED_STYLE_ID_LOCAL_INSET_BOTTOM:
    case GENERATED_STYLE_ID_LOCAL_INSET_LEFT:
    case GENERATED_STYLE_ID_IMAGE_RENDERING:
    case GENERATED_STYLE_ID_WRITING_MODE:
        return true;
    default:
        return false;
    }
}

// schema.rs:7663-7663
void generated_style_id_debug(struct builder *b, enum generated_style_id self) {
    generated_debug_pascal(generated_style_id_name(self), b);
}

// schema.rs:7672-7672
const struct style_mask STYLE_MASK_EMPTY = {};

// schema.rs:7684-7684
struct style_mask style_mask_rare(void) {
    return (struct style_mask){.words.at = {0x000001e040000000, 0x0600000020100000, 0x002000010358c1c8,
                                            0x3f05f5feb807a03e, 0x000000000000001e}};
}

// schema.rs:7686-7686
struct style_mask style_mask_cold(void) {
    return (struct style_mask){.words.at = {0xfbe0000800000000, 0x00ff7001006ed400, 0x03896ff2f0212c30,
                                            0xc002080000f04180, 0x0000000000000001}};
}

// schema.rs:7688-7688
struct style_mask style_mask_ordinary(void) {
    return (struct style_mask){.words.at = {0xffffffffffffffff, 0xffff7fffffffffff, 0xffffffffffffffff,
                                            0xffffffffffffffff, 0x000000000000001f}};
}

// schema.rs:7690-7694
struct style_mask style_mask_of(enum generated_style_id id) {
    struct style_mask out = {};
    out.words.at[(uint32_t)id / 64] |= UINT64_C(1) << ((uint32_t)id % 64);
    return out;
}

// schema.rs:7696-7698
bool style_mask_has(struct style_mask self, enum generated_style_id id) {
    return (self.words.at[(uint32_t)id / 64] & (UINT64_C(1) << ((uint32_t)id % 64))) != 0;
}

// schema.rs:7700-7700
void style_mask_set(struct style_mask *self, enum generated_style_id id) {
    self->words.at[(uint32_t)id / 64] |= UINT64_C(1) << ((uint32_t)id % 64);
}

// schema.rs:7702-7702
void style_mask_clear(struct style_mask *self, enum generated_style_id id) {
    self->words.at[(uint32_t)id / 64] &= ~(UINT64_C(1) << ((uint32_t)id % 64));
}

// schema.rs:7706-7706
bool style_mask_intersects(struct style_mask self, struct style_mask other) {
    for (size_t i = 0; i < STYLE_MASK_WORDS; i++)
        if ((self.words.at[i] & other.words.at[i]) != 0)
            return true;
    return false;
}

// schema.rs:7710-7710
struct style_mask style_mask_union(struct style_mask self, struct style_mask other) {
    struct style_mask out = self;
    for (size_t i = 0; i < STYLE_MASK_WORDS; i++)
        out.words.at[i] |= other.words.at[i];
    return out;
}

// schema.rs:7712-7712
struct style_mask style_mask_minus(struct style_mask self, struct style_mask other) {
    struct style_mask out = self;
    for (size_t i = 0; i < STYLE_MASK_WORDS; i++)
        out.words.at[i] &= ~other.words.at[i];
    return out;
}
