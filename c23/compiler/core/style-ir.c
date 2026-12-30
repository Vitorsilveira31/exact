// engine/core/src/style_ir.rs
#include "core.h"

#define STYLE_PROP_ID_OVERSCROLLS true
const struct style_prop_id STYLE_PROP_ID_WIDTH = {.value = 1};
const struct style_prop_id STYLE_PROP_ID_HEIGHT = {.value = 2};
const struct style_prop_id STYLE_PROP_ID_COLOR = {.value = 3};
const struct style_prop_id STYLE_PROP_ID_FONT_SIZE = {.value = 4};
const struct style_prop_id STYLE_PROP_ID_DIRECTION = {.value = 5};
const struct style_prop_id STYLE_PROP_ID_DISPLAY = {.value = 6};
const struct style_prop_id STYLE_PROP_ID_FLEX_DIRECTION = {.value = 7};
const struct style_prop_id STYLE_PROP_ID_ALIGN = {.value = 8};
const struct style_prop_id STYLE_PROP_ID_PADDING = {.value = 9};
const struct style_prop_id STYLE_PROP_ID_GAP = {.value = 10};
const struct style_prop_id STYLE_PROP_ID_BORDER = {.value = 11};
const struct style_prop_id STYLE_PROP_ID_BOX_SIZING = {.value = 12};
const struct style_prop_id STYLE_PROP_ID_SHRINK = {.value = 13};
const struct style_prop_id STYLE_PROP_ID_POSITION = {.value = 14};
const struct style_prop_id STYLE_PROP_ID_TEXT_ALIGN = {.value = 15};
const struct style_prop_id STYLE_PROP_ID_WEIGHT = {.value = 16};
const struct style_prop_id STYLE_PROP_ID_APPEARANCE = {.value = 17};
const struct style_prop_id STYLE_PROP_ID_SHORTHAND = {.value = 18};
const struct style_prop_id STYLE_PROP_ID_TOP = {.value = 19};
const struct style_prop_id STYLE_PROP_ID_RIGHT = {.value = 20};
const struct style_prop_id STYLE_PROP_ID_BOTTOM = {.value = 21};
const struct style_prop_id STYLE_PROP_ID_LEFT = {.value = 22};
const struct style_prop_id STYLE_PROP_ID_WRAP = {.value = 23};
const struct style_prop_id STYLE_PROP_ID_ROW_GAP = {.value = 24};
const struct style_prop_id STYLE_PROP_ID_COLUMN_GAP = {.value = 25};
const struct style_prop_id STYLE_PROP_ID_JUSTIFY = {.value = 26};
const struct style_prop_id STYLE_PROP_ID_ALIGN_CONTENT = {.value = 27};
const struct style_prop_id STYLE_PROP_ID_PAD_TOP = {.value = 28};
const struct style_prop_id STYLE_PROP_ID_PAD_RIGHT = {.value = 29};
const struct style_prop_id STYLE_PROP_ID_PAD_BOTTOM = {.value = 30};
const struct style_prop_id STYLE_PROP_ID_PAD_LEFT = {.value = 31};
const struct style_prop_id STYLE_PROP_ID_BORDER_WIDTH_TOP = {.value = 36};
const struct style_prop_id STYLE_PROP_ID_BORDER_WIDTH_RIGHT = {.value = 37};
const struct style_prop_id STYLE_PROP_ID_BORDER_WIDTH_BOTTOM = {.value = 38};
const struct style_prop_id STYLE_PROP_ID_BORDER_WIDTH_LEFT = {.value = 39};
const struct style_prop_id STYLE_PROP_ID_BORDER_STYLE_TOP = {.value = 40};
const struct style_prop_id STYLE_PROP_ID_BORDER_STYLE_RIGHT = {.value = 41};
const struct style_prop_id STYLE_PROP_ID_BORDER_STYLE_BOTTOM = {.value = 42};
const struct style_prop_id STYLE_PROP_ID_BORDER_STYLE_LEFT = {.value = 43};
const struct style_prop_id STYLE_PROP_ID_MIN_WIDTH = {.value = 32};
const struct style_prop_id STYLE_PROP_ID_MIN_HEIGHT = {.value = 33};
const struct style_prop_id STYLE_PROP_ID_MAX_WIDTH = {.value = 34};
const struct style_prop_id STYLE_PROP_ID_MAX_HEIGHT = {.value = 35};
const struct style_prop_id STYLE_PROP_ID_ALIGN_SELF = {.value = 44};
const struct style_prop_id STYLE_PROP_ID_OVERFLOW_X = {.value = 45};
const struct style_prop_id STYLE_PROP_ID_OVERFLOW_Y = {.value = 46};
const struct style_prop_id STYLE_PROP_ID_FLEX_GROW = {.value = 47};
const struct style_prop_id STYLE_PROP_ID_FLEX_BASIS = {.value = 48};
const struct style_prop_id STYLE_PROP_ID_MARGIN_TOP = {.value = 49};
const struct style_prop_id STYLE_PROP_ID_MARGIN_RIGHT = {.value = 50};
const struct style_prop_id STYLE_PROP_ID_MARGIN_BOTTOM = {.value = 51};
const struct style_prop_id STYLE_PROP_ID_MARGIN_LEFT = {.value = 52};
const struct style_prop_id STYLE_PROP_ID_LINE_HEIGHT = {.value = 53};
const struct style_prop_id STYLE_PROP_ID_FONT_STYLE = {.value = 54};
const struct style_prop_id STYLE_PROP_ID_FONT_VARIANT_NUMERIC = {.value = 55};
const struct style_prop_id STYLE_PROP_ID_FONT_FAMILY = {.value = 56};
const struct style_prop_id STYLE_PROP_ID_GRID_COLUMNS = {.value = 57};
const struct style_prop_id STYLE_PROP_ID_LETTER_SPACING = {.value = 58};
const struct style_prop_id STYLE_PROP_ID_LINE_CLAMP = {.value = 59};
const struct style_prop_id STYLE_PROP_ID_WHITE_SPACE = {.value = 60};
const struct style_prop_id STYLE_PROP_ID_TEXT_OVERFLOW = {.value = 61};
const struct style_prop_id STYLE_PROP_ID_TEXT_DECORATION = {.value = 62};
const struct style_prop_id STYLE_PROP_ID_POINTER_EVENTS = {.value = 63};
const struct style_prop_id STYLE_PROP_ID_OPACITY = {.value = 64};
const struct style_prop_id STYLE_PROP_ID_SCROLL_SNAP_TYPE = {.value = 65};
const struct style_prop_id STYLE_PROP_ID_SCROLL_SNAP_ALIGN = {.value = 66};
const struct style_prop_id STYLE_PROP_ID_ASPECT_RATIO = {.value = 67};
const struct style_prop_id STYLE_PROP_ID_OVERFLOW_WRAP = {.value = 68};
const struct style_prop_id STYLE_PROP_ID_HYPHENS = {.value = 69};
const struct style_prop_id STYLE_PROP_ID_TEXT_WRAP_STYLE = {.value = 70};
const struct style_prop_id STYLE_PROP_ID_TEXT_TRANSFORM = {.value = 71};
const struct style_prop_id STYLE_PROP_ID_GRID_COLUMN = {.value = 72};
const struct style_prop_id STYLE_PROP_ID_GRID_ROW = {.value = 73};
const struct style_prop_id STYLE_PROP_ID_SAFE_AREA = {.value = 74};
const struct style_prop_id STYLE_PROP_ID_SCROLLBAR_WIDTH = {.value = 75};
static const struct style_prop_id STYLE_PROP_ID_SCROLL_PADDING_1[] = {
    {.value = 76}, {.value = 77}, {.value = 78}, {.value = 79}};
