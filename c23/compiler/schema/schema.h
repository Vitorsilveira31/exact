// Exact's pure `#![no_std]` schema vocabulary, symbol paths, and metric tables generated from
// `kernel/tables/schema.json` (single table authority, P15).
#ifndef COMPILER_SCHEMA_H
#define COMPILER_SCHEMA_H
#include "../analyze/analyze.h"
#include "../base/file.h"
#include "../base/outside.h"

// One `backgroundMaterial`: each Apple platform's name for it (`~` when that platform draws
// another in its place), and the web's and Linux's stated approximation: a blur, a saturation and
// a tint per scheme.
struct material {
    // `UIBlurEffect.Style` (or `glass`, `glassClear`).
    struct slice ios;
    // `NSVisualEffectView.Material` (or `glass`, `glassClear`).
    struct slice macos;
    // The blur's standard deviation, points.
    float blur;
    // `saturate()`, percent (the web only).
    float saturate;
    // Tint under a light scheme, RGBA.
    struct u8_x4 light;
    // Tint under a dark scheme, RGBA.
    struct u8_x4 dark;
};

// One `buttonStyle`: what each platform draws for it (`~` when it draws another in its place) and
// the web's and Linux's stated look.
struct button_style {
    // `UIButton.Configuration`'s factory, iOS 26 and later.
    struct slice ios;
    // The factory before iOS 26.
    struct slice ios_before_26;
    // The `NSButton` look (`borderless`, `push`, `push-accent`, `glass`, `glass-accent`).
    struct slice macos;
    // The web's and Linux's look (`ua`, `text`, `soft`, `fill`, `glass`, `glass-fill`).
    struct slice look;
};

// One colour role (LLP 1095 D2): each Apple platform's class colour property (`@tint` for the
// view's inherited tint, `/a` for an alpha), and the two pairs a host without the platform's
// colour may show: Apple's, and the neutral one (LLP 1115.000 D3.2; `roles::Column`).
struct color_role {
    // The role's name: CSS's spelling for a system colour, which is how it is written; else
    // Exact's role, written `-exact-<name>` (LLP 1081 D2) and carried as `var(--exact-<name>,
    // …)` on the web.
    struct slice name;
    // WebKit's `-apple-system-*` name this role answers to, or empty.
    struct slice alias;
    // `UIColor`'s class property.
    struct slice ios;
    // `NSColor`'s class property.
    struct slice macos;
    // Apple's, under a light scheme, RGBA.
    uint32_t light;
    // Apple's, under a dark scheme, RGBA.
    uint32_t dark;
    // The neutral column's, under a light scheme, RGBA.
    uint32_t neutral_light;
    // The neutral column's, under a dark scheme, RGBA.
    uint32_t neutral_dark;
};

// One platform text style (LLP 1115 D3): written `-exact-<name>` (or its WebKit alias) as a
// `font-size`, and what a heading's level lowers to.
struct schema_generated_text_style {
    // The style's name, without `-exact-`.
    struct slice name;
    // WebKit's `-apple-system-*` name for it, or empty.
    struct slice alias;
    // `UIFont.TextStyle`'s.
    struct slice ios;
    // `NSFont.TextStyle`'s.
    struct slice macos;
    // Its weight, CSS's number, in each column of the metric table: the web, iOS, the Mac,
    // neutral (LLP 1115.000 D12.2).
    struct u16_x4 weights;
    // Its size at each of `TEXT_STYLE_BODIES`.
    struct f32_list sizes;
    // UIKit line pitch at each of `TEXT_STYLE_BODIES`.
    struct f32_list ios_pitches;
    // Other columns' leading as a ratio of font size. `None` is `normal`, the face's own (LLP
    // 1115.000 D12.2).
    struct f32_option_x4 leadings;
};

enum metric_value_kind : uint8_t {
    METRIC_VALUE_NUMBER,
    METRIC_VALUE_TEXT,
    METRIC_VALUE_EM,
    METRIC_VALUE_REM,
};
// What a metric is in one column (LLP 1115.002 D6; LLP 1115.000 D17).
struct metric_value {
    enum metric_value_kind kind;
    union {
        // Pixels, or a row's bare number.
        double number;
        // A `style` row's CSS text; `unset` in any kind: no value in this column.
        struct slice text;
        // A length in `em`: this many of the control's font size.
        double em;
        // A length in `rem`: this many of the root font size.
        double rem;
    };
};

// What a metric's values are, which says what reads it.
enum metric_kind : uint8_t {
    // The CSS value of the style row it is written on: a compiler's sheet names it
    // `-exact-<name>`.
    METRIC_KIND_STYLE,
    // A length code reads (`metrics::length_in`).
    METRIC_KIND_LENGTH,
    // A ratio, a weight or an opacity code reads (`metrics::number_in`).
    METRIC_KIND_NUMBER,
};

// One metric of a look Exact draws itself: its value in each column.
struct metric {
    // The metric's name, without `-exact-`.
    struct slice name;
    // What its values are.
    enum metric_kind kind;
    // Its values are lengths: a `length` row, or a `style` row written on a length property,
    // whose number is px.
    bool length;
    // On iOS.
    struct metric_value ios;
    // On the Mac.
    struct metric_value macos;
    // In the web's first look, which a process reads until its host says otherwise.
    struct metric_value web;
    // In the neutral look: the web's, and a host's that paints its own controls.
    struct metric_value neutral;
    // In Android's Material look: the web's first look unless the row says otherwise.
    struct metric_value material;
    // In the terminal (LLP 1121 stage 11 B): the web's first look, which it read before it
    // had a column.
    struct metric_value terminal;
};

enum scale_value_kind : uint8_t {
    SCALE_VALUE_PX,
    SCALE_VALUE_CELLS,
    SCALE_VALUE_FULL,
};
// A base-scale value in one column (LLP 1121 stage 11 B).
struct scale_value {
    enum scale_value_kind kind;
    union {
        // Pixels (points).
        double px;
        // The terminal's cells, `n ch`.
        double cells;
    };
};

enum scale_source_kind : uint8_t {
    SCALE_SOURCE_METRIC,
    SCALE_SOURCE_STRETCH,
    SCALE_SOURCE_MEASURED,
    SCALE_SOURCE_GUIDELINE,
    SCALE_SOURCE_FULL,
    SCALE_SOURCE_TERMINAL,
};
// Where a base-scale cell's value comes from.
struct scale_source {
    enum scale_source_kind kind;
    union {
        // A metrics row in the same column, read when the schema was built.
        struct slice metric;
        // A metrics row read for a role it doesn't name, where the table permits the
        // stretch (stage 13 D5), and why.
        struct {
            // The metrics row.
            struct slice metric;
            // Why, in a line.
            struct slice why;
        } stretch;
        // A measurement, by its entry in kernel/tables/scale-measured.md.
        struct slice measured;
        // A published guideline or the neutral look's own steps, by its entry there.
        struct slice guideline;
    };
};

// One cell: its value and its source.
struct scale_cell {
    // The value.
    struct scale_value value;
    // Its source.
    struct scale_source source;
};

// One base name and its cell in each column.
struct scale_row {
    // The name an app writes.
    struct slice name;
    // iOS's.
    struct scale_cell ios;
    // The Mac's.
    struct scale_cell macos;
    // The neutral look's.
    struct scale_cell neutral;
    // Android's Material look's.
    struct scale_cell material;
    // The terminal's.
    struct scale_cell terminal;
};

// How a host honours a control's parameter (LLP 1121 D9).
enum fidelity : uint8_t {
    // As written.
    FIDELITY_EXACT,
    // Honoured, but the platform alters it.
    FIDELITY_BEST_EFFORT,
    // Not honoured: the platform's own stands.
    FIDELITY_NONE,
};

struct fidelity_slice_pair {
    enum fidelity first;
    struct slice second;
};

struct fidelity_slice_pair_x7 {
    struct fidelity_slice_pair at[7];
};

// A control's parameter and each host's fidelity for it, with why.
struct control_row {
    // The control (`switch`, `field`, …).
    struct slice control;
    // A state part's state where the row is that state's (`disabled`).
    struct slice_option state;
    // `accent-color`, or the colour role it reads.
    struct slice parameter;
    // Per host, in `CONTROL_HOSTS`' order.
    struct fidelity_slice_pair_x7 hosts;
};

// The arrows a painted group takes (LLP 1166.000 D1).
enum role_axis : uint8_t {
    ROLE_AXIS_BOTH,
    ROLE_AXIS_HORIZONTAL,
    ROLE_AXIS_VERTICAL,
};

// Interned property identifier. The discriminant is the wire id.
enum generated_prop_id : uint16_t {
    GENERATED_PROP_ID_DECODING = 312,
    GENERATED_PROP_ID_SAFE_AREA_EXTEND = 313,
    GENERATED_PROP_ID_SMART_QUOTES = 314,
    GENERATED_PROP_ID_SMART_DASHES = 315,
    GENERATED_PROP_ID_TEXT_REPLACEMENT = 316,
    GENERATED_PROP_ID_SEARCH_RESULTS_PLACEMENT = 317,
    GENERATED_PROP_ID_SPRINGLOAD = 318,
    GENERATED_PROP_ID_DRAGGABLE = 319,
    GENERATED_PROP_ID_TRANSFER_TEXT = 320,
    GENERATED_PROP_ID_TRANSFER_HTML = 321,
    GENERATED_PROP_ID_TRANSFER_TYPE = 322,
    GENERATED_PROP_ID_TRANSFER_DATA = 323,
    GENERATED_PROP_ID_DROP_ACCEPT = 324,
    GENERATED_PROP_ID_DROP_REJECT = 325,
    GENERATED_PROP_ID_LIFT_INSET = 326,
    GENERATED_PROP_ID_LIFT_RADIUS = 327,
    GENERATED_PROP_ID_LIFT_BACKGROUND = 328,
    GENERATED_PROP_ID_TRANSFER_PICTURES = 329,
    GENERATED_PROP_ID_TRANSFER_FILES = 330,
    GENERATED_PROP_ID_TRANSFER_NAMES = 331,
    GENERATED_PROP_ID_SCROLL_INSET_ADJUSTMENT = 332,
    GENERATED_PROP_ID_SCROLL_INDICATOR_ADJUSTMENT = 333,
    GENERATED_PROP_ID_SCROLL_CONTENT_INSET = 334,
    GENERATED_PROP_ID_SCROLL_VERTICAL_INDICATOR_INSETS = 335,
    GENERATED_PROP_ID_SCROLL_HORIZONTAL_INDICATOR_INSETS = 336,
    GENERATED_PROP_ID_LAYOUT_MARGINS = 337,
    GENERATED_PROP_ID_DIRECTIONAL_LAYOUT_MARGINS = 338,
    GENERATED_PROP_ID_PRESERVES_SUPERVIEW_LAYOUT_MARGINS = 339,
    GENERATED_PROP_ID_INSETS_LAYOUT_MARGINS_FROM_SAFE_AREA = 340,
    GENERATED_PROP_ID_RESPECTS_SYSTEM_MINIMUM_LAYOUT_MARGINS = 341,
    GENERATED_PROP_ID_LOADING = 310,
    GENERATED_PROP_ID_FETCHPRIORITY = 311,
    GENERATED_PROP_ID_TEXT = 0,
    GENERATED_PROP_ID_IMAGE_SOURCE = 1,
    GENERATED_PROP_ID_PLACEHOLDER = 2,
    GENERATED_PROP_ID_ACCESSIBILITY_LABEL = 3,
    GENERATED_PROP_ID_CHECKED = 4,
    GENERATED_PROP_ID_DISABLED = 5,
    GENERATED_PROP_ID_SHOWS_SCROLL_INDICATOR = 6,
    GENERATED_PROP_ID_SELECTABLE = 7,
    GENERATED_PROP_ID_GROUPED_ROW_SEPARATOR = 8,
    GENERATED_PROP_ID_LANG = 9,
    GENERATED_PROP_ID_FOCUSABLE = 10,
    GENERATED_PROP_ID_TEST_ID = 11,
    GENERATED_PROP_ID_NATIVE_ID = 12,
    GENERATED_PROP_ID_TAB_INDEX = 13,
    GENERATED_PROP_ID_HREF = 14,
    GENERATED_PROP_ID_TYPE = 15,
    GENERATED_PROP_ID_EDITABLE = 16,
    GENERATED_PROP_ID_VALUE = 17,
    GENERATED_PROP_ID_SCROLL_LOCKED = 19,
    GENERATED_PROP_ID_INERT = 20,
    GENERATED_PROP_ID_ACCESSIBILITY_ROLE = 21,
    GENERATED_PROP_ID_ACCESSIBILITY_HINT = 22,
    GENERATED_PROP_ID_ACCESSIBILITY_VALUE_TEXT = 23,
    GENERATED_PROP_ID_ACCESSIBILITY_CHECKED = 24,
    GENERATED_PROP_ID_ACCESSIBILITY_SELECTED = 25,
    GENERATED_PROP_ID_ACCESSIBILITY_EXPANDED = 26,
    GENERATED_PROP_ID_ACCESSIBILITY_DISABLED = 27,
    GENERATED_PROP_ID_ACCESSIBILITY_LIVE = 28,
    GENERATED_PROP_ID_ACCESSIBILITY_BUSY = 29,
    GENERATED_PROP_ID_ACCESSIBILITY_HEADING_LEVEL = 30,
    GENERATED_PROP_ID_ACCESSIBILITY_ELEMENTS_HIDDEN = 31,
    GENERATED_PROP_ID_ACCESSIBILITY_MODAL = 32,
    GENERATED_PROP_ID_SEMANTIC_TAG = 33,
    GENERATED_PROP_ID_NATIVE_VIEW_MODULE_NAME = 34,
    GENERATED_PROP_ID_NATIVE_VIEW_PROPS = 35,
    GENERATED_PROP_ID_SCROLL_TOP = 36,
    GENERATED_PROP_ID_VIRTUALIZED = 37,
    GENERATED_PROP_ID_INPUT_MODE = 39,
    GENERATED_PROP_ID_VIEWPORT_FIT = 40,
    GENERATED_PROP_ID_INTERACTIVE_WIDGET = 41,
    GENERATED_PROP_ID_SRC = 42,
    GENERATED_PROP_ID_SANDBOX = 43,
    GENERATED_PROP_ID_ID = 44,
    GENERATED_PROP_ID_POPOVER = 45,
    GENERATED_PROP_ID_POPOVERTARGET = 46,
    GENERATED_PROP_ID_POPOVERTARGETACTION = 47,
    GENERATED_PROP_ID_ACCESSIBILITY_KEY_SHORTCUTS = 48,
    GENERATED_PROP_ID_SCROLL_FOLLOW_END = 49,
    GENERATED_PROP_ID_KEYBOARD_DISMISS_MODE = 50,
    GENERATED_PROP_ID_NAVIGATION_KEY = 51,
    GENERATED_PROP_ID_NAVIGATION_BACK = 52,
    GENERATED_PROP_ID_CONTEXT_TARGET = 53,
    GENERATED_PROP_ID_BACKGROUND_MATERIAL = 54,
    GENERATED_PROP_ID_RETAIN_FOCUS = 55,
    GENERATED_PROP_ID_SWIPE_INDICATOR = 56,
    GENERATED_PROP_ID_AUTOCAPITALIZE = 57,
    GENERATED_PROP_ID_AUTOCORRECT = 58,
    GENERATED_PROP_ID_SCROLL_LEFT = 59,
    GENERATED_PROP_ID_NAVIGATION_PRESENTATION = 60,
    GENERATED_PROP_ID_CLOSEDBY = 61,
    GENERATED_PROP_ID_SPELLCHECK = 62,
    GENERATED_PROP_ID_EMOJI_PICKER = 63,
    GENERATED_PROP_ID_CONTEXT_MAGNIFY = 64,
    GENERATED_PROP_ID_SWIPE_CONTENT = 65,
    GENERATED_PROP_ID_SWIPE_LEADING = 66,
    GENERATED_PROP_ID_SWIPE_TRAILING = 67,
    GENERATED_PROP_ID_DESTRUCTIVE = 68,
    GENERATED_PROP_ID_COMMANDFOR = 69,
    GENERATED_PROP_ID_COMMAND = 70,
    GENERATED_PROP_ID_NAVIGATION_SOURCE = 71,
    GENERATED_PROP_ID_NAVIGATION_DETENT = 72,
    GENERATED_PROP_ID_ACCESSIBILITY_ORIENTATION = 73,
    GENERATED_PROP_ID_TOOLBAR_PLACEMENT = 74,
    GENERATED_PROP_ID_HEIGHT_DRAG_FOR = 75,
    GENERATED_PROP_ID_TRANSFORM_DRAG_FOR = 76,
    GENERATED_PROP_ID_REORDER_FOR = 77,
    GENERATED_PROP_ID_LIST_ITEM_KEY = 78,
    GENERATED_PROP_ID_ESTIMATED_ITEM_HEIGHT = 79,
    GENERATED_PROP_ID_ESTIMATED_ITEM_WIDTH = 208,
    GENERATED_PROP_ID_INITIAL_ITEM_COUNT = 215,
    GENERATED_PROP_ID_DATASET = 219,
    GENERATED_PROP_ID_NAVIGATION_SCROLL = 220,
    GENERATED_PROP_ID_NAVIGATION_SPLIT = 262,
    GENERATED_PROP_ID_ACCESSIBILITY_CONTROLS = 221,
    GENERATED_PROP_ID_ACCESSIBILITY_ACTIVE_DESCENDANT = 309,
    GENERATED_PROP_ID_HATCH = 222,
    GENERATED_PROP_ID_SCROLL_RESTORATION = 214,
    GENERATED_PROP_ID_SCROLL_START = 223,
    GENERATED_PROP_ID_ACCESSIBILITY_PRESSED = 224,
    GENERATED_PROP_ID_ACCESSIBILITY_POS_IN_SET = 81,
    GENERATED_PROP_ID_ACCESSIBILITY_SET_SIZE = 82,
    GENERATED_PROP_ID_POSTER = 83,
    GENERATED_PROP_ID_AUTOPLAY = 84,
    GENERATED_PROP_ID_CONTROLS = 85,
    GENERATED_PROP_ID_LOOP = 86,
    GENERATED_PROP_ID_MUTED = 87,
    GENERATED_PROP_ID_PRELOAD = 88,
    GENERATED_PROP_ID_PLAYSINLINE = 89,
    GENERATED_PROP_ID_CROSSORIGIN = 90,
    GENERATED_PROP_ID_CONTROLSLIST = 91,
    GENERATED_PROP_ID_DISABLEPICTUREINPICTURE = 92,
    GENERATED_PROP_ID_DISABLEREMOTEPLAYBACK = 93,
    GENERATED_PROP_ID_VOLUME = 94,
    GENERATED_PROP_ID_PLAYBACK_RATE = 95,
    GENERATED_PROP_ID_CURRENT_TIME = 96,
    GENERATED_PROP_ID_PAUSED = 97,
    GENERATED_PROP_ID_PRESERVES_PITCH = 98,
    GENERATED_PROP_ID_ALLOWS_PICTURE_IN_PICTURE_PLAYBACK = 99,
    GENERATED_PROP_ID_CAN_START_PICTURE_IN_PICTURE_AUTOMATICALLY_FROM_INLINE = 100,
    GENERATED_PROP_ID_ENTERS_FULL_SCREEN_WHEN_PLAYBACK_BEGINS = 101,
    GENERATED_PROP_ID_EXITS_FULL_SCREEN_WHEN_PLAYBACK_ENDS = 102,
    GENERATED_PROP_ID_SHOWS_TIMECODES = 103,
    GENERATED_PROP_ID_ALLOWS_VIDEO_FRAME_ANALYSIS = 104,
    GENERATED_PROP_ID_REQUIRES_LINEAR_PLAYBACK = 105,
    GENERATED_PROP_ID_PREFERRED_PEAK_BIT_RATE = 106,
    GENERATED_PROP_ID_PREFERRED_FORWARD_BUFFER_DURATION = 107,
    GENERATED_PROP_ID_AUTOMATICALLY_WAITS_TO_MINIMIZE_STALLING = 108,
    GENERATED_PROP_ID_PREVENTS_DISPLAY_SLEEP_DURING_VIDEO_PLAYBACK = 109,
    GENERATED_PROP_ID_PLAYBACK_VISIBILITY_THRESHOLD = 110,
    GENERATED_PROP_ID_MARKUP = 111,
    GENERATED_PROP_ID_AUTOFOCUS = 112,
    GENERATED_PROP_ID_ACTION = 113,
    GENERATED_PROP_ID_HEAD_TITLE = 114,
    GENERATED_PROP_ID_HEAD_DESCRIPTION = 115,
    GENERATED_PROP_ID_HEAD_IMAGE = 116,
    GENERATED_PROP_ID_HEAD_CANONICAL = 117,
    GENERATED_PROP_ID_HEAD_ROBOTS = 118,
    GENERATED_PROP_ID_SCROLL_DOCUMENT = 119,
    GENERATED_PROP_ID_HEAD_STATUS = 120,
    GENERATED_PROP_ID_REFRESHING = 121,
    GENERATED_PROP_ID_VIEW_BOX = 122,
    GENERATED_PROP_ID_PRESERVE_ASPECT_RATIO = 123,
    GENERATED_PROP_ID_POINTS = 124,
    GENERATED_PROP_ID_D = 125,
    GENERATED_PROP_ID_PATH_LENGTH = 126,
    GENERATED_PROP_ID_X1 = 129,
    GENERATED_PROP_ID_Y1 = 130,
    GENERATED_PROP_ID_X2 = 131,
    GENERATED_PROP_ID_Y2 = 132,
    GENERATED_PROP_ID_BITMAP_WIDTH = 133,
    GENERATED_PROP_ID_BITMAP_HEIGHT = 134,
    GENERATED_PROP_ID_FX = 135,
    GENERATED_PROP_ID_FY = 136,
    GENERATED_PROP_ID_FR = 137,
    GENERATED_PROP_ID_GRADIENT_UNITS = 138,
    GENERATED_PROP_ID_GRADIENT_TRANSFORM = 139,
    GENERATED_PROP_ID_SPREAD_METHOD = 140,
    GENERATED_PROP_ID_OFFSET = 141,
    GENERATED_PROP_ID_CLIP_PATH_UNITS = 142,
    GENERATED_PROP_ID_TEXT_X = 143,
    GENERATED_PROP_ID_TEXT_Y = 144,
    GENERATED_PROP_ID_TEXT_DX = 145,
    GENERATED_PROP_ID_TEXT_DY = 146,
    GENERATED_PROP_ID_MARKER_WIDTH = 147,
    GENERATED_PROP_ID_MARKER_HEIGHT = 148,
    GENERATED_PROP_ID_REF_X = 149,
    GENERATED_PROP_ID_REF_Y = 150,
    GENERATED_PROP_ID_ORIENT = 151,
    GENERATED_PROP_ID_MARKER_UNITS = 152,
    GENERATED_PROP_ID_MASK_UNITS = 153,
    GENERATED_PROP_ID_MASK_CONTENT_UNITS = 154,
    GENERATED_PROP_ID_PATTERN_UNITS = 155,
    GENERATED_PROP_ID_PATTERN_CONTENT_UNITS = 156,
    GENERATED_PROP_ID_PATTERN_TRANSFORM = 157,
    GENERATED_PROP_ID_FE = 158,
    GENERATED_PROP_ID_IN = 159,
    GENERATED_PROP_ID_IN2 = 160,
    GENERATED_PROP_ID_RESULT = 161,
    GENERATED_PROP_ID_STD_DEVIATION = 162,
    GENERATED_PROP_ID_FE_DX = 163,
    GENERATED_PROP_ID_FE_DY = 164,
    GENERATED_PROP_ID_OPERATOR = 165,
    GENERATED_PROP_ID_K1 = 166,
    GENERATED_PROP_ID_K2 = 167,
    GENERATED_PROP_ID_K3 = 168,
    GENERATED_PROP_ID_K4 = 169,
    GENERATED_PROP_ID_MODE = 170,
    GENERATED_PROP_ID_VALUES = 171,
    GENERATED_PROP_ID_EDGE_MODE = 172,
    GENERATED_PROP_ID_FE_RADIUS = 173,
    GENERATED_PROP_ID_TABLE_VALUES = 174,
    GENERATED_PROP_ID_SLOPE = 175,
    GENERATED_PROP_ID_INTERCEPT = 176,
    GENERATED_PROP_ID_AMPLITUDE = 177,
    GENERATED_PROP_ID_EXPONENT = 178,
    GENERATED_PROP_ID_BASE_FREQUENCY = 179,
    GENERATED_PROP_ID_NUM_OCTAVES = 180,
    GENERATED_PROP_ID_SEED = 181,
    GENERATED_PROP_ID_STITCH_TILES = 182,
    GENERATED_PROP_ID_FE_SCALE = 183,
    GENERATED_PROP_ID_X_CHANNEL_SELECTOR = 184,
    GENERATED_PROP_ID_Y_CHANNEL_SELECTOR = 185,
    GENERATED_PROP_ID_FE_ORDER = 186,
    GENERATED_PROP_ID_KERNEL_MATRIX = 187,
    GENERATED_PROP_ID_DIVISOR = 188,
    GENERATED_PROP_ID_BIAS = 189,
    GENERATED_PROP_ID_TARGET_X = 190,
    GENERATED_PROP_ID_TARGET_Y = 191,
    GENERATED_PROP_ID_PRESERVE_ALPHA = 192,
    GENERATED_PROP_ID_SURFACE_SCALE = 193,
    GENERATED_PROP_ID_DIFFUSE_CONSTANT = 194,
    GENERATED_PROP_ID_SPECULAR_CONSTANT = 195,
    GENERATED_PROP_ID_SPECULAR_EXPONENT = 196,
    GENERATED_PROP_ID_AZIMUTH = 197,
    GENERATED_PROP_ID_ELEVATION = 198,
    GENERATED_PROP_ID_LIGHT_X = 199,
    GENERATED_PROP_ID_LIGHT_Y = 200,
    GENERATED_PROP_ID_LIGHT_Z = 201,
    GENERATED_PROP_ID_POINTS_AT_X = 202,
    GENERATED_PROP_ID_POINTS_AT_Y = 203,
    GENERATED_PROP_ID_POINTS_AT_Z = 204,
    GENERATED_PROP_ID_LIMITING_CONE_ANGLE = 205,
    GENERATED_PROP_ID_FILTER_UNITS = 206,
    GENERATED_PROP_ID_PRIMITIVE_UNITS = 207,
    GENERATED_PROP_ID_ACCEPT = 209,
    GENERATED_PROP_ID_MULTIPLE = 210,
    GENERATED_PROP_ID_MIN = 211,
    GENERATED_PROP_ID_MAX = 212,
    GENERATED_PROP_ID_STEP = 213,
    GENERATED_PROP_ID_GLASS_GROUP = 216,
    GENERATED_PROP_ID_BUTTON_STYLE = 217,
    GENERATED_PROP_ID_SYMBOL_EFFECT_VALUE = 218,
    GENERATED_PROP_ID_LIST_STYLE = 225,
    GENERATED_PROP_ID_SHARED_ELEMENT = 226,
    GENERATED_PROP_ID_ROWS = 227,
    GENERATED_PROP_ID_MAXLENGTH = 228,
    GENERATED_PROP_ID_TARGET = 229,
    GENERATED_PROP_ID_ENTER_KEY_HINT = 230,
    GENERATED_PROP_ID_ACCESSIBILITY_INVALID = 231,
    GENERATED_PROP_ID_ACCESSIBILITY_DESCRIBED_BY = 232,
    GENERATED_PROP_ID_ACCESSIBILITY_REQUIRED = 233,
    GENERATED_PROP_ID_ACCESSIBILITY_HAS_POPUP = 234,
    GENERATED_PROP_ID_ACCESSIBILITY_LABELLED_BY = 235,
    GENERATED_PROP_ID_HEAD_EDITED = 236,
    GENERATED_PROP_ID_TITLE = 237,
    GENERATED_PROP_ID_CONTEXT_POPOVER = 238,
    GENERATED_PROP_ID_CONTEXT_PREVIEW = 239,
    GENERATED_PROP_ID_ACCESSIBILITY_CURRENT = 240,
    GENERATED_PROP_ID_REORDER_GROUP = 241,
    GENERATED_PROP_ID_FOCUS_GUIDE = 242,
    GENERATED_PROP_ID_NAME = 243,
    GENERATED_PROP_ID_MEDIA_TITLE = 244,
    GENERATED_PROP_ID_MEDIA_ARTIST = 245,
    GENERATED_PROP_ID_MEDIA_ALBUM = 246,
    GENERATED_PROP_ID_MEDIA_ARTWORK = 247,
    GENERATED_PROP_ID_SEEKBACKWARD_OFFSET = 248,
    GENERATED_PROP_ID_SEEKFORWARD_OFFSET = 249,
    GENERATED_PROP_ID_COLOR_SPACE = 250,
    GENERATED_PROP_ID_COLOR_TYPE = 251,
    GENERATED_PROP_ID_AUTOCOMPLETE = 252,
    GENERATED_PROP_ID_STATUS_BAR_STYLE = 254,
    GENERATED_PROP_ID_STATUS_BAR_ANIMATION = 255,
    GENERATED_PROP_ID_ACCESSIBILITY_VALUE_NOW = 256,
    GENERATED_PROP_ID_ACCESSIBILITY_VALUE_MIN = 257,
    GENERATED_PROP_ID_ACCESSIBILITY_VALUE_MAX = 258,
    GENERATED_PROP_ID_NAVIGATION_BAR = 259,
    GENERATED_PROP_ID_INTERSECT_MARGIN = 260,
    GENERATED_PROP_ID_MENU_PLACEMENT = 261,
    GENERATED_PROP_ID_MENU_REMOVE = 263,
    GENERATED_PROP_ID_LIST_ROWS = 264,
    GENERATED_PROP_ID_DISABLED_STYLED = 265,
    GENERATED_PROP_ID_NAVIGATION_GRABBER = 266,
    GENERATED_PROP_ID_ACCESSIBILITY_ATOMIC = 267,
    GENERATED_PROP_ID_WAKELOCK = 268,
    GENERATED_PROP_ID_MIDI_INPUTS = 269,
    GENERATED_PROP_ID_FONT_SHORTHAND = 270,
    GENERATED_PROP_ID_NAVIGATION_INITIAL_DETENT = 271,
    GENERATED_PROP_ID_DATETIME = 272,
    GENERATED_PROP_ID_TIME_FORMAT = 273,
    GENERATED_PROP_ID_START = 274,
    GENERATED_PROP_ID_END = 275,
    GENERATED_PROP_ID_TEXT_RESERVATION = 276,
    GENERATED_PROP_ID_DECORATIONS = 277,
    GENERATED_PROP_ID_DECORATION_STYLES = 278,
    GENERATED_PROP_ID_ALERT_PART = 279,
    GENERATED_PROP_ID_DEFAULT_SURFACE = 280,
    GENERATED_PROP_ID_GROUPED_ACTION = 281,
    GENERATED_PROP_ID_PARTITION = 282,
    GENERATED_PROP_ID_APPLE_ALLOWS_BACK_FORWARD_NAVIGATION_GESTURES = 283,
    GENERATED_PROP_ID_APPLE_ALLOWS_MAGNIFICATION = 284,
    GENERATED_PROP_ID_APPLE_INACTIVE_SCHEDULING_POLICY = 285,
    GENERATED_PROP_ID_ATOMS = 286,
    GENERATED_PROP_ID_ATOM_STYLES = 287,
    GENERATED_PROP_ID_ATOM_FACES = 288,
    GENERATED_PROP_ID_REACH_MARGIN = 289,
    GENERATED_PROP_ID_ORIENTATIONLOCK = 290,
    GENERATED_PROP_ID_KEEP_MOUNTED = 291,
    GENERATED_PROP_ID_MENU_KEYS = 292,
    GENERATED_PROP_ID_PARAGRAPH_DIRS = 293,
    GENERATED_PROP_ID_ACCESSIBILITY_SORT = 294,
    GENERATED_PROP_ID_COL_SPAN = 295,
    GENERATED_PROP_ID_ROW_SPAN = 296,
    GENERATED_PROP_ID_SCOPE = 297,
    GENERATED_PROP_ID_NAVIGATION_HISTORY = 298,
    GENERATED_PROP_ID_RETURN_PRESSES = 299,
    GENERATED_PROP_ID_SYSTEM_BARS_HIDDEN = 300,
    GENERATED_PROP_ID_SVG_RELATIVE_FONT_WEIGHT = 301,
    GENERATED_PROP_ID_MENU_ORDER = 302,
    GENERATED_PROP_ID_GLASS_INTERACTIVE = 303,
    GENERATED_PROP_ID_REL = 304,
    GENERATED_PROP_ID_TIP = 305,
    GENERATED_PROP_ID_TIP_MESSAGE = 306,
    GENERATED_PROP_ID_TIP_IMAGE = 307,
    GENERATED_PROP_ID_TIP_DONE = 308,
    GENERATED_PROP_ID_TAB_BAR_MINIMIZE = 342,
    GENERATED_PROP_ID_NAVIGATION_SELECTED_DETENT = 343,
    GENERATED_PROP_ID_NAVIGATION_DETENT_REQUEST = 344,
    GENERATED_PROP_ID_PROGRESSIVE_BLUR_RADIUS = 345,
    GENERATED_PROP_ID_KERNEL_UNIT_LENGTH = 346,
    GENERATED_PROP_ID_TYPE_SELECT = 347,
    GENERATED_PROP_ID_INTERESTFOR = 348,
    GENERATED_PROP_ID_AUDIOVISUAL_BACKGROUND_PLAYBACK_POLICY = 349,
    GENERATED_PROP_ID_ACCESSIBILITY_MULTI_SELECTABLE = 350,
    GENERATED_PROP_ID_ACCESSIBILITY_READ_ONLY = 351,
    GENERATED_PROP_ID_ACCESSIBILITY_ROW_COUNT = 352,
    GENERATED_PROP_ID_ACCESSIBILITY_COL_COUNT = 353,
    GENERATED_PROP_ID_ACCESSIBILITY_ROW_INDEX = 354,
    GENERATED_PROP_ID_ACCESSIBILITY_COL_INDEX = 355,
    GENERATED_PROP_ID_ACCESSIBILITY_ROLE_DESCRIPTION = 356,
    GENERATED_PROP_ID_ACCESSIBILITY_DEFAULT_FOCUS = 357,
    GENERATED_PROP_ID_ANCHOR_NAME = 358,
    GENERATED_PROP_ID_POSITION_ANCHOR = 359,
    GENERATED_PROP_ID_BUTTON_ROLE = 360,
    GENERATED_PROP_ID_NEUTRAL_VALUE = 361,
    GENERATED_PROP_ID_ACCESSIBILITY_ACTIONS = 362,
    GENERATED_PROP_ID_SEARCH_SCOPE_ACTIVATION = 363,
    GENERATED_PROP_ID_SEARCH_BAR_PLACEMENT = 364,
    GENERATED_PROP_ID_MESSAGE_ORIGINS = 365,
    GENERATED_PROP_ID_WRITING_SUGGESTIONS = 366,
    GENERATED_PROP_ID_ACCESSIBILITY_SPEAK_AS = 367,
    GENERATED_PROP_ID_ACCESSIBILITY_DETAILS = 368,
    GENERATED_PROP_ID_SEVERITY = 369,
    GENERATED_PROP_ID_SCROLL_CLIP_MARGIN = 370,
    GENERATED_PROP_ID_TEXT_AXIS = 371,
    GENERATED_PROP_ID_ACCESSIBILITY_INPUT_LABELS = 372,
    GENERATED_PROP_ID_ACCESSIBILITY_ACTIVATION_POINT = 373,
    GENERATED_PROP_ID_APP_REGION = 374,
    GENERATED_PROP_ID_ALPHA = 375,
    GENERATED_PROP_ID_LIST = 376,
    GENERATED_PROP_ID_START_TIME = 377,
    GENERATED_PROP_ID_END_TIME = 378,
    GENERATED_PROP_ID_TRANSFER_EFFECT = 379,
    GENERATED_PROP_ID_ACCESSIBILITY_VALUE = 380,
    GENERATED_PROP_ID_MAX_ZOOM = 381,
};