const struct style_prop_id_list STYLE_PROP_ID_SCROLL_PADDING = {(void *)STYLE_PROP_ID_SCROLL_PADDING_1, 4, 0};
static const struct style_prop_id STYLE_PROP_ID_SCROLL_MARGIN_1[] = {
    {.value = 80}, {.value = 81}, {.value = 82}, {.value = 83}};
const struct style_prop_id_list STYLE_PROP_ID_SCROLL_MARGIN = {(void *)STYLE_PROP_ID_SCROLL_MARGIN_1, 4, 0};
const struct style_prop_id STYLE_PROP_ID_JUSTIFY_ITEMS = {.value = 84};
const struct style_prop_id STYLE_PROP_ID_TEXT_BOX_TRIM = {.value = 85};
const struct style_prop_id STYLE_PROP_ID_TEXT_BOX_EDGE = {.value = 86};
const struct style_prop_id STYLE_PROP_ID_FIELD_SIZING = {.value = 87};
const struct style_prop_id STYLE_PROP_ID_SCROLL_SNAP_STOP = {.value = 90};
const struct style_prop_id STYLE_PROP_ID_FIXED_CONTAINER = {.value = 92};
const struct style_prop_id STYLE_PROP_ID_WRITING_MODE = {.value = 93};
const struct style_prop_id STYLE_PROP_ID_PAD_INLINE_START = {.value = 94};
const struct style_prop_id STYLE_PROP_ID_PAD_INLINE_END = {.value = 95};
const struct style_prop_id STYLE_PROP_ID_MARGIN_INLINE_START = {.value = 96};
const struct style_prop_id STYLE_PROP_ID_MARGIN_INLINE_END = {.value = 97};
const struct style_prop_id STYLE_PROP_ID_INSET_INLINE_START = {.value = 98};
const struct style_prop_id STYLE_PROP_ID_INSET_INLINE_END = {.value = 99};
const struct style_prop_id STYLE_PROP_ID_GRID_ROWS = {.value = 100};
const struct style_prop_id STYLE_PROP_ID_ORDER = {.value = 101};
const struct style_prop_id STYLE_PROP_ID_OVERSCROLL_BEHAVIOR_Y = {.value = 102};
const struct style_prop_id STYLE_PROP_ID_TEXT_FIT = {.value = 103};
const struct style_prop_id STYLE_PROP_ID_LANGUAGE = {.value = 104};
const struct style_prop_id STYLE_PROP_ID_MODE = {.value = 105};
const struct style_prop_id INSETS_READ = {.value = 32767};
const struct style_prop_id GRID_REM = {.value = 32766};