struct generated_prop_id_option {
    bool some;
    enum generated_prop_id value;
};

// A composite role's membership and keys, from the schema.
struct role_keys {
    struct slice role;
    struct slice_list member_roles;
    struct slice_list member_tags;
    bool descendants;
    enum role_axis axis;
    bool orientation;
    bool wraps;
    bool press;
    bool ends;
    struct generated_prop_id_option tab_entry;
};

// Kernel node category. The closed v1 tag set.
enum generated_node_type : uint8_t {
    GENERATED_NODE_TYPE_VIEW = 0,
    GENERATED_NODE_TYPE_TEXT = 1,
    GENERATED_NODE_TYPE_IMAGE = 2,
    GENERATED_NODE_TYPE_SCROLL_VIEW = 3,
    GENERATED_NODE_TYPE_LIST = 4,
    GENERATED_NODE_TYPE_TEXT_INPUT = 5,
    GENERATED_NODE_TYPE_PRESSABLE = 6,
    GENERATED_NODE_TYPE_SVG = 7,
    GENERATED_NODE_TYPE_CONTROL = 8,
    GENERATED_NODE_TYPE_NATIVE_VIEW = 9,
    GENERATED_NODE_TYPE_CANVAS = 10,
    GENERATED_NODE_TYPE_WEB_VIEW = 11,
    GENERATED_NODE_TYPE_VIDEO = 12,
    GENERATED_NODE_TYPE_HEAD = 13,
    GENERATED_NODE_TYPE_SVG_GROUP = 14,
    GENERATED_NODE_TYPE_SVG_PATH = 15,
    GENERATED_NODE_TYPE_SVG_POLYLINE = 16,
    GENERATED_NODE_TYPE_SVG_POLYGON = 17,
    GENERATED_NODE_TYPE_SVG_CIRCLE = 18,
    GENERATED_NODE_TYPE_SVG_LINE = 19,
    GENERATED_NODE_TYPE_SVG_RECT = 20,
    GENERATED_NODE_TYPE_SVG_ELLIPSE = 21,
    GENERATED_NODE_TYPE_SVG_VIEWPORT = 22,
    GENERATED_NODE_TYPE_SVG_DEFS = 23,
    GENERATED_NODE_TYPE_SVG_LINEAR_GRADIENT = 24,
    GENERATED_NODE_TYPE_SVG_RADIAL_GRADIENT = 25,
    GENERATED_NODE_TYPE_SVG_STOP = 26,
    GENERATED_NODE_TYPE_SVG_USE = 27,
    GENERATED_NODE_TYPE_SVG_SYMBOL = 28,
    GENERATED_NODE_TYPE_SVG_CLIP_PATH = 29,
    GENERATED_NODE_TYPE_SVG_TEXT = 30,
    GENERATED_NODE_TYPE_SVG_T_SPAN = 31,
    GENERATED_NODE_TYPE_SVG_MARKER = 32,
    GENERATED_NODE_TYPE_SVG_MASK = 33,
    GENERATED_NODE_TYPE_SVG_PATTERN = 34,
    GENERATED_NODE_TYPE_SVG_FOREIGN_OBJECT = 35,
    GENERATED_NODE_TYPE_SVG_FILTER = 36,
    GENERATED_NODE_TYPE_SVG_FE = 37,
};

// Declared value type of a prop. The wire carries values typed; a mismatch is a decode rejection.
enum prop_kind : uint8_t {
    PROP_KIND_STR = 0,
    PROP_KIND_BOOL = 1,
    PROP_KIND_INT = 2,
    PROP_KIND_FLOAT = 3,
};

// Wire vocabulary `AlignContent`; the discriminant is the wire byte.
enum align_content : uint8_t {
    ALIGN_CONTENT_FLEX_START = 0,
    ALIGN_CONTENT_FLEX_END = 1,
    ALIGN_CONTENT_CENTER = 2,
    ALIGN_CONTENT_STRETCH = 3,
    ALIGN_CONTENT_SPACE_BETWEEN = 4,
    ALIGN_CONTENT_SPACE_AROUND = 5,
    ALIGN_CONTENT_SPACE_EVENLY = 6,
    ALIGN_CONTENT_NORMAL = 7,
    ALIGN_CONTENT_START = 8,
    ALIGN_CONTENT_END = 9,
};

// Wire vocabulary `AlignItems`; the discriminant is the wire byte.
enum align_items : uint8_t {
    ALIGN_ITEMS_FLEX_START = 0,
    ALIGN_ITEMS_FLEX_END = 1,
    ALIGN_ITEMS_CENTER = 2,
    ALIGN_ITEMS_BASELINE = 3,
    ALIGN_ITEMS_STRETCH = 4,
    ALIGN_ITEMS_NORMAL = 5,
    ALIGN_ITEMS_START = 6,
    ALIGN_ITEMS_END = 7,
    ALIGN_ITEMS_SELF_START = 8,
    ALIGN_ITEMS_SELF_END = 9,
};

// Wire vocabulary `AlignSelf`; the discriminant is the wire byte.
enum align_self : uint8_t {
    ALIGN_SELF_AUTO = 0,
    ALIGN_SELF_FLEX_START = 1,
    ALIGN_SELF_FLEX_END = 2,
    ALIGN_SELF_CENTER = 3,
    ALIGN_SELF_BASELINE = 4,
    ALIGN_SELF_STRETCH = 5,
    ALIGN_SELF_START = 6,
    ALIGN_SELF_END = 7,
    ALIGN_SELF_SELF_START = 8,
    ALIGN_SELF_SELF_END = 9,
};

// Wire vocabulary `AnimationTrigger`; the discriminant is the wire byte.
enum animation_trigger : uint8_t {
    ANIMATION_TRIGGER_VIEW = 0,
    ANIMATION_TRIGGER_NONE = 1,
};

// Wire vocabulary `Appearance`; the discriminant is the wire byte.
enum appearance : uint8_t {
    APPEARANCE_AUTO = 0,
    APPEARANCE_NONE = 1,
    APPEARANCE_TEXTFIELD = 2,
};

// Wire vocabulary `BackfaceVisibility`; the discriminant is the wire byte.
enum backface_visibility : uint8_t {
    BACKFACE_VISIBILITY_VISIBLE = 0,
    BACKFACE_VISIBILITY_HIDDEN = 1,
};

// Wire vocabulary `BackgroundAttachment`; the discriminant is the wire byte.
enum background_attachment : uint8_t {
    BACKGROUND_ATTACHMENT_SCROLL = 0,
    BACKGROUND_ATTACHMENT_FIXED = 1,
};

// Wire vocabulary `BackgroundClip`; the discriminant is the wire byte.
enum background_clip : uint8_t {
    BACKGROUND_CLIP_BORDER_BOX = 0,
    BACKGROUND_CLIP_PADDING_BOX = 1,
    BACKGROUND_CLIP_CONTENT_BOX = 2,
    BACKGROUND_CLIP_TEXT = 3,
};

// Wire vocabulary `BorderStyle`; the discriminant is the wire byte.
enum border_style : uint8_t {
    BORDER_STYLE_NONE = 0,
    BORDER_STYLE_HIDDEN = 1,
    BORDER_STYLE_SOLID = 2,
    BORDER_STYLE_INSET = 3,
    BORDER_STYLE_DOTTED = 4,
    BORDER_STYLE_DASHED = 5,
};

// Wire vocabulary `BoxSizing`; the discriminant is the wire byte.
enum box_sizing : uint8_t {
    BOX_SIZING_CONTENT_BOX = 0,
    BOX_SIZING_BORDER_BOX = 1,
};

// Wire vocabulary `BreakBetween`; the discriminant is the wire byte.
enum break_between : uint8_t {
    BREAK_BETWEEN_AUTO = 0,
    BREAK_BETWEEN_AVOID = 1,
    BREAK_BETWEEN_COLUMN = 2,
    BREAK_BETWEEN_AVOID_COLUMN = 3,
};

// Wire vocabulary `BreakInside`; the discriminant is the wire byte.
enum break_inside : uint8_t {
    BREAK_INSIDE_AUTO = 0,
    BREAK_INSIDE_AVOID = 1,
    BREAK_INSIDE_AVOID_COLUMN = 2,
};

// Wire vocabulary `ClipRule`; the discriminant is the wire byte.
enum clip_rule : uint8_t {
    CLIP_RULE_NONZERO = 0,
    CLIP_RULE_EVENODD = 1,
};

// Wire vocabulary `ColorInterpolationFilters`; the discriminant is the wire byte.
enum color_interpolation_filters : uint8_t {
    COLOR_INTERPOLATION_FILTERS_AUTO = 0,
    COLOR_INTERPOLATION_FILTERS_SRGB = 1,
    COLOR_INTERPOLATION_FILTERS_LINEAR_RGB = 2,
};

// Wire vocabulary `ColorScheme`; the discriminant is the wire byte.
enum color_scheme : uint8_t {
    COLOR_SCHEME_NORMAL = 0,
    COLOR_SCHEME_LIGHT = 1,
    COLOR_SCHEME_DARK = 2,
};

// Wire vocabulary `ColumnFill`; the discriminant is the wire byte.
enum column_fill : uint8_t {
    COLUMN_FILL_BALANCE = 0,
    COLUMN_FILL_AUTO = 1,
};

// Wire vocabulary `ColumnRuleStyle`; the discriminant is the wire byte.
enum column_rule_style : uint8_t {
    COLUMN_RULE_STYLE_NONE = 0,
    COLUMN_RULE_STYLE_HIDDEN = 1,
    COLUMN_RULE_STYLE_SOLID = 2,
};

// Wire vocabulary `ContentTransition`; the discriminant is the wire byte.
enum content_transition : uint8_t {
    CONTENT_TRANSITION_NONE = 0,
    CONTENT_TRANSITION_NUMERIC = 1,
    CONTENT_TRANSITION_NUMERIC_COUNTDOWN = 2,
};

// Wire vocabulary `ContentVisibility`; the discriminant is the wire byte.
enum content_visibility : uint8_t {
    CONTENT_VISIBILITY_VISIBLE = 0,
    CONTENT_VISIBILITY_AUTO = 1,
    CONTENT_VISIBILITY_HIDDEN = 2,
};

// Wire vocabulary `ControlCornerStyle`; the discriminant is the wire byte.
enum control_corner_style : uint8_t {
    CONTROL_CORNER_STYLE_DYNAMIC = 0,
    CONTROL_CORNER_STYLE_SMALL = 1,
    CONTROL_CORNER_STYLE_MEDIUM = 2,
    CONTROL_CORNER_STYLE_LARGE = 3,
    CONTROL_CORNER_STYLE_CAPSULE = 4,
};

// Wire vocabulary `ControlSize`; the discriminant is the wire byte.
enum control_size : uint8_t {
    CONTROL_SIZE_MINI = 0,
    CONTROL_SIZE_SMALL = 1,
    CONTROL_SIZE_MEDIUM = 2,
    CONTROL_SIZE_LARGE = 3,
};

// Wire vocabulary `Cursor`; the discriminant is the wire byte.
enum cursor : uint8_t {
    CURSOR_AUTO = 0,
    CURSOR_DEFAULT = 1,
    CURSOR_NONE = 2,
    CURSOR_CONTEXT_MENU = 3,
    CURSOR_HELP = 4,
    CURSOR_POINTER = 5,
    CURSOR_PROGRESS = 6,
    CURSOR_WAIT = 7,
    CURSOR_CELL = 8,
    CURSOR_CROSSHAIR = 9,
    CURSOR_TEXT = 10,
    CURSOR_VERTICAL_TEXT = 11,
    CURSOR_ALIAS = 12,
    CURSOR_COPY = 13,
    CURSOR_MOVE = 14,
    CURSOR_NO_DROP = 15,
    CURSOR_NOT_ALLOWED = 16,
    CURSOR_GRAB = 17,
    CURSOR_GRABBING = 18,
    CURSOR_E_RESIZE = 19,
    CURSOR_N_RESIZE = 20,
    CURSOR_NE_RESIZE = 21,
    CURSOR_NW_RESIZE = 22,
    CURSOR_S_RESIZE = 23,
    CURSOR_SE_RESIZE = 24,
    CURSOR_SW_RESIZE = 25,
    CURSOR_W_RESIZE = 26,
    CURSOR_EW_RESIZE = 27,
    CURSOR_NS_RESIZE = 28,
    CURSOR_NESW_RESIZE = 29,
    CURSOR_NWSE_RESIZE = 30,
    CURSOR_COL_RESIZE = 31,
    CURSOR_ROW_RESIZE = 32,
    CURSOR_ALL_SCROLL = 33,
    CURSOR_ZOOM_IN = 34,
    CURSOR_ZOOM_OUT = 35,
};

// Wire vocabulary `Direction`; the discriminant is the wire byte.
enum generated_direction : uint8_t {
    GENERATED_DIRECTION_LTR = 0,
    GENERATED_DIRECTION_RTL = 1,
};

// Wire vocabulary `Display`; the discriminant is the wire byte.
enum display : uint8_t {
    DISPLAY_BLOCK = 0,
    DISPLAY_FLEX = 1,
    DISPLAY_GRID = 2,
    DISPLAY_NONE = 3,
};

// Wire vocabulary `DominantBaseline`; the discriminant is the wire byte.
enum dominant_baseline : uint8_t {
    DOMINANT_BASELINE_AUTO = 0,
    DOMINANT_BASELINE_ALPHABETIC = 1,
    DOMINANT_BASELINE_MIDDLE = 2,
    DOMINANT_BASELINE_CENTRAL = 3,
    DOMINANT_BASELINE_HANGING = 4,
    DOMINANT_BASELINE_TEXT_TOP = 5,
    DOMINANT_BASELINE_TEXT_BOTTOM = 6,
    DOMINANT_BASELINE_IDEOGRAPHIC = 7,
    DOMINANT_BASELINE_MATHEMATICAL = 8,
};

// Wire vocabulary `DynamicRangeLimit`; the discriminant is the wire byte.
enum dynamic_range_limit : uint8_t {
    DYNAMIC_RANGE_LIMIT_STANDARD = 0,
    DYNAMIC_RANGE_LIMIT_CONSTRAINED = 1,
    DYNAMIC_RANGE_LIMIT_NO_LIMIT = 2,
};

// Wire vocabulary `FieldSizing`; the discriminant is the wire byte.
enum field_sizing : uint8_t {
    FIELD_SIZING_FIXED = 0,
    FIELD_SIZING_CONTENT = 1,
};

// Wire vocabulary `FillRule`; the discriminant is the wire byte.
enum fill_rule : uint8_t {
    FILL_RULE_NONZERO = 0,
    FILL_RULE_EVENODD = 1,
};

// Wire vocabulary `FlexDirection`; the discriminant is the wire byte.
enum flex_direction : uint8_t {
    FLEX_DIRECTION_ROW = 0,
    FLEX_DIRECTION_COLUMN = 1,
    FLEX_DIRECTION_ROW_REVERSE = 2,
    FLEX_DIRECTION_COLUMN_REVERSE = 3,
};

// Wire vocabulary `FlexWrap`; the discriminant is the wire byte.
enum flex_wrap : uint8_t {
    FLEX_WRAP_NOWRAP = 0,
    FLEX_WRAP_WRAP = 1,
    FLEX_WRAP_WRAP_REVERSE = 2,
};

// Wire vocabulary `FontOpticalSizing`; the discriminant is the wire byte.
enum font_optical_sizing : uint8_t {
    FONT_OPTICAL_SIZING_AUTO = 0,
    FONT_OPTICAL_SIZING_NONE = 1,
};

// Wire vocabulary `FontSmoothing`; the discriminant is the wire byte.
enum font_smoothing : uint8_t {
    FONT_SMOOTHING_AUTO = 0,
    FONT_SMOOTHING_ANTIALIASED = 1,
};

// Wire vocabulary `FontStyle`; the discriminant is the wire byte.
enum font_style : uint8_t {
    FONT_STYLE_NORMAL = 0,
    FONT_STYLE_ITALIC = 1,
};

// Wire vocabulary `FontVariantLigatures`; the discriminant is the wire byte.
enum font_variant_ligatures : uint8_t {
    FONT_VARIANT_LIGATURES_NORMAL = 0,
    FONT_VARIANT_LIGATURES_NONE = 1,
    FONT_VARIANT_LIGATURES_COMMON_LIGATURES = 2,
    FONT_VARIANT_LIGATURES_NO_COMMON_LIGATURES = 3,
    FONT_VARIANT_LIGATURES_DISCRETIONARY_LIGATURES = 4,
    FONT_VARIANT_LIGATURES_NO_DISCRETIONARY_LIGATURES = 5,
    FONT_VARIANT_LIGATURES_HISTORICAL_LIGATURES = 6,
    FONT_VARIANT_LIGATURES_NO_HISTORICAL_LIGATURES = 7,
    FONT_VARIANT_LIGATURES_CONTEXTUAL = 8,
    FONT_VARIANT_LIGATURES_NO_CONTEXTUAL = 9,
};

// Wire vocabulary `FontVariantNumeric`; the discriminant is the wire byte.
enum font_variant_numeric : uint8_t {
    FONT_VARIANT_NUMERIC_NORMAL = 0,
    FONT_VARIANT_NUMERIC_TABULAR_NUMS = 1,
};

// Wire vocabulary `GridAutoFlow`; the discriminant is the wire byte.
enum grid_auto_flow : uint8_t {
    GRID_AUTO_FLOW_ROW = 0,
    GRID_AUTO_FLOW_COLUMN = 1,
    GRID_AUTO_FLOW_DENSE = 2,
    GRID_AUTO_FLOW_ROW_DENSE = 3,
    GRID_AUTO_FLOW_COLUMN_DENSE = 4,
};

// Wire vocabulary `HoverEffect`; the discriminant is the wire byte.
enum hover_effect : uint8_t {
    HOVER_EFFECT_AUTO = 0,
    HOVER_EFFECT_HIGHLIGHT = 1,
    HOVER_EFFECT_LIFT = 2,
    HOVER_EFFECT_HOVER = 3,
    HOVER_EFFECT_NONE = 4,
};

// Wire vocabulary `Hyphens`; the discriminant is the wire byte.
enum hyphens : uint8_t {
    HYPHENS_NONE = 0,
    HYPHENS_MANUAL = 1,
    HYPHENS_AUTO = 2,
};

// Wire vocabulary `ImageRendering`; the discriminant is the wire byte.
enum image_rendering : uint8_t {
    IMAGE_RENDERING_AUTO = 0,
    IMAGE_RENDERING_CRISP_EDGES = 1,
    IMAGE_RENDERING_PIXELATED = 2,
};

// Wire vocabulary `InterpolateSize`; the discriminant is the wire byte.
enum interpolate_size : uint8_t {
    INTERPOLATE_SIZE_NUMERIC_ONLY = 0,
    INTERPOLATE_SIZE_ALLOW_KEYWORDS = 1,
};

// Wire vocabulary `Isolation`; the discriminant is the wire byte.
enum isolation : uint8_t {
    ISOLATION_AUTO = 0,
    ISOLATION_ISOLATE = 1,
};

// Wire vocabulary `JustifyContent`; the discriminant is the wire byte.
enum justify_content : uint8_t {
    JUSTIFY_CONTENT_FLEX_START = 0,
    JUSTIFY_CONTENT_FLEX_END = 1,
    JUSTIFY_CONTENT_CENTER = 2,
    JUSTIFY_CONTENT_SPACE_BETWEEN = 3,
    JUSTIFY_CONTENT_SPACE_AROUND = 4,
    JUSTIFY_CONTENT_SPACE_EVENLY = 5,
    JUSTIFY_CONTENT_NORMAL = 6,
    JUSTIFY_CONTENT_START = 7,
    JUSTIFY_CONTENT_END = 8,
};

// Wire vocabulary `JustifyItems`; the discriminant is the wire byte.
enum justify_items : uint8_t {
    JUSTIFY_ITEMS_NORMAL = 0,
    JUSTIFY_ITEMS_STRETCH = 1,
    JUSTIFY_ITEMS_CENTER = 2,
    JUSTIFY_ITEMS_START = 3,
    JUSTIFY_ITEMS_END = 4,
    JUSTIFY_ITEMS_SELF_START = 5,
    JUSTIFY_ITEMS_SELF_END = 6,
    JUSTIFY_ITEMS_FLEX_START = 7,
    JUSTIFY_ITEMS_FLEX_END = 8,
    JUSTIFY_ITEMS_LEFT = 9,
    JUSTIFY_ITEMS_RIGHT = 10,
    JUSTIFY_ITEMS_BASELINE = 11,
    JUSTIFY_ITEMS_SAFE_START = 12,
    JUSTIFY_ITEMS_SAFE_END = 13,
    JUSTIFY_ITEMS_SAFE_SELF_START = 14,
    JUSTIFY_ITEMS_SAFE_SELF_END = 15,
    JUSTIFY_ITEMS_SAFE_FLEX_START = 16,
    JUSTIFY_ITEMS_SAFE_FLEX_END = 17,
    JUSTIFY_ITEMS_SAFE_CENTER = 18,
    JUSTIFY_ITEMS_SAFE_LEFT = 19,
    JUSTIFY_ITEMS_SAFE_RIGHT = 20,
    JUSTIFY_ITEMS_UNSAFE_START = 21,
    JUSTIFY_ITEMS_UNSAFE_END = 22,
    JUSTIFY_ITEMS_UNSAFE_SELF_START = 23,
    JUSTIFY_ITEMS_UNSAFE_SELF_END = 24,
    JUSTIFY_ITEMS_UNSAFE_FLEX_START = 25,
    JUSTIFY_ITEMS_UNSAFE_FLEX_END = 26,
    JUSTIFY_ITEMS_UNSAFE_CENTER = 27,
    JUSTIFY_ITEMS_UNSAFE_LEFT = 28,
    JUSTIFY_ITEMS_UNSAFE_RIGHT = 29,
};

// Wire vocabulary `MaskType`; the discriminant is the wire byte.
enum mask_type : uint8_t {
    MASK_TYPE_LUMINANCE = 0,
    MASK_TYPE_ALPHA = 1,
};

// Wire vocabulary `MixBlendMode`; the discriminant is the wire byte.
enum mix_blend_mode : uint8_t {
    MIX_BLEND_MODE_NORMAL = 0,
    MIX_BLEND_MODE_MULTIPLY = 1,
    MIX_BLEND_MODE_SCREEN = 2,
    MIX_BLEND_MODE_OVERLAY = 3,
    MIX_BLEND_MODE_DARKEN = 4,
    MIX_BLEND_MODE_LIGHTEN = 5,
    MIX_BLEND_MODE_COLOR_DODGE = 6,
    MIX_BLEND_MODE_COLOR_BURN = 7,
    MIX_BLEND_MODE_HARD_LIGHT = 8,
    MIX_BLEND_MODE_SOFT_LIGHT = 9,
    MIX_BLEND_MODE_DIFFERENCE = 10,
    MIX_BLEND_MODE_EXCLUSION = 11,
    MIX_BLEND_MODE_HUE = 12,
    MIX_BLEND_MODE_SATURATION = 13,
    MIX_BLEND_MODE_COLOR = 14,
    MIX_BLEND_MODE_LUMINOSITY = 15,
};

// Wire vocabulary `ObjectFit`; the discriminant is the wire byte.
enum object_fit : uint8_t {
    OBJECT_FIT_FILL = 0,
    OBJECT_FIT_CONTAIN = 1,
    OBJECT_FIT_COVER = 2,
    OBJECT_FIT_NONE = 3,
    OBJECT_FIT_SCALE_DOWN = 4,
};

// Wire vocabulary `OutlineStyle`; the discriminant is the wire byte.
enum outline_style : uint8_t {
    OUTLINE_STYLE_NONE = 0,
    OUTLINE_STYLE_SOLID = 1,
};

// Wire vocabulary `Overflow`; the discriminant is the wire byte.
enum generated_overflow : uint8_t {
    GENERATED_OVERFLOW_VISIBLE = 0,
    GENERATED_OVERFLOW_HIDDEN = 1,
    GENERATED_OVERFLOW_SCROLL = 2,
    GENERATED_OVERFLOW_AUTO = 3,
    GENERATED_OVERFLOW_CLIP = 4,
};

// Wire vocabulary `OverflowWrap`; the discriminant is the wire byte.
enum overflow_wrap : uint8_t {
    OVERFLOW_WRAP_NORMAL = 0,
    OVERFLOW_WRAP_BREAK_WORD = 1,
    OVERFLOW_WRAP_ANYWHERE = 2,
};

// Wire vocabulary `OverscrollBehavior`; the discriminant is the wire byte.
enum overscroll_behavior : uint8_t {
    OVERSCROLL_BEHAVIOR_AUTO = 0,
    OVERSCROLL_BEHAVIOR_CONTAIN = 1,
    OVERSCROLL_BEHAVIOR_NONE = 2,
};

// Wire vocabulary `PointerEvents`; the discriminant is the wire byte.
enum pointer_events : uint8_t {
    POINTER_EVENTS_AUTO = 0,
    POINTER_EVENTS_NONE = 1,
    POINTER_EVENTS_VISIBLE_PAINTED = 2,
    POINTER_EVENTS_VISIBLE_FILL = 3,
    POINTER_EVENTS_VISIBLE_STROKE = 4,
    POINTER_EVENTS_VISIBLE = 5,
    POINTER_EVENTS_PAINTED = 6,
    POINTER_EVENTS_FILL = 7,
    POINTER_EVENTS_STROKE = 8,
    POINTER_EVENTS_ALL = 9,
    POINTER_EVENTS_BOUNDING_BOX = 10,
};

// Wire vocabulary `PositionArea`; the discriminant is the wire byte.
enum position_area : uint8_t {
    POSITION_AREA_NONE = 0,
    POSITION_AREA_BOTTOM_SPAN_RIGHT = 1,
    POSITION_AREA_BOTTOM = 2,
    POSITION_AREA_BOTTOM_SPAN_ALL = 3,
    POSITION_AREA_TOP_SPAN_RIGHT = 4,
    POSITION_AREA_TOP = 5,
    POSITION_AREA_TOP_SPAN_ALL = 6,
    POSITION_AREA_CENTER = 7,
    POSITION_AREA_RIGHT_SPAN_BOTTOM = 8,
    POSITION_AREA_BOTTOM_SPAN_LEFT = 9,
    POSITION_AREA_TOP_SPAN_LEFT = 10,
    POSITION_AREA_LEFT = 11,
    POSITION_AREA_RIGHT = 12,
    POSITION_AREA_LEFT_SPAN_TOP = 13,
    POSITION_AREA_LEFT_SPAN_BOTTOM = 14,
    POSITION_AREA_LEFT_SPAN_ALL = 15,
    POSITION_AREA_RIGHT_SPAN_TOP = 16,
    POSITION_AREA_RIGHT_SPAN_ALL = 17,
    POSITION_AREA_TOP_LEFT = 18,
    POSITION_AREA_TOP_RIGHT = 19,
    POSITION_AREA_BOTTOM_LEFT = 20,
    POSITION_AREA_BOTTOM_RIGHT = 21,
    POSITION_AREA_BLOCK_END_SPAN_INLINE_END = 22,
    POSITION_AREA_BLOCK_END = 23,
    POSITION_AREA_BLOCK_END_SPAN_ALL = 24,
    POSITION_AREA_BLOCK_START_SPAN_INLINE_END = 25,
    POSITION_AREA_BLOCK_START = 26,
    POSITION_AREA_BLOCK_START_SPAN_ALL = 27,
    POSITION_AREA_INLINE_END_SPAN_BLOCK_END = 28,
    POSITION_AREA_BLOCK_END_SPAN_INLINE_START = 29,
    POSITION_AREA_BLOCK_START_SPAN_INLINE_START = 30,
    POSITION_AREA_INLINE_START = 31,
    POSITION_AREA_INLINE_END = 32,
    POSITION_AREA_INLINE_START_SPAN_BLOCK_START = 33,
    POSITION_AREA_INLINE_START_SPAN_BLOCK_END = 34,
    POSITION_AREA_INLINE_START_SPAN_ALL = 35,
    POSITION_AREA_INLINE_END_SPAN_BLOCK_START = 36,
    POSITION_AREA_INLINE_END_SPAN_ALL = 37,
    POSITION_AREA_BLOCK_START_INLINE_START = 38,
    POSITION_AREA_BLOCK_START_INLINE_END = 39,
    POSITION_AREA_BLOCK_END_INLINE_START = 40,
    POSITION_AREA_BLOCK_END_INLINE_END = 41,
};

// Wire vocabulary `PositionType`; the discriminant is the wire byte.
enum position_type : uint8_t {
    POSITION_TYPE_RELATIVE = 0,
    POSITION_TYPE_ABSOLUTE = 1,
    POSITION_TYPE_STATIC = 2,
    POSITION_TYPE_STICKY = 3,
    POSITION_TYPE_FIXED = 4,
};

// Wire vocabulary `PressHaptic`; the discriminant is the wire byte.
enum press_haptic : uint8_t {
    PRESS_HAPTIC_NONE = 0,
    PRESS_HAPTIC_SELECTION = 1,
    PRESS_HAPTIC_IMPACT_LIGHT = 2,
    PRESS_HAPTIC_IMPACT_MEDIUM = 3,
    PRESS_HAPTIC_IMPACT_HEAVY = 4,
    PRESS_HAPTIC_IMPACT_SOFT = 5,
    PRESS_HAPTIC_IMPACT_RIGID = 6,
};

// Wire vocabulary `Resize`; the discriminant is the wire byte.
enum resize : uint8_t {
    RESIZE_NONE = 0,
    RESIZE_BOTH = 1,
    RESIZE_HORIZONTAL = 2,
    RESIZE_VERTICAL = 3,
    RESIZE_BLOCK = 4,
    RESIZE_INLINE = 5,
};

// Wire vocabulary `SafeArea`; the discriminant is the wire byte.
enum generated_safe_area : uint8_t {
    GENERATED_SAFE_AREA_AUTO = 0,
    GENERATED_SAFE_AREA_NONE = 1,
    GENERATED_SAFE_AREA_TOP = 2,
    GENERATED_SAFE_AREA_RIGHT = 3,
    GENERATED_SAFE_AREA_BOTTOM = 4,
    GENERATED_SAFE_AREA_LEFT = 5,
};

// Wire vocabulary `SafeAreaEdges`; the discriminant is the wire byte.
enum safe_area_edges : uint8_t {
    SAFE_AREA_EDGES_NONE = 0,
    SAFE_AREA_EDGES_TOP = 1,
    SAFE_AREA_EDGES_RIGHT = 2,
    SAFE_AREA_EDGES_BOTTOM = 3,
    SAFE_AREA_EDGES_LEFT = 4,
    SAFE_AREA_EDGES_START = 5,
    SAFE_AREA_EDGES_END = 6,
};

// Wire vocabulary `ScrollBehavior`; the discriminant is the wire byte.
enum scroll_behavior : uint8_t {
    SCROLL_BEHAVIOR_AUTO = 0,
    SCROLL_BEHAVIOR_SMOOTH = 1,
};

// Wire vocabulary `ScrollEdgeEffect`; the discriminant is the wire byte.
enum scroll_edge_effect : uint8_t {
    SCROLL_EDGE_EFFECT_AUTOMATIC = 0,
    SCROLL_EDGE_EFFECT_SOFT = 1,
    SCROLL_EDGE_EFFECT_HARD = 2,
    SCROLL_EDGE_EFFECT_NONE = 3,
};

// Wire vocabulary `ScrollSnapAlign`; the discriminant is the wire byte.
enum scroll_snap_align : uint8_t {
    SCROLL_SNAP_ALIGN_NONE = 0,
    SCROLL_SNAP_ALIGN_START = 1,
    SCROLL_SNAP_ALIGN_END = 2,
    SCROLL_SNAP_ALIGN_CENTER = 3,
    SCROLL_SNAP_ALIGN_NONE_START = 4,
    SCROLL_SNAP_ALIGN_NONE_END = 5,
    SCROLL_SNAP_ALIGN_NONE_CENTER = 6,
    SCROLL_SNAP_ALIGN_START_NONE = 7,
    SCROLL_SNAP_ALIGN_START_END = 8,
    SCROLL_SNAP_ALIGN_START_CENTER = 9,
    SCROLL_SNAP_ALIGN_END_NONE = 10,
    SCROLL_SNAP_ALIGN_END_START = 11,
    SCROLL_SNAP_ALIGN_END_CENTER = 12,
    SCROLL_SNAP_ALIGN_CENTER_NONE = 13,
    SCROLL_SNAP_ALIGN_CENTER_START = 14,
    SCROLL_SNAP_ALIGN_CENTER_END = 15,
};

// Wire vocabulary `ScrollSnapStop`; the discriminant is the wire byte.
enum scroll_snap_stop : uint8_t {
    SCROLL_SNAP_STOP_NORMAL = 0,
    SCROLL_SNAP_STOP_ALWAYS = 1,
};

// Wire vocabulary `ScrollSnapType`; the discriminant is the wire byte.
enum scroll_snap_type : uint8_t {
    SCROLL_SNAP_TYPE_NONE = 0,
    SCROLL_SNAP_TYPE_X_MANDATORY = 1,
    SCROLL_SNAP_TYPE_Y_MANDATORY = 2,
    SCROLL_SNAP_TYPE_BOTH_MANDATORY = 3,
    SCROLL_SNAP_TYPE_X = 4,
    SCROLL_SNAP_TYPE_Y = 5,
    SCROLL_SNAP_TYPE_BOTH = 6,
};

// Wire vocabulary `ScrollbarWidth`; the discriminant is the wire byte.
enum scrollbar_width : uint8_t {
    SCROLLBAR_WIDTH_AUTO = 0,
    SCROLLBAR_WIDTH_THIN = 1,
    SCROLLBAR_WIDTH_NONE = 2,
};

// Wire vocabulary `SmartInvert`; the discriminant is the wire byte.
enum smart_invert : uint8_t {
    SMART_INVERT_AUTO = 0,
    SMART_INVERT_IGNORE = 1,
};

// Wire vocabulary `StrokeLinecap`; the discriminant is the wire byte.
enum stroke_linecap : uint8_t {
    STROKE_LINECAP_BUTT = 0,
    STROKE_LINECAP_ROUND = 1,
    STROKE_LINECAP_SQUARE = 2,
};

// Wire vocabulary `StrokeLinejoin`; the discriminant is the wire byte.
enum stroke_linejoin : uint8_t {
    STROKE_LINEJOIN_MITER = 0,
    STROKE_LINEJOIN_ROUND = 1,
    STROKE_LINEJOIN_BEVEL = 2,
};

// Wire vocabulary `SymbolEffect`; the discriminant is the wire byte.
enum symbol_effect : uint8_t {
    SYMBOL_EFFECT_NONE = 0,
    SYMBOL_EFFECT_BOUNCE = 1,
    SYMBOL_EFFECT_PULSE = 2,
    SYMBOL_EFFECT_WIGGLE = 3,
    SYMBOL_EFFECT_BREATHE = 4,
    SYMBOL_EFFECT_ROTATE = 5,
    SYMBOL_EFFECT_VARIABLE_COLOR = 6,
    SYMBOL_EFFECT_SCALE = 7,
    SYMBOL_EFFECT_REPLACE = 8,
};

// Wire vocabulary `SymbolRendering`; the discriminant is the wire byte.
enum symbol_rendering : uint8_t {
    SYMBOL_RENDERING_MONOCHROME = 0,
    SYMBOL_RENDERING_HIERARCHICAL = 1,
    SYMBOL_RENDERING_PALETTE = 2,
    SYMBOL_RENDERING_MULTICOLOR = 3,
};

// Wire vocabulary `TextAlign`; the discriminant is the wire byte.
enum text_align : uint8_t {
    TEXT_ALIGN_LEFT = 0,
    TEXT_ALIGN_CENTER = 1,
    TEXT_ALIGN_RIGHT = 2,
    TEXT_ALIGN_JUSTIFY = 3,
    TEXT_ALIGN_START = 4,
    TEXT_ALIGN_END = 5,
};

// Wire vocabulary `TextAnchor`; the discriminant is the wire byte.
enum text_anchor : uint8_t {
    TEXT_ANCHOR_START = 0,
    TEXT_ANCHOR_MIDDLE = 1,
    TEXT_ANCHOR_END = 2,
};

// Wire vocabulary `TextBoxEdge`; the discriminant is the wire byte.
enum text_box_edge : uint8_t {
    TEXT_BOX_EDGE_AUTO = 0,
    TEXT_BOX_EDGE_TEXT = 1,
    TEXT_BOX_EDGE_CAP = 2,
    TEXT_BOX_EDGE_EX = 3,
    TEXT_BOX_EDGE_TEXT_ALPHABETIC = 4,
    TEXT_BOX_EDGE_CAP_ALPHABETIC = 5,
    TEXT_BOX_EDGE_EX_ALPHABETIC = 6,
};

// Wire vocabulary `TextBoxTrim`; the discriminant is the wire byte.
enum text_box_trim : uint8_t {
    TEXT_BOX_TRIM_NONE = 0,
    TEXT_BOX_TRIM_TRIM_START = 1,
    TEXT_BOX_TRIM_TRIM_END = 2,
    TEXT_BOX_TRIM_TRIM_BOTH = 3,
};

// Wire vocabulary `TextDecorationLine`; the discriminant is the wire byte.
enum text_decoration_line : uint8_t {
    TEXT_DECORATION_LINE_NONE = 0,
    TEXT_DECORATION_LINE_UNDERLINE = 1,
    TEXT_DECORATION_LINE_LINE_THROUGH = 2,
    TEXT_DECORATION_LINE_UNDERLINE_LINE_THROUGH = 3,
};

// Wire vocabulary `TextOverflow`; the discriminant is the wire byte.
enum text_overflow : uint8_t {
    TEXT_OVERFLOW_CLIP = 0,
    TEXT_OVERFLOW_ELLIPSIS = 1,
    TEXT_OVERFLOW_EXACT_MIDDLE = 2,
};

// Wire vocabulary `TextTransform`; the discriminant is the wire byte.
enum text_transform : uint8_t {
    TEXT_TRANSFORM_NONE = 0,
    TEXT_TRANSFORM_UPPERCASE = 1,
    TEXT_TRANSFORM_LOWERCASE = 2,
    TEXT_TRANSFORM_CAPITALIZE = 3,
};

// Wire vocabulary `TextWrapStyle`; the discriminant is the wire byte.
enum text_wrap_style : uint8_t {
    TEXT_WRAP_STYLE_AUTO = 0,
    TEXT_WRAP_STYLE_BALANCE = 1,
};

// Wire vocabulary `TimelineAxis`; the discriminant is the wire byte.
enum timeline_axis : uint8_t {
    TIMELINE_AXIS_BLOCK = 0,
    TIMELINE_AXIS_INLINE = 1,
    TIMELINE_AXIS_X = 2,
    TIMELINE_AXIS_Y = 3,
};

// Wire vocabulary `TintAdjustment`; the discriminant is the wire byte.
enum tint_adjustment : uint8_t {
    TINT_ADJUSTMENT_AUTO = 0,
    TINT_ADJUSTMENT_NORMAL = 1,
    TINT_ADJUSTMENT_DIMMED = 2,
};

// Wire vocabulary `TouchAction`; the discriminant is the wire byte.
enum generated_touch_action : uint8_t {
    GENERATED_TOUCH_ACTION_AUTO = 0,
    GENERATED_TOUCH_ACTION_NONE = 1,
    GENERATED_TOUCH_ACTION_PAN_X = 2,
    GENERATED_TOUCH_ACTION_PAN_Y = 3,
    GENERATED_TOUCH_ACTION_PAN_LEFT = 4,
    GENERATED_TOUCH_ACTION_PAN_RIGHT = 5,
    GENERATED_TOUCH_ACTION_PAN_UP = 6,
    GENERATED_TOUCH_ACTION_PAN_DOWN = 7,
    GENERATED_TOUCH_ACTION_PAN_LEFT_PAN_Y = 8,
    GENERATED_TOUCH_ACTION_PAN_RIGHT_PAN_Y = 9,
    GENERATED_TOUCH_ACTION_PAN_X_PAN_UP = 10,
    GENERATED_TOUCH_ACTION_PAN_X_PAN_DOWN = 11,
    GENERATED_TOUCH_ACTION_MANIPULATION = 12,
    GENERATED_TOUCH_ACTION_PAN_X_PAN_Y = 13,
    GENERATED_TOUCH_ACTION_PAN_LEFT_PAN_UP = 14,
    GENERATED_TOUCH_ACTION_PAN_LEFT_PAN_DOWN = 15,
    GENERATED_TOUCH_ACTION_PAN_RIGHT_PAN_UP = 16,
    GENERATED_TOUCH_ACTION_PAN_RIGHT_PAN_DOWN = 17,
    GENERATED_TOUCH_ACTION_PINCH_ZOOM = 18,
    GENERATED_TOUCH_ACTION_PAN_Y_PINCH_ZOOM = 19,
    GENERATED_TOUCH_ACTION_PAN_UP_PINCH_ZOOM = 20,
    GENERATED_TOUCH_ACTION_PAN_DOWN_PINCH_ZOOM = 21,
    GENERATED_TOUCH_ACTION_PAN_X_PINCH_ZOOM = 22,
    GENERATED_TOUCH_ACTION_PAN_X_PAN_Y_PINCH_ZOOM = 23,
    GENERATED_TOUCH_ACTION_PAN_X_PAN_UP_PINCH_ZOOM = 24,
    GENERATED_TOUCH_ACTION_PAN_X_PAN_DOWN_PINCH_ZOOM = 25,
    GENERATED_TOUCH_ACTION_PAN_LEFT_PINCH_ZOOM = 26,
    GENERATED_TOUCH_ACTION_PAN_LEFT_PAN_Y_PINCH_ZOOM = 27,
    GENERATED_TOUCH_ACTION_PAN_LEFT_PAN_UP_PINCH_ZOOM = 28,
    GENERATED_TOUCH_ACTION_PAN_LEFT_PAN_DOWN_PINCH_ZOOM = 29,
    GENERATED_TOUCH_ACTION_PAN_RIGHT_PINCH_ZOOM = 30,
    GENERATED_TOUCH_ACTION_PAN_RIGHT_PAN_Y_PINCH_ZOOM = 31,
    GENERATED_TOUCH_ACTION_PAN_RIGHT_PAN_UP_PINCH_ZOOM = 32,
    GENERATED_TOUCH_ACTION_PAN_RIGHT_PAN_DOWN_PINCH_ZOOM = 33,
};

// Wire vocabulary `TransformBox`; the discriminant is the wire byte.
enum transform_box : uint8_t {
    TRANSFORM_BOX_VIEW_BOX = 0,
    TRANSFORM_BOX_FILL_BOX = 1,
    TRANSFORM_BOX_STROKE_BOX = 2,
    TRANSFORM_BOX_CONTENT_BOX = 3,
    TRANSFORM_BOX_BORDER_BOX = 4,
};

// Wire vocabulary `UserSelect`; the discriminant is the wire byte.
enum user_select : uint8_t {
    USER_SELECT_AUTO = 0,
    USER_SELECT_NONE = 1,
    USER_SELECT_TEXT = 2,
    USER_SELECT_ALL = 3,
    USER_SELECT_CONTAIN = 4,
};

// Wire vocabulary `VectorEffect`; the discriminant is the wire byte.
enum vector_effect : uint8_t {
    VECTOR_EFFECT_NONE = 0,
    VECTOR_EFFECT_NON_SCALING_STROKE = 1,
};

// Wire vocabulary `VerticalAlign`; the discriminant is the wire byte.
enum vertical_align : uint8_t {
    VERTICAL_ALIGN_BASELINE = 0,
    VERTICAL_ALIGN_MIDDLE = 1,
    VERTICAL_ALIGN_TEXT_TOP = 2,
    VERTICAL_ALIGN_TEXT_BOTTOM = 3,
};

// Wire vocabulary `Visibility`; the discriminant is the wire byte.
enum visibility : uint8_t {
    VISIBILITY_VISIBLE = 0,
    VISIBILITY_HIDDEN = 1,
    VISIBILITY_COLLAPSE = 2,
};

// Wire vocabulary `WhiteSpace`; the discriminant is the wire byte.
enum white_space : uint8_t {
    WHITE_SPACE_NORMAL = 0,
    WHITE_SPACE_PRE_WRAP = 1,
    WHITE_SPACE_NOWRAP = 2,
    WHITE_SPACE_PRE_LINE = 3,
    WHITE_SPACE_PRE = 4,
};

// Wire vocabulary `WrapFlow`; the discriminant is the wire byte.
enum wrap_flow : uint8_t {
    WRAP_FLOW_AUTO = 0,
    WRAP_FLOW_BOTH = 1,
    WRAP_FLOW_START = 2,
    WRAP_FLOW_END = 3,
    WRAP_FLOW_MINIMUM = 4,
    WRAP_FLOW_MAXIMUM = 5,
    WRAP_FLOW_CLEAR = 6,
};

// Wire vocabulary `WritingMode`; the discriminant is the wire byte.
enum writing_mode : uint8_t {
    WRITING_MODE_HORIZONTAL_TB = 0,
    WRITING_MODE_VERTICAL_RL = 1,
};

// Wire codec of a style row.
enum style_codec : uint8_t {
    STYLE_CODEC_DIMENSION,
    STYLE_CODEC_LINE_HEIGHT,
    STYLE_CODEC_F32,
    STYLE_CODEC_U8,
    STYLE_CODEC_U16,
    STYLE_CODEC_U32,
    STYLE_CODEC_I32,
    STYLE_CODEC_AUTO_I32,
    STYLE_CODEC_COLOR_VALUE,
    STYLE_CODEC_KEYWORD_COLOR,
    STYLE_CODEC_VEC2,
    STYLE_CODEC_TRACKS,
    STYLE_CODEC_PLACEMENT,
    STYLE_CODEC_TRANSITIONS,
    STYLE_CODEC_ANIMATIONS,
    STYLE_CODEC_CLIP_PATH,
    STYLE_CODEC_SHAPE_OUTSIDE,
    STYLE_CODEC_ASPECT_RATIO,
    STYLE_CODEC_PAINT,
    STYLE_CODEC_DASH_ARRAY,
    STYLE_CODEC_TRANSFORM,
    STYLE_CODEC_TRANSFORM_ORIGIN,
    STYLE_CODEC_PAINT_ORDER,
    STYLE_CODEC_MARKER,
    STYLE_CODEC_FILTER,
    STYLE_CODEC_BACKGROUND_IMAGE,
    STYLE_CODEC_BACKDROP_FILTER,
    STYLE_CODEC_BOX_SHADOW,
    STYLE_CODEC_TEXT_SHADOW,
    STYLE_CODEC_FONT_VARIATIONS,
    STYLE_CODEC_FONT_FEATURES,
    STYLE_CODEC_MASK_IMAGE,
    STYLE_CODEC_CORNER_SHAPE,
    STYLE_CODEC_ROTATE_AXIS,
    STYLE_CODEC_SYMBOL_PALETTE,
    STYLE_CODEC_DRAG_TIMELINE,
    STYLE_CODEC_ANIMATION_TIMELINE,
    STYLE_CODEC_ANIMATION_RANGE,
    STYLE_CODEC_TIMELINE_SCOPE,
    STYLE_CODEC_TIMELINE_NAME,
    STYLE_CODEC_VIEW_TIMELINE_INSET,
    STYLE_CODEC_POSITION_TRY_FALLBACKS,
    STYLE_CODEC_ENUM,
};