static bool style_prop_id_inset_length(struct style_prop_id self);
static bool keyword_in(struct value_style_value v, uint16_t low, uint16_t high) {
    return v.kind == VALUE_STYLE_VALUE_KEYWORD && v.keyword >= low && v.keyword <= high;
}

// Length(_) | Percent(_) | Calc(_) | Math(1..) | Rem(_)
static bool is_length(struct value_style_value v) {
    return v.kind == VALUE_STYLE_VALUE_LENGTH || v.kind == VALUE_STYLE_VALUE_PERCENT
           || v.kind == VALUE_STYLE_VALUE_CALC || (v.kind == VALUE_STYLE_VALUE_MATH && v.math >= 1)
           || v.kind == VALUE_STYLE_VALUE_REM;
}

static bool finite_non_negative(uint32_t bits) {
    float n = bits_float(bits);
    return isfinite(n) && n >= 0.f;
}

static bool unit_interval(uint32_t bits) {
    float n = bits_float(bits);
    return isfinite(n) && n >= 0.f && n <= 1.f;
}

static bool border_width_number(struct value_style_value v) {
    switch (v.kind) {
    case VALUE_STYLE_VALUE_FACTOR:
        return finite_non_negative(v.factor);
    case VALUE_STYLE_VALUE_OVERLAY_WIDTH:
        return finite_non_negative(v.overlay_width);
    case VALUE_STYLE_VALUE_REM:
        return finite_non_negative(v.rem);
    default:
        return false;
    }
}

// A grid line or span is valid when its number is not zero; the top two bits tag the kind.
static bool grid_placement_valid(uint32_t code) {
    switch (code >> 30) {
    case 0:
        return (code & 0x3fffffff) == 0;
    case 1:
    case 2:
        return (code & 0xffff) != 0;
    default:
        return false;
    }
}

static bool ratio_valid(struct u32_x2 ratio) {
    float w = bits_float(ratio.at[0]);
    float h = bits_float(ratio.at[1]);
    return isfinite(w) && isfinite(h) && w >= 0.f && h >= 0.f;
}

static double f64_from_le(struct u8_x8 bytes) {
    uint64_t bits = 0;
    for (int i = 7; i >= 0; i--)
        bits = (bits << 8) | bytes.at[i];
    return bits_double(bits);
}

// style_ir.rs:99-99
const struct style_prop_id STYLE_PROP_ID_TEXT_DECORATION_LINE = {.value = 62};

// style_ir.rs:137-138
const unsigned __int128 STYLE_PROP_ID_INLINE_MASK =
    ((unsigned __int128)1 << 99) - ((unsigned __int128)1 << 93);

// style_ir.rs:139-147
static const struct style_prop_id STYLE_PROP_ID_LAST_SHARED = {.value = 101};

// style_ir.rs:150-160
const struct style_prop_id STYLE_PROP_ID_LAST = {.value = 105};

// style_ir.rs:163-172
// A larger cascade table does not enable an id below its end that no reader links.
bool style_prop_id_available(struct style_prop_id self) {
    if (style_prop_id_equal(self, STYLE_PROP_ID_OVERSCROLL_BEHAVIOR_Y))
        return STYLE_PROP_ID_OVERSCROLLS;
    if (style_prop_id_equal(self, STYLE_PROP_ID_TEXT_FIT))
        return true;
    if (style_prop_id_equal(self, STYLE_PROP_ID_LANGUAGE))
        return LANGUAGE_TEXT_LANGUAGE;
    if (style_prop_id_equal(self, STYLE_PROP_ID_MODE))
        return true;
    return self.value >= 0x8000
           || (self.value >= STYLE_PROP_ID_WIDTH.value && self.value <= STYLE_PROP_ID_LAST_SHARED.value);
}

// style_ir.rs:175-198
// The two sides share a value grammar. Only the cascade needs the actual direction.
struct style_prop_id style_prop_id_physical(struct style_prop_id self, enum value_direction direction) {
#if !EXACT_INLINE_SIDES
    return self;
#endif
    struct style_prop_id start, left, right;
    if (style_prop_id_equal(self, STYLE_PROP_ID_PAD_INLINE_START)
        || style_prop_id_equal(self, STYLE_PROP_ID_PAD_INLINE_END)) {
        start = STYLE_PROP_ID_PAD_INLINE_START;
        left = STYLE_PROP_ID_PAD_LEFT;
        right = STYLE_PROP_ID_PAD_RIGHT;
    } else if (style_prop_id_equal(self, STYLE_PROP_ID_MARGIN_INLINE_START)
               || style_prop_id_equal(self, STYLE_PROP_ID_MARGIN_INLINE_END)) {
        start = STYLE_PROP_ID_MARGIN_INLINE_START;
        left = STYLE_PROP_ID_MARGIN_LEFT;
        right = STYLE_PROP_ID_MARGIN_RIGHT;
    } else if (style_prop_id_equal(self, STYLE_PROP_ID_INSET_INLINE_START)
               || style_prop_id_equal(self, STYLE_PROP_ID_INSET_INLINE_END)) {
        start = STYLE_PROP_ID_INSET_INLINE_START;
        left = STYLE_PROP_ID_LEFT;
        right = STYLE_PROP_ID_RIGHT;
    } else {
        return self;
    }
    bool is_start = style_prop_id_equal(self, start);
    return is_start == (direction == VALUE_DIRECTION_LTR) ? left : right;
}

// style_ir.rs:200-202
bool style_prop_id_grid_template(struct style_prop_id self) {
    return style_prop_id_equal(self, STYLE_PROP_ID_GRID_COLUMNS)
           || style_prop_id_equal(self, STYLE_PROP_ID_GRID_ROWS);
}

// style_ir.rs:204-206
bool style_prop_id_font_math(struct style_prop_id self) {
    return style_prop_id_equal(self, STYLE_PROP_ID_FONT_SIZE)
           || style_prop_id_equal(self, STYLE_PROP_ID_LINE_HEIGHT);
}

// style_ir.rs:207-209
bool style_prop_id_scroll_spacing(struct style_prop_id self) {
    return self.value >= STYLE_PROP_ID_SCROLL_PADDING.at[0].value
           && self.value <= STYLE_PROP_ID_SCROLL_MARGIN.at[3].value;
}

// style_ir.rs:210-212
bool style_prop_id_scroll_margin(struct style_prop_id self) {
    return self.value >= STYLE_PROP_ID_SCROLL_MARGIN.at[0].value
           && self.value <= STYLE_PROP_ID_SCROLL_MARGIN.at[3].value;
}

// style_ir.rs:213-215
struct size_option style_prop_id_margin_side(struct style_prop_id self) {
    return style_prop_id_side(style_prop_id_physical(self, VALUE_DIRECTION_LTR), STYLE_PROP_ID_MARGIN_TOP);
}

// style_ir.rs:216-219
struct size_option style_prop_id_side(struct style_prop_id self, struct style_prop_id first) {
    if (self.value < first.value)
        return (struct size_option){};
    uint16_t side = self.value - first.value;
    return side < 4 ? (struct size_option){true, side} : (struct size_option){};
}

// style_ir.rs:220-228
struct size_size_pair_option style_prop_id_limit(struct style_prop_id self) {
    if (style_prop_id_equal(self, STYLE_PROP_ID_MIN_WIDTH))
        return (struct size_size_pair_option){true, {0, 0}};
    if (style_prop_id_equal(self, STYLE_PROP_ID_MIN_HEIGHT))
        return (struct size_size_pair_option){true, {0, 1}};
    if (style_prop_id_equal(self, STYLE_PROP_ID_MAX_WIDTH))
        return (struct size_size_pair_option){true, {1, 0}};
    if (style_prop_id_equal(self, STYLE_PROP_ID_MAX_HEIGHT))
        return (struct size_size_pair_option){true, {1, 1}};
    return (struct size_size_pair_option){};
}

// style_ir.rs:229-231
struct size_option style_prop_id_border_width_side(struct style_prop_id self) {
    return style_prop_id_side(self, STYLE_PROP_ID_BORDER_WIDTH_TOP);
}

// style_ir.rs:232-234
struct size_option style_prop_id_border_style_side(struct style_prop_id self) {
    return style_prop_id_side(self, STYLE_PROP_ID_BORDER_STYLE_TOP);
}

// style_ir.rs:236-238
struct size_option style_prop_id_padding_side(struct style_prop_id self) {
    return style_prop_id_side(style_prop_id_physical(self, VALUE_DIRECTION_LTR), STYLE_PROP_ID_PAD_TOP);
}

// style_ir.rs:239-242
struct slice_option style_prop_id_admission_gap(struct style_prop_id self, struct value_style_value value,
                                                bool control) {
    bool native_size = control && style_prop_id_equal(self, STYLE_PROP_ID_APPEARANCE)
                       && value.kind == VALUE_STYLE_VALUE_KEYWORD && value.keyword == 1;
    return native_size ? (struct slice_option){true, TEXT("layout.native-control-size")}
                       : (struct slice_option){};
}