// One style row; the discriminant is the mask bit.
enum generated_style_id : uint16_t {
    GENERATED_STYLE_ID_WIDTH = 0,
    GENERATED_STYLE_ID_HEIGHT = 1,
    GENERATED_STYLE_ID_MIN_WIDTH = 2,
    GENERATED_STYLE_ID_MIN_HEIGHT = 3,
    GENERATED_STYLE_ID_MAX_WIDTH = 4,
    GENERATED_STYLE_ID_MAX_HEIGHT = 5,
    GENERATED_STYLE_ID_PADDING_TOP = 6,
    GENERATED_STYLE_ID_PADDING_RIGHT = 7,
    GENERATED_STYLE_ID_PADDING_BOTTOM = 8,
    GENERATED_STYLE_ID_PADDING_LEFT = 9,
    GENERATED_STYLE_ID_MARGIN_TOP = 10,
    GENERATED_STYLE_ID_MARGIN_RIGHT = 11,
    GENERATED_STYLE_ID_MARGIN_BOTTOM = 12,
    GENERATED_STYLE_ID_MARGIN_LEFT = 13,
    GENERATED_STYLE_ID_FLEX_DIRECTION = 14,
    GENERATED_STYLE_ID_FLEX_WRAP = 15,
    GENERATED_STYLE_ID_JUSTIFY_CONTENT = 16,
    GENERATED_STYLE_ID_ALIGN_ITEMS = 17,
    GENERATED_STYLE_ID_ALIGN_SELF = 18,
    GENERATED_STYLE_ID_ALIGN_CONTENT = 19,
    GENERATED_STYLE_ID_FLEX_GROW = 20,
    GENERATED_STYLE_ID_FLEX_SHRINK = 21,
    GENERATED_STYLE_ID_FLEX_BASIS = 22,
    GENERATED_STYLE_ID_POSITION_TYPE = 23,
    GENERATED_STYLE_ID_TOP = 24,
    GENERATED_STYLE_ID_RIGHT = 25,
    GENERATED_STYLE_ID_BOTTOM = 26,
    GENERATED_STYLE_ID_LEFT = 27,
    GENERATED_STYLE_ID_ROW_GAP = 28,
    GENERATED_STYLE_ID_COLUMN_GAP = 29,
    GENERATED_STYLE_ID_ASPECT_RATIO = 30,
    GENERATED_STYLE_ID_DISPLAY = 31,
    GENERATED_STYLE_ID_BOX_SIZING = 32,
    GENERATED_STYLE_ID_OVERFLOW_X = 33,
    GENERATED_STYLE_ID_OVERFLOW_Y = 34,
    GENERATED_STYLE_ID_Z_INDEX = 35,
    GENERATED_STYLE_ID_GRID_AUTO_FLOW = 36,
    GENERATED_STYLE_ID_GRID_TEMPLATE_COLUMNS = 37,
    GENERATED_STYLE_ID_GRID_TEMPLATE_ROWS = 38,
    GENERATED_STYLE_ID_GRID_COLUMN = 39,
    GENERATED_STYLE_ID_GRID_ROW = 40,
    GENERATED_STYLE_ID_JUSTIFY_ITEMS = 41,
    GENERATED_STYLE_ID_DIRECTION = 42,
    GENERATED_STYLE_ID_BORDER_WIDTH_TOP = 43,
    GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT = 44,
    GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM = 45,
    GENERATED_STYLE_ID_BORDER_WIDTH_LEFT = 46,
    GENERATED_STYLE_ID_BACKGROUND_COLOR = 47,
    GENERATED_STYLE_ID_OPACITY = 48,
    GENERATED_STYLE_ID_BORDER_RADIUS_TOP_LEFT = 49,
    GENERATED_STYLE_ID_BORDER_RADIUS_TOP_RIGHT = 50,
    GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT = 51,
    GENERATED_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT = 52,
    GENERATED_STYLE_ID_BORDER_COLOR_TOP = 53,
    GENERATED_STYLE_ID_BORDER_COLOR_RIGHT = 54,
    GENERATED_STYLE_ID_BORDER_COLOR_BOTTOM = 55,
    GENERATED_STYLE_ID_BORDER_COLOR_LEFT = 56,
    GENERATED_STYLE_ID_BOX_SHADOW = 57,
    GENERATED_STYLE_ID_CARET_COLOR = 58,
    GENERATED_STYLE_ID_BACKDROP_FILTER = 59,
    GENERATED_STYLE_ID_TRANSLATE = 60,
    GENERATED_STYLE_ID_SCALE = 61,
    GENERATED_STYLE_ID_ROTATE = 62,
    GENERATED_STYLE_ID_OBJECT_FIT = 63,
    GENERATED_STYLE_ID_FONT_SIZE = 64,
    GENERATED_STYLE_ID_FONT_WEIGHT = 65,
    GENERATED_STYLE_ID_FONT_STYLE = 66,
    GENERATED_STYLE_ID_FONT_FAMILY = 67,
    GENERATED_STYLE_ID_TEXT_ALIGN = 68,
    GENERATED_STYLE_ID_LINE_HEIGHT = 69,
    GENERATED_STYLE_ID_LETTER_SPACING = 70,
    GENERATED_STYLE_ID_TEXT_DECORATION_LINE = 71,
    GENERATED_STYLE_ID_FONT_VARIANT_NUMERIC = 72,
    GENERATED_STYLE_ID_LINE_CLAMP = 73,
    GENERATED_STYLE_ID_TEXT_OVERFLOW = 74,
    GENERATED_STYLE_ID_TEXT_COLOR = 75,
    GENERATED_STYLE_ID_TRANSITION = 76,
    GENERATED_STYLE_ID_WHITE_SPACE = 77,
    GENERATED_STYLE_ID_OVERSCROLL_BEHAVIOR_X = 78,
    GENERATED_STYLE_ID_OVERSCROLL_BEHAVIOR_Y = 79,
    GENERATED_STYLE_ID_FIELD_SIZING = 80,
    GENERATED_STYLE_ID_SCROLL_SNAP_TYPE = 81,
    GENERATED_STYLE_ID_SCROLL_SNAP_ALIGN = 82,
    GENERATED_STYLE_ID_TOUCH_ACTION = 83,
    GENERATED_STYLE_ID_CLIP_PATH = 84,
    GENERATED_STYLE_ID_SCROLLBAR_WIDTH = 85,
    GENERATED_STYLE_ID_TINT_COLOR = 86,
    GENERATED_STYLE_ID_OVERFLOW_WRAP = 87,
    GENERATED_STYLE_ID_BORDER_STYLE_TOP = 88,
    GENERATED_STYLE_ID_BORDER_STYLE_RIGHT = 89,
    GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM = 90,
    GENERATED_STYLE_ID_BORDER_STYLE_LEFT = 91,
    GENERATED_STYLE_ID_WRAP_FLOW = 92,
    GENERATED_STYLE_ID_SHAPE_OUTSIDE = 93,
    GENERATED_STYLE_ID_SHAPE_MARGIN = 94,
    GENERATED_STYLE_ID_INTERPOLATE_SIZE = 95,
    GENERATED_STYLE_ID_SCROLL_BEHAVIOR = 96,
    GENERATED_STYLE_ID_FILL = 97,
    GENERATED_STYLE_ID_STROKE = 98,
    GENERATED_STYLE_ID_STROKE_WIDTH = 99,
    GENERATED_STYLE_ID_STROKE_LINECAP = 100,
    GENERATED_STYLE_ID_STROKE_LINEJOIN = 101,
    GENERATED_STYLE_ID_STROKE_MITERLIMIT = 102,
    GENERATED_STYLE_ID_STROKE_DASHARRAY = 103,
    GENERATED_STYLE_ID_STROKE_DASHOFFSET = 104,
    GENERATED_STYLE_ID_FILL_OPACITY = 105,
    GENERATED_STYLE_ID_STROKE_OPACITY = 106,
    GENERATED_STYLE_ID_FILL_RULE = 107,
    GENERATED_STYLE_ID_CX = 108,
    GENERATED_STYLE_ID_CY = 109,
    GENERATED_STYLE_ID_R = 110,
    GENERATED_STYLE_ID_ANIMATION = 111,
    GENERATED_STYLE_ID_X = 112,
    GENERATED_STYLE_ID_Y = 113,
    GENERATED_STYLE_ID_RX = 114,
    GENERATED_STYLE_ID_RY = 115,
    GENERATED_STYLE_ID_TRANSFORM = 116,
    GENERATED_STYLE_ID_TRANSFORM_ORIGIN = 117,
    GENERATED_STYLE_ID_TRANSFORM_BOX = 118,
    GENERATED_STYLE_ID_VECTOR_EFFECT = 119,
    GENERATED_STYLE_ID_VISIBILITY = 120,
    GENERATED_STYLE_ID_STOP_COLOR = 121,
    GENERATED_STYLE_ID_STOP_OPACITY = 122,
    GENERATED_STYLE_ID_PAINT_ORDER = 123,
    GENERATED_STYLE_ID_CLIP_RULE = 124,
    GENERATED_STYLE_ID_TEXT_ANCHOR = 125,
    GENERATED_STYLE_ID_DOMINANT_BASELINE = 126,
    GENERATED_STYLE_ID_POINTER_EVENTS = 127,
    GENERATED_STYLE_ID_MARKER_START = 128,
    GENERATED_STYLE_ID_MARKER_MID = 129,
    GENERATED_STYLE_ID_MARKER_END = 130,
    GENERATED_STYLE_ID_SVG_MASK = 131,
    GENERATED_STYLE_ID_MASK_TYPE = 132,
    GENERATED_STYLE_ID_FILTER = 133,
    GENERATED_STYLE_ID_FLOOD_COLOR = 134,
    GENERATED_STYLE_ID_FLOOD_OPACITY = 135,
    GENERATED_STYLE_ID_LIGHTING_COLOR = 136,
    GENERATED_STYLE_ID_COLOR_INTERPOLATION_FILTERS = 137,
    GENERATED_STYLE_ID_MIX_BLEND_MODE = 138,
    GENERATED_STYLE_ID_ISOLATION = 139,
    GENERATED_STYLE_ID_TEXT_TRANSFORM = 140,
    GENERATED_STYLE_ID_BACKGROUND_IMAGE = 141,
    GENERATED_STYLE_ID_EXIT_ANIMATION = 142,
    GENERATED_STYLE_ID_LAYOUT_TRANSITION = 143,
    GENERATED_STYLE_ID_PRESS_SCALE = 144,
    GENERATED_STYLE_ID_ACCENT_COLOR = 145,
    GENERATED_STYLE_ID_APPEARANCE = 146,
    GENERATED_STYLE_ID_DRAG_TIMELINE = 147,
    GENERATED_STYLE_ID_ANIMATION_TIMELINE = 148,
    GENERATED_STYLE_ID_ANIMATION_RANGE = 149,
    GENERATED_STYLE_ID_TIMELINE_SCOPE = 150,
    GENERATED_STYLE_ID_TEXT_SHADOW = 151,
    GENERATED_STYLE_ID_MASK_IMAGE = 152,
    GENERATED_STYLE_ID_CORNER_SHAPE = 153,
    GENERATED_STYLE_ID_TEXT_STROKE_WIDTH = 154,
    GENERATED_STYLE_ID_TEXT_STROKE_COLOR = 155,
    GENERATED_STYLE_ID_BACKGROUND_CLIP = 156,
    GENERATED_STYLE_ID_ROTATE_AXIS = 157,
    GENERATED_STYLE_ID_TRANSLATE_Z = 158,
    GENERATED_STYLE_ID_PERSPECTIVE = 159,
    GENERATED_STYLE_ID_PERSPECTIVE_ORIGIN = 160,
    GENERATED_STYLE_ID_BACKFACE_VISIBILITY = 161,
    GENERATED_STYLE_ID_SYMBOL_RENDERING = 162,
    GENERATED_STYLE_ID_SYMBOL_PALETTE = 163,
    GENERATED_STYLE_ID_SYMBOL_VALUE = 164,
    GENERATED_STYLE_ID_SYMBOL_EFFECT = 165,
    GENERATED_STYLE_ID_PRESS_HAPTIC = 166,
    GENERATED_STYLE_ID_CONTENT_TRANSITION = 167,
    GENERATED_STYLE_ID_SCROLL_EDGE_EFFECT = 168,
    GENERATED_STYLE_ID_HOVER_EFFECT = 169,
    GENERATED_STYLE_ID_SMART_INVERT = 170,
    GENERATED_STYLE_ID_BACKGROUND_ATTACHMENT = 171,
    GENERATED_STYLE_ID_CURSOR = 172,
    GENERATED_STYLE_ID_RESIZE = 173,
    GENERATED_STYLE_ID_USER_SELECT = 174,
    GENERATED_STYLE_ID_ORDER = 175,
    GENERATED_STYLE_ID_POSITION_AREA = 176,
    GENERATED_STYLE_ID_TEXT_INDENT = 177,
    GENERATED_STYLE_ID_HYPHENS = 178,
    GENERATED_STYLE_ID_TRANSLATE_PERCENT = 179,
    GENERATED_STYLE_ID_COLUMN_COUNT = 180,
    GENERATED_STYLE_ID_COLUMN_WIDTH = 181,
    GENERATED_STYLE_ID_COLUMN_FILL = 182,
    GENERATED_STYLE_ID_COLUMN_RULE_WIDTH = 183,
    GENERATED_STYLE_ID_COLUMN_RULE_STYLE = 184,
    GENERATED_STYLE_ID_COLUMN_RULE_COLOR = 185,
    GENERATED_STYLE_ID_WIDOWS = 186,
    GENERATED_STYLE_ID_ORPHANS = 187,
    GENERATED_STYLE_ID_BREAK_BEFORE = 188,
    GENERATED_STYLE_ID_BREAK_AFTER = 189,
    GENERATED_STYLE_ID_BREAK_INSIDE = 190,
    GENERATED_STYLE_ID_DYNAMIC_RANGE_LIMIT = 191,
    GENERATED_STYLE_ID_COLOR_SCHEME = 192,
    GENERATED_STYLE_ID_ANIMATION_TRIGGER = 193,
    GENERATED_STYLE_ID_SCROLL_PADDING_TOP = 194,
    GENERATED_STYLE_ID_SCROLL_PADDING_RIGHT = 195,
    GENERATED_STYLE_ID_SCROLL_PADDING_BOTTOM = 196,
    GENERATED_STYLE_ID_SCROLL_PADDING_LEFT = 197,
    GENERATED_STYLE_ID_CONTROL_SIZE = 198,
    GENERATED_STYLE_ID_CONTROL_CORNER_STYLE = 199,
    GENERATED_STYLE_ID_FIT = 200,
    GENERATED_STYLE_ID_TEXT_BOX_TRIM = 201,
    GENERATED_STYLE_ID_TEXT_BOX_EDGE = 202,
    GENERATED_STYLE_ID_OUTLINE_STYLE = 203,
    GENERATED_STYLE_ID_TEXT_WRAP_STYLE = 204,
    GENERATED_STYLE_ID_PLACEHOLDER_COLOR = 205,
    GENERATED_STYLE_ID_POSITION_TRY_FALLBACKS = 206,
    GENERATED_STYLE_ID_SCROLL_MARGIN_TOP = 207,
    GENERATED_STYLE_ID_SCROLL_MARGIN_RIGHT = 208,
    GENERATED_STYLE_ID_SCROLL_MARGIN_BOTTOM = 209,
    GENERATED_STYLE_ID_SCROLL_MARGIN_LEFT = 210,
    GENERATED_STYLE_ID_MODE = 211,
    GENERATED_STYLE_ID_PRESS_OPACITY = 212,
    GENERATED_STYLE_ID_PRESS_BACKGROUND_COLOR = 213,
    GENERATED_STYLE_ID_PRESS_COLOR = 214,
    GENERATED_STYLE_ID_PRESS_OPACITY_TO = 215,
    GENERATED_STYLE_ID_FONT_STRETCH = 216,
    GENERATED_STYLE_ID_FONT_VARIATION_SETTINGS = 217,
    GENERATED_STYLE_ID_FONT_OPTICAL_SIZING = 218,
    GENERATED_STYLE_ID_ZOOM = 219,
    GENERATED_STYLE_ID_VERTICAL_ALIGN = 220,
    GENERATED_STYLE_ID_BASELINE_SHIFT = 221,
    GENERATED_STYLE_ID_FONT_SMOOTHING = 222,
    GENERATED_STYLE_ID_BORDER_SPACING = 223,
    GENERATED_STYLE_ID_FONT_VARIANT_LIGATURES = 224,
    GENERATED_STYLE_ID_OUTLINE_WIDTH = 225,
    GENERATED_STYLE_ID_OUTLINE_COLOR = 226,
    GENERATED_STYLE_ID_OUTLINE_OFFSET = 227,
    GENERATED_STYLE_ID_TINT_ADJUSTMENT = 228,
    GENERATED_STYLE_ID_HIT_SLOP_TOP = 229,
    GENERATED_STYLE_ID_HIT_SLOP_RIGHT = 230,
    GENERATED_STYLE_ID_HIT_SLOP_BOTTOM = 231,
    GENERATED_STYLE_ID_HIT_SLOP_LEFT = 232,
    GENERATED_STYLE_ID_FONT_FEATURE_SETTINGS = 233,
    GENERATED_STYLE_ID_GLASS_TINT = 234,
    GENERATED_STYLE_ID_TRANSLATE_VELOCITY = 235,
    GENERATED_STYLE_ID_SCROLL_TIMELINE_NAME = 236,
    GENERATED_STYLE_ID_SCROLL_TIMELINE_AXIS = 237,
    GENERATED_STYLE_ID_VIEW_TIMELINE_NAME = 238,
    GENERATED_STYLE_ID_VIEW_TIMELINE_AXIS = 239,
    GENERATED_STYLE_ID_VIEW_TIMELINE_INSET = 240,
    GENERATED_STYLE_ID_SCROLL_SNAP_STOP = 241,
    GENERATED_STYLE_ID_SAFE_AREA = 242,
    GENERATED_STYLE_ID_LOCAL_INSET_TOP = 243,
    GENERATED_STYLE_ID_LOCAL_INSET_RIGHT = 244,
    GENERATED_STYLE_ID_LOCAL_INSET_BOTTOM = 245,
    GENERATED_STYLE_ID_LOCAL_INSET_LEFT = 246,
    GENERATED_STYLE_ID_IMAGE_RENDERING = 247,
    GENERATED_STYLE_ID_INSET_BLOCK_START = 248,
    GENERATED_STYLE_ID_INSET_BLOCK_END = 249,
    GENERATED_STYLE_ID_INSET_INLINE_START = 250,
    GENERATED_STYLE_ID_INSET_INLINE_END = 251,
    GENERATED_STYLE_ID_CONTENT_VISIBILITY = 252,
    GENERATED_STYLE_ID_CONTAIN_INTRINSIC_HEIGHT = 253,
    GENERATED_STYLE_ID_PRESS_CURSOR = 254,
    GENERATED_STYLE_ID_SCROLL_EDGE_EFFECT_HIDDEN = 255,
    GENERATED_STYLE_ID_WRITING_MODE = 256,
    GENERATED_STYLE_ID_PADDING_INLINE_START = 257,
    GENERATED_STYLE_ID_PADDING_INLINE_END = 258,
    GENERATED_STYLE_ID_MARGIN_INLINE_START = 259,
    GENERATED_STYLE_ID_MARGIN_INLINE_END = 260,
};

// Which style rows are set. One bit per row, in row order.
struct style_mask {
    struct u64_x5 words;
};

// The closed wire-visible op list for EXWF frame revision 1.
enum op_code : uint8_t {
    OP_CODE_CREATE_VIEW = 1,
    OP_CODE_DESTROY_VIEW = 2,
    OP_CODE_SET_PROP = 3,
    OP_CODE_CLEAR_PROP = 4,
    OP_CODE_SET_STYLE = 5,
    OP_CODE_CLEAR_STYLE = 6,
    OP_CODE_SET_CHILDREN = 7,
    OP_CODE_ATTACH_ROOT = 8,
    OP_CODE_SET_LOOKS = 9,
};

// The axis that a keyword belongs to. A number and `center` fit both.
enum schema_activation_point_axis : uint8_t {
    SCHEMA_ACTIVATION_POINT_AXIS_ACROSS,
    SCHEMA_ACTIVATION_POINT_AXIS_DOWN,
};

struct generated_node_type_option {
    bool some;
    enum generated_node_type value;
};

// Borrowed node attributes needed to compute navigation bar facts without constructing
// `StyleProps` or `PropList`.
struct bar_attrs {
    // Node kind.
    struct generated_node_type_option node_type;
    // `accessibilityRole` string, if present.
    struct slice_option role;
    // `accessibilityHeadingLevel`, if present.
    struct i64_option heading_level;
    // `type` attribute string (e.g. `"search"`, `"button"`).
    struct slice_option control_type;
    // `semanticTag` string (e.g. `"header"`, `"nav"`, `"dialog"`).
    struct slice_option semantic_tag;
    // Whether `href` is present.
    bool has_href;
    // Whether `popover` is present.
    bool has_popover;
    // Node `id` attribute string, if present.
    struct slice_option id;
    // `navigationBar` string, if present.
    struct slice_option navigation_bar;
    // Whether `display: none`.
    bool display_none;
    // Whether `appearance: none` was explicitly authored.
    bool authored_appearance_none;
    // Whether `disabled=true`.
    bool disabled;
    // Whether the node hears `press`.
    bool press;
    // Whether the node opens a popover or modal dialog.
    bool opens;
    // Navigation root's `navigationBack` id, if any.
    struct slice_option back;
};

// A header-shaped route's header, as a bar shows it.
struct header_shape_u32 {
    // The `header`.
    uint32_t header;
    // Its one heading: the bar's title. None for a header with no heading, whose bar has no
    // title.
    struct u32_option heading;
    // The first visible text after the heading outside an item.
    struct u32_option subtitle;
    // The heading's level: 1 is the screen's own title (UIKit's large title), any other an
    // inline one; 0 with no heading.
    uint32_t level;
    // The items before the heading, in order: its buttons and readouts (`role="status"`).
    struct u32_list leading;
    // The items after it, in order.
    struct u32_list trailing;
    // Every button of the header, the stack's Back control among them (which is in neither
    // list where the platform's own Back stands for it). A readout is not one: nothing
    // presses it.
    struct u32_list items;
    // Its `input type="search"`, the first.
    struct u32_option search;
    // Its `tablist`, the first: the title's segments.
    struct u32_option segments;
    // The pressable around the heading, which a tap on the title presses.
    struct u32_option tap;
};

// What a route shows of the platform's bar.
enum bars_bar : uint8_t {
    // The route's `header`, projected: its heading the title, its buttons the items, and the
    // platform's Back when it is pushed.
    BARS_BAR_HEADER = 0,
    // The platform's Back alone, with no title: a pushed route with no bar of its own.
    BARS_BAR_BACK = 1,
    // No bar.
    BARS_BAR_HIDDEN = 2,
};

struct bars_walk_u32 {
    struct u32_list headings;
    struct u32_option subtitle;
    struct u32_option unplaced;
    struct u32_list leading;
    struct u32_list trailing;
    struct u32_list items;
    struct u32_option search;
    struct u32_option segments;
    struct u32_option tap;
};

enum bars_missing : uint8_t {
    BARS_MISSING_DISABLED,
    BARS_MISSING_PRECEDED,
    BARS_MISSING_SUPPRESSED,
    BARS_MISSING_EXTRA_HEADING,
    BARS_MISSING_UNPLACED,
};

// Which platform control a node is, by its `type` prop (and a checkbox's role).
enum control_kind : uint8_t {
    // `input type="checkbox"`.
    CONTROL_KIND_CHECKBOX,
    // `input type="checkbox" switch`.
    CONTROL_KIND_SWITCH,
    // `input type="radio"`.
    CONTROL_KIND_RADIO,
    // `input type="file"` (LLP 1069.002).
    CONTROL_KIND_FILE,
    // `select`, its options the node's children.
    CONTROL_KIND_SELECT,
    // `input type="range"`.
    CONTROL_KIND_RANGE,
    // `input type="range" appearance="-exact-stepper"`: plus and minus buttons.
    CONTROL_KIND_STEPPER,
    // `input type="date"`: `yyyy-mm-dd`.
    CONTROL_KIND_DATE,
    // `input type="time"`: `hh:mm`, or with seconds.
    CONTROL_KIND_TIME,
    // `input type="datetime-local"`: a date, `T`, a time; no zone.
    CONTROL_KIND_DATE_TIME_LOCAL,
    // `input type="color"`: `#rrggbb`. Its node is a `TextInput`.
    CONTROL_KIND_COLOR,
    // `button appearance="auto"`: the platform's button (LLP 1069.011).
    CONTROL_KIND_BUTTON,
    // `progress` with no `value`: indeterminate activity indicator.
    CONTROL_KIND_PROGRESS,
    // `progress` with a `value`: determinate progress bar (LLP 1116 D8).
    CONTROL_KIND_PROGRESS_BAR,
};

// A half-open source range in UTF-16 code units.
struct decorations_range {
    // The first code unit.
    uint32_t start;
    // The code unit after the range.
    uint32_t end;
};

// A named range painted over source text.
struct decorations_span {
    // A declaration visible to this field.
    struct slice name;
    // The source characters it styles.
    struct decorations_range range;
};

struct decorations_span_list {
    struct decorations_span *at;
    uint32_t count, room;
};

// One app record. Its complete source is part of its identity: an equal span list computed for
// new text is still a new record.
struct decorations {
    // The exact string for which the app produced these ranges.
    struct slice value;
    // Named ranges, in precedence order; later ranges win overlaps.
    struct decorations_span_list spans;
};

// Ranges reconciled against the host's current text. This does not replace the app record: retain
// that record to reconcile again after another keystroke.
struct decorations_resolved {
    // Whether the record names an older or different source string.
    bool provisional;
    // Reconciled ranges, with original precedence preserved.
    struct decorations_span_list spans;
};

// The single replacement between two strings' common prefix and suffix.
struct decorations_edit {
    // The unchanged prefix's UTF-16 length.
    uint32_t start;
    // The end of the replaced source in the old string.
    uint32_t old_end;
    // The end of its replacement in the current string.
    uint32_t new_end;
};

enum detent_kind : uint8_t {
    DETENT_POINTS,
    DETENT_PERCENT,
    DETENT_MEDIUM,
    DETENT_LARGE,
    DETENT_FIT,
};
// One authored stop. Keep system identifiers distinct from equal fractions.
struct detent {
    enum detent_kind kind;
    union {
        // A point height above the bottom safe area.
        double points;
        // A percentage of the maximum height.
        double percent;
    };
};

enum detents_unit : uint8_t {
    DETENTS_UNIT_POINTS,
    DETENTS_UNIT_PERCENT,
    DETENTS_UNIT_CONTENT,
};

enum height_kind : uint8_t {
    HEIGHT_MAXIMUM,
    HEIGHT_CONTENT,
    HEIGHT_SCALED,
};
struct height {
    enum height_kind kind;
    union {
        struct {
            enum detents_unit unit;
            double factor;
        } scaled;
    };
};

enum detents_error_kind : uint8_t {
    DETENTS_ERROR_WORD,
    DETENTS_ERROR_FIT,
    DETENTS_ERROR_ORDER,
};
// Why a sheet height list cannot be presented.
struct detents_error {
    enum detents_error_kind kind;
    union {
        // An unknown height.
        struct slice word;
        // This height need not exceed the previous one.
        struct slice order;
    };
};

// Small integer-key hasher shared by `exact-kernel` and `exact-scene`. Not a cryptographic hash;
// only for internal integer node/layout identities.
struct id_hasher {
    uint64_t value;
};

// What a button does to a dialog or popover target (`LLP 1172.023.000` §9).
enum dialog_action : uint8_t {
    // `show-popover`, or `popovertargetaction="show"`.
    DIALOG_ACTION_SHOW,
    // `hide-popover`, or `popovertargetaction="hide"`.
    DIALOG_ACTION_HIDE,
    // `toggle-popover`, or a `popovertarget` with any other action.
    DIALOG_ACTION_TOGGLE,
    // `show-modal` on a `dialog`.
    DIALOG_ACTION_SHOW_MODAL,
    // `close` on a `dialog`.
    DIALOG_ACTION_CLOSE,
};

// `text-box-edge`'s under edge.
enum under_edge : uint8_t {
    // The font's descent.
    UNDER_EDGE_TEXT = 0,
    // The alphabetic baseline.
    UNDER_EDGE_ALPHABETIC = 1,
};

// `normal`, or up to `Self::MAX` OpenType features by four-letter tag, each set to a value: 1
// turns a feature on, 0 off, and a larger one picks an alternate. A tag named twice keeps its
// last value, in the place of its first. It applies after `font-variant-numeric` and
// `font-variant-ligatures`, and wins for the same feature (CSS Fonts 4 §7.2).
struct font_features {
    uint8_t len;
    struct u32_u32_pair_x16 features;
};

struct word_buf {
    struct u8_x8 buf;
    size_t len;
    size_t total_chars;
    bool escaped;
    bool all_ascii_digits;
    bool has_digits;
    uint32_t sat_num;
};

// The value's characters, read as CSS Syntax 3 §4 tokenizes them without allocating.
struct font_features_tokens {
    struct slice s;
    size_t i;
};

// `normal`, or up to `Self::MAX` axes by four-letter tag, each set to a number in the axis's own
// units. A tag named twice keeps its last value, in the place of its first. It applies after
// `font-weight`, `font-stretch` and optical sizing, and wins for the same axis.
struct font_variations {
    uint8_t len;
    struct u32_f32_pair_x8 axes;
};

enum gradient_length_kind : uint8_t {
    GRADIENT_LENGTH_PX,
    GRADIENT_LENGTH_PERCENT,
};
// A `<length-percentage>` of a position or a radius.
struct gradient_length {
    enum gradient_length_kind kind;
    union {
        // CSS pixels.
        float px;
        // Percent of the box's side, 0–100 (keywords are 0, 50, 100).
        float percent;
    };
};

// CSS `<radial-extent>`.
enum extent : uint8_t {
    // `closest-side`.
    EXTENT_CLOSEST_SIDE,
    // `closest-corner`.
    EXTENT_CLOSEST_CORNER,
    // `farthest-side`.
    EXTENT_FARTHEST_SIDE,
    // `farthest-corner`, the initial value.
    EXTENT_FARTHEST_CORNER,
};

struct gradient_length_x2 {
    struct gradient_length at[2];
};

enum radial_size_kind : uint8_t {
    RADIAL_SIZE_EXTENT,
    RADIAL_SIZE_RADII,
};
// CSS `<radial-size>` (CSS Images 3 §3.2.1).
struct radial_size {
    enum radial_size_kind kind;
    union {
        // An extent keyword, measured from the centre to the box.
        enum extent extent;
        // Horizontal and vertical radii; a circle's are one px length twice.
        struct gradient_length_x2 radii;
    };
};

// The ending shape of a `radial-gradient()`, before the box is known.
struct radial {
    // `circle`, else `ellipse`.
    bool circle;
    // How far the shape reaches.
    struct radial_size size;
    // Its centre: horizontal, vertical.
    struct gradient_length_x2 at;
};

// An ARIA state or property of a composite widget.
struct widget_aria {
    // Attribute as written in Contract and HTML.
    struct slice name;
    // Kernel property carrying this attribute.
    enum generated_prop_id prop;
    // Lower bound for counts and indices. Other attributes have no numeric range.
    struct i32_option min;
};

// The metric table's columns: a platform or a look whose shapes Exact draws.
enum metrics_column : uint8_t {
    // The `web` column (LLP 1116 D1's first look): read only by a process that says no column
    // (headless and test runs), and as Material's fallback for a row it lacks.
    METRICS_COLUMN_WEB,
    // iOS's (and tvOS's, visionOS's and watchOS's, which draw as it does).
    METRICS_COLUMN_IOS,
    // The Mac's.
    METRICS_COLUMN_MAC,
    // The neutral look's (LLP 1115.000 D4 part B, D17): the browser's (every web build), and
    // a host's that paints its own controls.
    METRICS_COLUMN_NEUTRAL,
    // Android's Material look (LLP 1115.001.001 D2.4), which Android's reader reads: Compose
    // Material 3's values at the pinned version, and the `web` column's where a row has none
    // of its own.
    METRICS_COLUMN_MATERIAL,
    // The terminal's (LLP 1121 stage 11 B), which its host says: the `web` column's in every
    // metric, and its own in the base scale.
    METRICS_COLUMN_TERMINAL,
};

struct metrics_style_index {
    struct u16_x64 first;
    struct u16_x248 next;
};

// A node's paint facts of its own (§2.1).
struct paint_order_own {
    // Its used `position` is not `static`; a root counts.
    bool positioned;
    // A stacking context by its own values or by host policy (D2, D3).
    bool stacks;
    // Its applicable `z-index`: authored, on a positioned box or a flex or grid item, clamped
    // to ±`Z_MAX`.
    struct i32_option z;
    // It stacks only by host policy, motion or structure (D2, D3), not by CSS it carries: the
    // web writes `isolation: isolate` for it.
    bool policy;
    // Outside the box tree's painting (an element inside an `svg`, a head, a top-layer dialog
    // or popover): no rank, no isolation, nothing escapes it into its parent.
    bool outside;
    // Its `order` among its flex or grid siblings. An absolutely positioned box, like a child
    // of a block, has 0.
    int32_t order;
};

// What a node lets escape into its parent's painting (§2.2).
struct potentials {
    // A non-zero `z-index` that nothing between traps.
    bool z;
    // Something at level 0 that nothing between traps, not under a positioned box within the
    // node.
    bool level0;
    // Its children's ranks come from `order` (`place_by_order`). They mean nothing outside
    // it, so a host that flattens boxes keeps this one.
    bool ordered;
};

// One child's record, once its parent's list is decided.
struct child {
    // Its own facts.
    struct paint_order_own own;
    // Whether its parent's list isolates it.
    bool isolated;
    // What its own children let escape into it.
    struct potentials potentials;
};

// One node's answer.
struct paint_order_placed {
    // The web isolates it.
    bool isolated;
    // Twice its rank among its siblings (`rank`).
    int64_t rank;
    // It stacks only by policy (`Own::policy`): the web writes `isolation: isolate` for it
    // whether or not it is isolated.
    bool policy;
};

// The physical edges whose controller or docked keyboard clearance is waived.
struct ignore {
    // Top, right, bottom and left in bit order.
    uint8_t container;
    // Only a docked keyboard intersects the bottom edge.
    bool keyboard;
    // Move the original box to the lower edge instead of growing it.
    bool align_bottom;
};

enum safe_area_policy_kind : uint8_t {
    SAFE_AREA_POLICY_IGNORE,
    SAFE_AREA_POLICY_PADDING,
    SAFE_AREA_POLICY_ADDITIONAL,
    SAFE_AREA_POLICY_CONTROLLER,
};
// Local reservations share the safe-area policy row. Keep them distinct from the controller's
// waiver bits, including in admission.
struct safe_area_policy {
    enum safe_area_policy_kind kind;
    union {
        // Waive the selected incoming edges.
        struct ignore ignore;
        // Add a band inside the box, in 1/64 point units.
        struct u16_x4 padding;
        // Signed change passed to descendants, independent of the box's own waiver.
        struct {
            struct ignore ignore;
            struct i16_x4 values;
        } additional;
        // Native contribution. Only the host's resulting measurement reaches layout.
        struct {
            struct ignore ignore;
            struct i16_x4 values;
        } controller;
    };
};

enum inset_value_kind : uint8_t {
    INSET_VALUE_UNSET,
    INSET_VALUE_POLICY,
    INSET_VALUE_EDGES,
};
// A native choice or signed insets in declaration order.
struct inset_value {
    enum inset_value_kind kind;
    union {
        // Host policy ordinal, starting at one.
        uint32_t policy;
        // Four physical or directional edge lengths.
        struct f32_x4 edges;
    };
};

enum spacing_edge_kind : uint8_t {
    SPACING_EDGE_BOX,
    SPACING_EDGE_TEXT,
    SPACING_EDGE_MIXED,
};
// What a box in a column shows the box above or below it.
struct spacing_edge {
    enum spacing_edge_kind kind;
    union {
        // Text.
        struct {
            // Its font size in points.
            float size;
            // The line height in points that the system gives its text style, if it
            // has one.
            struct f32_option line;
            // The line height that a text style gives its line box, and not its font.
            struct f32_option laid;
        } text;
        // A row with text of this size in points beside something else. It stands from a
        // box as its text does, and from text as a box does.
        float mixed;
    };
};

// The system font's extents at a size of one point.
struct spacing_face {
    float ascent;
    float descent;
    float capital;
    bool whole_points;
};

// An icon token's source form, as the build writes it after `symbol:` (LLP 1121 D10):
// `icon|<sf>|<view_box>|<path>|<svg>`, each empty for none.
//
// The `<path>` of an icon whose SVG fills even-odd starts `evenodd:` (stage 14 C2):
// `evenodd:M…;M…`, every `;` path by that one rule; a nonzero icon's is its `d`s alone. This type
// is the ONE reader of either: `Icon::parse` for a source, `Icon::of_row` for a row's fields;
// nothing else slices them (a guard test scans the hosts and tools for it).
struct symbols_icon {
    // The SF Symbol Apple draws.
    struct slice sf;
    // The SVG's viewBox, `min-x min-y width height`.
    struct slice view_box;
    // Its paths' `d`, drawn as a template (filled), its rule's marker stripped; empty for an
    // SVG drawn from a file or an Apple raster asset.
    struct slice path;
    // The SVG's path under `assets/`.
    struct slice svg;
    // Its paths are filled even-odd (the `evenodd:` marker), else nonzero.
    bool even_odd;
};

// A symbol's path for a host that draws paths (LLP 1035.004 D1, LLP 1121 D10).
struct symbol_path {
    // Its paths' `d`, joined by `;` (an icon's SVG may hold several, each filled on its own).
    struct slice d;
    // Filled, else stroked (a role's outline).
    bool filled;
    // Filled even-odd (a `-fill` role's silhouette, or an icon whose SVG says so, stage 14
    // C2), else nonzero.
    bool even_odd;
    // Its viewBox, `min-x min-y width height`: a role's is `0 0 24 24`.
    struct slice view_box;
};

// Whose shapes a host that draws paths gives the roles (LLP 1115.001 D14): the schema's
// `symbolGlyphs`, where a platform's own symbols draw a role differently from the table's path.
enum symbol_set : uint8_t {
    // The table's own paths: the web's, and the Linux desktop's neutral look (LLP 1115.000
    // D17).
    SYMBOL_SET_WEB,
    // Windows: Segoe Fluent Icons' shapes.
    SYMBOL_SET_FLUENT,
    // Android: Material Symbols' shapes.
    SYMBOL_SET_MATERIAL,
};

enum axis_offer_kind : uint8_t {
    AXIS_OFFER_DEFINITE,
    AXIS_OFFER_MAX_CONTENT,
    AXIS_OFFER_MIN_CONTENT,
};
// Typed available-space offer for one layout axis.
struct axis_offer {
    enum axis_offer_kind kind;
    union {
        // A definite number of layout points.
        float definite;
    };
};

// The available space offered to a root.
struct text_offer {
    // Horizontal offer.
    struct axis_offer width;
    // Vertical offer.
    struct axis_offer height;
};

// A platform font, with the id under which the host registered its family. The existing computed
// `font-family` row and text runs carry that id; the host resolves it to `family`, including a
// platform-only font name.
struct control_font {
    // Family name resolved by the host (possibly a platform font name).
    struct slice family;
    // Host font registry/plan stack id, as in `TextStyle::font_family`.
    uint16_t family_id;
    // Logical pixels, finite and positive.
    float size;
    // CSS font weight.
    uint16_t weight;
    // Normal or italic.
    enum font_style style;
};

// The platform's starting font for each kind. Secure/search use `field`. Apple supplies these
// before the first layout; the web inherits the page.
struct control_text_styles {
    // Single-line field, including secure and search fields.
    struct control_font field;
    // Multi-line field.
    struct control_font textarea;
    // Native button.
    struct control_font button;
};

struct control_font_option {
    bool some;
    struct control_font value;
};

// Optional platform fonts for each native button size. Missing entries use
// `ControlTextStyles::button`; hosts obtain these from their platform.
struct button_fonts {
    // Mini control font.
    struct control_font_option mini;
    // Small control font.
    struct control_font_option small;
    // Medium (default) control font.
    struct control_font_option medium;
    // Large control font.
    struct control_font_option large;
};

// What a measurer reserves for an image in its paragraph: the image's margin box, and where it
// sits against the line's baseline.
struct inline_box {
    // The margin box's width.
    float width;
    // The margin box's height.
    float height;
    // `vertical-align`'s keyword.
    enum vertical_align align;
    // `vertical-align`'s length: how far the box is raised from where `align` puts it.
    float shift;
};

// The language that a text declares with `lang`: a BCP 47 tag, or nothing where the text leaves
// its language unspecified.
//
// The tag is held in place so that a style stays `Copy` and every cache keyed on a style is keyed
// on its language. A longer tag loses its last subtags, as a lookup drops them (RFC 4647 §3.4).
struct text_language {
    struct u8_x11 value;
};

// Run-level style: everything that changes glyph metrics.
struct schema_text_text_style {
    // Font size in points.
    float font_size;
    // CSS weight 100–900.
    uint16_t font_weight;
    // Normal or italic.
    enum font_style font_style;
    // CSS `font-stretch`, percent of normal width (100).
    float font_stretch;
    // CSS `font-variation-settings`, set after weight, width and size.
    struct font_variations font_variations;
    // CSS `font-optical-sizing`: `auto` sets a face's `opsz` to the size.
    enum font_optical_sizing font_optical_sizing;
    // Index into the host's font registry (0 = system default).
    uint16_t font_family;
    // Resolved logical length, or natural metrics. Zero remains explicit.
    struct f32_option line_height;
    // Additional advance per glyph, in points.
    float letter_spacing;
    // OpenType numeric-feature bitmask.
    uint8_t font_variant_numeric;
    // CSS `font-variant-ligatures` as `crate::FontVariantLigatures`' bits: which OpenType
    // ligature features are turned on or off.
    uint8_t font_variant_ligatures;
    // CSS `font-feature-settings`, applied after `font-variant-numeric` and
    // `font-variant-ligatures` and winning for the same feature.
    struct font_features font_features;
    // Bold Text weights this run's font (LLP 1115.000 D12.3): its weight is stepped already,
    // and a weight a host gives a piece of it itself (a Markdown piece's bold) takes the same
    // step.
    bool bold_text;
    // The language that chooses among a character's regional glyphs and among line breaks.
    struct text_language language;
};

// What the node's string is: plain text, or a markup the host styles. @ref LLP 1045 D3 — the
// kernel carries the prop and the source as one run; a host that links `exact-markdown` expands
// it for measure and paint.
enum markup : uint8_t {
    // The text as written.
    MARKUP_NONE,
    // Markdown source.
    MARKUP_MARKDOWN,
};

// Paragraph-level style: what applies to the whole measured block.
struct paragraph {
    // What the runs' text is; `Markdown` means one run of source.
    enum markup markup;
    // The paragraph strut: minimum line box even when all inline runs are smaller.
    struct schema_text_text_style strut;
    // Base direction.
    enum generated_direction direction;
    // Horizontal alignment, physical: `start` and `end` are resolved against `direction`
    // (`TextAlign::physical`), so a host never sees them.
    enum text_align text_align;
    // Maximum lines; 0 means unlimited.
    uint32_t line_clamp;
    // How an over-long last line is truncated.
    enum text_overflow text_overflow;
    // Whether otherwise unbreakable text may wrap.
    enum overflow_wrap overflow_wrap;
    // CSS whitespace preservation/collapsing.
    enum white_space white_space;
    // The measurement width is the line length, vertical in `vertical-rl`.
    enum writing_mode writing_mode;
    // CSS `text-wrap-style`: `balance` breaks the lines before the first forced break at the
    // narrowest width that keeps their count, up to six lines.
    enum text_wrap_style text_wrap_style;
    // CSS `text-indent` in points: the first line starts this far in from the start edge
    // (right under `rtl`) and has that much less room.
    float text_indent;
    // CSS `hyphens`. `none` already reached the runs' text (`Hyphens::shown`); a host
    // hyphenates `auto` where it can.
    enum hyphens hyphens;
    // CSS `text-box-trim` and `text-box-edge` (Inline Layout 3 §4): the measurer cuts the
    // first line's over edge and the last line's under edge to these font metrics, so its
    // height and first baseline are the trimmed box's, and the host paints the lines where it
    // measured them.
    enum text_box_trim text_box_trim;
    // The edges `text_box_trim` cuts to.
    enum text_box_edge text_box_edge;
};

// What a run's inline boxes (the `text` nodes it is in, within its paragraph) take along the line
// beside its text, in points: their inline-axis padding, border and margin (CSS 2 §8.3, §10.3.1),
// a box's start side before its first run and its end side after its last, as a box broken across
// lines takes them (`box-decoration-break: slice`). `start` and `end` follow the paragraph's
// direction. A measurer adds `start` before the run's first glyph and `end` after its last.
struct inline_edges {
    // Before the run's first glyph.
    float start;
    // After its last.
    float end;
};

struct inline_box_option {
    bool some;
    struct inline_box value;
};

// One styled run of text.
struct text_run {
    // The text as measured and painted: `text-transform` already applied (LLP 1064 D5),
    // borrowed from the node when it changes nothing.
    struct slice text;
    // Its style.
    struct schema_text_text_style style;
    // An image in the paragraph (LLP 1011.002): the box a measurer reserves in place of this
    // run's text, which is `INLINE_BOX_TEXT`.
    struct inline_box_option inline_;
    // The room its inline boxes' padding, border and margin take along the line before and
    // after its text (`InlineEdges`).
    struct inline_edges edges;
};

// A Markdown node's `atoms` and `atomFaces` JSON, as the kernel holds them (LLP 1045.000 D3): a
// host that draws atoms expands the source with them, for measure and paint alike. Empty strings
// are none.
struct markup_atoms {
    // The compiled kinds (`atoms`).
    struct slice kinds;
    // The app's faces (`atomFaces`).
    struct slice faces;
};

struct text_run_list {
    struct text_run *at;
    uint32_t count, room;
};

// A measurement request carrying optional exclusions of type `E` (typically
// `exact_textflow::FlowShape`, or `()` when exclusions are not linked).
struct text_measure_request {
    // The runs, in order. Never empty.
    struct text_run_list runs;
    // Paragraph style.
    struct paragraph paragraph;
    // Horizontal offer.
    struct axis_offer width;
    // Vertical offer.
    struct axis_offer height;
    // A Markdown paragraph's inline atoms (LLP 1045.000 D2): its `atoms` and `atomFaces`,
    // which a label's width depends on; empty otherwise.
    struct markup_atoms atoms;
};

struct metrics_column_option {
    bool some;
    enum metrics_column value;
};

struct radial_option {
    bool some;
    struct radial value;
};

struct generated_style_id_syntax_span_slice_triple_list {
    struct generated_style_id_syntax_span_slice_triple *at;
    uint32_t count, room;
};

struct generated_style_id_syntax_span_slice_triple {
    enum generated_style_id first;
    struct syntax_span second;
    struct slice third;
};

struct material_option {
    bool some;
    struct material value;
};

struct button_style_option {
    bool some;
    struct button_style value;
};

struct color_role_list {
    struct color_role *at;
    uint32_t count, room;
};

struct schema_generated_text_style_list {
    struct schema_generated_text_style *at;
    uint32_t count, room;
};

struct metric_list {
    struct metric *at;
    uint32_t count, room;
};

struct scale_row_list {
    struct scale_row *at;
    uint32_t count, room;
};

struct control_row_list {
    struct control_row *at;
    uint32_t count, room;
};

struct role_keys_list {
    struct role_keys *at;
    uint32_t count, room;
};

struct schema_activation_point_axis_option {
    bool some;
    enum schema_activation_point_axis value;
};

struct f32_f32_pair_schema_activation_point_axis_option_pair {
    struct f32_f32_pair first;
    struct schema_activation_point_axis_option second;
};

struct f32_f32_pair_schema_activation_point_axis_option_pair_option {
    bool some;
    struct f32_f32_pair_schema_activation_point_axis_option_pair value;
};

struct u32_bars_missing_pair {
    uint32_t first;
    enum bars_missing second;
};

struct header_shape_u32_option {
    bool some;
    struct header_shape_u32 value;
};

struct size_detent_pair_list {
    struct size_detent_pair *at;
    uint32_t count, room;
};

struct size_detent_pair {
    size_t first;
    struct detent second;
};

struct paint_order_own_potentials_pair_list {
    struct paint_order_own_potentials_pair *at;
    uint32_t count, room;
};

struct paint_order_own_potentials_pair {
    struct paint_order_own first;
    struct potentials second;
};

struct paint_order_placed_list {
    struct paint_order_placed *at;
    uint32_t count, room;
};

struct generated_prop_id_x5 {
    enum generated_prop_id at[5];
};

struct generated_prop_id_x4 {
    enum generated_prop_id at[4];
};

struct inset_value_option {
    bool some;
    struct inset_value value;
};

struct symbol_path_option {
    bool some;
    struct symbol_path value;
};

struct color_scheme_x3 {
    enum color_scheme at[3];
};

struct color_scheme_option {
    bool some;
    enum color_scheme value;
};

struct symbols_icon_option {
    bool some;
    struct symbols_icon value;
};

struct transform_box_x5 {
    enum transform_box at[5];
};

struct transform_box_option {
    bool some;
    enum transform_box value;
};

struct scroll_snap_stop_x2 {
    enum scroll_snap_stop at[2];
};

struct scroll_snap_stop_option {
    bool some;
    enum scroll_snap_stop value;
};

struct generated_prop_id_x376 {
    enum generated_prop_id at[376];
};

struct widget_aria_list {
    struct widget_aria *at;
    uint32_t count, room;
};

struct overflow_wrap_x3 {
    enum overflow_wrap at[3];
};

struct overflow_wrap_option {
    bool some;
    enum overflow_wrap value;
};

struct mix_blend_mode_x16 {
    enum mix_blend_mode at[16];
};

struct mix_blend_mode_option {
    bool some;
    enum mix_blend_mode value;
};

struct break_between_x4 {
    enum break_between at[4];
};

struct break_between_option {
    bool some;
    enum break_between value;
};

struct decorations_edit_u32_u32_triple {
    struct decorations_edit first;
    uint32_t second;
    uint32_t third;
};

struct decorations_range_option {
    bool some;
    struct decorations_range value;
};

struct text_wrap_style_x2 {
    enum text_wrap_style at[2];
};

struct text_wrap_style_option {
    bool some;
    enum text_wrap_style value;
};

struct position_type_x5 {
    enum position_type at[5];
};

struct position_type_option {
    bool some;
    enum position_type value;
};

struct control_size_x4 {
    enum control_size at[4];
};

struct control_size_option {
    bool some;
    enum control_size value;
};

struct overscroll_behavior_x3 {
    enum overscroll_behavior at[3];
};

struct overscroll_behavior_option {
    bool some;
    enum overscroll_behavior value;
};

struct break_inside_x3 {
    enum break_inside at[3];
};

struct break_inside_option {
    bool some;
    enum break_inside value;
};

struct detent_option {
    bool some;
    struct detent value;
};

struct align_self_x10 {
    enum align_self at[10];
};

struct align_self_option {
    bool some;
    enum align_self value;
};

struct text_anchor_x3 {
    enum text_anchor at[3];
};

struct text_anchor_option {
    bool some;
    enum text_anchor value;
};

struct font_optical_sizing_x2 {
    enum font_optical_sizing at[2];
};

struct font_optical_sizing_option {
    bool some;
    enum font_optical_sizing value;
};

struct text_decoration_line_x4 {
    enum text_decoration_line at[4];
};

struct text_decoration_line_option {
    bool some;
    enum text_decoration_line value;
};

struct safe_area_policy_option {
    bool some;
    struct safe_area_policy value;
};

struct generated_direction_x2 {
    enum generated_direction at[2];
};

struct generated_direction_option {
    bool some;
    enum generated_direction value;
};

struct font_variant_numeric_x2 {
    enum font_variant_numeric at[2];
};

struct font_variant_numeric_option {
    bool some;
    enum font_variant_numeric value;
};

struct field_sizing_x2 {
    enum field_sizing at[2];
};

struct field_sizing_option {
    bool some;
    enum field_sizing value;
};

struct safe_area_edges_x7 {
    enum safe_area_edges at[7];
};

struct safe_area_edges_option {
    bool some;
    enum safe_area_edges value;
};

struct generated_touch_action_x34 {
    enum generated_touch_action at[34];
};

struct generated_touch_action_option {
    bool some;
    enum generated_touch_action value;
};

struct generated_overflow_x5 {
    enum generated_overflow at[5];
};

struct generated_overflow_option {
    bool some;
    enum generated_overflow value;
};

struct generated_node_type_x38 {
    enum generated_node_type at[38];
};

struct scroll_snap_align_option {
    bool some;
    enum scroll_snap_align value;
};

struct display_x4 {
    enum display at[4];
};

struct display_option {
    bool some;
    enum display value;
};

struct symbol_rendering_x4 {
    enum symbol_rendering at[4];
};

struct symbol_rendering_option {
    bool some;
    enum symbol_rendering value;
};

struct text_transform_x4 {
    enum text_transform at[4];
};

struct text_transform_option {
    bool some;
    enum text_transform value;
};

struct position_area_x42 {
    enum position_area at[42];
};

struct position_area_option {
    bool some;
    enum position_area value;
};

struct isolation_x2 {
    enum isolation at[2];
};

struct isolation_option {
    bool some;
    enum isolation value;
};

struct flex_direction_x4 {
    enum flex_direction at[4];
};

struct flex_direction_option {
    bool some;
    enum flex_direction value;
};

struct scroll_edge_effect_x4 {
    enum scroll_edge_effect at[4];
};

struct scroll_edge_effect_option {
    bool some;
    enum scroll_edge_effect value;
};

struct font_features_option {
    bool some;
    struct font_features value;
};

struct background_attachment_x2 {
    enum background_attachment at[2];
};

struct background_attachment_option {
    bool some;
    enum background_attachment value;
};

struct text_align_x6 {
    enum text_align at[6];
};

struct text_align_option {
    bool some;
    enum text_align value;
};

struct dominant_baseline_x9 {
    enum dominant_baseline at[9];
};

struct dominant_baseline_option {
    bool some;
    enum dominant_baseline value;
};

struct flex_wrap_x3 {
    enum flex_wrap at[3];
};

struct flex_wrap_option {
    bool some;
    enum flex_wrap value;
};

struct font_variant_ligatures_x10 {
    enum font_variant_ligatures at[10];
};

struct font_variant_ligatures_option {
    bool some;
    enum font_variant_ligatures value;
};

struct scroll_snap_type_x7 {
    enum scroll_snap_type at[7];
};

struct scroll_snap_type_option {
    bool some;
    enum scroll_snap_type value;
};

struct justify_content_x9 {
    enum justify_content at[9];
};

struct justify_content_option {
    bool some;
    enum justify_content value;
};

struct cursor_x36 {
    enum cursor at[36];
};

struct cursor_option {
    bool some;
    enum cursor value;
};

struct timeline_axis_x4 {
    enum timeline_axis at[4];
};

struct timeline_axis_option {
    bool some;
    enum timeline_axis value;
};

struct dynamic_range_limit_x3 {
    enum dynamic_range_limit at[3];
};

struct dynamic_range_limit_option {
    bool some;
    enum dynamic_range_limit value;
};

struct vector_effect_x2 {
    enum vector_effect at[2];
};

struct vector_effect_option {
    bool some;
    enum vector_effect value;
};

struct ignore_option {
    bool some;
    struct ignore value;
};

struct mask_type_x2 {
    enum mask_type at[2];
};

struct mask_type_option {
    bool some;
    enum mask_type value;
};

struct outline_style_x2 {
    enum outline_style at[2];
};

struct outline_style_option {
    bool some;
    enum outline_style value;
};

struct press_haptic_x7 {
    enum press_haptic at[7];
};

struct press_haptic_option {
    bool some;
    enum press_haptic value;
};

struct tint_adjustment_x3 {
    enum tint_adjustment at[3];
};

struct tint_adjustment_option {
    bool some;
    enum tint_adjustment value;
};

struct writing_mode_x2 {
    enum writing_mode at[2];
};

struct writing_mode_option {
    bool some;
    enum writing_mode value;
};

struct text_box_edge_x7 {
    enum text_box_edge at[7];
};

struct text_box_edge_option {
    bool some;
    enum text_box_edge value;
};

struct font_style_x2 {
    enum font_style at[2];
};

struct font_style_option {
    bool some;
    enum font_style value;
};

struct interpolate_size_x2 {
    enum interpolate_size at[2];
};

struct interpolate_size_option {
    bool some;
    enum interpolate_size value;
};

struct smart_invert_x2 {
    enum smart_invert at[2];
};

struct smart_invert_option {
    bool some;
    enum smart_invert value;
};

struct resize_x6 {
    enum resize at[6];
};

struct resize_option {
    bool some;
    enum resize value;
};

struct box_sizing_x2 {
    enum box_sizing at[2];
};

struct box_sizing_option {
    bool some;
    enum box_sizing value;
};

struct backface_visibility_x2 {
    enum backface_visibility at[2];
};

struct backface_visibility_option {
    bool some;
    enum backface_visibility value;
};

struct align_items_x10 {
    enum align_items at[10];
};

struct align_items_option {
    bool some;
    enum align_items value;
};

struct control_corner_style_x5 {
    enum control_corner_style at[5];
};

struct control_corner_style_option {
    bool some;
    enum control_corner_style value;
};

struct generated_style_id_x12 {
    enum generated_style_id at[12];
};

struct stroke_linecap_x3 {
    enum stroke_linecap at[3];
};

struct stroke_linecap_option {
    bool some;
    enum stroke_linecap value;
};

struct font_variations_option {
    bool some;
    struct font_variations value;
};

struct column_fill_x2 {
    enum column_fill at[2];
};

struct column_fill_option {
    bool some;
    enum column_fill value;
};

struct hover_effect_x5 {
    enum hover_effect at[5];
};

struct hover_effect_option {
    bool some;
    enum hover_effect value;
};

struct text_box_trim_x4 {
    enum text_box_trim at[4];
};

struct text_box_trim_option {
    bool some;
    enum text_box_trim value;
};

struct white_space_x5 {
    enum white_space at[5];
};

struct white_space_option {
    bool some;
    enum white_space value;
};

struct generated_safe_area_x6 {
    enum generated_safe_area at[6];
};

struct stroke_linejoin_x3 {
    enum stroke_linejoin at[3];
};

struct stroke_linejoin_option {
    bool some;
    enum stroke_linejoin value;
};

struct user_select_x5 {
    enum user_select at[5];
};

struct user_select_option {
    bool some;
    enum user_select value;
};

struct control_kind_option {
    bool some;
    enum control_kind value;
};

struct justify_items_x30 {
    enum justify_items at[30];
};

struct justify_items_option {
    bool some;
    enum justify_items value;
};

struct column_rule_style_x3 {
    enum column_rule_style at[3];
};

struct column_rule_style_option {
    bool some;
    enum column_rule_style value;
};

struct hyphens_x3 {
    enum hyphens at[3];
};

struct hyphens_option {
    bool some;
    enum hyphens value;
};

struct object_fit_x5 {
    enum object_fit at[5];
};

struct object_fit_option {
    bool some;
    enum object_fit value;
};

struct background_clip_x4 {
    enum background_clip at[4];
};

struct background_clip_option {
    bool some;
    enum background_clip value;
};

struct op_code_x9 {
    enum op_code at[9];
};

struct generated_style_id_x261 {
    enum generated_style_id at[261];
};

struct generated_style_id_option {
    bool some;
    enum generated_style_id value;
};

struct clip_rule_x2 {
    enum clip_rule at[2];
};

struct clip_rule_option {
    bool some;
    enum clip_rule value;
};

struct content_transition_x3 {
    enum content_transition at[3];
};

struct content_transition_option {
    bool some;
    enum content_transition value;
};

struct wrap_flow_x7 {
    enum wrap_flow at[7];
};

struct wrap_flow_option {
    bool some;
    enum wrap_flow value;
};

struct align_content_x10 {
    enum align_content at[10];
};

struct align_content_option {
    bool some;
    enum align_content value;
};

struct animation_trigger_x2 {
    enum animation_trigger at[2];
};

struct animation_trigger_option {
    bool some;
    enum animation_trigger value;
};

struct font_smoothing_x2 {
    enum font_smoothing at[2];
};

struct font_smoothing_option {
    bool some;
    enum font_smoothing value;
};

struct image_rendering_x3 {
    enum image_rendering at[3];
};

struct image_rendering_option {
    bool some;
    enum image_rendering value;
};

struct symbol_effect_x9 {
    enum symbol_effect at[9];
};

struct symbol_effect_option {
    bool some;
    enum symbol_effect value;
};

struct scrollbar_width_x3 {
    enum scrollbar_width at[3];
};

struct scrollbar_width_option {
    bool some;
    enum scrollbar_width value;
};

struct vertical_align_x4 {
    enum vertical_align at[4];
};

struct vertical_align_option {
    bool some;
    enum vertical_align value;
};

struct border_style_x6 {
    enum border_style at[6];
};

struct border_style_option {
    bool some;
    enum border_style value;
};

struct pointer_events_x11 {
    enum pointer_events at[11];
};

struct pointer_events_option {
    bool some;
    enum pointer_events value;
};

struct scroll_snap_align_x16 {
    enum scroll_snap_align at[16];
};

struct text_overflow_x3 {
    enum text_overflow at[3];
};

struct text_overflow_option {
    bool some;
    enum text_overflow value;
};

struct color_interpolation_filters_x3 {
    enum color_interpolation_filters at[3];
};

struct color_interpolation_filters_option {
    bool some;
    enum color_interpolation_filters value;
};

struct content_visibility_x3 {
    enum content_visibility at[3];
};

struct content_visibility_option {
    bool some;
    enum content_visibility value;
};

struct appearance_x3 {
    enum appearance at[3];
};

struct appearance_option {
    bool some;
    enum appearance value;
};

struct fill_rule_x2 {
    enum fill_rule at[2];
};

struct fill_rule_option {
    bool some;
    enum fill_rule value;
};

struct scroll_behavior_x2 {
    enum scroll_behavior at[2];
};

struct scroll_behavior_option {
    bool some;
    enum scroll_behavior value;
};

struct grid_auto_flow_x5 {
    enum grid_auto_flow at[5];
};

struct visibility_x3 {
    enum visibility at[3];
};

struct visibility_option {
    bool some;
    enum visibility value;
};

struct slice_extent_pair {
    struct slice first;
    enum extent second;
};

struct slice_extent_pair_x4 {
    struct slice_extent_pair at[4];
};

struct gradient_length_option {
    bool some;
    struct gradient_length value;
};

struct grid_auto_flow_option {
    bool some;
    enum grid_auto_flow value;
};

struct control_text_styles_option {
    bool some;
    struct control_text_styles value;
};

struct button_fonts_option {
    bool some;
    struct button_fonts value;
};

struct generated_style_id_x4 {
    enum generated_style_id at[4];
};

struct scale_value_option {
    bool some;
    struct scale_value value;
};

struct slice_metrics_column_pair {
    struct slice first;
    enum metrics_column second;
};