// style_ir.rs:243-248
bool style_prop_id_custom(uint16_t token, struct style_prop_id *out, struct core_fault *error) {
    if (token >= 0x8000) {
        *error = (struct core_fault){.kind = CORE_FAULT_MALFORMED_STYLE};
        return false;
    }
    *out = (struct style_prop_id){.value = (uint16_t)(token | 0x8000)};
    return true;
}

// style_ir.rs:249-254
bool style_prop_id_offset(struct style_prop_id self) {
    struct style_prop_id p = style_prop_id_physical(self, VALUE_DIRECTION_LTR);
    return style_prop_id_equal(p, STYLE_PROP_ID_TOP) || style_prop_id_equal(p, STYLE_PROP_ID_RIGHT)
           || style_prop_id_equal(p, STYLE_PROP_ID_BOTTOM) || style_prop_id_equal(p, STYLE_PROP_ID_LEFT);
}

// style_ir.rs:255-257
bool style_prop_id_signed_inset(struct style_prop_id self) {
    return style_prop_id_offset(self) || style_prop_id_margin_side(self).some
           || style_prop_id_scroll_margin(self);
}

// style_ir.rs:258-260
bool style_prop_id_sizing(struct style_prop_id self) {
    return style_prop_id_limit(self).some || style_prop_id_equal(self, STYLE_PROP_ID_WIDTH)
           || style_prop_id_equal(self, STYLE_PROP_ID_HEIGHT)
           || style_prop_id_equal(self, STYLE_PROP_ID_FLEX_BASIS);
}

// style_ir.rs:261-266
static bool style_prop_id_inset_length(struct style_prop_id self) {
    return style_prop_id_signed_inset(self) || style_prop_id_scroll_spacing(self)
           || style_prop_id_padding_side(self).some || style_prop_id_sizing(self);
}

// style_ir.rs:268-274
// Properties whose computed length can depend on the box's resolved font.
bool style_prop_id_font_relative_length(struct style_prop_id self) {
    return style_prop_id_inset_length(self) || style_prop_id_equal(self, STYLE_PROP_ID_ROW_GAP)
           || style_prop_id_equal(self, STYLE_PROP_ID_COLUMN_GAP)
           || style_prop_id_equal(self, STYLE_PROP_ID_LETTER_SPACING);
}

// style_ir.rs:276-280
// Whether a font-relative or point length on this property admits n.
bool style_prop_id_accepts_font_relative(struct style_prop_id self, float n) {
    return (style_prop_id_font_relative_length(self) || style_prop_id_equal(self, STYLE_PROP_ID_LINE_HEIGHT))
           && isfinite(n)
           && (n >= 0.f || style_prop_id_signed_inset(self)
               || style_prop_id_equal(self, STYLE_PROP_ID_LETTER_SPACING));
}

// style_ir.rs:283-289
// Whether a calculation on this property can hold the live number of a binding. A gap
// takes no calculation.
bool style_prop_id_accepts_math_input(struct style_prop_id self) {
    return style_prop_id_offset(self) || style_prop_id_padding_side(self).some
           || style_prop_id_margin_side(self).some || style_prop_id_sizing(self)
           || style_prop_id_equal(self, STYLE_PROP_ID_FONT_SIZE);
}