struct slice_metrics_column_pair_x5 {
    struct slice_metrics_column_pair at[5];
};

struct generated_style_id_x4_x10 {
    struct generated_style_id_x4 at[10];
};

struct generated_style_id_x7 {
    enum generated_style_id at[7];
};

struct generated_style_id_u64_pair_set {
    struct generated_style_id_u64_pair *at;
    uint32_t count, room;
};

struct generated_style_id_u64_pair {
    enum generated_style_id first;
    uint64_t second;
};

struct generated_style_id_slice_set_map {
    struct generated_style_id_slice_set_map_entry *at;
    uint32_t count, room;
};

struct generated_style_id_list {
    enum generated_style_id *at;
    uint32_t count, room;
};

struct generated_style_id_expr_pair_list {
    struct generated_style_id_expr_pair *at;
    uint32_t count, room;
};

struct generated_style_id_expr_pair {
    enum generated_style_id first;
    struct expr second;
};

struct syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map {
    struct syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map_entry *at;
    uint32_t count, room;
};

struct slice_generated_style_id_list_bool_triple {
    struct slice first;
    struct generated_style_id_list second;
    bool third;
};

struct generated_style_id_x16 {
    enum generated_style_id at[16];
};

struct generated_style_id_slice_pair_list {
    struct generated_style_id_slice_pair *at;
    uint32_t count, room;
};

struct generated_style_id_slice_pair {
    enum generated_style_id first;
    struct slice second;
};

struct generated_prop_id_slice_pair_list {
    struct generated_prop_id_slice_pair *at;
    uint32_t count, room;
};

struct generated_prop_id_slice_pair {
    enum generated_prop_id first;
    struct slice second;
};

struct slice_generated_prop_id_pair {
    struct slice first;
    enum generated_prop_id second;
};

struct slice_generated_prop_id_pair_x4 {
    struct slice_generated_prop_id_pair at[4];
};

struct generated_style_id_x2 {
    enum generated_style_id at[2];
};

struct generated_style_id_x2_x7 {
    struct generated_style_id_x2 at[7];
};

struct slice_generated_style_id_list_pair {
    struct slice first;
    struct generated_style_id_list second;
};

struct slice_generated_style_id_list_pair_x5 {
    struct slice_generated_style_id_list_pair at[5];
};

struct generated_style_id_list_option {
    bool some;
    struct generated_style_id_list value;
};

struct slice_generated_prop_id_pair_x8 {
    struct slice_generated_prop_id_pair at[8];
};

struct generated_style_id_bindings_row_pair_list {
    struct generated_style_id_bindings_row_pair *at;
    uint32_t count, room;
};

struct generated_style_id_bindings_row_pair {
    enum generated_style_id first;
    struct bindings_row second;
};

struct generated_prop_id_x6 {
    enum generated_prop_id at[6];
};

struct spacing_edge_x2 {
    struct spacing_edge at[2];
};

struct metrics_column_x6 {
    enum metrics_column at[6];
};

struct generated_prop_id_u32_u32_triple {
    enum generated_prop_id first;
    uint32_t second;
    uint32_t third;
};

struct generated_prop_id_u32_u32_triple_x2 {
    struct generated_prop_id_u32_u32_triple at[2];
};

struct generated_prop_id_list {
    enum generated_prop_id *at;
    uint32_t count, room;
};

struct color_scheme_list {
    enum color_scheme *at;
    uint32_t count, room;
};

struct transform_box_list {
    enum transform_box *at;
    uint32_t count, room;
};

struct scroll_snap_stop_list {
    enum scroll_snap_stop *at;
    uint32_t count, room;
};

struct overflow_wrap_list {
    enum overflow_wrap *at;
    uint32_t count, room;
};

struct mix_blend_mode_list {
    enum mix_blend_mode *at;
    uint32_t count, room;
};

struct break_between_list {
    enum break_between *at;
    uint32_t count, room;
};

struct text_wrap_style_list {
    enum text_wrap_style *at;
    uint32_t count, room;
};

struct position_type_list {
    enum position_type *at;
    uint32_t count, room;
};

struct control_size_list {
    enum control_size *at;
    uint32_t count, room;
};

struct overscroll_behavior_list {
    enum overscroll_behavior *at;
    uint32_t count, room;
};

struct break_inside_list {
    enum break_inside *at;
    uint32_t count, room;
};

struct align_self_list {
    enum align_self *at;
    uint32_t count, room;
};

struct text_anchor_list {
    enum text_anchor *at;
    uint32_t count, room;
};

struct font_optical_sizing_list {
    enum font_optical_sizing *at;
    uint32_t count, room;
};

struct text_decoration_line_list {
    enum text_decoration_line *at;
    uint32_t count, room;
};

struct generated_direction_list {
    enum generated_direction *at;
    uint32_t count, room;
};

struct font_variant_numeric_list {
    enum font_variant_numeric *at;
    uint32_t count, room;
};

struct field_sizing_list {
    enum field_sizing *at;
    uint32_t count, room;
};

struct safe_area_edges_list {
    enum safe_area_edges *at;
    uint32_t count, room;
};

struct generated_touch_action_list {
    enum generated_touch_action *at;
    uint32_t count, room;
};

struct generated_overflow_list {
    enum generated_overflow *at;
    uint32_t count, room;
};

struct generated_node_type_list {
    enum generated_node_type *at;
    uint32_t count, room;
};

struct display_list {
    enum display *at;
    uint32_t count, room;
};

struct symbol_rendering_list {
    enum symbol_rendering *at;
    uint32_t count, room;
};

struct text_transform_list {
    enum text_transform *at;
    uint32_t count, room;
};

struct position_area_list {
    enum position_area *at;
    uint32_t count, room;
};

struct isolation_list {
    enum isolation *at;
    uint32_t count, room;
};

struct flex_direction_list {
    enum flex_direction *at;
    uint32_t count, room;
};

struct scroll_edge_effect_list {
    enum scroll_edge_effect *at;
    uint32_t count, room;
};

struct background_attachment_list {
    enum background_attachment *at;
    uint32_t count, room;
};

struct text_align_list {
    enum text_align *at;
    uint32_t count, room;
};

struct dominant_baseline_list {
    enum dominant_baseline *at;
    uint32_t count, room;
};

struct flex_wrap_list {
    enum flex_wrap *at;
    uint32_t count, room;
};

struct font_variant_ligatures_list {
    enum font_variant_ligatures *at;
    uint32_t count, room;
};

struct scroll_snap_type_list {
    enum scroll_snap_type *at;
    uint32_t count, room;
};

struct justify_content_list {
    enum justify_content *at;
    uint32_t count, room;
};

struct cursor_list {
    enum cursor *at;
    uint32_t count, room;
};

struct timeline_axis_list {
    enum timeline_axis *at;
    uint32_t count, room;
};

struct dynamic_range_limit_list {
    enum dynamic_range_limit *at;
    uint32_t count, room;
};

struct vector_effect_list {
    enum vector_effect *at;
    uint32_t count, room;
};

struct mask_type_list {
    enum mask_type *at;
    uint32_t count, room;
};

struct outline_style_list {
    enum outline_style *at;
    uint32_t count, room;
};

struct press_haptic_list {
    enum press_haptic *at;
    uint32_t count, room;
};

struct tint_adjustment_list {
    enum tint_adjustment *at;
    uint32_t count, room;
};

struct writing_mode_list {
    enum writing_mode *at;
    uint32_t count, room;
};

struct text_box_edge_list {
    enum text_box_edge *at;
    uint32_t count, room;
};

struct font_style_list {
    enum font_style *at;
    uint32_t count, room;
};

struct interpolate_size_list {
    enum interpolate_size *at;
    uint32_t count, room;
};

struct smart_invert_list {
    enum smart_invert *at;
    uint32_t count, room;
};

struct resize_list {
    enum resize *at;
    uint32_t count, room;
};

struct box_sizing_list {
    enum box_sizing *at;
    uint32_t count, room;
};

struct backface_visibility_list {
    enum backface_visibility *at;
    uint32_t count, room;
};

struct align_items_list {
    enum align_items *at;
    uint32_t count, room;
};

struct control_corner_style_list {
    enum control_corner_style *at;
    uint32_t count, room;
};

struct stroke_linecap_list {
    enum stroke_linecap *at;
    uint32_t count, room;
};

struct column_fill_list {
    enum column_fill *at;
    uint32_t count, room;
};

struct hover_effect_list {
    enum hover_effect *at;
    uint32_t count, room;
};

struct text_box_trim_list {
    enum text_box_trim *at;
    uint32_t count, room;
};

struct white_space_list {
    enum white_space *at;
    uint32_t count, room;
};

struct generated_safe_area_list {
    enum generated_safe_area *at;
    uint32_t count, room;
};

struct stroke_linejoin_list {
    enum stroke_linejoin *at;
    uint32_t count, room;
};

struct user_select_list {
    enum user_select *at;
    uint32_t count, room;
};

struct justify_items_list {
    enum justify_items *at;
    uint32_t count, room;
};

struct column_rule_style_list {
    enum column_rule_style *at;
    uint32_t count, room;
};

struct hyphens_list {
    enum hyphens *at;
    uint32_t count, room;
};

struct object_fit_list {
    enum object_fit *at;
    uint32_t count, room;
};

struct background_clip_list {
    enum background_clip *at;
    uint32_t count, room;
};

struct op_code_list {
    enum op_code *at;
    uint32_t count, room;
};

struct clip_rule_list {
    enum clip_rule *at;
    uint32_t count, room;
};

struct content_transition_list {
    enum content_transition *at;
    uint32_t count, room;
};

struct wrap_flow_list {
    enum wrap_flow *at;
    uint32_t count, room;
};

struct align_content_list {
    enum align_content *at;
    uint32_t count, room;
};

struct animation_trigger_list {
    enum animation_trigger *at;
    uint32_t count, room;
};

struct font_smoothing_list {
    enum font_smoothing *at;
    uint32_t count, room;
};

struct image_rendering_list {
    enum image_rendering *at;
    uint32_t count, room;
};

struct symbol_effect_list {
    enum symbol_effect *at;
    uint32_t count, room;
};

struct scrollbar_width_list {
    enum scrollbar_width *at;
    uint32_t count, room;
};

struct vertical_align_list {
    enum vertical_align *at;
    uint32_t count, room;
};

struct border_style_list {
    enum border_style *at;
    uint32_t count, room;
};

struct pointer_events_list {
    enum pointer_events *at;
    uint32_t count, room;
};

struct scroll_snap_align_list {
    enum scroll_snap_align *at;
    uint32_t count, room;
};

struct text_overflow_list {
    enum text_overflow *at;
    uint32_t count, room;
};

struct color_interpolation_filters_list {
    enum color_interpolation_filters *at;
    uint32_t count, room;
};

struct content_visibility_list {
    enum content_visibility *at;
    uint32_t count, room;
};

struct appearance_list {
    enum appearance *at;
    uint32_t count, room;
};

struct fill_rule_list {
    enum fill_rule *at;
    uint32_t count, room;
};

struct scroll_behavior_list {
    enum scroll_behavior *at;
    uint32_t count, room;
};

struct grid_auto_flow_list {
    enum grid_auto_flow *at;
    uint32_t count, room;
};

struct visibility_list {
    enum visibility *at;
    uint32_t count, room;
};

struct slice_extent_pair_list {
    struct slice_extent_pair *at;
    uint32_t count, room;
};

struct slice_metrics_column_pair_list {
    struct slice_metrics_column_pair *at;
    uint32_t count, room;
};

struct slice_generated_prop_id_pair_list {
    struct slice_generated_prop_id_pair *at;
    uint32_t count, room;
};

struct slice_generated_style_id_list_pair_list {
    struct slice_generated_style_id_list_pair *at;
    uint32_t count, room;
};

struct metrics_column_list {
    enum metrics_column *at;
    uint32_t count, room;
};

struct generated_prop_id_u32_u32_triple_list {
    struct generated_prop_id_u32_u32_triple *at;
    uint32_t count, room;
};

struct generated_style_id_slice_set_map_entry {
    enum generated_style_id key;
    struct slice_set value;
};

struct syntax_span_slice_pair_slice_generated_style_id_list_bool_triple_map_entry {
    struct syntax_span_slice_pair key;
    struct slice_generated_style_id_list_bool_triple value;
};

#include "support.h"

// ---- exact-schema/out/schema.rs ---