// style_ir.rs:290-452
bool style_prop_id_accepts(struct style_prop_id self, struct value_style_value v) {
    if (v.kind == VALUE_STYLE_VALUE_MATH_PX)
        return style_prop_id_accepts_math_input(self) && v.math_px.first != 0
               && isfinite(f64_from_le(v.math_px.second));
    if (v.kind == VALUE_STYLE_VALUE_LENGTH_RAMP)
        return style_prop_id_font_relative_length(self) && named_valid_length(v.length_ramp);
    bool font_size_points =
        style_prop_id_equal(self, STYLE_PROP_ID_FONT_SIZE) && v.kind == VALUE_STYLE_VALUE_POINTS;
    bool factor_scale =
        (style_prop_id_equal(self, STYLE_PROP_ID_FONT_SIZE) || style_prop_id_equal(self, STYLE_PROP_ID_SHRINK)
         || style_prop_id_equal(self, STYLE_PROP_ID_FLEX_GROW))
        && v.kind == VALUE_STYLE_VALUE_FACTOR;
    if (font_size_points || factor_scale)
        return finite_non_negative(v.kind == VALUE_STYLE_VALUE_POINTS ? v.points : v.factor);
    if (v.kind == VALUE_STYLE_VALUE_EM || v.kind == VALUE_STYLE_VALUE_POINTS)
        return style_prop_id_accepts_font_relative(
            self, bits_float(v.kind == VALUE_STYLE_VALUE_EM ? v.em : v.points));
    if (v.kind == VALUE_STYLE_VALUE_INSET)
        return v.inset.edge < 4 && style_prop_id_inset_length(self);

    struct style_prop_id p = style_prop_id_physical(self, VALUE_DIRECTION_LTR);
    if (style_prop_id_equal(p, STYLE_PROP_ID_FONT_STYLE)
        || style_prop_id_equal(p, STYLE_PROP_ID_FONT_VARIANT_NUMERIC))
        return keyword_in(v, 0, 1);
    if (style_prop_id_equal(p, STYLE_PROP_ID_FONT_FAMILY))
        return v.kind == VALUE_STYLE_VALUE_KEYWORD || v.kind == VALUE_STYLE_VALUE_AUTO;
    if (style_prop_id_equal(p, STYLE_PROP_ID_LANGUAGE))
        return v.kind == VALUE_STYLE_VALUE_LANGUAGE;
    if (style_prop_id_grid_template(p))
        return v.kind == VALUE_STYLE_VALUE_GRID_TRACKS && v.grid_tracks >= 1;
    if (style_prop_id_equal(p, STYLE_PROP_ID_GRID_COLUMN) || style_prop_id_equal(p, STYLE_PROP_ID_GRID_ROW))
        return v.kind == VALUE_STYLE_VALUE_GRID_PLACEMENT && grid_placement_valid(v.grid_placement.at[0])
               && grid_placement_valid(v.grid_placement.at[1]);
    if (style_prop_id_equal(p, STYLE_PROP_ID_LETTER_SPACING))
        return (v.kind == VALUE_STYLE_VALUE_FACTOR && isfinite(bits_float(v.factor)))
               || (v.kind == VALUE_STYLE_VALUE_REM && isfinite(bits_float(v.rem)));
    if (style_prop_id_equal(p, STYLE_PROP_ID_LINE_CLAMP) || style_prop_id_equal(p, STYLE_PROP_ID_ORDER))
        return v.kind == VALUE_STYLE_VALUE_INTEGER;
    if (style_prop_id_equal(p, STYLE_PROP_ID_WHITE_SPACE))
        return keyword_in(v, 0, 4);
    if (style_prop_id_equal(p, STYLE_PROP_ID_TEXT_OVERFLOW))
        return keyword_in(v, 0, 2);
    if (style_prop_id_equal(p, STYLE_PROP_ID_TEXT_DECORATION))
        return keyword_in(v, 0, 3);
    if (style_prop_id_equal(p, STYLE_PROP_ID_POINTER_EVENTS))
        return keyword_in(v, 0, 1);
    if (style_prop_id_scroll_spacing(p))
        return v.kind == VALUE_STYLE_VALUE_LENGTH || v.kind == VALUE_STYLE_VALUE_REM
               || v.kind == VALUE_STYLE_VALUE_AUTO || v.kind == VALUE_STYLE_VALUE_CALC
               || (!style_prop_id_scroll_margin(p) && v.kind == VALUE_STYLE_VALUE_PERCENT);
    if (style_prop_id_equal(p, STYLE_PROP_ID_SCROLL_SNAP_TYPE))
        return keyword_in(v, 0, 6);
    if (style_prop_id_equal(p, STYLE_PROP_ID_SAFE_AREA)) {
        if (v.kind == VALUE_STYLE_VALUE_KEYWORD)
            return v.keyword < 64;
        if (v.kind == VALUE_STYLE_VALUE_SAFE_ADJUSTMENT)
            return v.safe_adjustment.first < 64;
        if (v.kind == VALUE_STYLE_VALUE_CONTROLLER_ADJUSTMENT)
            return v.controller_adjustment.first < 64;
        return v.kind == VALUE_STYLE_VALUE_SAFE_PADDING;
    }
    if (style_prop_id_equal(p, STYLE_PROP_ID_SCROLL_SNAP_STOP))
        return keyword_in(v, 0, 1);
    if (style_prop_id_equal(p, STYLE_PROP_ID_SCROLL_SNAP_ALIGN))
        return keyword_in(v, 0, 15);
    if (style_prop_id_equal(p, STYLE_PROP_ID_SCROLLBAR_WIDTH)
        || style_prop_id_equal(p, STYLE_PROP_ID_OVERSCROLL_BEHAVIOR_Y)
        || style_prop_id_equal(p, STYLE_PROP_ID_OVERFLOW_WRAP)
        || style_prop_id_equal(p, STYLE_PROP_ID_HYPHENS))
        return keyword_in(v, 0, 2);
    if (style_prop_id_equal(p, STYLE_PROP_ID_CONTROL_SIZE))
        return keyword_in(v, 1, 4);
    if (style_prop_id_equal(p, STYLE_PROP_ID_CONTROL_CORNER_STYLE))
        return keyword_in(v, 1, 5);
    if (style_prop_id_equal(p, STYLE_PROP_ID_BUTTON_STYLE))
        return keyword_in(v, 1, 12);
    if (style_prop_id_equal(p, STYLE_PROP_ID_TEXT_WRAP_STYLE)
        || style_prop_id_equal(p, STYLE_PROP_ID_WRITING_MODE)
        || style_prop_id_equal(p, STYLE_PROP_ID_FIELD_SIZING))
        return keyword_in(v, 0, 1);
    if (style_prop_id_equal(p, STYLE_PROP_ID_TEXT_TRANSFORM)
        || style_prop_id_equal(p, STYLE_PROP_ID_TEXT_BOX_TRIM))
        return keyword_in(v, 0, 3);
    if (style_prop_id_equal(p, STYLE_PROP_ID_TEXT_BOX_EDGE))
        return keyword_in(v, 0, 6);
    if (style_prop_id_equal(p, STYLE_PROP_ID_ASPECT_RATIO)) {
        if (v.kind == VALUE_STYLE_VALUE_AUTO)
            return true;
        if (v.kind == VALUE_STYLE_VALUE_RATIO)
            return ratio_valid(v.ratio);
        if (v.kind == VALUE_STYLE_VALUE_AUTO_RATIO)
            return ratio_valid(v.auto_ratio);
        return false;
    }
    if (style_prop_id_equal(p, STYLE_PROP_ID_TEXT_FIT))
        return v.kind == VALUE_STYLE_VALUE_FACTOR && bits_float(v.factor) > 0.f
               && bits_float(v.factor) <= 100.f;
    if (style_prop_id_equal(p, STYLE_PROP_ID_MODE))
        return v.kind == VALUE_STYLE_VALUE_KEYWORD;
    if (style_prop_id_equal(p, STYLE_PROP_ID_OPACITY))
        return v.kind == VALUE_STYLE_VALUE_FACTOR && unit_interval(v.factor);
    if (style_prop_id_equal(p, STYLE_PROP_ID_LINE_HEIGHT)) {
        // Less than zero is the complement of the room between lines.
        if (v.kind == VALUE_STYLE_VALUE_LENGTH)
            return true;
        if (v.kind == VALUE_STYLE_VALUE_FACTOR)
            return finite_non_negative(v.factor);
        if (v.kind == VALUE_STYLE_VALUE_REM)
            return finite_non_negative(v.rem);
        return v.kind == VALUE_STYLE_VALUE_AUTO || (v.kind == VALUE_STYLE_VALUE_MATH && v.math >= 1);
    }
    if ((style_prop_id_equal(p, STYLE_PROP_ID_PAD_LEFT) || style_prop_id_equal(p, STYLE_PROP_ID_PAD_RIGHT))
        && v.kind == VALUE_STYLE_VALUE_CONTROLLER_PADDING && v.controller_padding.first >= 0
        && v.controller_padding.second >= 0)
        return true;
    if ((style_prop_id_equal(p, STYLE_PROP_ID_PAD_LEFT) || style_prop_id_equal(p, STYLE_PROP_ID_PAD_RIGHT)
         || style_prop_id_equal(p, STYLE_PROP_ID_MARGIN_LEFT)
         || style_prop_id_equal(p, STYLE_PROP_ID_MARGIN_RIGHT))
        && v.kind == VALUE_STYLE_VALUE_READABLE_INSET && v.readable_inset >= 0)
        return true;
    if ((style_prop_id_equal(p, STYLE_PROP_ID_MARGIN_TOP) || style_prop_id_equal(p, STYLE_PROP_ID_MARGIN_LEFT)
         || style_prop_id_equal(p, STYLE_PROP_ID_MARGIN_RIGHT))
        && v.kind == VALUE_STYLE_VALUE_CONTROLLER_MARGIN && v.controller_margin >= 0)
        return true;
    if (style_prop_id_inset_length(p)) {
        if (v.kind == VALUE_STYLE_VALUE_AUTO)
            return style_prop_id_signed_inset(p) || style_prop_id_sizing(p);
        if (keyword_in(v, 0, 2))
            return style_prop_id_sizing(p);
        return is_length(v);
    }
    if ((style_prop_id_equal(p, STYLE_PROP_ID_ROW_GAP) || style_prop_id_equal(p, STYLE_PROP_ID_COLUMN_GAP)
         || style_prop_id_equal(p, STYLE_PROP_ID_GAP))
        && SYSTEM_SPACING && value_style_value_equal(v, VALUE_STYLE_VALUE_SYSTEM_GAP))
        return true;
    if (style_prop_id_equal(p, STYLE_PROP_ID_GAP) || style_prop_id_equal(p, STYLE_PROP_ID_ROW_GAP)
        || style_prop_id_equal(p, STYLE_PROP_ID_COLUMN_GAP) || style_prop_id_equal(p, STYLE_PROP_ID_PADDING))
        return is_length(v);
    if (style_prop_id_equal(p, STYLE_PROP_ID_FONT_SIZE)
        && (value_style_value_named_font(v).some || (v.kind == VALUE_STYLE_VALUE_MATH && v.math >= 1)))
        return true;
    if (style_prop_id_equal(p, STYLE_PROP_ID_BORDER) || style_prop_id_equal(p, STYLE_PROP_ID_FONT_SIZE))
        return v.kind == VALUE_STYLE_VALUE_LENGTH || v.kind == VALUE_STYLE_VALUE_PERCENT
               || v.kind == VALUE_STYLE_VALUE_CALC || v.kind == VALUE_STYLE_VALUE_REM;
    if (style_prop_id_equal(p, STYLE_PROP_ID_COLOR) && v.kind == VALUE_STYLE_VALUE_MODE_COLOR
        && v.mode_color.first >= 1)
        return true;
    if (style_prop_id_equal(p, STYLE_PROP_ID_COLOR))
        return v.kind == VALUE_STYLE_VALUE_COLOR || v.kind == VALUE_STYLE_VALUE_COLOR_PAIR
               || (v.kind == VALUE_STYLE_VALUE_COLOR_ROLE && v.color_role >= 1);
    if (style_prop_id_equal(p, STYLE_PROP_ID_DISPLAY))
        return v.kind == VALUE_STYLE_VALUE_DISPLAY;
    if (style_prop_id_equal(p, STYLE_PROP_ID_FLEX_DIRECTION))
        return v.kind == VALUE_STYLE_VALUE_FLEX_DIRECTION;
    if (style_prop_id_equal(p, STYLE_PROP_ID_JUSTIFY) || style_prop_id_equal(p, STYLE_PROP_ID_ALIGN_CONTENT))
        return keyword_in(v, 0, 9);
    if (style_prop_id_border_width_side(p).some)
        return v.kind == VALUE_STYLE_VALUE_HAIRLINE || border_width_number(v);
    if (style_prop_id_border_style_side(p).some)
        return keyword_in(v, 0, 5);
    if (style_prop_id_equal(p, STYLE_PROP_ID_ALIGN_SELF))
        return keyword_in(v, 0, 8);
    if (style_prop_id_equal(p, STYLE_PROP_ID_JUSTIFY_ITEMS))
        return keyword_in(v, 1, 8);
    if (style_prop_id_equal(p, STYLE_PROP_ID_OVERFLOW_X) || style_prop_id_equal(p, STYLE_PROP_ID_OVERFLOW_Y))
        return keyword_in(v, 0, 4);
    if (style_prop_id_equal(p, STYLE_PROP_ID_WRAP))
        return keyword_in(v, 0, 2);
    if (style_prop_id_equal(p, STYLE_PROP_ID_ALIGN))
        return v.kind == VALUE_STYLE_VALUE_ALIGN;
    if (style_prop_id_equal(p, STYLE_PROP_ID_DIRECTION))
        return v.kind == VALUE_STYLE_VALUE_DIRECTION;
    if (style_prop_id_equal(p, STYLE_PROP_ID_WEIGHT))
        return keyword_in(v, 1, 1000) || v.kind == VALUE_STYLE_VALUE_HEADING_WEIGHT;
    if (style_prop_id_equal(p, STYLE_PROP_ID_TEXT_ALIGN))
        return keyword_in(v, 1, 6);
    if (style_prop_id_equal(p, STYLE_PROP_ID_APPEARANCE))
        return keyword_in(v, 1, 2);
    if (style_prop_id_equal(p, STYLE_PROP_ID_POSITION))
        return keyword_in(v, 0, 4);
    if (style_prop_id_equal(p, STYLE_PROP_ID_FIXED_CONTAINER))
        return keyword_in(v, 1, 1);
    if (style_prop_id_equal(p, STYLE_PROP_ID_BOX_SIZING) || style_prop_id_equal(p, STYLE_PROP_ID_SHORTHAND))
        return keyword_in(v, 0, 1);
    return p.value >= 0x8000;
}

// style_ir.rs:486-492
struct style_operand style_operand_binding(struct value_style_value value, bool written) {
    if (written)
        return (struct style_operand){.kind = STYLE_OPERAND_VALUE, .value = value};
    return (struct style_operand){.kind = STYLE_OPERAND_IMPLIED, .implied = value};
}

// style_ir.rs:495-503
struct style_rule style_rule_initial_content_box(void) {
    return (struct style_rule){
        .selector = {},
        .specificity = 0,
        .order = 0,
        .property = STYLE_PROP_ID_BOX_SIZING,
        .operand = {.kind = STYLE_OPERAND_IMPLIED,
                    .implied = {.kind = VALUE_STYLE_VALUE_KEYWORD, .keyword = 0}},
    };
}

// style_ir.rs:504-506
bool style_rule_validate(struct style_rule self, struct core_fault *error) {
    return style_prop_id_validate_operand(self.property, self.operand, error);
}