// Concrete WAI-ARIA, DPUB-ARIA and Graphics-ARIA roles (LLP 1166.002 D3).
extern const struct slice_list ARIA_ROLES;
// Portable symbol roles declared by the schema.
extern const struct slice_list SYMBOL_ROLES;
// Resolve a role to its Apple name, browser path, and whether that path is filled (even-odd)
// rather than stroked; never accepts a platform name.
struct slice_slice_bool_triple_option generated_symbol(struct slice role);
// A role by any of its spellings: its own name, Apple's name for it or a table alias (`.` and `_`
// read as `-`). `sf/<name>` is no role.
struct slice_option generated_symbol_role(struct slice name);
// A role's path on `platform` (`fluent`, `material`) and whether it is filled, where that
// platform draws the role in a shape of their own. Takes the role's own name only.
struct slice_bool_pair_option generated_symbol_glyph(struct slice role, struct slice platform);
// `backgroundMaterial`'s names, one per platform material (LLP 1053.000 D4).
extern const struct slice_list MATERIALS;
// A material by its name; never a platform name.
struct material_option generated_material(struct slice name);
// `buttonStyle`'s names, one per platform button style (LLP 1069.011 D2).
extern const struct slice_list BUTTON_STYLES;
// A button style by its name; never a platform name.
struct button_style_option generated_button_style(struct slice name);
// Every role, by id (`ColorValue::Role`).
extern const struct color_role_list GENERATED_COLOR_ROLES;
// The body sizes (root font sizes) the ramp is given at.
extern const struct f32_list TEXT_STYLE_BODIES;
// Every text style, by id.
extern const struct schema_generated_text_style_list TEXT_STYLES;
// Every named length, without `-exact-` (LLP 1115.000 D10.3).
extern const struct slice_list NAMED_LENGTHS;
// Every length ramp, without `-exact-`, and its length at each `TEXT_STYLE_BODIES` body size (LLP
// 1137).
extern const struct slice_f32_list_pair_list LENGTH_RAMPS;
// Every metric, in the schema's order.
extern const struct metric_list GENERATED_METRICS;
// `list-row-inset`.
enum : size_t { LIST_ROW_INSET = 104 };
// The base scale, in the schema's order.
extern const struct scale_row_list SCALE;
// The hosts a control row has a column for, in its order.
extern const struct slice_list CONTROL_HOSTS;
// The control-role table (LLP 1121 D9).
extern const struct control_row_list GENERATED_CONTROLS;
// Keys Exact supplies for painted composite roles (LLP 1166.000 D1).
extern const struct role_keys_list ROLE_KEYS;
// Name `i` of a packed table: `names[ends[i - 1]..ends[i]]`.
struct slice generated_packed_name(struct slice names, struct u16_list ends, size_t i);
// The index of `name` in a packed table of distinct nonempty names.
struct size_option generated_packed_find(struct slice names, struct u16_list ends, struct slice name);
// What `#[derive(Debug)]` writes for a variant spelled `pascal(name)` by build.rs: each word's
// first letter raised; `_`, `-` and spaces dropped.
void generated_debug_pascal(struct slice name, struct builder *f);
// Domain-separated SHA-256 (first 8 bytes, little-endian) of the canonical schema and wire codec
// sources.
enum : uint64_t { SCHEMA_DIGEST = 4698320947659090349ull };
// Every node type, in id order.
extern const struct generated_node_type_list GENERATED_NODE_TYPE_ALL;
// Decode a wire discriminant; unknown values are `None`.
struct generated_node_type_option generated_node_type_from_wire(uint8_t value);
// The tag name as authored.
struct slice generated_node_type_name(enum generated_node_type self);
// Look a tag name up; unknown names are `None`.
struct generated_node_type_option generated_node_type_from_name(struct slice name);
// Every prop, in id order.
extern const struct generated_prop_id_list GENERATED_PROP_ID_ALL;
// Image loading values and the native hosts' disposition.
struct slice_list_slice_pair_option generated_prop_id_image_hint(enum generated_prop_id self);
extern const struct widget_aria_list GENERATED_PROP_ID_WIDGET_ARIA;
const struct widget_aria *generated_prop_id_widget_aria(enum generated_prop_id self);
// Decode a wire id; unknown ids are `None`.
struct generated_prop_id_option generated_prop_id_from_wire(uint16_t value);
// The authored prop name.
struct slice generated_prop_id_name(enum generated_prop_id self);
// Look a prop name up; unknown names are `None`.
struct generated_prop_id_option generated_prop_id_from_name(struct slice name);
// Whether a `style` may set this prop (LLP 1069.011 D12).
bool generated_prop_id_styleable(enum generated_prop_id self);
// The declared value kind.
enum prop_kind generated_prop_id_kind(enum generated_prop_id self);
// Every value, in wire order.
extern const struct align_content_list ALIGN_CONTENT_ALL;
// The authored spelling.
#define ALIGN_CONTENT_NAMES TEXT("flex-startflex-endcenterstretchspace-betweenspace-aroundspace-evenlynormalstartend")
extern const struct u16_list ALIGN_CONTENT_ENDS;
struct slice align_content_name(enum align_content self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct align_content_option align_content_from_name(struct slice name);
// Every value, in wire order.
extern const struct align_items_list ALIGN_ITEMS_ALL;
// The authored spelling.
#define ALIGN_ITEMS_NAMES TEXT("flex-startflex-endcenterbaselinestretchnormalstartendself-startself-end")
extern const struct u16_list ALIGN_ITEMS_ENDS;
struct slice align_items_name(enum align_items self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct align_items_option align_items_from_name(struct slice name);
// Every value, in wire order.
extern const struct align_self_list ALIGN_SELF_ALL;
// The authored spelling.
#define ALIGN_SELF_NAMES TEXT("autoflex-startflex-endcenterbaselinestretchstartendself-startself-end")
extern const struct u16_list ALIGN_SELF_ENDS;
struct slice align_self_name(enum align_self self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct align_self_option align_self_from_name(struct slice name);
// Every value, in wire order.
extern const struct animation_trigger_list ANIMATION_TRIGGER_ALL;
// The authored spelling.
#define ANIMATION_TRIGGER_NAMES TEXT("viewnone")
extern const struct u16_list ANIMATION_TRIGGER_ENDS;
struct slice animation_trigger_name(enum animation_trigger self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct animation_trigger_option animation_trigger_from_name(struct slice name);
// Every value, in wire order.
extern const struct appearance_list APPEARANCE_ALL;
// The authored spelling.
#define APPEARANCE_NAMES TEXT("autononetextfield")
extern const struct u16_list APPEARANCE_ENDS;
struct slice appearance_name(enum appearance self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct appearance_option appearance_from_name(struct slice name);
// Every value, in wire order.
extern const struct backface_visibility_list BACKFACE_VISIBILITY_ALL;
// The authored spelling.
#define BACKFACE_VISIBILITY_NAMES TEXT("visiblehidden")
extern const struct u16_list BACKFACE_VISIBILITY_ENDS;
struct slice backface_visibility_name(enum backface_visibility self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct backface_visibility_option backface_visibility_from_name(struct slice name);
// Every value, in wire order.
extern const struct background_attachment_list BACKGROUND_ATTACHMENT_ALL;
// The authored spelling.
#define BACKGROUND_ATTACHMENT_NAMES TEXT("scrollfixed")
extern const struct u16_list BACKGROUND_ATTACHMENT_ENDS;
struct slice background_attachment_name(enum background_attachment self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct background_attachment_option background_attachment_from_name(struct slice name);
// Every value, in wire order.
extern const struct background_clip_list BACKGROUND_CLIP_ALL;
// The authored spelling.
#define BACKGROUND_CLIP_NAMES TEXT("border-boxpadding-boxcontent-boxtext")
extern const struct u16_list BACKGROUND_CLIP_ENDS;
struct slice background_clip_name(enum background_clip self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct background_clip_option background_clip_from_name(struct slice name);
// Every value, in wire order.
extern const struct border_style_list BORDER_STYLE_ALL;
// The authored spelling.
#define BORDER_STYLE_NAMES TEXT("nonehiddensolidinsetdotteddashed")
extern const struct u16_list BORDER_STYLE_ENDS;
struct slice border_style_name(enum border_style self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct border_style_option border_style_from_name(struct slice name);
// Every value, in wire order.
extern const struct box_sizing_list BOX_SIZING_ALL;
// The authored spelling.
#define BOX_SIZING_NAMES TEXT("content-boxborder-box")
extern const struct u16_list BOX_SIZING_ENDS;
struct slice box_sizing_name(enum box_sizing self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct box_sizing_option box_sizing_from_name(struct slice name);
// Every value, in wire order.
extern const struct break_between_list BREAK_BETWEEN_ALL;
// The authored spelling.
#define BREAK_BETWEEN_NAMES TEXT("autoavoidcolumnavoid-column")
extern const struct u16_list BREAK_BETWEEN_ENDS;
struct slice break_between_name(enum break_between self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct break_between_option break_between_from_name(struct slice name);
// Every value, in wire order.
extern const struct break_inside_list BREAK_INSIDE_ALL;
// The authored spelling.
#define BREAK_INSIDE_NAMES TEXT("autoavoidavoid-column")
extern const struct u16_list BREAK_INSIDE_ENDS;
struct slice break_inside_name(enum break_inside self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct break_inside_option break_inside_from_name(struct slice name);
// Every value, in wire order.
extern const struct clip_rule_list CLIP_RULE_ALL;
// The authored spelling.
#define CLIP_RULE_NAMES TEXT("nonzeroevenodd")
extern const struct u16_list CLIP_RULE_ENDS;
struct slice clip_rule_name(enum clip_rule self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct clip_rule_option clip_rule_from_name(struct slice name);
// Every value, in wire order.
extern const struct color_interpolation_filters_list COLOR_INTERPOLATION_FILTERS_ALL;
// The authored spelling.
#define COLOR_INTERPOLATION_FILTERS_NAMES TEXT("autosRGBlinearRGB")
extern const struct u16_list COLOR_INTERPOLATION_FILTERS_ENDS;
struct slice color_interpolation_filters_name(enum color_interpolation_filters self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct color_interpolation_filters_option color_interpolation_filters_from_name(struct slice name);
// Every value, in wire order.
extern const struct color_scheme_list COLOR_SCHEME_ALL;
// The authored spelling.
#define COLOR_SCHEME_NAMES TEXT("normallightdark")
extern const struct u16_list COLOR_SCHEME_ENDS;
struct slice color_scheme_name(enum color_scheme self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct color_scheme_option color_scheme_from_name(struct slice name);
// Every value, in wire order.
extern const struct column_fill_list COLUMN_FILL_ALL;
// The authored spelling.
#define COLUMN_FILL_NAMES TEXT("balanceauto")
extern const struct u16_list COLUMN_FILL_ENDS;
struct slice column_fill_name(enum column_fill self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct column_fill_option column_fill_from_name(struct slice name);
// Every value, in wire order.
extern const struct column_rule_style_list COLUMN_RULE_STYLE_ALL;
// The authored spelling.
#define COLUMN_RULE_STYLE_NAMES TEXT("nonehiddensolid")
extern const struct u16_list COLUMN_RULE_STYLE_ENDS;
struct slice column_rule_style_name(enum column_rule_style self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct column_rule_style_option column_rule_style_from_name(struct slice name);
// Every value, in wire order.
extern const struct content_transition_list CONTENT_TRANSITION_ALL;
// The authored spelling.
#define CONTENT_TRANSITION_NAMES TEXT("nonenumericnumeric-countdown")
extern const struct u16_list CONTENT_TRANSITION_ENDS;
struct slice content_transition_name(enum content_transition self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct content_transition_option content_transition_from_name(struct slice name);
// Every value, in wire order.
extern const struct content_visibility_list CONTENT_VISIBILITY_ALL;
// The authored spelling.
#define CONTENT_VISIBILITY_NAMES TEXT("visibleautohidden")
extern const struct u16_list CONTENT_VISIBILITY_ENDS;
struct slice content_visibility_name(enum content_visibility self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct content_visibility_option content_visibility_from_name(struct slice name);
// Every value, in wire order.
extern const struct control_corner_style_list CONTROL_CORNER_STYLE_ALL;
// The authored spelling.
#define CONTROL_CORNER_STYLE_NAMES TEXT("dynamicsmallmediumlargecapsule")
extern const struct u16_list CONTROL_CORNER_STYLE_ENDS;
struct slice control_corner_style_name(enum control_corner_style self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct control_corner_style_option control_corner_style_from_name(struct slice name);
// Every value, in wire order.
extern const struct control_size_list CONTROL_SIZE_ALL;
// The authored spelling.
#define CONTROL_SIZE_NAMES TEXT("minismallmediumlarge")
extern const struct u16_list CONTROL_SIZE_ENDS;
struct slice control_size_name(enum control_size self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct control_size_option control_size_from_name(struct slice name);
// Every value, in wire order.
extern const struct cursor_list CURSOR_ALL;
// Decode a wire byte; unknown values are `None`.
struct cursor_option cursor_from_wire(uint8_t value);
// The authored spelling.
#define CURSOR_NAMES TEXT("autodefaultnonecontext-menuhelppointerprogresswaitcellcrosshairtextvertical-textaliascopymoveno-dropnot-allowedgrabgrabbinge-resizen-resizene-resizenw-resizes-resizese-resizesw-resizew-resizeew-resizens-resizenesw-resizenwse-resizecol-resizerow-resizeall-scrollzoom-inzoom-out")
extern const struct u16_list CURSOR_ENDS;
struct slice cursor_name(enum cursor self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct cursor_option cursor_from_name(struct slice name);
// Every value, in wire order.
extern const struct generated_direction_list GENERATED_DIRECTION_ALL;
// The authored spelling.
#define GENERATED_DIRECTION_NAMES TEXT("ltrrtl")
extern const struct u16_list GENERATED_DIRECTION_ENDS;
struct slice generated_direction_name(enum generated_direction self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct generated_direction_option generated_direction_from_name(struct slice name);
// Every value, in wire order.
extern const struct display_list DISPLAY_ALL;
// The authored spelling.
#define DISPLAY_NAMES TEXT("blockflexgridnone")
extern const struct u16_list DISPLAY_ENDS;
struct slice display_name(enum display self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct display_option display_from_name(struct slice name);
// Every value, in wire order.
extern const struct dominant_baseline_list DOMINANT_BASELINE_ALL;
// The authored spelling.
#define DOMINANT_BASELINE_NAMES TEXT("autoalphabeticmiddlecentralhangingtext-toptext-bottomideographicmathematical")
extern const struct u16_list DOMINANT_BASELINE_ENDS;
struct slice dominant_baseline_name(enum dominant_baseline self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct dominant_baseline_option dominant_baseline_from_name(struct slice name);
// Every value, in wire order.
extern const struct dynamic_range_limit_list DYNAMIC_RANGE_LIMIT_ALL;
// The authored spelling.
#define DYNAMIC_RANGE_LIMIT_NAMES TEXT("standardconstrainedno-limit")
extern const struct u16_list DYNAMIC_RANGE_LIMIT_ENDS;
struct slice dynamic_range_limit_name(enum dynamic_range_limit self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct dynamic_range_limit_option dynamic_range_limit_from_name(struct slice name);
// Every value, in wire order.
extern const struct field_sizing_list FIELD_SIZING_ALL;
// The authored spelling.
#define FIELD_SIZING_NAMES TEXT("fixedcontent")
extern const struct u16_list FIELD_SIZING_ENDS;
struct slice field_sizing_name(enum field_sizing self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct field_sizing_option field_sizing_from_name(struct slice name);
// Every value, in wire order.
extern const struct fill_rule_list FILL_RULE_ALL;
// The authored spelling.
#define FILL_RULE_NAMES TEXT("nonzeroevenodd")
extern const struct u16_list FILL_RULE_ENDS;
struct slice fill_rule_name(enum fill_rule self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct fill_rule_option fill_rule_from_name(struct slice name);
// Every value, in wire order.
extern const struct flex_direction_list FLEX_DIRECTION_ALL;
// The authored spelling.
#define FLEX_DIRECTION_NAMES TEXT("rowcolumnrow-reversecolumn-reverse")
extern const struct u16_list FLEX_DIRECTION_ENDS;
struct slice flex_direction_name(enum flex_direction self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct flex_direction_option flex_direction_from_name(struct slice name);
// Every value, in wire order.
extern const struct flex_wrap_list FLEX_WRAP_ALL;
// The authored spelling.
#define FLEX_WRAP_NAMES TEXT("nowrapwrapwrap-reverse")
extern const struct u16_list FLEX_WRAP_ENDS;
struct slice flex_wrap_name(enum flex_wrap self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct flex_wrap_option flex_wrap_from_name(struct slice name);
// Every value, in wire order.
extern const struct font_optical_sizing_list FONT_OPTICAL_SIZING_ALL;
// The authored spelling.
#define FONT_OPTICAL_SIZING_NAMES TEXT("autonone")
extern const struct u16_list FONT_OPTICAL_SIZING_ENDS;
struct slice font_optical_sizing_name(enum font_optical_sizing self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct font_optical_sizing_option font_optical_sizing_from_name(struct slice name);
// Every value, in wire order.
extern const struct font_smoothing_list FONT_SMOOTHING_ALL;
// The authored spelling.
#define FONT_SMOOTHING_NAMES TEXT("autoantialiased")
extern const struct u16_list FONT_SMOOTHING_ENDS;
struct slice font_smoothing_name(enum font_smoothing self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct font_smoothing_option font_smoothing_from_name(struct slice name);
// Every value, in wire order.
extern const struct font_style_list FONT_STYLE_ALL;
// Decode a wire byte; unknown values are `None`.
struct font_style_option font_style_from_wire(uint8_t value);
// The authored spelling.
#define FONT_STYLE_NAMES TEXT("normalitalic")
extern const struct u16_list FONT_STYLE_ENDS;
struct slice font_style_name(enum font_style self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct font_style_option font_style_from_name(struct slice name);
// Every value, in wire order.
extern const struct font_variant_ligatures_list FONT_VARIANT_LIGATURES_ALL;
// The authored spelling.
#define FONT_VARIANT_LIGATURES_NAMES TEXT("normalnonecommon-ligaturesno-common-ligaturesdiscretionary-ligaturesno-discretionary-ligatureshistorical-ligaturesno-historical-ligaturescontextualno-contextual")
extern const struct u16_list FONT_VARIANT_LIGATURES_ENDS;
struct slice font_variant_ligatures_name(enum font_variant_ligatures self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct font_variant_ligatures_option font_variant_ligatures_from_name(struct slice name);
// This value's bits: 0 for the first, every `no-` value's for `none` (every value's where none is
// a `no-` one), else its own bit. Bits are numbered in vocabulary order, skipping the first value
// and `none`.
uint8_t font_variant_ligatures_keyword_bits(enum font_variant_ligatures self);
// A space-separated keyword list as a row's bits: the first value and `none` stand alone; a
// repeat, a value with its `no-` form and an unknown word are `None`.
struct u8_option font_variant_ligatures_bits(struct slice text);
// Every value, in wire order.
extern const struct font_variant_numeric_list FONT_VARIANT_NUMERIC_ALL;
// The authored spelling.
#define FONT_VARIANT_NUMERIC_NAMES TEXT("normaltabular-nums")
extern const struct u16_list FONT_VARIANT_NUMERIC_ENDS;
struct slice font_variant_numeric_name(enum font_variant_numeric self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct font_variant_numeric_option font_variant_numeric_from_name(struct slice name);
// This value's bits: 0 for the first, every `no-` value's for `none` (every value's where none is
// a `no-` one), else its own bit. Bits are numbered in vocabulary order, skipping the first value
// and `none`.
uint8_t font_variant_numeric_keyword_bits(enum font_variant_numeric self);
// A space-separated keyword list as a row's bits: the first value and `none` stand alone; a
// repeat, a value with its `no-` form and an unknown word are `None`.
struct u8_option font_variant_numeric_bits(struct slice text);
// Every value, in wire order.
extern const struct grid_auto_flow_list GRID_AUTO_FLOW_ALL;
// The authored spelling.
#define GRID_AUTO_FLOW_NAMES TEXT("rowcolumndenserow densecolumn dense")
extern const struct u16_list GRID_AUTO_FLOW_ENDS;
struct slice grid_auto_flow_name(enum grid_auto_flow self);
// Every value, in wire order.
extern const struct hover_effect_list HOVER_EFFECT_ALL;
// The authored spelling.
#define HOVER_EFFECT_NAMES TEXT("autohighlightlifthovernone")
extern const struct u16_list HOVER_EFFECT_ENDS;
struct slice hover_effect_name(enum hover_effect self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct hover_effect_option hover_effect_from_name(struct slice name);
// Every value, in wire order.
extern const struct hyphens_list HYPHENS_ALL;
// Decode a wire byte; unknown values are `None`.
struct hyphens_option hyphens_from_wire(uint8_t value);
// The authored spelling.
#define HYPHENS_NAMES TEXT("nonemanualauto")
extern const struct u16_list HYPHENS_ENDS;
struct slice hyphens_name(enum hyphens self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct hyphens_option hyphens_from_name(struct slice name);
// Every value, in wire order.
extern const struct image_rendering_list IMAGE_RENDERING_ALL;
// The authored spelling.
#define IMAGE_RENDERING_NAMES TEXT("autocrisp-edgespixelated")
extern const struct u16_list IMAGE_RENDERING_ENDS;
struct slice image_rendering_name(enum image_rendering self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct image_rendering_option image_rendering_from_name(struct slice name);
// Every value, in wire order.
extern const struct interpolate_size_list INTERPOLATE_SIZE_ALL;
// The authored spelling.
#define INTERPOLATE_SIZE_NAMES TEXT("numeric-onlyallow-keywords")
extern const struct u16_list INTERPOLATE_SIZE_ENDS;
struct slice interpolate_size_name(enum interpolate_size self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct interpolate_size_option interpolate_size_from_name(struct slice name);
// Every value, in wire order.
extern const struct isolation_list ISOLATION_ALL;
// The authored spelling.
#define ISOLATION_NAMES TEXT("autoisolate")
extern const struct u16_list ISOLATION_ENDS;
struct slice isolation_name(enum isolation self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct isolation_option isolation_from_name(struct slice name);
// Every value, in wire order.
extern const struct justify_content_list JUSTIFY_CONTENT_ALL;
// The authored spelling.
#define JUSTIFY_CONTENT_NAMES TEXT("flex-startflex-endcenterspace-betweenspace-aroundspace-evenlynormalstartend")
extern const struct u16_list JUSTIFY_CONTENT_ENDS;
struct slice justify_content_name(enum justify_content self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct justify_content_option justify_content_from_name(struct slice name);
// Every value, in wire order.
extern const struct justify_items_list JUSTIFY_ITEMS_ALL;
// The authored spelling.
#define JUSTIFY_ITEMS_NAMES TEXT("normalstretchcenterstartendself-startself-endflex-startflex-endleftrightbaselinesafe startsafe endsafe self-startsafe self-endsafe flex-startsafe flex-endsafe centersafe leftsafe rightunsafe startunsafe endunsafe self-startunsafe self-endunsafe flex-startunsafe flex-endunsafe centerunsafe leftunsafe right")
extern const struct u16_list JUSTIFY_ITEMS_ENDS;
struct slice justify_items_name(enum justify_items self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct justify_items_option justify_items_from_name(struct slice name);
// Every value, in wire order.
extern const struct mask_type_list MASK_TYPE_ALL;
// The authored spelling.
#define MASK_TYPE_NAMES TEXT("luminancealpha")
extern const struct u16_list MASK_TYPE_ENDS;
struct slice mask_type_name(enum mask_type self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct mask_type_option mask_type_from_name(struct slice name);
// Every value, in wire order.
extern const struct mix_blend_mode_list MIX_BLEND_MODE_ALL;
// The authored spelling.
#define MIX_BLEND_MODE_NAMES TEXT("normalmultiplyscreenoverlaydarkenlightencolor-dodgecolor-burnhard-lightsoft-lightdifferenceexclusionhuesaturationcolorluminosity")
extern const struct u16_list MIX_BLEND_MODE_ENDS;
struct slice mix_blend_mode_name(enum mix_blend_mode self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct mix_blend_mode_option mix_blend_mode_from_name(struct slice name);
// Every value, in wire order.
extern const struct object_fit_list OBJECT_FIT_ALL;
// The authored spelling.
#define OBJECT_FIT_NAMES TEXT("fillcontaincovernonescale-down")
extern const struct u16_list OBJECT_FIT_ENDS;
struct slice object_fit_name(enum object_fit self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct object_fit_option object_fit_from_name(struct slice name);
// Every value, in wire order.
extern const struct outline_style_list OUTLINE_STYLE_ALL;
// The authored spelling.
#define OUTLINE_STYLE_NAMES TEXT("nonesolid")
extern const struct u16_list OUTLINE_STYLE_ENDS;
struct slice outline_style_name(enum outline_style self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct outline_style_option outline_style_from_name(struct slice name);
// Every value, in wire order.
extern const struct generated_overflow_list GENERATED_OVERFLOW_ALL;
// The authored spelling.
#define GENERATED_OVERFLOW_NAMES TEXT("visiblehiddenscrollautoclip")
extern const struct u16_list GENERATED_OVERFLOW_ENDS;
struct slice generated_overflow_name(enum generated_overflow self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct generated_overflow_option generated_overflow_from_name(struct slice name);
// Every value, in wire order.
extern const struct overflow_wrap_list OVERFLOW_WRAP_ALL;
// Decode a wire byte; unknown values are `None`.
struct overflow_wrap_option overflow_wrap_from_wire(uint8_t value);
// The authored spelling.
#define OVERFLOW_WRAP_NAMES TEXT("normalbreak-wordanywhere")
extern const struct u16_list OVERFLOW_WRAP_ENDS;
struct slice overflow_wrap_name(enum overflow_wrap self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct overflow_wrap_option overflow_wrap_from_name(struct slice name);
// Every value, in wire order.
extern const struct overscroll_behavior_list OVERSCROLL_BEHAVIOR_ALL;
// The authored spelling.
#define OVERSCROLL_BEHAVIOR_NAMES TEXT("autocontainnone")
extern const struct u16_list OVERSCROLL_BEHAVIOR_ENDS;
struct slice overscroll_behavior_name(enum overscroll_behavior self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct overscroll_behavior_option overscroll_behavior_from_name(struct slice name);
// Every value, in wire order.
extern const struct pointer_events_list METRIC_POINTER_EVENTS_ALL;
// The authored spelling.
#define POINTER_EVENTS_NAMES TEXT("autononevisiblePaintedvisibleFillvisibleStrokevisiblepaintedfillstrokeallbounding-box")
extern const struct u16_list POINTER_EVENTS_ENDS;
struct slice pointer_events_name(enum pointer_events self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct pointer_events_option pointer_events_from_name(struct slice name);
// Every value, in wire order.
extern const struct position_area_list POSITION_AREA_ALL;
// The authored spelling.
#define POSITION_AREA_NAMES TEXT("nonebottom span-rightbottombottom span-alltop span-righttoptop span-allcenterright span-bottombottom span-lefttop span-leftleftrightleft span-topleft span-bottomleft span-allright span-topright span-alltop lefttop rightbottom leftbottom rightblock-end span-inline-endblock-endblock-end span-allblock-start span-inline-endblock-startblock-start span-allinline-end span-block-endblock-end span-inline-startblock-start span-inline-startinline-startinline-endinline-start span-block-startinline-start span-block-endinline-start span-allinline-end span-block-startinline-end span-allblock-start inline-startblock-start inline-endblock-end inline-startblock-end inline-end")
extern const struct u16_list POSITION_AREA_ENDS;
struct slice position_area_name(enum position_area self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct position_area_option position_area_from_name(struct slice name);
// Every value, in wire order.
extern const struct position_type_list POSITION_TYPE_ALL;
// The authored spelling.
#define POSITION_TYPE_NAMES TEXT("relativeabsolutestaticstickyfixed")
extern const struct u16_list POSITION_TYPE_ENDS;
struct slice position_type_name(enum position_type self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct position_type_option position_type_from_name(struct slice name);
// Every value, in wire order.
extern const struct press_haptic_list PRESS_HAPTIC_ALL;
// The authored spelling.
#define PRESS_HAPTIC_NAMES TEXT("noneselectionimpact-lightimpact-mediumimpact-heavyimpact-softimpact-rigid")
extern const struct u16_list PRESS_HAPTIC_ENDS;
struct slice press_haptic_name(enum press_haptic self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct press_haptic_option press_haptic_from_name(struct slice name);
// Every value, in wire order.
extern const struct resize_list RESIZE_ALL;
// The authored spelling.
#define RESIZE_NAMES TEXT("nonebothhorizontalverticalblockinline")
extern const struct u16_list RESIZE_ENDS;
struct slice resize_name(enum resize self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct resize_option resize_from_name(struct slice name);
// Every value, in wire order.
extern const struct generated_safe_area_list GENERATED_SAFE_AREA_ALL;
// The authored spelling.
#define GENERATED_SAFE_AREA_NAMES TEXT("autononetoprightbottomleft")
extern const struct u16_list GENERATED_SAFE_AREA_ENDS;
// Every value, in wire order.
extern const struct safe_area_edges_list SAFE_AREA_EDGES_ALL;
// The authored spelling.
#define SAFE_AREA_EDGES_NAMES TEXT("nonetoprightbottomleftstartend")
extern const struct u16_list SAFE_AREA_EDGES_ENDS;
struct slice safe_area_edges_name(enum safe_area_edges self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct safe_area_edges_option safe_area_edges_from_name(struct slice name);
// This value's bits: 0 for the first, every `no-` value's for `none` (every value's where none is
// a `no-` one), else its own bit. Bits are numbered in vocabulary order, skipping the first value
// and `none`.
uint8_t safe_area_edges_keyword_bits(enum safe_area_edges self);
// A space-separated keyword list as a row's bits: the first value and `none` stand alone; a
// repeat, a value with its `no-` form and an unknown word are `None`.
struct u8_option safe_area_edges_bits(struct slice text);
// Every value, in wire order.
extern const struct scroll_behavior_list SCROLL_BEHAVIOR_ALL;
// The authored spelling.
#define SCROLL_BEHAVIOR_NAMES TEXT("autosmooth")
extern const struct u16_list SCROLL_BEHAVIOR_ENDS;
struct slice scroll_behavior_name(enum scroll_behavior self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct scroll_behavior_option scroll_behavior_from_name(struct slice name);
// Every value, in wire order.
extern const struct scroll_edge_effect_list SCROLL_EDGE_EFFECT_ALL;
// The authored spelling.
#define SCROLL_EDGE_EFFECT_NAMES TEXT("automaticsofthardnone")
extern const struct u16_list SCROLL_EDGE_EFFECT_ENDS;
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct scroll_edge_effect_option scroll_edge_effect_from_name(struct slice name);
// Every value, in wire order.
extern const struct scroll_snap_align_list SCROLL_SNAP_ALIGN_ALL;
// The authored spelling.
#define SCROLL_SNAP_ALIGN_NAMES TEXT("nonestartendcenternone startnone endnone centerstart nonestart endstart centerend noneend startend centercenter nonecenter startcenter end")
extern const struct u16_list SCROLL_SNAP_ALIGN_ENDS;
struct slice scroll_snap_align_name(enum scroll_snap_align self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct scroll_snap_align_option scroll_snap_align_from_name(struct slice name);
// Every value, in wire order.
extern const struct scroll_snap_stop_list SCROLL_SNAP_STOP_ALL;
// The authored spelling.
#define SCROLL_SNAP_STOP_NAMES TEXT("normalalways")
extern const struct u16_list SCROLL_SNAP_STOP_ENDS;
struct slice scroll_snap_stop_name(enum scroll_snap_stop self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct scroll_snap_stop_option scroll_snap_stop_from_name(struct slice name);
// Every value, in wire order.
extern const struct scroll_snap_type_list SCROLL_SNAP_TYPE_ALL;
// The authored spelling.
#define SCROLL_SNAP_TYPE_NAMES TEXT("nonex mandatoryy mandatoryboth mandatoryxyboth")
extern const struct u16_list SCROLL_SNAP_TYPE_ENDS;
struct slice scroll_snap_type_name(enum scroll_snap_type self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct scroll_snap_type_option scroll_snap_type_from_name(struct slice name);
// Every value, in wire order.
extern const struct scrollbar_width_list SCROLLBAR_WIDTH_ALL;
// The authored spelling.
#define SCROLLBAR_WIDTH_NAMES TEXT("autothinnone")
extern const struct u16_list SCROLLBAR_WIDTH_ENDS;
struct slice scrollbar_width_name(enum scrollbar_width self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct scrollbar_width_option scrollbar_width_from_name(struct slice name);
// Every value, in wire order.
extern const struct smart_invert_list SMART_INVERT_ALL;
// The authored spelling.
#define SMART_INVERT_NAMES TEXT("autoignore")
extern const struct u16_list SMART_INVERT_ENDS;
struct slice smart_invert_name(enum smart_invert self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct smart_invert_option smart_invert_from_name(struct slice name);
// Every value, in wire order.
extern const struct stroke_linecap_list STROKE_LINECAP_ALL;
// The authored spelling.
#define STROKE_LINECAP_NAMES TEXT("buttroundsquare")
extern const struct u16_list STROKE_LINECAP_ENDS;
struct slice stroke_linecap_name(enum stroke_linecap self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct stroke_linecap_option stroke_linecap_from_name(struct slice name);
// Every value, in wire order.
extern const struct stroke_linejoin_list STROKE_LINEJOIN_ALL;
// The authored spelling.
#define STROKE_LINEJOIN_NAMES TEXT("miterroundbevel")
extern const struct u16_list STROKE_LINEJOIN_ENDS;
struct slice stroke_linejoin_name(enum stroke_linejoin self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct stroke_linejoin_option stroke_linejoin_from_name(struct slice name);
// Every value, in wire order.
extern const struct symbol_effect_list SYMBOL_EFFECT_ALL;
// The authored spelling.
#define SYMBOL_EFFECT_NAMES TEXT("nonebouncepulsewigglebreatherotatevariable-colorscalereplace")
extern const struct u16_list SYMBOL_EFFECT_ENDS;
struct slice symbol_effect_name(enum symbol_effect self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct symbol_effect_option symbol_effect_from_name(struct slice name);
// Every value, in wire order.
extern const struct symbol_rendering_list SYMBOL_RENDERING_ALL;
// The authored spelling.
#define SYMBOL_RENDERING_NAMES TEXT("monochromehierarchicalpalettemulticolor")
extern const struct u16_list SYMBOL_RENDERING_ENDS;
struct slice symbol_rendering_name(enum symbol_rendering self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct symbol_rendering_option symbol_rendering_from_name(struct slice name);
// Every value, in wire order.
extern const struct text_align_list TEXT_ALIGN_ALL;
// Decode a wire byte; unknown values are `None`.
struct text_align_option text_align_from_wire(uint8_t value);
// The authored spelling.
#define TEXT_ALIGN_NAMES TEXT("leftcenterrightjustifystartend")
extern const struct u16_list TEXT_ALIGN_ENDS;
struct slice text_align_name(enum text_align self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct text_align_option text_align_from_name(struct slice name);
// Every value, in wire order.
extern const struct text_anchor_list TEXT_ANCHOR_ALL;
// The authored spelling.
#define TEXT_ANCHOR_NAMES TEXT("startmiddleend")
extern const struct u16_list TEXT_ANCHOR_ENDS;
struct slice text_anchor_name(enum text_anchor self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct text_anchor_option text_anchor_from_name(struct slice name);
// Every value, in wire order.
extern const struct text_box_edge_list TEXT_BOX_EDGE_ALL;
// Decode a wire byte; unknown values are `None`.
struct text_box_edge_option text_box_edge_from_wire(uint8_t value);
// The authored spelling.
#define TEXT_BOX_EDGE_NAMES TEXT("autotextcapextext-alphabeticcap-alphabeticex-alphabetic")
extern const struct u16_list TEXT_BOX_EDGE_ENDS;
struct slice text_box_edge_name(enum text_box_edge self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct text_box_edge_option text_box_edge_from_name(struct slice name);
// Every value, in wire order.
extern const struct text_box_trim_list TEXT_BOX_TRIM_ALL;
// Decode a wire byte; unknown values are `None`.
struct text_box_trim_option text_box_trim_from_wire(uint8_t value);
// The authored spelling.
#define TEXT_BOX_TRIM_NAMES TEXT("nonetrim-starttrim-endtrim-both")
extern const struct u16_list TEXT_BOX_TRIM_ENDS;
struct slice text_box_trim_name(enum text_box_trim self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct text_box_trim_option text_box_trim_from_name(struct slice name);
// Every value, in wire order.
extern const struct text_decoration_line_list TEXT_DECORATION_LINE_ALL;
// The authored spelling.
#define TEXT_DECORATION_LINE_NAMES TEXT("noneunderlineline-throughunderline line-through")
extern const struct u16_list TEXT_DECORATION_LINE_ENDS;
struct slice text_decoration_line_name(enum text_decoration_line self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct text_decoration_line_option text_decoration_line_from_name(struct slice name);
// Every value, in wire order.
extern const struct text_overflow_list TEXT_OVERFLOW_ALL;
// Decode a wire byte; unknown values are `None`.
struct text_overflow_option text_overflow_from_wire(uint8_t value);
// The authored spelling.
#define TEXT_OVERFLOW_NAMES TEXT("clipellipsis-exact-middle")
extern const struct u16_list TEXT_OVERFLOW_ENDS;
struct slice text_overflow_name(enum text_overflow self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct text_overflow_option text_overflow_from_name(struct slice name);
// Every value, in wire order.
extern const struct text_transform_list TEXT_TRANSFORM_ALL;
// The authored spelling.
#define TEXT_TRANSFORM_NAMES TEXT("noneuppercaselowercasecapitalize")
extern const struct u16_list TEXT_TRANSFORM_ENDS;
struct slice text_transform_name(enum text_transform self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct text_transform_option text_transform_from_name(struct slice name);
// Every value, in wire order.
extern const struct text_wrap_style_list TEXT_WRAP_STYLE_ALL;
// Decode a wire byte; unknown values are `None`.
struct text_wrap_style_option text_wrap_style_from_wire(uint8_t value);
// The authored spelling.
#define TEXT_WRAP_STYLE_NAMES TEXT("autobalance")
extern const struct u16_list TEXT_WRAP_STYLE_ENDS;
struct slice text_wrap_style_name(enum text_wrap_style self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct text_wrap_style_option text_wrap_style_from_name(struct slice name);
// Every value, in wire order.
extern const struct timeline_axis_list TIMELINE_AXIS_ALL;
// The authored spelling.
#define TIMELINE_AXIS_NAMES TEXT("blockinlinexy")
extern const struct u16_list TIMELINE_AXIS_ENDS;
struct slice timeline_axis_name(enum timeline_axis self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct timeline_axis_option timeline_axis_from_name(struct slice name);
// Every value, in wire order.
extern const struct tint_adjustment_list TINT_ADJUSTMENT_ALL;
// The authored spelling.
#define TINT_ADJUSTMENT_NAMES TEXT("autonormaldimmed")
extern const struct u16_list TINT_ADJUSTMENT_ENDS;
struct slice tint_adjustment_name(enum tint_adjustment self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct tint_adjustment_option tint_adjustment_from_name(struct slice name);
// Every value, in wire order.
extern const struct generated_touch_action_list GENERATED_TOUCH_ACTION_ALL;
// The authored spelling.
#define GENERATED_TOUCH_ACTION_NAMES TEXT("autononepan-xpan-ypan-leftpan-rightpan-uppan-downpan-left pan-ypan-right pan-ypan-x pan-uppan-x pan-downmanipulationpan-x pan-ypan-left pan-uppan-left pan-downpan-right pan-uppan-right pan-downpinch-zoompan-y pinch-zoompan-up pinch-zoompan-down pinch-zoompan-x pinch-zoompan-x pan-y pinch-zoompan-x pan-up pinch-zoompan-x pan-down pinch-zoompan-left pinch-zoompan-left pan-y pinch-zoompan-left pan-up pinch-zoompan-left pan-down pinch-zoompan-right pinch-zoompan-right pan-y pinch-zoompan-right pan-up pinch-zoompan-right pan-down pinch-zoom")
extern const struct u16_list GENERATED_TOUCH_ACTION_ENDS;
struct slice generated_touch_action_name(enum generated_touch_action self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct generated_touch_action_option generated_touch_action_from_name(struct slice name);
// Every value, in wire order.
extern const struct transform_box_list TRANSFORM_BOX_ALL;
// The authored spelling.
#define TRANSFORM_BOX_NAMES TEXT("view-boxfill-boxstroke-boxcontent-boxborder-box")
extern const struct u16_list TRANSFORM_BOX_ENDS;
struct slice transform_box_name(enum transform_box self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct transform_box_option transform_box_from_name(struct slice name);
// Every value, in wire order.
extern const struct user_select_list METRIC_USER_SELECT_ALL;
// The authored spelling.
#define USER_SELECT_NAMES TEXT("autononetextallcontain")
extern const struct u16_list USER_SELECT_ENDS;
struct slice user_select_name(enum user_select self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct user_select_option user_select_from_name(struct slice name);
// Every value, in wire order.
extern const struct vector_effect_list VECTOR_EFFECT_ALL;
// The authored spelling.
#define VECTOR_EFFECT_NAMES TEXT("nonenon-scaling-stroke")
extern const struct u16_list VECTOR_EFFECT_ENDS;
struct slice vector_effect_name(enum vector_effect self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct vector_effect_option vector_effect_from_name(struct slice name);
// Every value, in wire order.
extern const struct vertical_align_list VERTICAL_ALIGN_ALL;
// The authored spelling.
#define VERTICAL_ALIGN_NAMES TEXT("baselinemiddletext-toptext-bottom")
extern const struct u16_list VERTICAL_ALIGN_ENDS;
struct slice vertical_align_name(enum vertical_align self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct vertical_align_option vertical_align_from_name(struct slice name);
// Every value, in wire order.
extern const struct visibility_list VISIBILITY_ALL;
// The authored spelling.
#define VISIBILITY_NAMES TEXT("visiblehiddencollapse")
extern const struct u16_list VISIBILITY_ENDS;
struct slice visibility_name(enum visibility self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct visibility_option visibility_from_name(struct slice name);
// Every value, in wire order.
extern const struct white_space_list WHITE_SPACE_ALL;
// Decode a wire byte; unknown values are `None`.
struct white_space_option white_space_from_wire(uint8_t value);
// The authored spelling.
#define WHITE_SPACE_NAMES TEXT("normalpre-wrapnowrappre-linepre")
extern const struct u16_list WHITE_SPACE_ENDS;
struct slice white_space_name(enum white_space self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct white_space_option white_space_from_name(struct slice name);
// Every value, in wire order.
extern const struct wrap_flow_list WRAP_FLOW_ALL;
// The authored spelling.
#define WRAP_FLOW_NAMES TEXT("autobothstartendminimummaximumclear")
extern const struct u16_list WRAP_FLOW_ENDS;
struct slice wrap_flow_name(enum wrap_flow self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct wrap_flow_option wrap_flow_from_name(struct slice name);
// Every value, in wire order.
extern const struct writing_mode_list WRITING_MODE_ALL;
// Decode a wire byte; unknown values are `None`.
struct writing_mode_option writing_mode_from_wire(uint8_t value);
// The authored spelling.
#define WRITING_MODE_NAMES TEXT("horizontal-tbvertical-rl")
extern const struct u16_list WRITING_MODE_ENDS;
struct slice writing_mode_name(enum writing_mode self);
// Look an authored spelling up; unknown spellings are `None`, never a fallback.
struct writing_mode_option writing_mode_from_name(struct slice name);
// Number of style rows.
enum : size_t { GENERATED_STYLE_ID_COUNT = 261 };
// Every row, in bit order.
extern const struct generated_style_id_list GENERATED_STYLE_ID_ALL;
// The mask bit.
uint32_t generated_style_id_bit(enum generated_style_id self);
// The row for a mask bit; out-of-range bits are `None`.
struct generated_style_id_option generated_style_id_from_bit(uint32_t bit);
// The field name.
#define GENERATED_STYLE_ID_NAMES TEXT("widthheightmin_widthmin_heightmax_widthmax_heightpadding_toppadding_rightpadding_bottompadding_leftmargin_topmargin_rightmargin_bottommargin_leftflex_directionflex_wrapjustify_contentalign_itemsalign_selfalign_contentflex_growflex_shrinkflex_basisposition_typetoprightbottomleftrow_gapcolumn_gapaspect_ratiodisplaybox_sizingoverflow_xoverflow_yz_indexgrid_auto_flowgrid_template_columnsgrid_template_rowsgrid_columngrid_rowjustify_itemsdirectionborder_width_topborder_width_rightborder_width_bottomborder_width_leftbackground_coloropacityborder_radius_top_leftborder_radius_top_rightborder_radius_bottom_rightborder_radius_bottom_leftborder_color_topborder_color_rightborder_color_bottomborder_color_leftbox_shadowcaret_colorbackdrop_filtertranslatescalerotateobject_fitfont_sizefont_weightfont_stylefont_familytext_alignline_heightletter_spacingtext_decoration_linefont_variant_numericline_clamptext_overflowtext_colortransitionwhite_spaceoverscroll_behavior_xoverscroll_behavior_yfield_sizingscroll_snap_typescroll_snap_aligntouch_actionclip_pathscrollbar_widthtint_coloroverflow_wrapborder_style_topborder_style_rightborder_style_bottomborder_style_leftwrap_flowshape_outsideshape_margininterpolate_sizescroll_behaviorfillstrokestroke_widthstroke_linecapstroke_linejoinstroke_miterlimitstroke_dasharraystroke_dashoffsetfill_opacitystroke_opacityfill_rulecxcyranimationxyrxrytransformtransform_origintransform_boxvector_effectvisibilitystop_colorstop_opacitypaint_orderclip_ruletext_anchordominant_baselinepointer_eventsmarker_startmarker_midmarker_endsvg_maskmask_typefilterflood_colorflood_opacitylighting_colorcolor_interpolation_filtersmix_blend_modeisolationtext_transformbackground_imageexit_animationlayout_transitionpress_scaleaccent_colorappearancedrag_timelineanimation_timelineanimation_rangetimeline_scopetext_shadowmask_imagecorner_shapetext_stroke_widthtext_stroke_colorbackground_cliprotate_axistranslate_zperspectiveperspective_originbackface_visibilitysymbol_renderingsymbol_palettesymbol_valuesymbol_effectpress_hapticcontent_transitionscroll_edge_effecthover_effectsmart_invertbackground_attachmentcursorresizeuser_selectorderposition_areatext_indenthyphenstranslate_percentcolumn_countcolumn_widthcolumn_fillcolumn_rule_widthcolumn_rule_stylecolumn_rule_colorwidowsorphansbreak_beforebreak_afterbreak_insidedynamic_range_limitcolor_schemeanimation_triggerscroll_padding_topscroll_padding_rightscroll_padding_bottomscroll_padding_leftcontrol_sizecontrol_corner_stylefittext_box_trimtext_box_edgeoutline_styletext_wrap_styleplaceholder_colorposition_try_fallbacksscroll_margin_topscroll_margin_rightscroll_margin_bottomscroll_margin_leftmodepress_opacitypress_background_colorpress_colorpress_opacity_tofont_stretchfont_variation_settingsfont_optical_sizingzoomvertical_alignbaseline_shiftfont_smoothingborder_spacingfont_variant_ligaturesoutline_widthoutline_coloroutline_offsettint_adjustmenthit_slop_tophit_slop_righthit_slop_bottomhit_slop_leftfont_feature_settingsglass_tinttranslate_velocityscroll_timeline_namescroll_timeline_axisview_timeline_nameview_timeline_axisview_timeline_insetscroll_snap_stopsafe_arealocal_inset_toplocal_inset_rightlocal_inset_bottomlocal_inset_leftimage_renderinginset_block_startinset_block_endinset_inline_startinset_inline_endcontent_visibilitycontain_intrinsic_heightpress_cursorscroll_edge_effect_hiddenwriting_modepadding_inline_startpadding_inline_endmargin_inline_startmargin_inline_end")
extern const struct u16_list GENERATED_STYLE_ID_ENDS;
struct slice generated_style_id_name(enum generated_style_id self);
// Look a field name up.
struct generated_style_id_option generated_style_id_from_name(struct slice name);
// The wire codec.
enum style_codec generated_style_id_codec(enum generated_style_id self);
// Accepted spellings in wire order for enum rows; empty for other codecs.
struct slice_list generated_style_id_enum_names(enum generated_style_id self);
// Of `enum_names`, those the compiler refuses an author (the schema's `refused`).
struct slice_list generated_style_id_refused_enum_names(enum generated_style_id self);
// Whether CSS gives the row no percentage, alone or in a calculation (dimension rows only).
bool generated_style_id_refuses_percent(enum generated_style_id self);
// Whether a change re-runs layout.
bool generated_style_id_affects_layout(enum generated_style_id self);
// Whether a change invalidates text measurement.
bool generated_style_id_affects_text(enum generated_style_id self);
// Whether the row follows CSS inheritance: a node without its own row takes the nearest logical
// ancestor's computed value.
bool generated_style_id_inherited(enum generated_style_id self);
void generated_style_id_debug(struct builder *b, enum generated_style_id self);
// Number of 64-bit words in the style mask.
enum : size_t { STYLE_MASK_WORDS = 5 };
// No rows set.
extern const struct style_mask STYLE_MASK_EMPTY;
// Every row set.
extern const struct style_mask STYLE_MASK_ALL;
// Rows whose change invalidates text measurement.
extern const struct style_mask STYLE_MASK_TEXT;
// Rows that follow CSS inheritance (LLP 1035.000 D1).
extern const struct style_mask STYLE_MASK_INHERITED;
// Bits above the last row. A wire mask with any of these set is rejected.
extern const struct style_mask STYLE_MASK_RESERVED;
// Rows stored in rare style storage.
struct style_mask style_mask_rare(void);
// Rows stored in cold style storage.
struct style_mask style_mask_cold(void);
// Rows shared independently of per-node declarations.
struct style_mask style_mask_ordinary(void);
// A mask with exactly one row set.
struct style_mask style_mask_of(enum generated_style_id id);
// Whether a row is set.
bool style_mask_has(struct style_mask self, enum generated_style_id id);
// Set a row.
void style_mask_set(struct style_mask *self, enum generated_style_id id);
// Clear a row.
void style_mask_clear(struct style_mask *self, enum generated_style_id id);
// Whether any row is set in both masks.
bool style_mask_intersects(struct style_mask self, struct style_mask other);
// Union.
struct style_mask style_mask_union(struct style_mask self, struct style_mask other);
// Difference (`self` minus `other`).
struct style_mask style_mask_minus(struct style_mask self, struct style_mask other);
// Every opcode, in id order.
extern const struct op_code_list OP_CODE_ALL;
// ---- kernel/schema/src/activation_point.rs -----------------------------------------------------

struct f32_f32_pair_schema_activation_point_axis_option_pair_option activation_point_place(struct slice word);
// The place across the element, then the place down it. One value leaves the other axis in the
// middle. Two keywords can come in either order.
struct f32_f32_pair_x2_option activation_point_parse(struct slice text);
// ---- kernel/schema/src/bars.rs -----------------------------------------------------------------

// A text whose role is `heading`.
enum : uint32_t { FACT_HEADING = 1 };
// An `input type="search"`.
enum : uint32_t { SEARCH = 2 };
// It hears `press`.
enum : uint32_t { PRESS = 8 };
// A button whose invocation opens a popover or modal dialog.
enum : uint32_t { OPENS = 16 };
// Its `id` matches the navigation root's Back control (`navigationBack`).
enum : uint32_t { FACT_BACK = 32 };
// A `header`.
enum : uint32_t { FACT_HEADER = 64 };
// Unshown: `display: none` or non-visible `visibility`.
enum : uint32_t { FACT_HIDDEN = 128 };
// A route that says `navigationBar="none"`.
enum : uint32_t { NO_BAR = 256 };
// The author wrote `appearance: none` on it (LLP 1075.003 §9.10).
enum : uint32_t { FACT_AUTHORED = 512 };
// Its role is `status`: a readout the bar shows as an unpressed item.
enum : uint32_t { STATUS = 1024 };
// A `popover` or `dialog`: top-layer content excluded from the bar.
enum : uint32_t { FACT_LAYER = 2048 };
// A button that says `disabled=true`.
enum : uint32_t { FACT_DISABLED = 4096 };
// An `href` or `role="link"`.
enum : uint32_t { FACT_LINK = 16384 };
// A plain box (`View`) that may wrap or separate bar items.
enum : uint32_t { FACT_BOX = 32768 };
// Document metadata has no place in the route's content order.
enum : uint32_t { FACT_METADATA = 131072 };
// Heading `aria-level` (1..=6) shift; 0 when unspecified (ARIA default 2).
enum : uint32_t { FACT_LEVEL = 18 };
// Compute the bit-packed bar facts for one node from its borrowed attributes.
uint32_t fact_from_attrs(struct bar_attrs a);
// LLP 1115.000 D5.2, D5.3: the bar is decided route by route.
enum bars_bar bars_bar_of(bool asked_none, bool header, bool pushed, bool back_button);
void bars_walk_u32_place(struct bars_walk_u32 *self, uint32_t item);
// Whether a `rel` value holds `token`: HTML's set of space-separated tokens, compared ASCII
// case-insensitively.
bool bars_rel_has(struct slice rel, struct slice token);
// The live-time formats accepted by `<time format="...">` (LLP 1126 D6).
extern const struct slice_list TIME_FORMATS;
// Whether a grouped list row authored box styles that require its own box.
bool bars_authored_row_box(struct style_mask written, bool column);
// A nested subtitle column's minimum height also needs its own views.
bool bars_authored_subtitle_box(struct style_mask written);
// ---- kernel/schema/src/confirmation.rs ---------------------------------------------------------

// The alert shape: explanatory text, one cancel, and at most three buttons with it. `texts`
// counts a prompt's text fields with its lines.
bool confirmation_is_alert(size_t texts, size_t actions, size_t cancels);
// An alert's words: its title is the label (`aria-label`, "Remove Book?"), else its first line;
// its message is the rest, a line each.
struct slice_option_slice_option_pair confirmation_alert_text(struct slice_option label, struct slice_list lines);
// ---- kernel/schema/src/control.rs --------------------------------------------------------------

// Classify a node without constructing a `PropList`.
struct control_kind_option control_kind_from_parts(enum generated_node_type node_type, struct slice_option control_type, struct slice_option role, bool has_value_or_start);
// HTML limits user edits in text fields and text areas, in UTF-16 units. Pass "text" for a text
// area. A negative limit leaves the field unrestricted.
struct size_option control_text_maxlength(struct slice input_type, int64_t value);
// ---- kernel/schema/src/decorations.rs ----------------------------------------------------------

// `AtomFace`'s fields in the compiler's order (LLP 1045.000 D2), each a text, by its JSON name. A
// plan that binds `atomFaces` puts this list in its compatibility id (`exact_bake`), so a binary
// that reads other fields is never given it; a test ties it, with each field's type (text, or
// `direction`'s three words), to the compiler's shape.
extern const struct slice_list ATOM_FACE_FIELDS;
// The saturating cast truncates fractions and clips finite offsets to the UTF-16 index range.
struct u32_option decorations_offset(double value);
// Keep a nonempty range inside a string of `length` code units.
struct decorations_range_option decorations_range_clamped(struct decorations_range self, uint32_t length);
// Map one old boundary. Replacement-interior boundaries collapse to its start; an unchanged
// suffix moves by the replacement's length difference.
uint32_t decorations_edit_boundary(struct decorations_edit self, uint32_t offset);
struct decorations_range_option decorations_edit_range(struct decorations_edit self, struct decorations_range range, uint32_t length);
// Resolve the current field text without changing it. A record for that text paints as given; one
// for other text paints provisionally, each range adjusted as the DOM adjusts a live `Range`
// across the one replacement between the two strings, until the app's next record.
struct decorations_resolved decorations_resolve(const struct decorations *self, struct slice value);
// ---- kernel/schema/src/detents.rs --------------------------------------------------------------

// Parse a single word for both route declarations and dialog admission.
struct detent_option detent_parse(struct slice word);
struct height detent_height(struct detent self);
// Whether a word names a valid detent.
bool detents_detent_word(struct slice word);
// Order comparable route heights with maximum stops last. Preserve declaration order among
// heights that can cross. Keep the declared index for selection.
struct size_detent_pair_list detents_route_order(struct slice_list words);
// The first of a `navigationDetent`'s valid words that is not taller than the one before it on
// every screen (LLP 1075.003 §9.13): UIKit takes detents from shortest to tallest. A point height
// and a share of the sheet's maximum (`medium`, which is half, or a percentage) cross on some
// screen, so the words before `large` are of one kind and ascend; `large`, the maximum, goes
// last, and `100%` is `large` (the same height, so one of them only). `fit-content` has its own
// rule.
struct slice_option detents_detent_out_of_order(struct slice_list words);
// Check a complete list, including the empty (unspecified) list.
bool detents_validate(struct slice value, struct detents_error *error);
// ---- kernel/schema/src/enums.rs ----------------------------------------------------------------

void id_hasher_write_u32(struct id_hasher *self, uint32_t value);
void id_hasher_write_u64(struct id_hasher *self, uint64_t value);
// CSS Overflow 3 §3.1: visible/clip compute to auto/hidden beside a scrolling axis; together they
// remain non-scrolling.
enum generated_overflow generated_overflow_computed(enum generated_overflow self, enum generated_overflow other);
// LLP 1263.001 D2. Resolve the image's logical edges in its own direction.
struct u32_option generated_direction_image_edges(enum generated_direction self, struct slice value);
// CSS's `start` and `end` as `left` or `right` for a paragraph whose base direction is
// `direction`; every other value is already physical.
enum text_align text_align_physical(enum text_align self, enum generated_direction direction);
// `text` as this paragraph's runs carry it: under `hyphens: none` a soft hyphen is no break, so
// it becomes U+034F COMBINING GRAPHEME JOINER, as invisible, no break opportunity (UAX #14 CM),
// and the same length in UTF-8 and UTF-16, so no offset moves.
struct slice hyphens_shown(enum hyphens self, struct slice text);
// Whether consecutive spaces and spaces at line edges are preserved (`pre` and `pre-wrap`,
// matching `exact_textflow::WhiteSpace::preserves`).
bool white_space_preserves(enum white_space self);
// Whether the last line's under edge is cut.
bool text_box_trim_end(enum text_box_trim self);
// The under edge: one keyword leaves it `text`.
enum under_edge text_box_edge_under(enum text_box_edge self);
// CSS's `text-decoration-line`: one keyword, or `underline` and `line-through` in either order.
// The pair's name is CSS's two keywords, which the web writes as it is (LLP 1081 D2).
struct text_decoration_line_option text_decoration_line_from_css(struct slice text);
// `none`, or an axis (`x`, `y` or `both`) and a strictness, `proximity` when unsaid. `x
// proximity` is the row's `x`.
struct scroll_snap_type_option scroll_snap_type_from_css(struct slice text);
// One keyword for both axes, or the block axis's then the inline axis's. Two equal keywords are
// the one.
struct scroll_snap_align_option scroll_snap_align_from_css(struct slice text);
// ---- kernel/schema/src/font_features.rs --------------------------------------------------------

// Default empty (`normal`) feature list.
extern const struct font_features FONT_FEATURES_DEFAULT;
// The most features one value names. A run carries these by value (`TextStyle`, the hosts' runs),
// so the list is bounded; sixteen is more than an app picks from a face's character variants,
// stylistic sets and figure styles together.
enum : size_t { FONT_FEATURES_MAX = 16 };
// The features as (tag, value), the tag big-endian (`'tnum'` is `0x746e756d`).
struct u32_u32_pair_list font_features_features(const struct font_features *self);
// Whether it is `normal`: no feature named.
bool font_features_is_empty(const struct font_features *self);
// The row's parse; `None` where `Self::check` refuses.
struct font_features_option font_features_parse(struct slice css);
// `normal`, or a comma-separated list of a quoted four-character tag (U+0020–U+007E, read as a
// CSS string: escapes decoded) and an optional value: a non-negative integer, `on` (1) or `off`
// (0); a tag alone is 1. Anything else is refused, as CSS refuses it, and so are more than
// `Self::MAX` distinct tags. A value past `Self::MAX_VALUE` is that.
bool font_features_check(struct slice css, struct font_features *out, struct slice *error);
// As CSS serializes it (a value of 1 left unsaid, a tag a CSS string), what `Self::parse` reads
// back.
struct slice font_features_css(const struct font_features *self);
struct u32_slice_pair_option font_features_split_tag(struct slice css);
void font_features_write_css_tag(uint32_t tag, struct builder *out);
// Whitespace and comments.
void font_features_tokens_space(struct font_features_tokens *self);
// A string token's value (§4.3.5): an escape is its character, an escaped newline nothing, and
// the end of the input closes it.
bool font_features_tokens_tag(struct font_features_tokens *self, uint32_t *out, struct slice *error);
// An escape after its backslash (§4.3.7): up to six hex digits and one whitespace, or the
// character itself.
uint32_t font_features_tokens_escape(struct font_features_tokens *self);
// The characters of an identifier or number token, an identifier's escapes decoded (§4.3.11), and
// whether there were any.
struct word_buf font_features_tokens_word(struct font_features_tokens *self);
// The optional value: `on`, `off`, or an integer token of zero or more, clamped to
// `FontFeatures::MAX_VALUE`; none is 1.
bool font_features_tokens_value(struct font_features_tokens *self, uint32_t *out, struct slice *error);
// ---- kernel/schema/src/font_variations.rs ------------------------------------------------------

// Default empty (`normal`) variation axis list.
extern const struct font_variations FONT_VARIATIONS_DEFAULT;
// The most axes one value names: a variable font has a dozen or so, and a run carries these by
// value (`TextStyle`, the hosts' runs).
enum : size_t { FONT_VARIATIONS_MAX = 8 };
// The axes as (tag, value), the tag big-endian (`'wght'` is `0x77676874`).
struct u32_f32_pair_list font_variations_axes(const struct font_variations *self);
// Whether it is `normal`: no axis named.
bool font_variations_is_empty(const struct font_variations *self);
// The row's parse: `normal`, or a comma-separated list of a quoted four-character tag
// (U+0020–U+007E) and a finite number. More than `Self::MAX` distinct tags is refused, as
// anything else invalid.
struct font_variations_option font_variations_parse(struct slice css);
// As CSS writes it, what `Self::parse` reads back.
struct slice font_variations_css(const struct font_variations *self);
// ---- kernel/schema/src/gradient.rs -------------------------------------------------------------

// The line through the centre whose perpendiculars touch the extreme corners. A corner direction
// carries two signs. Its normal passes through the other two corners, so the direction scales
// with the opposite box dimensions.
struct f32_f32_pair_x2 gradient_line(struct f32_x2 arg0, struct f32_x2 arg1, bool corner);
// The length in CSS pixels along a side.
float gradient_length_resolve(struct gradient_length self, float side);
// The centre and the two radii in a box. `core` has no `f32::hypot`, so the caller supplies it.
struct f32_f32_pair_x2 radial_place(struct radial self, struct f32_x2 arg1, float (*hypot)(float, float));
// ---- kernel/schema/src/lib.rs ------------------------------------------------------------------

// Whether a number is a valid count or index for this attribute.
bool widget_aria_accepts_number(const struct widget_aria *self, double n);
// ---- kernel/schema/src/metrics.rs --------------------------------------------------------------

// The row inset for a list whose rows keep to the platform's readable width. The sheet reads it
// as `grouped-row-inset`, which is the least it can be.
#define READABLE_ROW_INSET TEXT("-exact-grouped-row-inset+readable")
// The metric `text` names, written `-exact-<name>` exactly: a compiler wrote it, so it has no
// other spelling. Only a `style` row has a name a sheet can write.
const struct metric *metrics_named(struct slice text);
// A metric's value in a column.
struct metric_value metrics_value(const struct metric *metric, enum metrics_column column);
// A `length` metric in `column`, in pixels: `index` is its place in `METRICS` (`metric::*`), `em`
// the font size of the control it is read for and `rem` the root's. `None` where the column has
// no value.
struct f32_option metrics_length_in(size_t index, enum metrics_column column, float em, float rem);
// Index into a 4-column text-style weight/leading table (`[Web, Ios, Mac, Neutral]`).
size_t metrics_column_index(enum metrics_column column);
// The size of text style `id` where the root font size is `root`: the schema's ramp read at
// `root` (LLP 1115 D3).
float metrics_text_style_size(uint8_t id, float root);
// A ramp of sizes, one per `TEXT_STYLE_BODIES` body size, read where the root font size is
// `root`: between two body sizes it interpolates; below the first or above the last, the nearest
// size scales with the root.
float metrics_ramp(struct f32_list sizes, float root);
// Packed RGBA (`#eeeeeeff`) used when an `inset` or `outset` border side has `currentcolor`
// (Blink's `colorIncludingFallback` base).
enum : uint32_t { INSET_CURRENT_RGBA = 4008636159u };
// A color role by id; `None` past the generated `crate::COLOR_ROLES` table.
const struct color_role *metrics_role_of(uint8_t id);
// ---- kernel/schema/src/node.rs -----------------------------------------------------------------

// Whether `SetChildren` may target this type. A `Text` holds only inline runs (its `Text`
// children), which are measured with it, never laid out. A `Canvas` holds children laid out in
// its box — the web's `layoutsubtree` — that never size it (LLP 1014 D1). A `Control` holds a
// `select`'s options, which a closed select never lays out (LLP 1069.001 D2), or a native
// button's title and image, its face (LLP 1069.011 D5).
bool generated_node_type_can_hold_children(enum generated_node_type self);
// Whether the node is measured by the text measurer.
bool generated_node_type_is_text_leaf(enum generated_node_type self);
// Whether the node is a scroll container by default (overflow on its block axis is `scroll`
// unless the producer says otherwise).
bool generated_node_type_scrolls_by_default(enum generated_node_type self);
// Whether the node describes the document rather than drawing in it (`head`, LLP 1048.003 D1): it
// takes no space, whatever its rows say, and holds no children.
bool generated_node_type_is_metadata(enum generated_node_type self);
// An element inside an `svg`: `g` or a shape (LLP 1055 D3). Never laid out as a box.
bool generated_node_type_is_svg_element(enum generated_node_type self);
// A shape that draws a path.
bool generated_node_type_is_svg_shape(enum generated_node_type self);
// The SVG element name.
struct slice_option generated_node_type_svg_tag(enum generated_node_type self);
// Grammar descriptor `(is_list, keywords)` for SVG attribute-only lengths covered by LLP 1055.000
// D4 and D11; `None` for every other property.
struct bool_slice_list_pair_option generated_prop_id_svg_attribute_length_spec(enum generated_prop_id self);
// ---- kernel/schema/src/paint_order.rs ----------------------------------------------------------

// Authored `z-index` is clamped to this. The values above it are reserved for the host: the
// Arrange lift on every host and, on the web, the development tools (§3.7).
enum : int32_t { Z_MAX = 2147483645 };
// It paints at level 0 when it is not in flow: positioned with no non-zero `z`, or stacking with
// `z` 0 or none.
bool paint_order_own_level0(struct paint_order_own self);
bool paint_order_own_traps(struct paint_order_own self, bool isolated);
// What `child` contributes to its parent's potentials.
struct potentials paint_order_contribution(struct child child);
// Which of a parent's children the web isolates, left to right (§2.3): (z) a non-stacking child
// that lets a non-zero `z-index` escape; (a) a static, non-stacking child that lets something at
// level 0 escape, after a sibling that is positioned, stacks, is isolated or leaks; (b) a static,
// non-stacking child after a sibling that leaks.
struct bool_list paint_order_decide(struct paint_order_own_potentials_pair_list children);
// A child's place among its siblings (§2.4), as an integer twice the rank: a non-zero `z` is
// `2z`, rank ½ is 1, in flow is 0. Lossless, and the encoding the Apple batch carries.
int64_t paint_order_rank(struct paint_order_own own, bool isolated);
// Each child's answer when none has an `order`.
struct paint_order_placed_list paint_order_place(struct paint_order_own_potentials_pair_list children);
// Each child's answer when `order` places some of them. Within a stacking level, siblings paint
// in order-modified document order (CSS Display 3, "Display Order"). Numbering the distinct pairs
// of level and `order` keeps one rank for a host to sort by. A child in flow with no `order`
// stays at 0, and none has level 0's 1. As in `rank`, a rank from a `z-index` is even. The others
// are odd, so a host can tell a raised panel from an item.
struct paint_order_placed_list paint_order_place_by_order(struct paint_order_own_potentials_pair_list children);
// Whether the platform button paints a stacking context for its look and state.
bool paint_order_button_policy(struct slice style, bool disabled);
// ---- kernel/schema/src/rotation.rs -------------------------------------------------------------

// An angle in degrees: `deg`, `rad`, `grad`, `turn`, or a bare number.
struct f32_option rotation_angle(struct slice word);
// Parse an axis and an angle in degrees. A bare angle rotates around z.
struct f32_x3_f32_pair_option rotation_parse(struct slice text);
// ---- kernel/schema/src/safe_area.rs ------------------------------------------------------------

// Read an ignore list. An omitted region selects both, an omitted edge all.
struct ignore_option ignore_parse(struct slice words);
// Physical container edges in the low nibble, then keyboard and alignment.
uint16_t ignore_bits(struct ignore self);
// Legacy bare edge lists apply to the container alone. The newer shorthand always writes an
// explicit region into the plan.
struct ignore_option ignore_from_plan(struct slice value);
// Decode a validated policy without changing legacy edge lists.
struct safe_area_policy_option safe_area_policy_from_plan(struct slice value, float auto_);
// Signed physical lengths at layout precision. Never truncate an overflowing edge.
struct i16_x4_option safe_area_additional(struct slice value);
// Nonnegative physical lengths in layout units. A reservation cannot depend on its own observed
// depth.
struct u16_x4_option safe_area_padding(struct slice value, float auto_);
// The per-port properties that share the native inset writer (LLP 1123 D14).
extern const struct generated_prop_id_list SCROLL_PROPERTIES;
// Per-view margin inputs. Physical and directional declarations are alternatives.
extern const struct generated_prop_id_list MARGIN_PROPERTIES;
// Parse the same language for literal declarations and reactive updates.
struct inset_value_option safe_area_inset_value(enum generated_prop_id prop, struct slice value);
struct f32_x4_option safe_area_lengths(struct slice value, bool points, struct f32_option auto_);
// ---- kernel/schema/src/scale.rs ----------------------------------------------------------------

// The horizontal and vertical factors. One factor sets both axes. Each is a number or a
// percentage.
struct f32_x2_option scale_parse(struct slice text);
// ---- kernel/schema/src/scroll_edge.rs ----------------------------------------------------------

// A uniform effect or a comma-separated list of edge sets ending in a style. An automatic edge is
// absent from both sets. A logical automatic beside a styled physical side would lose its
// precedence, so refuse that pair.
struct u16_option scroll_edge_effect_parse_style(struct slice text);
// Unpack the validated uniform effect, soft edges and hard edges for the presenter.
struct u32_u32_u32_triple scroll_edge_effect_unpack_style(uint16_t code);
// ---- kernel/schema/src/spacing.rs --------------------------------------------------------------

// The word that asks for them: `gap="-exact-system" padding="-exact-system"`.
#define SPACING_NAME TEXT("-exact-system")
// `.padding()` on each side, in points.
#define SPACING_PADDING 16.0
// Between two boxes that are not text, and between any two boxes of a row, in points.
#define BETWEEN_BOXES 8.0f
// The edge of a row that shows this one beside `other`, in either order: its largest text
// decides, and of two texts of one size the one with a text style.
struct spacing_edge spacing_edge_beside(struct spacing_edge self, struct spacing_edge other);
// The system font of iOS.
extern const struct spacing_face SPACING_IOS;
// The system font of macOS.
extern const struct spacing_face MACOS;
float spacing_face_height(struct spacing_face self, float size);
// The points between a box and the one below it, at `scale` pixels to a point. Text is measured
// from its ascent and its descent.
float spacing_face_distance(struct spacing_face self, struct spacing_edge above, struct spacing_edge below, float scale);
// What a line of a text style has on each side beyond the height that SwiftUI gives it.
float spacing_face_half_leading(struct spacing_face self, struct spacing_edge edge, float scale);
// ---- kernel/schema/src/symbols.rs --------------------------------------------------------------

// The Apple image key a `symbol:` role draws: an `sf/<name>`'s own name, a token's SF Symbol or
// baked template key (LLP 1121 D10), or a portable role's Apple name; "" for a role with none,
// which draws no glyph. A role is read by any of its spellings, as the compiler reads a literal
// source: a computed `symbol:house` or `symbol:gear` draws what the literal would.
struct slice symbols_apple_symbol_name(struct slice role);
// The image source that stands for the system's spinner in a native button. The words that say
// what the button waits for can follow it after a `|`.
#define BUTTON_SPINNER TEXT("symbol:sf/-exact-progress")
// The portable role `name` spells (itself, Apple's name for it or a table alias), or `name` as
// given when it spells none.
struct slice symbols_portable_role(struct slice name);
// The marker an even-odd icon's path starts with (stage 14 C2).
#define SYMBOLS_ICON_EVEN_ODD TEXT("evenodd:")
// The icon a name after `symbol:` is, when it is one.
struct symbols_icon_option symbols_icon_parse(struct slice name);
// The icon a plan `icons` row is, from its fields as stored (its path with its rule's marker, as
// in the source form): what every reader of the table builds. `None` for a rule it doesn't know,
// a marker with no path (or only whitespace), or a second `:` after the marker.
struct symbols_icon_option symbols_icon_of_row(struct slice sf, struct slice view_box, struct slice path, struct slice svg);
// The source form a host reads, after `symbol:` (as the build writes a literal, and the runner a
// computed source from a row).
struct slice symbols_icon_form(const struct symbols_icon *self);
// `symbol_path` for a host that draws `set`'s shapes: a role that set draws as its own takes that
// shape, by any of its spellings, as the lowering reads a literal (`sf/chevron.backward` is
// `back`). An icon token is the author's own image and draws as written.
struct symbol_path_option symbols_symbol_path_in(struct slice name, enum symbol_set set);
// ---- kernel/schema/src/text.rs -----------------------------------------------------------------

// A definite viewport.
struct text_offer text_offer_definite(float width, float height);
// The text an inline box's run carries: OBJECT REPLACEMENT CHARACTER, as an `NSTextAttachment`
// stands in an attributed string.
#define INLINE_BOX_TEXT TEXT("￼")
// The longest tag that is kept whole: `ca-valencia` or `zh-cmn-Hans`.
enum : size_t { TEXT_LANGUAGE_ROOM = 11 };
// The language that a `lang` attribute names. A value that is no tag names none.
struct text_language text_language_parse(struct slice tag);
// The tag, or an empty string for an unspecified language.
struct slice text_language_tag(struct text_language self);
// The tag's bytes, followed by zeros.
struct u8_x11 text_language_bytes(struct text_language self);
// The language whose `Self::bytes` these are.
struct text_language text_language_from_bytes(struct u8_x11 bytes);
// The style rows that contribute to a `TextStyle`.
extern const struct generated_style_id_list SCHEMA_TEXT_TEXT_STYLE_ROWS;
// Initial run style matching CSS / schema defaults before any authored rows.
struct schema_text_text_style schema_text_text_style_initial(void);
// Initial paragraph style with `strut` as its strut.
struct paragraph paragraph_initial(struct schema_text_text_style strut);
// Whether it takes no room.
bool inline_edges_is_empty(struct inline_edges self);
// A run of text in `style`.
struct text_run text_run_new(struct slice text, struct schema_text_text_style style);
#endif
