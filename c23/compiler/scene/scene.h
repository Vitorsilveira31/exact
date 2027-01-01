// The scene: one retained description of what is shown, published as typed revisions (LLP
// 1172.023.000). The table owns the records and their readers.
#ifndef COMPILER_SCENE_H
#define COMPILER_SCENE_H
#include "../plan/plan.h"
#include "../schema/schema.h"
#include "side.h"

struct access_set {
    uint32_t node;
    uint32_t position;
    uint32_t size;
    uint32_t rows;
    uint32_t columns;
    uint32_t row;
    uint32_t column;
    uint32_t multiselectable;
    uint32_t role_offset;
    uint32_t role_count;
};

struct exgl_glyph {
    uint16_t gid;
    float x;
    float y;
    float advance;
    uint32_t source_start;
    uint32_t source_end;
};

struct exgl_glyph_list {
    struct exgl_glyph *at;
    uint32_t count, room;
};

struct exgl_run {
    uint32_t face_index;
    uint32_t size_bits;
    uint32_t color_rgba;
    uint8_t decorations;
    struct exgl_glyph_list glyphs;
};

struct exgl_run_list {
    struct exgl_run *at;
    uint32_t count, room;
};

struct exgl_line {
    float origin_x;
    float origin_y;
    float baseline;
    float used;
    float height;
    struct exgl_run_list runs;
};

struct exgl_line_list {
    struct exgl_line *at;
    uint32_t count, room;
};

struct exgl_document {
    uint16_t version;
    bool rtl;
    struct slice source_text;
    struct exgl_line_list lines;
};

struct exgl_fields {
    struct u8_list value;
};

enum wire_easing_kind : uint8_t {
    WIRE_EASING_LINEAR,
    WIRE_EASING_EASE,
    WIRE_EASING_EASE_IN,
    WIRE_EASING_EASE_OUT,
    WIRE_EASING_EASE_IN_OUT,
    WIRE_EASING_CUBIC_BEZIER,
    WIRE_EASING_PIECEWISE_LINEAR,
};
struct wire_easing {
    enum wire_easing_kind kind;
    union {
        struct {
            float x1;
            float y1;
            float x2;
            float y2;
        } cubic_bezier;
        // Piecewise-linear `linear(...)` stops `(input, output)` with inputs sorted in
        // `0..=1`.
        struct f32_f32_pair_list piecewise_linear;
    };
};

struct wire_easing_option {
    bool some;
    struct wire_easing value;
};

struct wire_stop {
    float offset;
    struct wire_easing_option easing;
    struct f32_option opacity;
    struct f32_x4_option translate;
    // Factors for the width and the height.
    struct f32_x2_option scale;
    struct f32_option rotate;
    struct u32_x2_option background;
};

struct wire_stop_list {
    struct wire_stop *at;
    uint32_t count, room;
};

struct wire_anim {
    struct slice name;
    float duration_ms;
    float delay_ms;
    float iterations;
    bool infinite;
    bool paused;
    uint8_t direction;
    uint8_t fill_mode;
    struct wire_easing easing;
    struct wire_stop_list stops;
};

struct wire_timeline {
    uint32_t source;
    uint32_t consumer;
    bool horizontal;
    // The source is the node's own translation under a gesture, not a scroll offset.
    bool drag;
    uint8_t percent_mask;
    struct f32_x2 range;
    struct u32_list scope;
};

struct wire_cursor {
    struct u8_list first;
    size_t second;
};

struct wire_anim_list {
    struct wire_anim *at;
    uint32_t count, room;
};

struct wire_timeline_option {
    bool some;
    struct wire_timeline value;
};

struct wire_motion {
    struct wire_anim_list enter;
    struct wire_anim_list exit;
    struct wire_timeline_option timeline;
};

enum tier : uint8_t {
    TIER_NOTHING = 0,
    TIER_LAYER = 1,
    TIER_VIEW = 2,
};

enum scene_role : uint8_t {
    SCENE_ROLE_NONE = 0,
    SCENE_ROLE_TEXT = 1,
    SCENE_ROLE_HEADING = 2,
    SCENE_ROLE_BUTTON = 3,
    SCENE_ROLE_TEXTBOX = 4,
    SCENE_ROLE_LIST = 5,
    SCENE_ROLE_IMAGE = 6,
    SCENE_ROLE_ALERT = 7,
    SCENE_ROLE_ALERTDIALOG = 8,
    SCENE_ROLE_APPLICATION = 9,
    SCENE_ROLE_ARTICLE = 10,
    SCENE_ROLE_BANNER = 11,
    SCENE_ROLE_BLOCKQUOTE = 12,
    SCENE_ROLE_CAPTION = 13,
    SCENE_ROLE_CELL = 14,
    SCENE_ROLE_CHECKBOX = 15,
    SCENE_ROLE_CODE = 16,
    SCENE_ROLE_COLUMNHEADER = 17,
    SCENE_ROLE_COMBOBOX = 18,
    SCENE_ROLE_COMMENT = 19,
    SCENE_ROLE_COMPLEMENTARY = 20,
    SCENE_ROLE_CONTENTINFO = 21,
    SCENE_ROLE_DEFINITION = 22,
    SCENE_ROLE_DELETION = 23,
    SCENE_ROLE_DIALOG = 24,
    SCENE_ROLE_DIRECTORY = 25,
    SCENE_ROLE_DOCUMENT = 26,
    SCENE_ROLE_EMPHASIS = 27,
    SCENE_ROLE_FEED = 28,
    SCENE_ROLE_FIGURE = 29,
    SCENE_ROLE_FORM = 30,
    SCENE_ROLE_GENERIC = 31,
    SCENE_ROLE_GRAPHICS_DOCUMENT = 32,
    SCENE_ROLE_GRAPHICS_OBJECT = 33,
    SCENE_ROLE_GRAPHICS_SYMBOL = 34,
    SCENE_ROLE_GRID = 35,
    SCENE_ROLE_GRIDCELL = 36,
    SCENE_ROLE_GROUP = 37,
    SCENE_ROLE_INSERTION = 38,
    SCENE_ROLE_LINK = 39,
    SCENE_ROLE_LISTBOX = 40,
    SCENE_ROLE_LISTITEM = 41,
    SCENE_ROLE_LOG = 42,
    SCENE_ROLE_MAIN = 43,
    SCENE_ROLE_MARK = 44,
    SCENE_ROLE_MARQUEE = 45,
    SCENE_ROLE_MATH = 46,
    SCENE_ROLE_MENU = 47,
    SCENE_ROLE_MENUBAR = 48,
    SCENE_ROLE_MENUITEM = 49,
    SCENE_ROLE_MENUITEMCHECKBOX = 50,
    SCENE_ROLE_MENUITEMRADIO = 51,
    SCENE_ROLE_METER = 52,
    SCENE_ROLE_NAVIGATION = 53,
    SCENE_ROLE_NOTE = 54,
    SCENE_ROLE_OPTION = 55,
    SCENE_ROLE_PARAGRAPH = 56,
    SCENE_ROLE_PROGRESSBAR = 57,
    SCENE_ROLE_RADIO = 58,
    SCENE_ROLE_RADIOGROUP = 59,
    SCENE_ROLE_REGION = 60,
    SCENE_ROLE_ROW = 61,
    SCENE_ROLE_ROWGROUP = 62,
    SCENE_ROLE_ROWHEADER = 63,
    SCENE_ROLE_SCROLLBAR = 64,
    SCENE_ROLE_SEARCH = 65,
    SCENE_ROLE_SEARCHBOX = 66,
    SCENE_ROLE_SECTIONFOOTER = 67,
    SCENE_ROLE_SECTIONHEADER = 68,
    SCENE_ROLE_SEPARATOR = 69,
    SCENE_ROLE_SLIDER = 70,
    SCENE_ROLE_SPINBUTTON = 71,
    SCENE_ROLE_STATUS = 72,
    SCENE_ROLE_STRONG = 73,
    SCENE_ROLE_SUBSCRIPT = 74,
    SCENE_ROLE_SUGGESTION = 75,
    SCENE_ROLE_SUPERSCRIPT = 76,
    SCENE_ROLE_SWITCH = 77,
    SCENE_ROLE_TAB = 78,
    SCENE_ROLE_TABLE = 79,
    SCENE_ROLE_TABLIST = 80,
    SCENE_ROLE_TABPANEL = 81,
    SCENE_ROLE_TERM = 82,
    SCENE_ROLE_TIME = 83,
    SCENE_ROLE_TIMER = 84,
    SCENE_ROLE_TOOLBAR = 85,
    SCENE_ROLE_TOOLTIP = 86,
    SCENE_ROLE_TREE = 87,
    SCENE_ROLE_TREEGRID = 88,
    SCENE_ROLE_TREEITEM = 89,
};

enum scene_presentation : uint8_t {
    SCENE_PRESENTATION_PUSH = 0,
    SCENE_PRESENTATION_SHEET = 1,
    SCENE_PRESENTATION_FULL_SCREEN = 2,
    SCENE_PRESENTATION_MODAL_ON_COMPACT = 3,
    SCENE_PRESENTATION_INSPECTOR = 4,
};

enum host : uint8_t {
    HOST_UIKIT = 0,
    HOST_PAINTED = 1,
    HOST_APPKIT = 2,
};

enum scene_kind : uint8_t {
    SCENE_KIND_BOX,
    SCENE_KIND_TEXT,
    SCENE_KIND_PRESSABLE,
    SCENE_KIND_BUTTON,
    SCENE_KIND_COLOR,
    SCENE_KIND_FIELD,
    SCENE_KIND_SCROLL,
#if EXACT_CANVAS_IMAGES
    SCENE_KIND_IMAGE,
#endif
    SCENE_KIND_SVG,
    SCENE_KIND_SVG_PART,
    SCENE_KIND_CHECKBOX,
    SCENE_KIND_SWITCH,
    SCENE_KIND_RADIO,
    SCENE_KIND_SELECT,
    SCENE_KIND_RANGE,
    SCENE_KIND_STEPPER,
    SCENE_KIND_FILE,
    SCENE_KIND_DATE,
    SCENE_KIND_TIME,
    SCENE_KIND_DATE_TIME_LOCAL,
    SCENE_KIND_PROGRESS,
    SCENE_KIND_NATIVE_VIEW,
    SCENE_KIND_CANVAS,
    SCENE_KIND_WEB_VIEW,
    SCENE_KIND_VIDEO,
    SCENE_KIND_HEAD,
};

enum scene_table : uint8_t {
    SCENE_TABLE_NODE,
    SCENE_TABLE_TEXT,
    SCENE_TABLE_LABEL,
    SCENE_TABLE_AUTHORED,
    SCENE_TABLE_FONT,
    SCENE_TABLE_SLOP,
    SCENE_TABLE_ENTRY,
    SCENE_TABLE_SITE,
    SCENE_TABLE_PAINT,
    SCENE_TABLE_PAINT_ORDER,
    SCENE_TABLE_TEXT_COLOUR,
    SCENE_TABLE_CLIP_RECT,
    SCENE_TABLE_HEADING,
    SCENE_TABLE_TEXT_STYLE,
#if EXACT_CANVAS_IMAGES
    SCENE_TABLE_IMAGE_SOURCE,
    SCENE_TABLE_IMAGE_STYLE,
#endif
#if EXACT_NATIVE
    SCENE_TABLE_FIELD_HINTS,
    SCENE_TABLE_DIALOG,
    SCENE_TABLE_DIALOG_PART,
    SCENE_TABLE_INVOCATION,
    SCENE_TABLE_EFFECT,
    SCENE_TABLE_SNAP_PORT,
    SCENE_TABLE_SNAP_AREA,
    SCENE_TABLE_HREF,
    SCENE_TABLE_GESTURE,
    SCENE_TABLE_REORDER,
    SCENE_TABLE_CHROME,
    SCENE_TABLE_CHROME_ITEM,
    SCENE_TABLE_VIEWPORT_FIT,
    SCENE_TABLE_COVERED,
    SCENE_TABLE_VIDEO_MEDIA,
    SCENE_TABLE_NATIVE_VIEW_DATA,
    SCENE_TABLE_MATERIAL,
    SCENE_TABLE_TAB_BAR,
    SCENE_TABLE_TAB_BAR_ACCESSORY,
    SCENE_TABLE_TAB_BAR_ITEM,
    SCENE_TABLE_BOX_SHADOW,
    SCENE_TABLE_TRANSFORM,
    SCENE_TABLE_MENU_COMMAND,
    SCENE_TABLE_FORM_CONTROL,
#endif
#if EXACT_NATIVE || EXACT_SHORTCUTS
    SCENE_TABLE_SHORTCUT,
#endif
#if EXACT_NATIVE
    SCENE_TABLE_CONTEXT_MENU,
#endif
#if EXACT_SCENE_ADMISSION
    SCENE_TABLE_DOCUMENT_TITLE,
    SCENE_TABLE_COLOUR_SCOPE,
#endif
#if EXACT_VECTORS
    SCENE_TABLE_VECTOR_PAINT,
#endif
    SCENE_TABLE_SCROLL_EXTENT,
#if EXACT_TIER2_TEXT
    SCENE_TABLE_GLYPH_LINES,
#endif
#if EXACT_NATIVE
    SCENE_TABLE_FIELD_INSETS,
    SCENE_TABLE_WEB_VIEW_SOURCE,
#endif
#if EXACT_NATIVE || EXACT_ADVISORY
    SCENE_TABLE_ADVISORY_TITLE,
#endif
#if EXACT_NATIVE
    SCENE_TABLE_POINTER_TARGET,
    SCENE_TABLE_DRAG_OFFER,
    SCENE_TABLE_DROP_TARGET,
    SCENE_TABLE_PRESS_CUE,
    SCENE_TABLE_FOREGROUND_BLUR,
    SCENE_TABLE_SCROLL_EDGE,
    SCENE_TABLE_REFRESH,
    SCENE_TABLE_PRESS_FEEDBACK,
    SCENE_TABLE_KEYFRAME_ANIM,
    SCENE_TABLE_LINEAR_GRADIENT,
    SCENE_TABLE_TEXT_SELECTION,
    SCENE_TABLE_KEYBOARD_HINTS,
    SCENE_TABLE_SCROLL_PLACEMENT,
#endif
    SCENE_TABLE_BORDER_PATTERN,
#if EXACT_NATIVE
    SCENE_TABLE_SYSTEM_BARS,
    SCENE_TABLE_SCROLL_POLICY,
    SCENE_TABLE_VIEW_MARGINS,
    SCENE_TABLE_CONTROLLER_MARGINS,
    SCENE_TABLE_SCROLL_POSITION,
#endif
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
    SCENE_TABLE_MARKDOWN_RUNS,
#endif
#if EXACT_AUDIO
    SCENE_TABLE_AUDIO_PLAYBACK,
#endif
#if EXACT_HATCHES
    SCENE_TABLE_HATCH,
#endif
#if EXACT_NATIVE
    SCENE_TABLE_PARAGRAPH_LINKS,
    SCENE_TABLE_BUTTON_FACE,
#endif
#if EXACT_FIELD_DECORATIONS
    SCENE_TABLE_FIELD_DECORATIONS,
#endif
#if EXACT_NATIVE
    SCENE_TABLE_ROUTE_SOURCE,
    SCENE_TABLE_ACCESS_ACTIONS,
    SCENE_TABLE_ACCESS_DETAILS,
#endif
#if EXACT_ACCESS_SETS
    SCENE_TABLE_ACCESS_SET,
#endif
#if EXACT_SCENE_COLOURS
    SCENE_TABLE_COLOUR_ROLES,
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
    SCENE_TABLE_ROW_TEMPLATE,
    SCENE_TABLE_RUNTIME_VECTOR,
    SCENE_TABLE_VECTOR_HIT_TARGET,
#endif
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
    SCENE_TABLE_TEXT_LANGUAGE,
#endif
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
    SCENE_TABLE_SCROLL_CLIP,
#endif
#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
    SCENE_TABLE_HOVER_FEEDBACK,
#endif
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
    SCENE_TABLE_SCROLL_ZOOM,
#endif
};

enum scene_phase : uint8_t {
    SCENE_PHASE_BEGAN = 0,
    SCENE_PHASE_CHANGED = 1,
    SCENE_PHASE_CANCELLED = 2,
    SCENE_PHASE_COMPLETED = 3,
};

enum scene_observed : uint8_t {
    SCENE_OBSERVED_FOCUS,
    SCENE_OBSERVED_COMPOSITION,
    SCENE_OBSERVED_NAVIGATION,
    SCENE_OBSERVED_SCROLL,
    SCENE_OBSERVED_VALUE,
#if EXACT_CANVAS_IMAGES
    SCENE_OBSERVED_NATURAL_SIZE,
#endif
#if EXACT_NATIVE
    SCENE_OBSERVED_PLACEMENT,
#endif
};

enum colour_role : uint32_t {
    COLOUR_ROLE_NONE = 0,
    COLOUR_ROLE_CANVAS = 1,
    COLOUR_ROLE_CANVAS_TEXT = 2,
    COLOUR_ROLE_LINK_TEXT = 3,
    COLOUR_ROLE_GRAY_TEXT = 4,
    COLOUR_ROLE_HIGHLIGHT = 5,
    COLOUR_ROLE_HIGHLIGHT_TEXT = 6,
    COLOUR_ROLE_ACCENT_COLOR = 7,
    COLOUR_ROLE_ACCENT_COLOR_TEXT = 8,
    COLOUR_ROLE_FIELD = 9,
    COLOUR_ROLE_FIELD_TEXT = 10,
    COLOUR_ROLE_BUTTON_FACE = 11,
    COLOUR_ROLE_BUTTON_TEXT = 12,
    COLOUR_ROLE_LABEL = 13,
    COLOUR_ROLE_SECONDARY_LABEL = 14,
    COLOUR_ROLE_TERTIARY_LABEL = 15,
    COLOUR_ROLE_QUATERNARY_LABEL = 16,
    COLOUR_ROLE_PLACEHOLDER = 17,
    COLOUR_ROLE_SEPARATOR = 18,
    COLOUR_ROLE_OPAQUE_SEPARATOR = 19,
    COLOUR_ROLE_LINK = 20,
    COLOUR_ROLE_BACKGROUND = 21,
    COLOUR_ROLE_SECONDARY_BACKGROUND = 22,
    COLOUR_ROLE_TERTIARY_BACKGROUND = 23,
    COLOUR_ROLE_GROUPED_BACKGROUND = 24,
    COLOUR_ROLE_SECONDARY_GROUPED_BACKGROUND = 25,
    COLOUR_ROLE_TERTIARY_GROUPED_BACKGROUND = 26,
    COLOUR_ROLE_FILL = 27,
    COLOUR_ROLE_SECONDARY_FILL = 28,
    COLOUR_ROLE_TERTIARY_FILL = 29,
    COLOUR_ROLE_QUATERNARY_FILL = 30,
    COLOUR_ROLE_SYSTEM_RED = 31,
    COLOUR_ROLE_SYSTEM_ORANGE = 32,
    COLOUR_ROLE_SYSTEM_YELLOW = 33,
    COLOUR_ROLE_SYSTEM_GREEN = 34,
    COLOUR_ROLE_SYSTEM_MINT = 35,
    COLOUR_ROLE_SYSTEM_TEAL = 36,
    COLOUR_ROLE_SYSTEM_CYAN = 37,
    COLOUR_ROLE_SYSTEM_BLUE = 38,
    COLOUR_ROLE_SYSTEM_INDIGO = 39,
    COLOUR_ROLE_SYSTEM_PURPLE = 40,
    COLOUR_ROLE_SYSTEM_PINK = 41,
    COLOUR_ROLE_SYSTEM_BROWN = 42,
    COLOUR_ROLE_SYSTEM_GRAY = 43,
    COLOUR_ROLE_SYMBOL = 44,
};

enum kernel_border_style : uint8_t {
    KERNEL_BORDER_STYLE_NONE = 0,
    KERNEL_BORDER_STYLE_HIDDEN = 1,
    KERNEL_BORDER_STYLE_SOLID = 2,
    KERNEL_BORDER_STYLE_INSET = 3,
    KERNEL_BORDER_STYLE_DOTTED = 4,
    KERNEL_BORDER_STYLE_DASHED = 5,
};

enum native_event : uint8_t {
    NATIVE_EVENT_ACTIVATE = 0,
    NATIVE_EVENT_CLOSE = 1,
    NATIVE_EVENT_REQUEST_CLOSE = 2,
    NATIVE_EVENT_NAVIGATE = 3,
    NATIVE_EVENT_FOCUS = 4,
    NATIVE_EVENT_BLUR = 5,
    NATIVE_EVENT_KEY = 6,
    NATIVE_EVENT_HOVER_ENTER = 7,
    NATIVE_EVENT_HOVER_LEAVE = 8,
    NATIVE_EVENT_SWIPE_RIGHT = 9,
    NATIVE_EVENT_SWIPE_LEFT = 10,
    NATIVE_EVENT_DETENT_RELEASE = 11,
    NATIVE_EVENT_HEIGHT_RELEASE = 12,
    NATIVE_EVENT_TRANSFORM_RELEASE = 13,
    NATIVE_EVENT_DOUBLE_TAP = 14,
    NATIVE_EVENT_LONG_PRESS = 15,
    NATIVE_EVENT_PAN_RELEASE = 16,
    NATIVE_EVENT_REORDER_DROP = 17,
    NATIVE_EVENT_CONTEXTMENU = 18,
    NATIVE_EVENT_CONTROL_INPUT = 19,
    NATIVE_EVENT_CONTROL_CHANGE = 20,
    NATIVE_EVENT_LOAD = 21,
    NATIVE_EVENT_MESSAGE = 22,
    NATIVE_EVENT_SUBMIT = 23,
    NATIVE_EVENT_TRANSFORM_GEOMETRY = 24,
    NATIVE_EVENT_POINTER_DOWN = 25,
    NATIVE_EVENT_POINTER_MOVE = 26,
    NATIVE_EVENT_POINTER_UP = 27,
    NATIVE_EVENT_REFRESH = 28,
    NATIVE_EVENT_PAN = 29,
    NATIVE_EVENT_DRAG_START = 30,
    NATIVE_EVENT_DRAG_END = 31,
    NATIVE_EVENT_LOCAL_DROP = 32,
    NATIVE_EVENT_LOCAL_ENTER = 33,
    NATIVE_EVENT_LOCAL_OVER = 34,
    NATIVE_EVENT_LOCAL_LEAVE = 35,
    NATIVE_EVENT_LOCAL_DROP_PREVIEWED = 36,
    NATIVE_EVENT_PAN_CANCEL = 37,
    NATIVE_EVENT_IMAGE_ERROR = 38,
    NATIVE_EVENT_INTRINSIC_SIZE = 39,
    NATIVE_EVENT_SCROLL_DRAG_START = 40,
    NATIVE_EVENT_TOGGLE = 41,
#if EXACT_GEOMETRY_OBSERVERS
    NATIVE_EVENT_RESIZE = 42,
    NATIVE_EVENT_INTERSECT = 43,
#endif
    NATIVE_EVENT_SELECTION_CHANGE = 44,
    NATIVE_EVENT_RANGE_REPLACEMENT = 45,
    NATIVE_EVENT_WHEEL = 46,
    NATIVE_EVENT_HISTORY_SWIPE = 47,
    NATIVE_EVENT_FILE_CANCEL = 48,
    NATIVE_EVENT_PASTE = 49,
    NATIVE_EVENT_MARKED_INPUT = 50,
    NATIVE_EVENT_COMPOSITION_END = 51,
    NATIVE_EVENT_PLAY = 52,
    NATIVE_EVENT_PAUSE = 53,
    NATIVE_EVENT_ENDED = 54,
    NATIVE_EVENT_MEDIA_ERROR = 55,
    NATIVE_EVENT_TIME_UPDATE = 56,
    NATIVE_EVENT_DURATION_CHANGE = 57,
    NATIVE_EVENT_PICTURE_ENTER = 58,
    NATIVE_EVENT_PICTURE_LEAVE = 59,
    NATIVE_EVENT_PICTURE_ERROR = 60,
    NATIVE_EVENT_REVEAL_END = 61,
    NATIVE_EVENT_ATOM_PRESS = 62,
    NATIVE_EVENT_RANGE_COMMIT = 63,
    NATIVE_EVENT_COMPOSITION_START = 64,
    NATIVE_EVENT_SCROLL_DRAG_END = 65,
    NATIVE_EVENT_DOCUMENT_SCROLL = 66,
    NATIVE_EVENT_SCROLL_SNAP_CHANGE = 67,
    NATIVE_EVENT_ACCESSIBILITY_FOCUS = 68,
};

struct scene_position {
    uint32_t node;
    float tx;
    float ty;
};

struct scene_gradient_stop {
    float at;
    uint32_t rgba;
};

struct scene_gradient_stop_x16 {
    struct scene_gradient_stop at[16];
};

struct gradient_ramp {
    uint32_t count;
    struct scene_gradient_stop_x16 stops;
};

struct gradient_layer {
    float start_x;
    float start_y;
    float end_x;
    float end_y;
    struct gradient_ramp light;
    struct gradient_ramp dark;
};

struct transition_timing {
    uint32_t curve;
    float duration;
    float delay;
    float stiffness;
    float damping;
    float mass;
    float x1;
    float y1;
    float x2;
    float y2;
};

struct scene_header {
    uint64_t session;
    uint64_t revision;
    uint64_t base;
    uint64_t tables;
    uint32_t schema;
    uint32_t generation;
    uint32_t whole;
    uint32_t roots;
};

struct removal {
    uint64_t key;
    uint32_t table;
};

struct scene_target {
    uint64_t revision;
    uint32_t node;
    uint32_t generation;
};

struct scene_observation {
    uint64_t session;
    uint64_t revision;
    uint32_t generation;
    uint32_t node;
    uint32_t node_generation;
    uint32_t interaction;
    uint32_t kind;
    uint32_t phase;
    uint32_t value_offset;
    uint32_t value_count;
};

struct acknowledgement {
    uint64_t session;
    uint64_t revision;
    uint32_t generation;
};

struct scene_metrics {
    float width;
    float height;
    float baseline;
};

struct resolved_style {
    float size;
    uint32_t weight;
    uint32_t slant;
    float stretch;
    uint32_t optical;
    uint32_t family;
    uint32_t line_height_set;
    float line_height;
    float spacing;
    uint32_t numeric;
    uint32_t ligatures;
    uint32_t bold;
    uint32_t variations_offset;
    uint32_t variations_count;
    uint32_t features_offset;
    uint32_t features_count;
};

struct measure_run {
    struct resolved_style style;
    uint32_t text_offset;
    uint32_t text_count;
};

struct measure_paragraph {
    struct resolved_style strut;
    uint32_t markup;
    uint32_t direction;
    uint32_t alignment;
    uint32_t clamp;
    uint32_t overflow;
    uint32_t wrap;
    uint32_t whitespace;
    uint32_t wrap_style;
    float indent;
    uint32_t hyphens;
    uint32_t trim;
    uint32_t edge;
    uint32_t field;
};

struct natural_image_size {
    uint64_t session;
    uint64_t revision;
    uint32_t node;
    uint32_t generation;
    float width;
    float height;
    uint32_t source_offset;
    uint32_t source_count;
};

struct replace {
    uint32_t node;
    uint32_t from;
};

struct native_decision {
    uint64_t request;
    uint32_t node;
    uint32_t generation;
    uint32_t allowed;
};

struct scene_node {
    uint32_t node;
    uint32_t generation;
    uint32_t kind;
    uint32_t flags;
    float x;
    float y;
    float width;
    float height;
    uint32_t children_offset;
    uint32_t children_count;
};

struct scene_text {
    uint32_t node;
    uint32_t text_offset;
    uint32_t text_count;
#if EXACT_NATIVE
    uint32_t selectable;
#endif
};

struct scene_label {
    uint32_t node;
    uint32_t label_offset;
    uint32_t label_count;
};

struct scene_authored {
    uint32_t node;
    uint32_t role;
    uint32_t state;
    uint32_t value;
};

struct scene_font {
    uint32_t node;
    float size;
};

struct slop {
    uint32_t node;
    float top;
    float right;
    float bottom;
    float left;
};

struct scene_entry {
    uint64_t visit;
    uint32_t node;
    uint32_t outlet;
    uint32_t order;
    uint32_t presentation;
    uint32_t url_offset;
    uint32_t url_count;
    uint32_t route;
    uint32_t modal_group;
    uint32_t column;
    uint32_t presented_stack;
#if EXACT_NATIVE
    uint32_t back_withheld;
#endif
};

struct scene_site {
    uint32_t node;
    uint32_t site;
#if EXACT_NATIVE
    uint32_t grouped_edges;
#endif
#if EXACT_GEOMETRY_OBSERVERS && EXACT_NATIVE
    uint32_t resize;
    uint32_t intersect;
    uint32_t observer_root;
    uint32_t margin_percent;
    struct f32_x4 margin;
    float content_x;
    float content_y;
    float content_width;
    float content_height;
#endif
};

struct scene_paint {
    uint32_t node;
    uint32_t background_light;
    uint32_t background_dark;
    float top;
    uint32_t top_light;
    uint32_t top_dark;
    float right;
    uint32_t right_light;
    uint32_t right_dark;
    float bottom;
    uint32_t bottom_light;
    uint32_t bottom_dark;
    float left;
    uint32_t left_light;
    uint32_t left_dark;
    float top_left_x;
    float top_left_y;
    float top_right_x;
    float top_right_y;
    float bottom_right_x;
    float bottom_right_y;
    float bottom_left_x;
    float bottom_left_y;
};

struct scene_paint_order {
    uint32_t node;
    int64_t rank;
    uint32_t isolated;
    uint32_t policy;
};

struct text_colour {
    uint32_t node;
    uint32_t light;
    uint32_t dark;
};

struct clip_rect {
    uint32_t node;
    float x;
    float y;
    float width;
    float height;
};

struct heading {
    uint32_t node;
    uint32_t level;
    float size;
    uint32_t weight;
};

struct scene_text_style {
    uint32_t node;
    uint32_t weight;
    uint32_t alignment;
    uint32_t own_weight;
#if EXACT_TYPOGRAPHY
    uint32_t line_height_set;
    float line_height;
    float baseline;
    uint32_t clamp;
    uint32_t overflow;
    uint32_t whitespace;
    float spacing;
    uint32_t slant;
    uint32_t numeric;
    uint32_t decoration;
    uint32_t direction;
    uint32_t family;
    uint32_t hyphens;
    uint32_t trim;
    uint32_t edge;
#endif
};

struct image_source {
    uint32_t node;
    uint32_t kind;
    uint32_t source_offset;
    uint32_t source_count;
};

struct image_style {
    uint32_t node;
    uint32_t fit;
    uint32_t extend;
    uint32_t tint;
    uint32_t light;
    uint32_t dark;
    uint32_t symbol_ink;
    uint32_t symbol_rendering;
    uint32_t palette_count;
    uint32_t palette_1_light;
    uint32_t palette_1_dark;
    uint32_t palette_1_role;
    uint32_t palette_2_light;
    uint32_t palette_2_dark;
    uint32_t palette_2_role;
    uint32_t palette_3_light;
    uint32_t palette_3_dark;
    uint32_t palette_3_role;
};

struct field_hints {
    uint32_t node;
    uint32_t capitalization;
    uint32_t keyboard;
    uint32_t returnkey;
    uint32_t content;
    uint32_t correction_off;
    uint32_t spelling_off;
    uint32_t multiple;
    uint32_t markdown;
    uint32_t editor_events;
    uint32_t content_sizing;
    uint32_t substitutions_off;
    uint32_t search;
    uint32_t secure;
    uint32_t coloured;
    uint32_t light;
    uint32_t dark;
    float scroll_margin_top;
    float scroll_margin_bottom;
    uint32_t max_length_plus_one;
    uint32_t placeholder_offset;
    uint32_t placeholder_count;
};

struct scene_dialog {
    uint32_t node;
    uint32_t kind;
    uint32_t commanded;
    uint32_t closedby;
    uint32_t has_detents;
    uint32_t grabber;
    uint32_t title_or_detents_offset;
    uint32_t title_or_detents_count;
#if EXACT_POPOVER_SIDE
    uint32_t side;
#endif
};

struct dialog_part {
    uint32_t node;
    uint32_t owner;
    uint32_t part;
    uint32_t style;
    uint32_t preferred;
};

struct scene_invocation {
    uint32_t node;
    uint32_t target;
    uint32_t command;
    uint32_t menu_order;
#if EXACT_INTEREST
    uint32_t interest;
#endif
};

struct scene_effect {
    uint32_t node;
    float opacity;
    uint32_t interactive;
    uint32_t disabled_styled;
};

struct snap_port {
    uint32_t node;
    uint32_t axes;
    uint32_t mandatory;
    float padding_top;
    float padding_right;
    float padding_bottom;
    float padding_left;
};

struct snap_area {
    uint32_t node;
    uint32_t owner;
    uint32_t stop_always;
    uint32_t x_align;
    uint32_t y_align;
    float x;
    float y;
    float width;
    float height;
};

struct scene_href {
    uint32_t node;
    uint32_t external;
    uint32_t springload;
    uint32_t destination_offset;
    uint32_t destination_count;
};

struct gesture {
    uint32_t node;
    uint32_t style_mask;
    float tx;
    float ty;
    float scale;
    float rotate;
    float opacity;
    float height;
    uint32_t target_depth;
    uint32_t spec_offset;
    uint32_t spec_count;
};

struct reorder {
    uint32_t node;
    uint32_t role;
    uint32_t parent_list;
    uint32_t row_node;
    uint32_t flags;
    uint32_t index;
    uint32_t id_len;
    float first_y;
    uint32_t text_offset;
    uint32_t text_count;
};

struct chrome {
    uint32_t node;
    uint32_t bar;
    uint32_t mode;
    uint32_t title_mode;
    uint32_t scroll;
    uint32_t header;
    uint32_t back;
    uint32_t title_weight;
    uint32_t subtitle;
    uint32_t implicit_backgrounds;
    uint32_t selected_detent;
    uint32_t detent_request;
    uint32_t sheet_grabber;
    uint32_t title_offset;
    uint32_t title_count;
};

struct chrome_item {
    uint32_t node;
    uint32_t route;
    uint32_t header;
    uint32_t ordinal;
    uint32_t flags;
    uint32_t results;
    uint32_t spec_offset;
    uint32_t spec_count;
};

struct viewport_fit {
    uint32_t node;
    uint32_t cover;
};

struct scene_covered {
    uint32_t node;
    uint32_t whole;
};

struct video_media {
    uint32_t node;
    uint32_t flags;
    uint32_t fit;
    float volume;
    float rate;
    float position;
    uint32_t src_offset;
    uint32_t src_count;
};

struct native_view_data {
    uint32_t node;
    uint32_t payload_offset;
    uint32_t payload_count;
};

struct scene_material {
    uint32_t node;
    uint32_t material;
    uint32_t group;
    float group_spacing;
    uint32_t interactive;
    uint32_t tinted;
    uint32_t tint_light;
    uint32_t tint_dark;
    float blur_radius;
};

struct tab_bar {
    uint32_t node;
    uint32_t outlet;
    uint32_t accessory;
    uint32_t hidden;
    uint32_t selected_index;
    uint32_t item_count;
    uint32_t minimize;
    uint32_t adaptive;
};

struct tab_bar_accessory {
    uint32_t node;
    uint32_t bar;
};

struct tab_bar_item {
    uint32_t node;
    uint32_t bar;
    uint32_t ordinal;
    uint32_t flags;
    uint32_t spec_offset;
    uint32_t spec_count;
};

struct scene_box_shadow {
    uint32_t node;
    uint32_t wire_offset;
    uint32_t wire_count;
};

struct transform {
    uint32_t node;
    float tx;
    float ty;
    float tx_pct;
    float ty_pct;
    float tz;
    float scale;
    float scale_y;
    float angle;
    float axis_x;
    float axis_y;
    float axis_z;
    uint32_t continuous;
    uint32_t touch_action;
    uint32_t transitions;
    struct transition_timing scale_timing;
    struct transition_timing opacity_timing;
    struct transition_timing translate_timing;
    struct transition_timing height_timing;
    struct transition_timing layout_timing;
    struct transition_timing rotate_timing;
    struct transition_timing background_timing;
};

struct menu_command {
    uint32_t node;
    uint32_t flags;
    uint32_t spec_offset;
    uint32_t spec_count;
};

struct form_control {
    uint32_t node;
    uint32_t flags;
    float value;
    float min;
    float max;
    float step;
};

struct shortcut {
    uint32_t node;
    uint32_t chords_offset;
    uint32_t chords_count;
};

struct context_menu {
    uint32_t node;
    uint32_t target;
    uint32_t menu_order;
};

struct vector_paint {
    uint32_t node;
    uint32_t site;
    uint32_t current;
    uint32_t light;
    uint32_t dark;
    uint32_t fill;
    uint32_t fill_light;
    uint32_t fill_dark;
    uint32_t stroke;
    uint32_t stroke_light;
    uint32_t stroke_dark;
    float radius;
    float stroke_width;
    float stroke_opacity;
    float dash_offset;
    uint32_t path_offset;
    uint32_t path_count;
};

struct scroll_extent {
    uint32_t node;
    float width;
    float height;
    uint32_t keyboard_dismissal;
    uint32_t report_axis;
#if EXACT_NATIVE
    uint32_t drag_start;
    uint32_t overscroll_y;
#endif
};

struct field_insets {
    uint32_t node;
    float top;
    float right;
    float bottom;
    float left;
};

struct web_view_source {
    uint32_t node;
    uint32_t src_offset;
    uint32_t src_count;
};

struct advisory_title {
    uint32_t node;
    uint32_t text_offset;
    uint32_t text_count;
};

struct pointer_target {
    uint32_t node;
    uint32_t down;
    uint32_t motion;
    uint32_t up;
    uint32_t wheel;
    uint32_t history;
    uint64_t history_visit;
    uint32_t text_offset;
    uint32_t text_count;
};

struct scene_drag_offer {
    uint32_t node;
    uint32_t plain_end;
    uint32_t html_end;
    uint32_t type_end;
    uint32_t data_end;
    uint32_t assets_end;
    uint32_t has_pictures;
    uint32_t drag_start;
    uint32_t drag_end;
    uint32_t lift_shape;
    float lift_inset;
    float lift_radius;
    uint32_t lift_ground;
    uint32_t payload_offset;
    uint32_t payload_count;
};

struct drop_target {
    uint32_t node;
    uint32_t type_end;
    uint32_t drag_enter;
    uint32_t drag_over;
    uint32_t drag_leave;
    uint32_t payload_offset;
    uint32_t payload_count;
};

struct press_cue {
    uint32_t node;
    uint32_t cue;
};

struct foreground_blur {
    uint32_t node;
    float radius;
};

struct scroll_edge {
    uint32_t node;
    uint32_t effect;
    uint32_t soft;
    uint32_t hard;
    uint32_t hidden;
};

struct scene_refresh {
    uint32_t node;
    uint32_t flags;
};

struct press_feedback {
    uint32_t node;
    float opacity;
    float scale;
    uint32_t bg_light;
    uint32_t bg_dark;
    uint32_t flags;
};

struct keyframe_anim {
    uint32_t node;
    uint32_t flags;
    uint32_t wire_offset;
    uint32_t wire_count;
};

struct gradient_layer_x3 {
    struct gradient_layer at[3];
};

struct linear_gradient {
    uint32_t node;
    float start_x;
    float start_y;
    float end_x;
    float end_y;
    struct gradient_ramp light;
    struct gradient_ramp dark;
#if EXACT_BACKGROUND_LAYERS
    uint32_t radial;
    uint32_t above_count;
    struct gradient_layer_x3 above;
#endif
};

struct text_selection {
    uint32_t node;
    uint32_t enabled;
};

struct keyboard_hints {
    uint32_t node;
    uint32_t flags;
    int64_t rank;
#if EXACT_MAC_TYPE_SELECT
    uint32_t type_select_offset;
    uint32_t type_select_count;
#endif
};

struct scroll_placement {
    uint32_t node;
    uint32_t sequence;
    uint32_t input_epoch;
    uint32_t kind;
    uint32_t run;
    float total;
};

struct border_pattern {
    uint32_t node;
    uint32_t styles;
};

struct system_bars {
    uint32_t node;
    uint32_t style;
    uint32_t visibility;
    uint32_t fade;
};

struct scene_scroll_policy {
    uint32_t node;
    uint32_t mode;
    uint32_t indicators;
    float content_top;
    float content_right;
    float content_bottom;
    float content_left;
    float vertical_top;
    float vertical_right;
    float vertical_bottom;
    float vertical_left;
    float horizontal_top;
    float horizontal_right;
    float horizontal_bottom;
    float horizontal_left;
};

struct view_margins {
    uint32_t node;
    uint32_t mode;
    uint32_t preserve;
    uint32_t from_safe_area;
    float top;
    float right_or_leading;
    float bottom;
    float left_or_trailing;
};

struct scene_controller_margins {
    uint32_t node;
    uint32_t minimum;
    uint32_t ignores_bottom;
    float additional_top;
    float additional_right;
    float additional_bottom;
    float additional_left;
};

struct scene_scroll_position {
    uint32_t node;
    uint32_t axes;
    float left;
    float top;
};

struct scene_markdown_runs {
    uint32_t node;
    uint32_t wire_offset;
    uint32_t wire_count;
};

struct audio_playback {
    uint32_t node;
    float volume;
    float rate;
};

struct hatch {
    uint32_t node;
    uint32_t payload_offset;
    uint32_t payload_count;
};

struct paragraph_links {
    uint32_t node;
    uint32_t links_offset;
    uint32_t links_count;
};

struct button_face {
    uint32_t node;
    uint32_t style;
    uint32_t control_size;
    uint32_t image_placement;
    uint32_t flags;
    float image_padding;
    float inset_top;
    float inset_right;
    float inset_bottom;
    float inset_left;
    uint32_t corner_style;
    float corner_radius;
    uint32_t text_align;
    uint32_t line_break;
    uint32_t tint_light;
    uint32_t tint_dark;
};

struct field_decorations {
    uint32_t node;
    uint32_t wire_offset;
    uint32_t wire_count;
};

struct route_source {
    uint32_t node;
    uint32_t source;
};

struct access_actions {
    uint32_t node;
    uint32_t targets_offset;
    uint32_t targets_count;
};

struct access_details {
    uint32_t node;
    uint32_t items_offset;
    uint32_t items_count;
};

struct colour_roles {
    uint32_t node;
    enum colour_role background;
    enum colour_role top;
    enum colour_role right;
    enum colour_role bottom;
    enum colour_role left;
    enum colour_role text;
    enum colour_role tint;
    enum colour_role symbol_tint;
    uint32_t inset;
};

struct row_template {
    uint32_t node;
    uint32_t template_id;
};

struct runtime_vector {
    uint32_t node;
    uint32_t flags;
    uint32_t fill_role;
    uint32_t stroke_role;
    uint32_t grad_top;
    uint32_t grad_bottom;
    uint32_t wire_offset;
    uint32_t wire_count;
};

struct vector_hit_target {
    uint32_t node;
    uint32_t point_count;
    float x_min;
    float x_max;
    float y_min;
    float y_max;
    uint32_t targets_offset;
    uint32_t targets_count;
};

struct scene_text_language {
    uint32_t node;
    uint32_t tag_offset;
    uint32_t tag_count;
};

struct scroll_clip {
    uint32_t node;
    float x;
    float y;
};

struct hover_feedback {
    uint32_t node;
    uint32_t flags;
    uint32_t up;
    uint32_t ink_up;
    float opacity;
    float scale_x;
    float scale_y;
    uint32_t bg_light;
    uint32_t bg_dark;
    uint32_t top_light;
    uint32_t top_dark;
    uint32_t right_light;
    uint32_t right_dark;
    uint32_t bottom_light;
    uint32_t bottom_dark;
    uint32_t left_light;
    uint32_t left_dark;
    uint32_t ink_light;
    uint32_t ink_dark;
    uint32_t roles;
    uint32_t border_roles;
};

struct scroll_zoom {
    uint32_t node;
    float max;
};

enum array : uint8_t {
    ARRAY_NODES,
    ARRAY_TEXTS,
    ARRAY_LABELS,
    ARRAY_ROLES,
    ARRAY_FONTS,
    ARRAY_SLOPS,
    ARRAY_ENTRIES,
    ARRAY_SITES,
    ARRAY_PAINTS,
    ARRAY_STACKING,
    ARRAY_COLOURS,
    ARRAY_CLIPS,
    ARRAY_HEADINGS,
    ARRAY_TYPOGRAPHY,
#if EXACT_CANVAS_IMAGES
    ARRAY_IMAGES,
    ARRAY_IMAGERY,
#endif
#if EXACT_NATIVE
    ARRAY_FIELDS,
    ARRAY_DIALOGS,
    ARRAY_DIALOGPARTS,
    ARRAY_INVOCATIONS,
    ARRAY_EFFECTS,
    ARRAY_SNAPPORTS,
    ARRAY_SNAPAREAS,
    ARRAY_HREFS,
    ARRAY_GESTURES,
    ARRAY_REORDERS,
    ARRAY_CHROME,
    ARRAY_CHROME_ITEMS,
    ARRAY_VIEWPORTS,
    ARRAY_COVERED,
    ARRAY_VIDEOS,
    ARRAY_NATIVE_VIEWS,
    ARRAY_MATERIALS,
    ARRAY_TAB_BARS,
    ARRAY_TAB_BAR_ACCESSORIES,
    ARRAY_TAB_BAR_ITEMS,
    ARRAY_SHADOWS,
    ARRAY_TRANSFORMS,
    ARRAY_MENU_COMMANDS,
    ARRAY_FORM_CONTROLS,
#endif
#if EXACT_NATIVE || EXACT_SHORTCUTS
    ARRAY_SHORTCUTS,
#endif
#if EXACT_NATIVE
    ARRAY_CONTEXT_MENUS,
#endif
#if EXACT_SCENE_ADMISSION
    ARRAY_TITLES,
    ARRAY_SCOPES,
#endif
#if EXACT_VECTORS
    ARRAY_VECTORS,
#endif
    ARRAY_SCROLL_EXTENTS,
#if EXACT_TIER2_TEXT
    ARRAY_GLYPH_LINES,
#endif
#if EXACT_NATIVE
    ARRAY_FIELD_INSETS,
    ARRAY_WEBVIEW_SOURCES,
#endif
#if EXACT_NATIVE || EXACT_ADVISORY
    ARRAY_ADVISORY_TITLES,
#endif
#if EXACT_NATIVE
    ARRAY_POINTER_TARGETS,
    ARRAY_DRAG_OFFERS,
    ARRAY_DROP_TARGETS,
    ARRAY_PRESS_CUES,
    ARRAY_FOREGROUND_BLURS,
    ARRAY_SCROLL_EDGES,
    ARRAY_REFRESHES,
    ARRAY_PRESS_FEEDBACK,
    ARRAY_KEYFRAME_ANIMS,
    ARRAY_GRADIENTS,
    ARRAY_TEXT_SELECTIONS,
    ARRAY_KEYBOARD_HINTS,
    ARRAY_SCROLL_PLACEMENTS,
#endif
    ARRAY_BORDER_PATTERNS,
#if EXACT_NATIVE
    ARRAY_SYSTEM_BARS,
    ARRAY_SCROLL_POLICIES,
    ARRAY_VIEW_MARGINS,
    ARRAY_CONTROLLER_MARGINS,
    ARRAY_SCROLL_POSITIONS,
#endif
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
    ARRAY_MARKDOWN_RUNS,
#endif
#if EXACT_AUDIO
    ARRAY_AUDIO_PLAYBACK,
#endif
#if EXACT_HATCHES
    ARRAY_HATCHES,
#endif
#if EXACT_NATIVE
    ARRAY_PARAGRAPH_LINKS,
    ARRAY_BUTTON_FACES,
#endif
#if EXACT_FIELD_DECORATIONS
    ARRAY_FIELD_DECORATIONS,
#endif
#if EXACT_NATIVE
    ARRAY_ROUTE_SOURCES,
    ARRAY_ACCESS_ACTIONS,
    ARRAY_ACCESS_DETAILS,
#endif
#if EXACT_ACCESS_SETS
    ARRAY_ACCESS_SETS,
#endif
    ARRAY_CHILDREN,
    ARRAY_REMOVALS,
    ARRAY_UTF8,
#if EXACT_SCENE_COLOURS
    ARRAY_COLOUR_ROLES,
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
    ARRAY_ROW_TEMPLATES,
    ARRAY_RUNTIME_VECTORS,
    ARRAY_VECTOR_HIT_TARGETS,
#endif
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
    ARRAY_TEXT_LANGUAGES,
#endif
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
    ARRAY_SCROLL_CLIPS,
#endif
#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
    ARRAY_HOVER_FEEDBACK,
#endif
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
    ARRAY_SCROLL_ZOOMS,
#endif
    ARRAY_REPLACES = ARRAY_UTF8 + 2 + (EXACT_ANDROID ? 3 * EXACT_SDUI + EXACT_TEXT_LANGUAGE + EXACT_SCROLL_CLIP + EXACT_HOVER_LOOK + EXACT_SCROLL_ZOOM : 7),
#if EXACT_NATIVE
    ARRAY_POSITIONS,
#endif
};

struct u64_colour_roles_slice_pair_map {
    struct u64_colour_roles_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_row_template_slice_pair_map {
    struct u64_row_template_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_runtime_vector_slice_pair_map {
    struct u64_runtime_vector_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_vector_hit_target_slice_pair_map {
    struct u64_vector_hit_target_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_text_language_slice_pair_map {
    struct u64_scene_text_language_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scroll_clip_slice_pair_map {
    struct u64_scroll_clip_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_hover_feedback_slice_pair_map {
    struct u64_hover_feedback_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scroll_zoom_slice_pair_map {
    struct u64_scroll_zoom_slice_pair_map_entry *at;
    uint32_t count, room;
};

// The rows of the tables that few scenes fill.
struct sparse_sides {
#if EXACT_SCENE_COLOURS
    struct u64_colour_roles_slice_pair_map colour_roles;
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
    struct u64_row_template_slice_pair_map row_templates;
    struct u64_runtime_vector_slice_pair_map runtime_vectors;
    struct u64_vector_hit_target_slice_pair_map vector_hit_targets;
#endif
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
    struct u64_scene_text_language_slice_pair_map text_languages;
#endif
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
    struct u64_scroll_clip_slice_pair_map scroll_clips;
#endif
#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
    struct u64_hover_feedback_slice_pair_map hover_feedback;
#endif
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
    struct u64_scroll_zoom_slice_pair_map scroll_zooms;
#endif
#if !(EXACT_SCENE_COLOURS || ((EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)) || ((EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)) || ((EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)) || ((EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)))
    char unused;
#endif
};

// `SparseSides` of a scene, allocated by the first write.
struct scene_sparse {
    struct sparse_sides *value;
};

struct scene_node_list {
    struct scene_node *at;
    uint32_t count, room;
};

struct scene_text_list {
    struct scene_text *at;
    uint32_t count, room;
};

struct scene_label_list {
    struct scene_label *at;
    uint32_t count, room;
};

struct scene_authored_list {
    struct scene_authored *at;
    uint32_t count, room;
};

struct scene_font_list {
    struct scene_font *at;
    uint32_t count, room;
};

struct slop_list {
    struct slop *at;
    uint32_t count, room;
};

struct scene_entry_list {
    struct scene_entry *at;
    uint32_t count, room;
};

struct scene_site_list {
    struct scene_site *at;
    uint32_t count, room;
};

struct scene_paint_list {
    struct scene_paint *at;
    uint32_t count, room;
};

struct scene_paint_order_list {
    struct scene_paint_order *at;
    uint32_t count, room;
};

struct text_colour_list {
    struct text_colour *at;
    uint32_t count, room;
};

struct clip_rect_list {
    struct clip_rect *at;
    uint32_t count, room;
};

struct heading_list {
    struct heading *at;
    uint32_t count, room;
};

struct scene_text_style_list {
    struct scene_text_style *at;
    uint32_t count, room;
};

struct image_source_list {
    struct image_source *at;
    uint32_t count, room;
};

struct image_style_list {
    struct image_style *at;
    uint32_t count, room;
};

struct field_hints_list {
    struct field_hints *at;
    uint32_t count, room;
};

struct scene_dialog_list {
    struct scene_dialog *at;
    uint32_t count, room;
};

struct dialog_part_list {
    struct dialog_part *at;
    uint32_t count, room;
};

struct scene_invocation_list {
    struct scene_invocation *at;
    uint32_t count, room;
};

struct scene_effect_list {
    struct scene_effect *at;
    uint32_t count, room;
};

struct snap_port_list {
    struct snap_port *at;
    uint32_t count, room;
};

struct snap_area_list {
    struct snap_area *at;
    uint32_t count, room;
};

struct scene_href_list {
    struct scene_href *at;
    uint32_t count, room;
};

struct gesture_list {
    struct gesture *at;
    uint32_t count, room;
};

struct reorder_list {
    struct reorder *at;
    uint32_t count, room;
};

struct chrome_list {
    struct chrome *at;
    uint32_t count, room;
};

struct chrome_item_list {
    struct chrome_item *at;
    uint32_t count, room;
};

struct viewport_fit_list {
    struct viewport_fit *at;
    uint32_t count, room;
};

struct scene_covered_list {
    struct scene_covered *at;
    uint32_t count, room;
};

struct video_media_list {
    struct video_media *at;
    uint32_t count, room;
};

struct native_view_data_list {
    struct native_view_data *at;
    uint32_t count, room;
};

struct scene_material_list {
    struct scene_material *at;
    uint32_t count, room;
};

struct tab_bar_list {
    struct tab_bar *at;
    uint32_t count, room;
};

struct tab_bar_accessory_list {
    struct tab_bar_accessory *at;
    uint32_t count, room;
};

struct tab_bar_item_list {
    struct tab_bar_item *at;
    uint32_t count, room;
};

struct scene_box_shadow_list {
    struct scene_box_shadow *at;
    uint32_t count, room;
};

struct transform_list_items {
    struct transform *at;
    uint32_t count, room;
};

struct menu_command_list {
    struct menu_command *at;
    uint32_t count, room;
};

struct form_control_list {
    struct form_control *at;
    uint32_t count, room;
};

struct shortcut_list {
    struct shortcut *at;
    uint32_t count, room;
};

struct context_menu_list {
    struct context_menu *at;
    uint32_t count, room;
};

struct document_title_list {
    struct document_title *at;
    uint32_t count, room;
};

struct scene_colour_scope_list {
    struct scene_colour_scope *at;
    uint32_t count, room;
};

struct vector_paint_list {
    struct vector_paint *at;
    uint32_t count, room;
};

struct scroll_extent_list {
    struct scroll_extent *at;
    uint32_t count, room;
};

struct glyph_lines_list {
    struct glyph_lines *at;
    uint32_t count, room;
};

struct field_insets_list {
    struct field_insets *at;
    uint32_t count, room;
};

struct web_view_source_list {
    struct web_view_source *at;
    uint32_t count, room;
};

struct advisory_title_list {
    struct advisory_title *at;
    uint32_t count, room;
};

struct pointer_target_list {
    struct pointer_target *at;
    uint32_t count, room;
};

struct scene_drag_offer_list {
    struct scene_drag_offer *at;
    uint32_t count, room;
};

struct drop_target_list {
    struct drop_target *at;
    uint32_t count, room;
};

struct press_cue_list {
    struct press_cue *at;
    uint32_t count, room;
};

struct foreground_blur_list {
    struct foreground_blur *at;
    uint32_t count, room;
};

struct scroll_edge_list {
    struct scroll_edge *at;
    uint32_t count, room;
};

struct scene_refresh_list {
    struct scene_refresh *at;
    uint32_t count, room;
};

struct press_feedback_list {
    struct press_feedback *at;
    uint32_t count, room;
};

struct keyframe_anim_list {
    struct keyframe_anim *at;
    uint32_t count, room;
};

struct linear_gradient_list {
    struct linear_gradient *at;
    uint32_t count, room;
};

struct text_selection_list {
    struct text_selection *at;
    uint32_t count, room;
};

struct keyboard_hints_list {
    struct keyboard_hints *at;
    uint32_t count, room;
};

struct scroll_placement_list {
    struct scroll_placement *at;
    uint32_t count, room;
};

struct border_pattern_list {
    struct border_pattern *at;
    uint32_t count, room;
};

struct system_bars_list {
    struct system_bars *at;
    uint32_t count, room;
};

struct scene_scroll_policy_list {
    struct scene_scroll_policy *at;
    uint32_t count, room;
};

struct view_margins_list {
    struct view_margins *at;
    uint32_t count, room;
};

struct scene_controller_margins_list {
    struct scene_controller_margins *at;
    uint32_t count, room;
};

struct scene_scroll_position_list {
    struct scene_scroll_position *at;
    uint32_t count, room;
};

struct scene_markdown_runs_list {
    struct scene_markdown_runs *at;
    uint32_t count, room;
};

struct audio_playback_list {
    struct audio_playback *at;
    uint32_t count, room;
};

struct hatch_list {
    struct hatch *at;
    uint32_t count, room;
};

struct paragraph_links_list {
    struct paragraph_links *at;
    uint32_t count, room;
};

struct button_face_list {
    struct button_face *at;
    uint32_t count, room;
};

struct field_decorations_list {
    struct field_decorations *at;
    uint32_t count, room;
};

struct route_source_list {
    struct route_source *at;
    uint32_t count, room;
};

struct access_actions_list {
    struct access_actions *at;
    uint32_t count, room;
};

struct access_details_list {
    struct access_details *at;
    uint32_t count, room;
};

struct access_set_list {
    struct access_set *at;
    uint32_t count, room;
};

struct removal_list {
    struct removal *at;
    uint32_t count, room;
};

struct colour_roles_list {
    struct colour_roles *at;
    uint32_t count, room;
};

struct row_template_list {
    struct row_template *at;
    uint32_t count, room;
};

struct runtime_vector_list {
    struct runtime_vector *at;
    uint32_t count, room;
};

struct vector_hit_target_list {
    struct vector_hit_target *at;
    uint32_t count, room;
};

struct scene_text_language_list {
    struct scene_text_language *at;
    uint32_t count, room;
};

struct scroll_clip_list {
    struct scroll_clip *at;
    uint32_t count, room;
};

struct hover_feedback_list {
    struct hover_feedback *at;
    uint32_t count, room;
};

struct scroll_zoom_list {
    struct scroll_zoom *at;
    uint32_t count, room;
};

struct replace_list {
    struct replace *at;
    uint32_t count, room;
};

struct scene_position_list {
    struct scene_position *at;
    uint32_t count, room;
};

// One revision: a whole snapshot, or a change against the revision `header.base` names. Rust
// retains these arrays until the consumer releases the entire revision.
struct scene_revision {
    struct scene_header header;
    // Node rows.
    struct scene_node_list nodes;
    // Text rows.
    struct scene_text_list texts;
    // Label rows.
    struct scene_label_list labels;
    // Authored rows.
    struct scene_authored_list roles;
    // Font rows.
    struct scene_font_list fonts;
    // Slop rows.
    struct slop_list slops;
    // Entry rows.
    struct scene_entry_list entries;
    // Site rows.
    struct scene_site_list sites;
    // Paint rows.
    struct scene_paint_list paints;
    // PaintOrder rows.
    struct scene_paint_order_list stacking;
    // TextColour rows.
    struct text_colour_list colours;
    // ClipRect rows.
    struct clip_rect_list clips;
    // Heading rows.
    struct heading_list headings;
    // TextStyle rows.
    struct scene_text_style_list typography;
#if EXACT_CANVAS_IMAGES
    // ImageSource rows.
    struct image_source_list images;
    // ImageStyle rows.
    struct image_style_list imagery;
#endif
#if EXACT_NATIVE
    // FieldHints rows.
    struct field_hints_list fields;
    // Dialog rows.
    struct scene_dialog_list dialogs;
    // DialogPart rows.
    struct dialog_part_list dialogparts;
    // Invocation rows.
    struct scene_invocation_list invocations;
    // Effect rows.
    struct scene_effect_list effects;
    // SnapPort rows.
    struct snap_port_list snapports;
    // SnapArea rows.
    struct snap_area_list snapareas;
    // Href rows.
    struct scene_href_list hrefs;
    // Gesture rows.
    struct gesture_list gestures;
    // Reorder rows.
    struct reorder_list reorders;
    // Chrome rows.
    struct chrome_list chrome;
    // ChromeItem rows.
    struct chrome_item_list chrome_items;
    // ViewportFit rows.
    struct viewport_fit_list viewports;
    // Covered rows.
    struct scene_covered_list covered;
    // VideoMedia rows.
    struct video_media_list videos;
    // NativeViewData rows.
    struct native_view_data_list native_views;
    // Material rows.
    struct scene_material_list materials;
    // TabBar rows.
    struct tab_bar_list tab_bars;
    // TabBarAccessory rows.
    struct tab_bar_accessory_list tab_bar_accessories;
    // TabBarItem rows.
    struct tab_bar_item_list tab_bar_items;
    // BoxShadow rows.
    struct scene_box_shadow_list shadows;
    // Transform rows.
    struct transform_list_items transforms;
    // MenuCommand rows.
    struct menu_command_list menu_commands;
    // FormControl rows.
    struct form_control_list form_controls;
#endif
#if EXACT_NATIVE || EXACT_SHORTCUTS
    // Shortcut rows.
    struct shortcut_list shortcuts;
#endif
#if EXACT_NATIVE
    // ContextMenu rows.
    struct context_menu_list context_menus;
#endif
#if EXACT_SCENE_ADMISSION
    // DocumentTitle rows.
    struct document_title_list titles;
    // ColourScope rows.
    struct scene_colour_scope_list scopes;
#endif
#if EXACT_VECTORS
    // VectorPaint rows.
    struct vector_paint_list vectors;
#endif
    // ScrollExtent rows.
    struct scroll_extent_list scroll_extents;
#if EXACT_TIER2_TEXT
    // GlyphLines rows.
    struct glyph_lines_list glyph_lines;
#endif
#if EXACT_NATIVE
    // FieldInsets rows.
    struct field_insets_list field_insets;
    // WebViewSource rows.
    struct web_view_source_list webview_sources;
#endif
#if EXACT_NATIVE || EXACT_ADVISORY
    // AdvisoryTitle rows.
    struct advisory_title_list advisory_titles;
#endif
#if EXACT_NATIVE
    // PointerTarget rows.
    struct pointer_target_list pointer_targets;
    // DragOffer rows.
    struct scene_drag_offer_list drag_offers;
    // DropTarget rows.
    struct drop_target_list drop_targets;
    // PressCue rows.
    struct press_cue_list press_cues;
    // ForegroundBlur rows.
    struct foreground_blur_list foreground_blurs;
    // ScrollEdge rows.
    struct scroll_edge_list scroll_edges;
    // Refresh rows.
    struct scene_refresh_list refreshes;
    // PressFeedback rows.
    struct press_feedback_list press_feedback;
    // KeyframeAnim rows.
    struct keyframe_anim_list keyframe_anims;
    // LinearGradient rows.
    struct linear_gradient_list gradients;
    // TextSelection rows.
    struct text_selection_list text_selections;
    // KeyboardHints rows.
    struct keyboard_hints_list keyboard_hints;
    // ScrollPlacement rows.
    struct scroll_placement_list scroll_placements;
#endif
    // BorderPattern rows.
    struct border_pattern_list border_patterns;
#if EXACT_NATIVE
    // SystemBars rows.
    struct system_bars_list system_bars;
    // ScrollPolicy rows.
    struct scene_scroll_policy_list scroll_policies;
    // ViewMargins rows.
    struct view_margins_list view_margins;
    // ControllerMargins rows.
    struct scene_controller_margins_list controller_margins;
    // ScrollPosition rows.
    struct scene_scroll_position_list scroll_positions;
#endif
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
    // MarkdownRuns rows.
    struct scene_markdown_runs_list markdown_runs;
#endif
#if EXACT_AUDIO
    // AudioPlayback rows.
    struct audio_playback_list audio_playback;
#endif
#if EXACT_HATCHES
    // Hatch rows.
    struct hatch_list hatches;
#endif
#if EXACT_NATIVE
    // ParagraphLinks rows.
    struct paragraph_links_list paragraph_links;
    // ButtonFace rows.
    struct button_face_list button_faces;
#endif
#if EXACT_FIELD_DECORATIONS
    // FieldDecorations rows.
    struct field_decorations_list field_decorations;
#endif
#if EXACT_NATIVE
    // RouteSource rows.
    struct route_source_list route_sources;
    // AccessActions rows.
    struct access_actions_list access_actions;
    // AccessDetails rows.
    struct access_details_list access_details;
#endif
#if EXACT_ACCESS_SETS
    // AccessSet rows.
    struct access_set_list access_sets;
#endif
    // The roots (`header.roots` of them), then each node record's child list.
    struct u32_list children;
    // The keys a change removes, each with its table.
    struct removal_list removals;
    // The strings records name by offset and count.
    struct u8_list utf8;
#if EXACT_SCENE_COLOURS
    // ColourRoles rows.
    struct colour_roles_list colour_roles;
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
    // RowTemplate rows.
    struct row_template_list row_templates;
    // RuntimeVector rows.
    struct runtime_vector_list runtime_vectors;
    // VectorHitTarget rows.
    struct vector_hit_target_list vector_hit_targets;
#endif
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
    // TextLanguage rows.
    struct scene_text_language_list text_languages;
#endif
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
    // ScrollClip rows.
    struct scroll_clip_list scroll_clips;
#endif
#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
    // HoverFeedback rows.
    struct hover_feedback_list hover_feedback;
#endif
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
    // ScrollZoom rows.
    struct scroll_zoom_list scroll_zooms;
#endif
    // List row roots the engine paired (LLP 1078, LLP 1251.000): each created `node` may take
    // the views of the removed `from`, and matching descendants in preorder take those of
    // `from`'s (exact preorder match, matching non-leaf skeleton with bounded optional leaf
    // differences, or, outside AppKit and when the unmatched rows differ in size, outlines
    // that differ only in how often a group with children repeats; the consumer's child
    // subsequence walk handles the last two; neither subtree holds a field). Complete for the
    // revision: read it before the revision's removals and node records. Each `from` is a
    // node the consumer holds and this revision removes, each `node` one it creates. A whole
    // revision carries none; a reader that ignores it reads the revision as without it.
    struct replace_list replaces;
#if EXACT_NATIVE
    // Plain translations in ascending mounted node order. Zero clears the transform.
    struct scene_position_list positions;
#endif
};

struct u64_scene_text_slice_pair_map {
    struct u64_scene_text_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_label_slice_pair_map {
    struct u64_scene_label_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_authored_slice_pair_map {
    struct u64_scene_authored_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_font_slice_pair_map {
    struct u64_scene_font_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_slop_slice_pair_map {
    struct u64_slop_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_entry_slice_pair_map {
    struct u64_scene_entry_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_site_slice_pair_map {
    struct u64_scene_site_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_paint_slice_pair_map {
    struct u64_scene_paint_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_paint_order_slice_pair_map {
    struct u64_scene_paint_order_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_text_colour_slice_pair_map {
    struct u64_text_colour_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_clip_rect_slice_pair_map {
    struct u64_clip_rect_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_heading_slice_pair_map {
    struct u64_heading_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_text_style_slice_pair_map {
    struct u64_scene_text_style_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_image_source_slice_pair_map {
    struct u64_image_source_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_image_style_slice_pair_map {
    struct u64_image_style_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_field_hints_slice_pair_map {
    struct u64_field_hints_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_dialog_slice_pair_map {
    struct u64_scene_dialog_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_dialog_part_slice_pair_map {
    struct u64_dialog_part_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_invocation_slice_pair_map {
    struct u64_scene_invocation_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_effect_slice_pair_map {
    struct u64_scene_effect_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_snap_port_slice_pair_map {
    struct u64_snap_port_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_snap_area_slice_pair_map {
    struct u64_snap_area_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_href_slice_pair_map {
    struct u64_scene_href_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_gesture_slice_pair_map {
    struct u64_gesture_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_reorder_slice_pair_map {
    struct u64_reorder_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_chrome_slice_pair_map {
    struct u64_chrome_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_chrome_item_slice_pair_map {
    struct u64_chrome_item_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_viewport_fit_slice_pair_map {
    struct u64_viewport_fit_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_covered_slice_pair_map {
    struct u64_scene_covered_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_video_media_slice_pair_map {
    struct u64_video_media_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_native_view_data_slice_pair_map {
    struct u64_native_view_data_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_material_slice_pair_map {
    struct u64_scene_material_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_tab_bar_slice_pair_map {
    struct u64_tab_bar_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_tab_bar_accessory_slice_pair_map {
    struct u64_tab_bar_accessory_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_tab_bar_item_slice_pair_map {
    struct u64_tab_bar_item_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_box_shadow_slice_pair_map {
    struct u64_scene_box_shadow_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_transform_slice_pair_map {
    struct u64_transform_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_menu_command_slice_pair_map {
    struct u64_menu_command_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_form_control_slice_pair_map {
    struct u64_form_control_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_shortcut_slice_pair_map {
    struct u64_shortcut_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_context_menu_slice_pair_map {
    struct u64_context_menu_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_document_title_slice_pair_map {
    struct u64_document_title_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_colour_scope_slice_pair_map {
    struct u64_scene_colour_scope_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_vector_paint_slice_pair_map {
    struct u64_vector_paint_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scroll_extent_slice_pair_map {
    struct u64_scroll_extent_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_glyph_lines_slice_pair_map {
    struct u64_glyph_lines_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_field_insets_slice_pair_map {
    struct u64_field_insets_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_web_view_source_slice_pair_map {
    struct u64_web_view_source_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_advisory_title_slice_pair_map {
    struct u64_advisory_title_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_pointer_target_slice_pair_map {
    struct u64_pointer_target_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_drag_offer_slice_pair_map {
    struct u64_scene_drag_offer_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_drop_target_slice_pair_map {
    struct u64_drop_target_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_press_cue_slice_pair_map {
    struct u64_press_cue_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_foreground_blur_slice_pair_map {
    struct u64_foreground_blur_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scroll_edge_slice_pair_map {
    struct u64_scroll_edge_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_refresh_slice_pair_map {
    struct u64_scene_refresh_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_press_feedback_slice_pair_map {
    struct u64_press_feedback_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_keyframe_anim_slice_pair_map {
    struct u64_keyframe_anim_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_linear_gradient_slice_pair_map {
    struct u64_linear_gradient_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_text_selection_slice_pair_map {
    struct u64_text_selection_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_keyboard_hints_slice_pair_map {
    struct u64_keyboard_hints_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scroll_placement_slice_pair_map {
    struct u64_scroll_placement_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_border_pattern_slice_pair_map {
    struct u64_border_pattern_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_system_bars_slice_pair_map {
    struct u64_system_bars_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_scroll_policy_slice_pair_map {
    struct u64_scene_scroll_policy_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_view_margins_slice_pair_map {
    struct u64_view_margins_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_controller_margins_slice_pair_map {
    struct u64_scene_controller_margins_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_scroll_position_slice_pair_map {
    struct u64_scene_scroll_position_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_scene_markdown_runs_slice_pair_map {
    struct u64_scene_markdown_runs_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_audio_playback_slice_pair_map {
    struct u64_audio_playback_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_hatch_slice_pair_map {
    struct u64_hatch_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_paragraph_links_slice_pair_map {
    struct u64_paragraph_links_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_button_face_slice_pair_map {
    struct u64_button_face_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_field_decorations_slice_pair_map {
    struct u64_field_decorations_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_route_source_slice_pair_map {
    struct u64_route_source_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_access_actions_slice_pair_map {
    struct u64_access_actions_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_access_details_slice_pair_map {
    struct u64_access_details_slice_pair_map_entry *at;
    uint32_t count, room;
};

struct u64_access_set_slice_pair_map {
    struct u64_access_set_slice_pair_map_entry *at;
    uint32_t count, room;
};

// Each side table's rows by key, with the string each carries.
struct scene_sides {
    struct u64_scene_text_slice_pair_map texts;
    struct u64_scene_label_slice_pair_map labels;
    struct u64_scene_authored_slice_pair_map roles;
    struct u64_scene_font_slice_pair_map fonts;
    struct u64_slop_slice_pair_map slops;
    struct u64_scene_entry_slice_pair_map entries;
    struct u64_scene_site_slice_pair_map sites;
    struct u64_scene_paint_slice_pair_map paints;
    struct u64_scene_paint_order_slice_pair_map stacking;
    struct u64_text_colour_slice_pair_map colours;
    struct u64_clip_rect_slice_pair_map clips;
    struct u64_heading_slice_pair_map headings;
    struct u64_scene_text_style_slice_pair_map typography;
#if EXACT_CANVAS_IMAGES
    struct u64_image_source_slice_pair_map images;
    struct u64_image_style_slice_pair_map imagery;
#endif
#if EXACT_NATIVE
    struct u64_field_hints_slice_pair_map fields;
    struct u64_scene_dialog_slice_pair_map dialogs;
    struct u64_dialog_part_slice_pair_map dialogparts;
    struct u64_scene_invocation_slice_pair_map invocations;
    struct u64_scene_effect_slice_pair_map effects;
    struct u64_snap_port_slice_pair_map snapports;
    struct u64_snap_area_slice_pair_map snapareas;
    struct u64_scene_href_slice_pair_map hrefs;
    struct u64_gesture_slice_pair_map gestures;
    struct u64_reorder_slice_pair_map reorders;
    struct u64_chrome_slice_pair_map chrome;
    struct u64_chrome_item_slice_pair_map chrome_items;
    struct u64_viewport_fit_slice_pair_map viewports;
    struct u64_scene_covered_slice_pair_map covered;
    struct u64_video_media_slice_pair_map videos;
    struct u64_native_view_data_slice_pair_map native_views;
    struct u64_scene_material_slice_pair_map materials;
    struct u64_tab_bar_slice_pair_map tab_bars;
    struct u64_tab_bar_accessory_slice_pair_map tab_bar_accessories;
    struct u64_tab_bar_item_slice_pair_map tab_bar_items;
    struct u64_scene_box_shadow_slice_pair_map shadows;
    struct u64_transform_slice_pair_map transforms;
    struct u64_menu_command_slice_pair_map menu_commands;
    struct u64_form_control_slice_pair_map form_controls;
#endif
#if EXACT_NATIVE || EXACT_SHORTCUTS
    struct u64_shortcut_slice_pair_map shortcuts;
#endif
#if EXACT_NATIVE
    struct u64_context_menu_slice_pair_map context_menus;
#endif
#if EXACT_SCENE_ADMISSION
    struct u64_document_title_slice_pair_map titles;
    struct u64_scene_colour_scope_slice_pair_map scopes;
#endif
#if EXACT_VECTORS
    struct u64_vector_paint_slice_pair_map vectors;
#endif
    struct u64_scroll_extent_slice_pair_map scroll_extents;
#if EXACT_TIER2_TEXT
    struct u64_glyph_lines_slice_pair_map glyph_lines;
#endif
#if EXACT_NATIVE
    struct u64_field_insets_slice_pair_map field_insets;
    struct u64_web_view_source_slice_pair_map webview_sources;
#endif
#if EXACT_NATIVE || EXACT_ADVISORY
    struct u64_advisory_title_slice_pair_map advisory_titles;
#endif
#if EXACT_NATIVE
    struct u64_pointer_target_slice_pair_map pointer_targets;
    struct u64_scene_drag_offer_slice_pair_map drag_offers;
    struct u64_drop_target_slice_pair_map drop_targets;
    struct u64_press_cue_slice_pair_map press_cues;
    struct u64_foreground_blur_slice_pair_map foreground_blurs;
    struct u64_scroll_edge_slice_pair_map scroll_edges;
    struct u64_scene_refresh_slice_pair_map refreshes;
    struct u64_press_feedback_slice_pair_map press_feedback;
    struct u64_keyframe_anim_slice_pair_map keyframe_anims;
    struct u64_linear_gradient_slice_pair_map gradients;
    struct u64_text_selection_slice_pair_map text_selections;
    struct u64_keyboard_hints_slice_pair_map keyboard_hints;
    struct u64_scroll_placement_slice_pair_map scroll_placements;
#endif
    struct u64_border_pattern_slice_pair_map border_patterns;
#if EXACT_NATIVE
    struct u64_system_bars_slice_pair_map system_bars;
    struct u64_scene_scroll_policy_slice_pair_map scroll_policies;
    struct u64_view_margins_slice_pair_map view_margins;
    struct u64_scene_controller_margins_slice_pair_map controller_margins;
    struct u64_scene_scroll_position_slice_pair_map scroll_positions;
#endif
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
    struct u64_scene_markdown_runs_slice_pair_map markdown_runs;
#endif
#if EXACT_AUDIO
    struct u64_audio_playback_slice_pair_map audio_playback;
#endif
#if EXACT_HATCHES
    struct u64_hatch_slice_pair_map hatches;
#endif
#if EXACT_NATIVE
    struct u64_paragraph_links_slice_pair_map paragraph_links;
    struct u64_button_face_slice_pair_map button_faces;
#endif
#if EXACT_FIELD_DECORATIONS
    struct u64_field_decorations_slice_pair_map field_decorations;
#endif
#if EXACT_NATIVE
    struct u64_route_source_slice_pair_map route_sources;
    struct u64_access_actions_slice_pair_map access_actions;
    struct u64_access_details_slice_pair_map access_details;
#endif
#if EXACT_ACCESS_SETS
    struct u64_access_set_slice_pair_map access_sets;
#endif
#if EXACT_SCENE_COLOURS || EXACT_TEXT_LANGUAGE || EXACT_SCROLL_CLIP || EXACT_HOVER_LOOK || EXACT_SCROLL_ZOOM
    // The tables that few scenes fill.
    struct scene_sparse sparse;
#endif
};

struct scene_shadow_shadow_layer {
    bool inset;
    bool drop;
    bool glyph;
    float offset_x;
    float offset_y;
    float blur;
    float spread;
    uint32_t light_rgba;
    uint32_t dark_rgba;
};

struct document_title {
    uint32_t node;
    uint32_t title_offset;
    uint32_t title_count;
};

struct scene_colour_scope {
    uint32_t node;
    uint32_t scheme;
    uint32_t accent;
    uint32_t light;
    uint32_t dark;
    uint32_t caret;
    uint32_t caret_light;
    uint32_t caret_dark;
};

struct glyph_lines {
    uint32_t node;
    uint32_t flags;
    uint32_t wire_offset;
    uint32_t wire_count;
};

struct compact_map {
    struct u32_list dense;
    size_t occupied;
    struct u32_u32_map overflow;
};

struct compact_map_f64_x2 {
    struct f64_x2_list dense;
    size_t occupied;
    struct u32_f64_x2_map overflow;
};

// A relation's key: its tag and first field in one word, then two more.
struct entry_index_key {
    uint64_t first;
    uint64_t second;
    uint64_t third;
};

enum small_u64_set_kind : uint8_t {
    SMALL_U64_SET_INLINE,
    SMALL_U64_SET_HEAP,
};
// Small inline-first `u64` set for navigation update scratch buffers.
struct small_u64_set {
    enum small_u64_set_kind kind;
    union {
        struct {
            struct u64_x16 buf;
            size_t len;
        } inline_;
        struct u64_list heap;
    };
};

struct entry_index_key_list {
    struct entry_index_key *at;
    uint32_t count, room;
};

struct entry_index_key_set {
    struct entry_index_key *at;
    uint32_t count, room;
};

enum compact_keys_kind : uint8_t {
    COMPACT_KEYS_VEC,
    COMPACT_KEYS_TREE,
};
// Flat sorted vector for typical navigation stacks, spilling to `BTreeSet` only on large bursts
// and demoting back after dismissal so B-tree node allocations are reclaimed.
struct compact_keys {
    enum compact_keys_kind kind;
    union {
        struct entry_index_key_list vec;
        struct entry_index_key_set tree;
    };
};

struct entry_index_key_range {
    struct entry_index_key start, end;
};

enum key_range_kind : uint8_t {
    KEY_RANGE_SLICE,
    KEY_RANGE_TREE,
};
struct key_range {
    enum key_range_kind kind;
    union {
        struct entry_index_key_list slice;
        struct entry_index_key_range tree;
    };
};

struct entry_index {
    struct compact_keys first;
};

// The nodes that the consumer does not have yet. Every revision leaves them out until one of
// `Producer::later` brings them. A node changes its place only among its siblings, so none moves
// between a waiting row and the rest of the scene.
struct later {
    struct u32_set nodes;
    // The first node of each waiting row and its parent, nearest to the port first.
    struct u32_u32_pair_list rows;
    // The pages that the last walked revision opened.
    struct u32_list opened;
    // A take found nothing else to publish since a page opened or a part went out.
    bool idle;
    // The next part brings everything that waits.
    bool hurry;
};

struct unplain {
    const struct scene_revision *first;
    struct u32_set second;
};

struct without {
    struct scene_revision *first;
    struct u32_set second;
};

struct only {
    const struct scene_sides *first;
    struct u32_set second;
    struct scene_sides third;
};

// The content of a page that a revision opens, on the way down to the rows that wait.
struct page {
    const struct scene_revision *revision;
    struct u32_size_map at;
    struct u32_set unplain;
    // What starts below this waits.
    float line;
};

struct popover_target {
    uint32_t generation;
    // Explicit source node and mount generation. An absent source uses the window.
    struct u32_u32_pair_option source;
};

struct popover_target_option {
    bool some;
    struct popover_target value;
};

// A dialog action for the node in the revision the host just applied (LLP 1172.023.000 §9).
struct dialog_command {
    // The dialog's node, with the same identity as a scene invocation target.
    uint32_t target;
    // The invocation action on this target.
    enum dialog_action action;
    // Popovers retain the mounts resolved for this command through acknowledgement.
    struct popover_target_option popover;
};

// A display's snapped placements. A parent keeps its fractional layout origin so rounding local
// coordinates cannot accumulate down a chain of nested boxes.
struct pixel_grid {
    double scale;
    struct compact_map_f64_x2 origins;
    struct u32_list stack;
    struct u32_list changed;
};

// Keep the local axes until the reader asks for a bounding box. Taking bounds at each ancestor
// would inflate a child under opposite rotations.
struct scene_placement_placement {
    struct f64_x2 origin;
    struct f64_x4 axes;
};

struct scene_item_list {
    struct scene_item *at;
    uint32_t count, room;
};

// Dense node storage indexed by node id, avoiding sparse `Item`-sized hash buckets.
struct item_store {
    struct scene_item_list dense;
    struct compact_map index;
};

struct snapshot_snapshot {
    // The last applied revision's header; revision 0 before the first.
    struct scene_header header;
    struct u32_list roots;
    struct item_store items;
    // Each non-root node's parent.
    struct compact_map parents;
    struct scene_sides sides;
    // The content nodes of entries covered by a later entry in their outlet: inert.
    struct u32_set covered;
    uint32_t authored_inert;
    struct u32_set modals;
#if EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT)
    struct u32_u32_pair_list modal_panels;
#endif
#if !EXACT_IOS || EXACT_NATIVE
    // Navigation references, outlet order and sheet membership, allocated with the first
    // entry.
    struct entry_index *entry_index;
#endif
#if EXACT_CANVAS_MEASURE
    // Side rows touched or copied by delta applies in the selected development build.
    size_t copied_side_rows;
#endif
};

// The content of a whole snapshot: the nodes in preorder and every side table.
struct scene_tables {
    struct u32_list roots;
    struct scene_item_list items;
    struct scene_sides sides;
};

struct scene_tables_option {
    bool some;
    struct scene_tables value;
};

struct u64_scene_tables_option_pair {
    uint64_t first;
    struct scene_tables_option second;
};

struct u64_scene_tables_option_pair_option {
    bool some;
    struct u64_scene_tables_option_pair value;
};

struct scene_revision_option {
    bool some;
    struct scene_revision value;
};

struct u64_scene_tables_option_scene_revision_option_triple {
    uint64_t first;
    struct scene_tables_option second;
    struct scene_revision_option third;
};

struct u64_scene_tables_option_scene_revision_option_triple_option {
    bool some;
    struct u64_scene_tables_option_scene_revision_option_triple value;
};

// Makes each revision against the last one its consumer acknowledged, and publishes nothing new
// while one is in flight: what changes meanwhile coalesces into one change, made when the
// acknowledgement arrives. A revision published and not taken is replaced by the next.
struct producer {
    uint64_t session;
    // The revision `Producer::walked` took last.
    struct snapshot_snapshot walked;
    uint32_t generation;
    uint64_t revision;
    // The revision can be based on tables retained by the caller's projection.
    struct u64_scene_tables_option_pair_option acknowledged;
    // The revision published since, with the revision itself until it is taken.
    struct u64_scene_tables_option_scene_revision_option_triple_option out;
    // The newest walk while a revision is in flight.
    struct scene_tables_option pending;
#if EXACT_LATER_ROWS
    struct later later;
#endif
};

enum old_index_kind : uint8_t {
    OLD_INDEX_DENSE,
    OLD_INDEX_SPARSE,
};
// Compact lookup from node id to slice index during `diff_items`.
struct old_index {
    enum old_index_kind kind;
    union {
        struct {
            uint32_t base;
            struct u32_list slots;
        } dense;
        struct u32_u32_map sparse;
    };
};

struct scene_item_ref_u32_option_pair_option_list {
    struct scene_item_ref_u32_option_pair_option *at;
    uint32_t count, room;
};

struct u32_scene_item_ref_u32_option_pair_map {
    struct u32_scene_item_ref_u32_option_pair_map_entry *at;
    uint32_t count, room;
};

enum producer_placed_kind : uint8_t {
    PRODUCER_PLACED_DENSE,
    PRODUCER_PLACED_SPARSE,
};
// Each node's record and parent, indexed densely when ids stay compact.
struct producer_placed {
    enum producer_placed_kind kind;
    union {
        struct scene_item_ref_u32_option_pair_option_list dense;
        struct u32_scene_item_ref_u32_option_pair_map sparse;
    };
};

struct stack_entry {
    const struct scene_entry_slice_pair *value;
};

enum target_refusal_kind : uint8_t {
    TARGET_REFUSAL_AHEAD,
    TARGET_REFUSAL_GONE,
    TARGET_REFUSAL_REBOUND,
#if EXACT_NATIVE
    TARGET_REFUSAL_POINTER,
#endif
    TARGET_REFUSAL_INERT,
    TARGET_REFUSAL_KIND,
};
struct target_refusal {
    enum target_refusal_kind kind;
    union {
        uint64_t ahead;
        uint32_t rebound;
    };
};

struct title_choice {
    size_t depth;
    struct u32_option first;
    struct u32_set rest;
};

// Parsed `NativeEvent::ReorderDrop` wire payload.
struct reorder_drop_payload {
    // Raw item string key (decoded, without `"s:"` prefix).
    struct slice item_key;
    // Optional insertion-before raw string key (`None` = logical end).
    struct slice_option before_key;
    // Authored `id` of the source list (non-empty).
    struct slice from_list_id;
    // Authored `id` of the destination list (non-empty).
    struct slice to_list_id;
};

// A node as the producer and a consumer hold it: its record, with its child list.
struct scene_item {
    struct scene_node node;
    struct u32_list children;
};

struct shape_node {
    uint32_t kind;
    uint32_t tier;
    uint32_t shape_flags;
    uint32_t children;
};

struct row_slot {
    uint32_t root;
    uint32_t shape_start;
    uint32_t shape_end;
    bool matched;
};

struct u32_scene_node_ref_map {
    struct u32_scene_node_ref_map_entry *at;
    uint32_t count, room;
};

enum rev_nodes_kind : uint8_t {
    REV_NODES_SORTED,
    REV_NODES_INLINE,
    REV_NODES_HEAP,
};
struct rev_nodes {
    enum rev_nodes_kind kind;
    union {
        struct {
            struct scene_node_list nodes;
            uint32_t min;
            uint32_t max;
        } sorted;
        struct scene_node_list inline_;
        struct u32_scene_node_ref_map heap;
    };
};

enum row_pairs_positions_kind : uint8_t {
    ROW_PAIRS_POSITIONS_SORTED,
    ROW_PAIRS_POSITIONS_INDEX,
};
struct row_pairs_positions {
    enum row_pairs_positions_kind kind;
    union {
        struct u32_size_pair_list sorted;
        struct {
            struct size_option (*index)(void *context, uint32_t);
            void *index_context;
        };
    };
};

struct buckets {
    struct u64_size_pair_x16 inline_;
    size_t inline_len;
    struct u64_size_map heads;
    struct size_list next;
};

enum range_mode : uint8_t {
    RANGE_MODE_NONE,
    RANGE_MODE_FORWARD,
    RANGE_MODE_BACKWARD,
};

// Borrow the text and replacement from one record. Construct document fragments directly in the
// consumer's format.
struct selection_payload_plan_value {
    struct slice text;
    // Sent before the range, or as `=` and a size when `text` holds it up to the range's end.
    struct slice_option replacement;
    struct u32_x2 offsets;
    struct slice direction;
    // The host's name for the text of a field, for a `TextRange` (LLP 1258.001 D3.2).
    struct slice_option name;
    struct plan_value_list fragments;
};

// Borrow the text and replacement from one record. Construct document fragments directly in the
// consumer's format.
struct selection_payload_unit {
    struct slice text;
    // Sent before the range, or as `=` and a size when `text` holds it up to the range's end.
    struct slice_option replacement;
    struct u32_x2 offsets;
    struct slice direction;
    // The host's name for the text of a field, for a `TextRange` (LLP 1258.001 D3.2).
    struct slice_option name;
};

// The strings of a revision's rows. The default reads every string as empty.
struct sides_texts {
    struct u8_list utf8;
    // The arena as a string, when all of it is UTF-8.
    struct slice_option validated;
};

enum sides_runs_kind : uint8_t {
    SIDES_RUNS_EMPTY,
    SIDES_RUNS_SINGLE,
    SIDES_RUNS_MANY,
};
// Maximal inclusive `(first, last)` node ID runs with zero heap allocation for 0 or 1 run.
struct sides_runs {
    enum sides_runs_kind kind;
    union {
        struct u32_u32_pair_x1 single;
        struct u32_u32_pair_list many;
    };
};

// Sorted node IDs removed by a change, with O(1) lookup for single runs and compact ranges.
struct gone_set {
    struct u32_list sorted;
    struct sides_runs runs;
    struct u64_list bits;
};

// Append the borrowed side rows to the outgoing revision in key order.
struct sides_feed {
    struct scene_revision *first;
    const struct scene_sides *second;
    struct unit_slice_result third;
};

// A revision's side rows by key, with their strings.
struct decode {
    const struct scene_revision *revision;
    struct slice_option utf8_str;
    struct scene_sides sides;
    struct unit_slice_result result;
};

// Validate every side table in `Revision` in place without building temporary maps, tracking the
// bitmask of tables that actually carry rows.
struct validate_sides {
    const struct scene_revision *revision;
    struct slice_option utf8_str;
    uint64_t present_mask;
    struct unit_slice_result result;
};

// Diff `new` against `old` via a single sorted merge-join and encode changed rows and removals
// directly into `revision`, avoiding any intermediate `Sides` or string clones.
struct diff_encode {
    const struct scene_sides *old;
    const struct scene_sides *new;
    struct u32_u32_pair_list wiped_runs;
    struct scene_revision *revision;
    struct unit_slice_result result;
};

// A change's side rows and removals against what is held, one table at a time: checked without
// mutating (`commit` false), then, once every check of the revision has passed, moved in place
// without cloning retained tables (`commit` true). Both phases share one visit per table.
struct sides_pass {
    struct scene_sides *held;
    const struct scene_revision *revision;
    struct slice_option utf8_str;
    struct removal_list removals;
    uint64_t removal_mask;
    uint64_t active_mask;
    // Nodes this change removes; their rows go with them.
    const struct gone_set *gone;
    // Whether a node exists once the change is applied.
    bool (*after)(void *context, uint32_t);
    void *after_context;
    bool commit;
    struct unit_slice_result result;
#if EXACT_CANVAS_MEASURE
    size_t *touched;
#endif
};

enum ancestry_kind : uint8_t {
    ANCESTRY_LEAF,
    ANCESTRY_BRANCH,
    ANCESTRY_SEEN_FROM,
};
// A walk can stop where a previous walk already reached a root.
struct ancestry {
    enum ancestry_kind kind;
    union {
        uint32_t seen_from;
    };
};

enum in_place_kind : uint8_t {
    IN_PLACE_INLINE,
    IN_PLACE_DYNAMIC,
};
struct in_place {
    enum in_place_kind kind;
    union {
        struct u32_x32 inline_;
    };
};

struct stacking {
    struct paint_order_own_potentials_pair_list value;
};

// The row's contribution to its parent's stacking and whether its children are items.
struct stacking_inputs {
    struct paint_order_own first;
    bool second;
};

// A platform that measures ordered, resolved runs and paragraph.
struct styled_platform {
    void *self;
    struct scene_metrics (*measure)(void *, const struct text_measure_request *);
    // Single-line editors may use a different control from a text area.
    struct scene_metrics (*measure_single_line_field)(void *, const struct text_measure_request *);
    // The native editor may reserve more height than its text.
    struct scene_metrics (*measure_field)(void *, const struct text_measure_request *);
    // An editor on AppKit without the border of the system.
    struct scene_metrics (*measure_bare_field)(void *, const struct text_measure_request *);
};

struct walk_facts {
    struct size_x3 *work;
};

struct history_swipe_payload {
    double x;
    double y;
    double amount;
    struct slice phase;
    struct slice direction;
};

struct wheel_payload {
    double x;
    double y;
    double dx;
    double dy;
    uint8_t mode;
    uint8_t flags;
    struct slice phase;
    bool momentum;
};

struct wheel_kind {
    bool discrete;
    uint8_t mode;
    uint8_t flags;
    bool momentum;
};

struct u32_transition_timing_pair_list {
    struct u32_transition_timing_pair *at;
    uint32_t count, room;
};

struct u32_transition_timing_pair {
    uint32_t first;
    struct transition_timing second;
};

struct scene_text_slice_pair {
    struct scene_text first;
    struct slice second;
};

struct scene_label_slice_pair {
    struct scene_label first;
    struct slice second;
};

struct scene_authored_slice_pair {
    struct scene_authored first;
    struct slice second;
};

struct scene_font_slice_pair {
    struct scene_font first;
    struct slice second;
};

struct slop_slice_pair {
    struct slop first;
    struct slice second;
};

struct scene_entry_slice_pair {
    struct scene_entry first;
    struct slice second;
};

struct scene_site_slice_pair {
    struct scene_site first;
    struct slice second;
};

struct scene_paint_slice_pair {
    struct scene_paint first;
    struct slice second;
};

struct scene_paint_order_slice_pair {
    struct scene_paint_order first;
    struct slice second;
};

struct text_colour_slice_pair {
    struct text_colour first;
    struct slice second;
};

struct clip_rect_slice_pair {
    struct clip_rect first;
    struct slice second;
};

struct heading_slice_pair {
    struct heading first;
    struct slice second;
};

struct scene_text_style_slice_pair {
    struct scene_text_style first;
    struct slice second;
};

struct image_source_slice_pair {
    struct image_source first;
    struct slice second;
};

struct image_style_slice_pair {
    struct image_style first;
    struct slice second;
};

struct field_hints_slice_pair {
    struct field_hints first;
    struct slice second;
};

struct scene_dialog_slice_pair {
    struct scene_dialog first;
    struct slice second;
};

struct dialog_part_slice_pair {
    struct dialog_part first;
    struct slice second;
};

struct scene_invocation_slice_pair {
    struct scene_invocation first;
    struct slice second;
};

struct scene_effect_slice_pair {
    struct scene_effect first;
    struct slice second;
};

struct snap_port_slice_pair {
    struct snap_port first;
    struct slice second;
};

struct snap_area_slice_pair {
    struct snap_area first;
    struct slice second;
};

struct scene_href_slice_pair {
    struct scene_href first;
    struct slice second;
};

struct gesture_slice_pair {
    struct gesture first;
    struct slice second;
};

struct reorder_slice_pair {
    struct reorder first;
    struct slice second;
};

struct chrome_slice_pair {
    struct chrome first;
    struct slice second;
};

struct chrome_item_slice_pair {
    struct chrome_item first;
    struct slice second;
};

struct viewport_fit_slice_pair {
    struct viewport_fit first;
    struct slice second;
};

struct scene_covered_slice_pair {
    struct scene_covered first;
    struct slice second;
};

struct video_media_slice_pair {
    struct video_media first;
    struct slice second;
};

struct native_view_data_slice_pair {
    struct native_view_data first;
    struct slice second;
};

struct scene_material_slice_pair {
    struct scene_material first;
    struct slice second;
};

struct tab_bar_slice_pair {
    struct tab_bar first;
    struct slice second;
};

struct tab_bar_accessory_slice_pair {
    struct tab_bar_accessory first;
    struct slice second;
};

struct tab_bar_item_slice_pair {
    struct tab_bar_item first;
    struct slice second;
};

struct scene_box_shadow_slice_pair {
    struct scene_box_shadow first;
    struct slice second;
};

struct transform_slice_pair {
    struct transform first;
    struct slice second;
};

struct menu_command_slice_pair {
    struct menu_command first;
    struct slice second;
};

struct form_control_slice_pair {
    struct form_control first;
    struct slice second;
};

struct shortcut_slice_pair {
    struct shortcut first;
    struct slice second;
};

struct context_menu_slice_pair {
    struct context_menu first;
    struct slice second;
};

struct document_title_slice_pair {
    struct document_title first;
    struct slice second;
};

struct scene_colour_scope_slice_pair {
    struct scene_colour_scope first;
    struct slice second;
};

struct vector_paint_slice_pair {
    struct vector_paint first;
    struct slice second;
};

struct scroll_extent_slice_pair {
    struct scroll_extent first;
    struct slice second;
};

struct glyph_lines_slice_pair {
    struct glyph_lines first;
    struct slice second;
};

struct field_insets_slice_pair {
    struct field_insets first;
    struct slice second;
};

struct web_view_source_slice_pair {
    struct web_view_source first;
    struct slice second;
};

struct advisory_title_slice_pair {
    struct advisory_title first;
    struct slice second;
};

struct pointer_target_slice_pair {
    struct pointer_target first;
    struct slice second;
};

struct scene_drag_offer_slice_pair {
    struct scene_drag_offer first;
    struct slice second;
};

struct drop_target_slice_pair {
    struct drop_target first;
    struct slice second;
};

struct press_cue_slice_pair {
    struct press_cue first;
    struct slice second;
};

struct foreground_blur_slice_pair {
    struct foreground_blur first;
    struct slice second;
};

struct scroll_edge_slice_pair {
    struct scroll_edge first;
    struct slice second;
};

struct scene_refresh_slice_pair {
    struct scene_refresh first;
    struct slice second;
};

struct press_feedback_slice_pair {
    struct press_feedback first;
    struct slice second;
};

struct keyframe_anim_slice_pair {
    struct keyframe_anim first;
    struct slice second;
};

struct linear_gradient_slice_pair {
    struct linear_gradient first;
    struct slice second;
};

struct text_selection_slice_pair {
    struct text_selection first;
    struct slice second;
};

struct keyboard_hints_slice_pair {
    struct keyboard_hints first;
    struct slice second;
};

struct scroll_placement_slice_pair {
    struct scroll_placement first;
    struct slice second;
};

struct border_pattern_slice_pair {
    struct border_pattern first;
    struct slice second;
};

struct system_bars_slice_pair {
    struct system_bars first;
    struct slice second;
};

struct scene_scroll_policy_slice_pair {
    struct scene_scroll_policy first;
    struct slice second;
};

struct view_margins_slice_pair {
    struct view_margins first;
    struct slice second;
};

struct scene_controller_margins_slice_pair {
    struct scene_controller_margins first;
    struct slice second;
};

struct scene_scroll_position_slice_pair {
    struct scene_scroll_position first;
    struct slice second;
};

struct scene_markdown_runs_slice_pair {
    struct scene_markdown_runs first;
    struct slice second;
};

struct audio_playback_slice_pair {
    struct audio_playback first;
    struct slice second;
};

struct hatch_slice_pair {
    struct hatch first;
    struct slice second;
};

struct paragraph_links_slice_pair {
    struct paragraph_links first;
    struct slice second;
};

struct button_face_slice_pair {
    struct button_face first;
    struct slice second;
};

struct field_decorations_slice_pair {
    struct field_decorations first;
    struct slice second;
};

struct route_source_slice_pair {
    struct route_source first;
    struct slice second;
};

struct access_actions_slice_pair {
    struct access_actions first;
    struct slice second;
};

struct access_details_slice_pair {
    struct access_details first;
    struct slice second;
};

struct access_set_slice_pair {
    struct access_set first;
    struct slice second;
};

struct colour_roles_slice_pair {
    struct colour_roles first;
    struct slice second;
};

struct row_template_slice_pair {
    struct row_template first;
    struct slice second;
};

struct runtime_vector_slice_pair {
    struct runtime_vector first;
    struct slice second;
};

struct vector_hit_target_slice_pair {
    struct vector_hit_target first;
    struct slice second;
};

struct scene_text_language_slice_pair {
    struct scene_text_language first;
    struct slice second;
};

struct scroll_clip_slice_pair {
    struct scroll_clip first;
    struct slice second;
};

struct hover_feedback_slice_pair {
    struct hover_feedback first;
    struct slice second;
};

struct scroll_zoom_slice_pair {
    struct scroll_zoom first;
    struct slice second;
};

struct transition_timing_x4 {
    struct transition_timing at[4];
};

struct scene_shadow_shadow_layer_list {
    struct scene_shadow_shadow_layer *at;
    uint32_t count, room;
};

struct scene_item_ref_list {
    const struct scene_item **at;
    uint32_t count, room;
};

struct scene_item_ref_list_removal_list_pair {
    struct scene_item_ref_list first;
    struct removal_list second;
};

struct scene_item_ref_list_removal_list_pair_option {
    bool some;
    struct scene_item_ref_list_removal_list_pair value;
};

struct scene_covered_slice_pair_option {
    bool some;
    struct scene_covered_slice_pair value;
};

struct scene_role_option {
    bool some;
    enum scene_role value;
};

struct reorder_drop_payload_option {
    bool some;
    struct reorder_drop_payload value;
};

struct row_pairs_positions_option {
    bool some;
    struct row_pairs_positions value;
};

struct shape_node_option {
    bool some;
    struct shape_node value;
};

struct shape_node_list {
    struct shape_node *at;
    uint32_t count, room;
};

struct u32_list_scene_item_list_pair {
    struct u32_list first;
    struct scene_item_list second;
};

struct u64_u64_scene_entry_slice_pair_map_slice_option_triple {
    uint64_t first;
    struct u64_scene_entry_slice_pair_map second;
    struct slice_option third;
};

struct compact_map_u32_list_pair {
    struct compact_map first;
    struct u32_list second;
};

struct compact_map_u32_list_pair_option {
    bool some;
    struct compact_map_u32_list_pair value;
};

struct u32_ancestry_map {
    struct u32_ancestry_map_entry *at;
    uint32_t count, room;
};

struct scene_entry_option_scene_entry_option_pair_list {
    struct scene_entry_option_scene_entry_option_pair *at;
    uint32_t count, room;
};

struct scene_entry_option {
    bool some;
    struct scene_entry value;
};

struct scene_entry_option_scene_entry_option_pair {
    struct scene_entry_option first;
    struct scene_entry_option second;
};

struct scene_kind_option {
    bool some;
    enum scene_kind value;
};

struct native_event_option {
    bool some;
    enum native_event value;
};

struct image_style_option {
    bool some;
    struct image_style value;
};

struct size_scene_item_pair_list {
    struct size_scene_item_pair *at;
    uint32_t count, room;
};

struct size_scene_item_pair {
    size_t first;
    struct scene_item second;
};

struct scene_item_ref_list_scene_sides_removal_list_triple {
    struct scene_item_ref_list first;
    struct scene_sides second;
    struct removal_list third;
};

struct size_u32_scene_node_u32_list_option_tuple_list {
    struct size_u32_scene_node_u32_list_option_tuple *at;
    uint32_t count, room;
};

struct size_u32_scene_node_u32_list_option_tuple {
    size_t first;
    uint32_t second;
    struct scene_node third;
    struct u32_list_option fourth;
};

struct context_menu_list_option {
    bool some;
    struct context_menu_list value;
};

struct u64_scene_tables_ref_pair {
    uint64_t first;
    const struct scene_tables *second;
};

struct u64_scene_tables_ref_pair_option {
    bool some;
    struct u64_scene_tables_ref_pair value;
};

struct scene_item_ref_u32_option_pair {
    const struct scene_item *first;
    struct u32_option second;
};

struct scene_item_ref_u32_option_pair_option {
    bool some;
    struct scene_item_ref_u32_option_pair value;
};

struct entry_index_key_option {
    bool some;
    struct entry_index_key value;
};

struct slice_colour_role_pair_list {
    struct slice_colour_role_pair *at;
    uint32_t count, room;
};

struct slice_colour_role_pair {
    struct slice first;
    enum colour_role second;
};

struct old_index_u32_u32_triple {
    struct old_index first;
    uint32_t second;
    uint32_t third;
};

struct old_index_u32_u32_triple_option {
    bool some;
    struct old_index_u32_u32_triple value;
};

struct array_option {
    bool some;
    enum array value;
};

struct scene_placement_placement_option {
    bool some;
    struct scene_placement_placement value;
};

struct scene_item_option {
    bool some;
    struct scene_item value;
};

struct range_mode_option {
    bool some;
    enum range_mode value;
};

struct selection_payload_plan_value_option {
    bool some;
    struct selection_payload_plan_value value;
};

struct selection_payload_unit_option {
    bool some;
    struct selection_payload_unit value;
};

struct scene_observed_option {
    bool some;
    enum scene_observed value;
};

struct kernel_border_style_option {
    bool some;
    enum kernel_border_style value;
};

struct colour_role_option {
    bool some;
    enum colour_role value;
};

struct wheel_payload_option {
    bool some;
    struct wheel_payload value;
};

struct wheel_kind_option {
    bool some;
    struct wheel_kind value;
};

struct in_place_option {
    bool some;
    struct in_place value;
};

struct rev_nodes_option {
    bool some;
    struct rev_nodes value;
};

struct scene_table_option {
    bool some;
    enum scene_table value;
};

struct history_swipe_payload_option {
    bool some;
    struct history_swipe_payload value;
};

struct scene_phase_option {
    bool some;
    enum scene_phase value;
};

struct u32_list_option_scene_item_list_u64_u64_scene_entry_slice_pair_map_slice_option_size_tuple {
    struct u32_list_option first;
    struct scene_item_list second;
    uint64_t third;
    struct u64_scene_entry_slice_pair_map fourth;
    struct slice_option fifth;
    size_t sixth;
};

struct stacking_inputs_option {
    bool some;
    struct stacking_inputs value;
};

struct scene_entry_slice_pair_ref_list {
    const struct scene_entry_slice_pair **at;
    uint32_t count, room;
};

struct tier_option {
    bool some;
    enum tier value;
};

struct target_refusal_option {
    bool some;
    struct target_refusal value;
};

struct scene_observation_u8_list_pair {
    struct scene_observation first;
    struct u8_list second;
};

struct transition_timing_option {
    bool some;
    struct transition_timing value;
};

struct scene_revision_list {
    struct scene_revision *at;
    uint32_t count, room;
};

struct scene_target_u32_pair {
    struct scene_target first;
    uint32_t second;
};

struct scene_target_u32_pair_option {
    bool some;
    struct scene_target_u32_pair value;
};

struct u64_producer_box_pair {
    uint64_t first;
    struct producer *second;
};

struct u64_producer_box_pair_option {
    bool some;
    struct u64_producer_box_pair value;
};

struct dialog_command_list {
    struct dialog_command *at;
    uint32_t count, room;
};

struct acknowledgement_dialog_command_list_pair {
    struct acknowledgement first;
    struct dialog_command_list second;
};

struct acknowledgement_dialog_command_list_pair_option {
    bool some;
    struct acknowledgement_dialog_command_list_pair value;
};

struct scene_paint_option {
    bool some;
    struct scene_paint value;
};

struct form_control_option {
    bool some;
    struct form_control value;
};

struct scene_material_option {
    bool some;
    struct scene_material value;
};

struct button_face_option {
    bool some;
    struct button_face value;
};

struct scene_box_shadow_slice_pair_option {
    bool some;
    struct scene_box_shadow_slice_pair value;
};

struct transform_option {
    bool some;
    struct transform value;
};

struct scroll_edge_option {
    bool some;
    struct scroll_edge value;
};

struct press_feedback_option {
    bool some;
    struct press_feedback value;
};

struct keyframe_anim_slice_pair_option {
    bool some;
    struct keyframe_anim_slice_pair value;
};

struct gradient_ramp_x2 {
    struct gradient_ramp at[2];
};

struct f32_x4_gradient_ramp_x2_pair {
    struct f32_x4 first;
    struct gradient_ramp_x2 second;
};

struct scene_target_option {
    bool some;
    struct scene_target value;
};

struct key_length_check {
    bool (*call)(enum native_event, size_t, struct slice *error);
};

struct scene_revision_u32_list_pair {
    struct scene_revision first;
    struct u32_list second;
};

struct scene_revision_u32_list_pair_option {
    bool some;
    struct scene_revision_u32_list_pair value;
};

struct scene_item_list_option {
    bool some;
    struct scene_item_list value;
};

struct snapshot_snapshot_ref_u64_set_pair {
    const struct snapshot_snapshot *first;
    struct u64_set second;
};

struct chrome_item_slice_pair_option {
    bool some;
    struct chrome_item_slice_pair value;
};

struct hover_feedback_option {
    bool some;
    struct hover_feedback value;
};

struct context_menu_option {
    bool some;
    struct context_menu value;
};

struct scene_kind_slice_pair {
    enum scene_kind first;
    struct slice second;
};

struct scene_kind_slice_pair_option {
    bool some;
    struct scene_kind_slice_pair value;
};

struct natural_image_size_list {
    struct natural_image_size *at;
    uint32_t count, room;
};

struct measure_paragraph_f32_pair {
    struct measure_paragraph first;
    float second;
};

struct measure_run_list {
    struct measure_run *at;
    uint32_t count, room;
};

struct measure_run_list_measure_paragraph_u8_list_f32_tuple {
    struct measure_run_list first;
    struct measure_paragraph second;
    struct u8_list third;
    float fourth;
};

struct acknowledgement_option {
    bool some;
    struct acknowledgement value;
};

struct scene_metrics_option {
    bool some;
    struct scene_metrics value;
};

struct u64_scene_text_slice_pair_map_entry {
    uint64_t key;
    struct scene_text_slice_pair value;
};

struct u64_scene_label_slice_pair_map_entry {
    uint64_t key;
    struct scene_label_slice_pair value;
};

struct u64_scene_authored_slice_pair_map_entry {
    uint64_t key;
    struct scene_authored_slice_pair value;
};

struct u64_scene_font_slice_pair_map_entry {
    uint64_t key;
    struct scene_font_slice_pair value;
};

struct u64_slop_slice_pair_map_entry {
    uint64_t key;
    struct slop_slice_pair value;
};

struct u64_scene_entry_slice_pair_map_entry {
    uint64_t key;
    struct scene_entry_slice_pair value;
};

struct u64_scene_site_slice_pair_map_entry {
    uint64_t key;
    struct scene_site_slice_pair value;
};

struct u64_scene_paint_slice_pair_map_entry {
    uint64_t key;
    struct scene_paint_slice_pair value;
};

struct u64_scene_paint_order_slice_pair_map_entry {
    uint64_t key;
    struct scene_paint_order_slice_pair value;
};

struct u64_text_colour_slice_pair_map_entry {
    uint64_t key;
    struct text_colour_slice_pair value;
};

struct u64_clip_rect_slice_pair_map_entry {
    uint64_t key;
    struct clip_rect_slice_pair value;
};

struct u64_heading_slice_pair_map_entry {
    uint64_t key;
    struct heading_slice_pair value;
};

struct u64_scene_text_style_slice_pair_map_entry {
    uint64_t key;
    struct scene_text_style_slice_pair value;
};

struct u64_image_source_slice_pair_map_entry {
    uint64_t key;
    struct image_source_slice_pair value;
};

struct u64_image_style_slice_pair_map_entry {
    uint64_t key;
    struct image_style_slice_pair value;
};

struct u64_field_hints_slice_pair_map_entry {
    uint64_t key;
    struct field_hints_slice_pair value;
};

struct u64_scene_dialog_slice_pair_map_entry {
    uint64_t key;
    struct scene_dialog_slice_pair value;
};

struct u64_dialog_part_slice_pair_map_entry {
    uint64_t key;
    struct dialog_part_slice_pair value;
};

struct u64_scene_invocation_slice_pair_map_entry {
    uint64_t key;
    struct scene_invocation_slice_pair value;
};

struct u64_scene_effect_slice_pair_map_entry {
    uint64_t key;
    struct scene_effect_slice_pair value;
};

struct u64_snap_port_slice_pair_map_entry {
    uint64_t key;
    struct snap_port_slice_pair value;
};

struct u64_snap_area_slice_pair_map_entry {
    uint64_t key;
    struct snap_area_slice_pair value;
};

struct u64_scene_href_slice_pair_map_entry {
    uint64_t key;
    struct scene_href_slice_pair value;
};

struct u64_gesture_slice_pair_map_entry {
    uint64_t key;
    struct gesture_slice_pair value;
};

struct u64_reorder_slice_pair_map_entry {
    uint64_t key;
    struct reorder_slice_pair value;
};

struct u64_chrome_slice_pair_map_entry {
    uint64_t key;
    struct chrome_slice_pair value;
};

struct u64_chrome_item_slice_pair_map_entry {
    uint64_t key;
    struct chrome_item_slice_pair value;
};

struct u64_viewport_fit_slice_pair_map_entry {
    uint64_t key;
    struct viewport_fit_slice_pair value;
};

struct u64_scene_covered_slice_pair_map_entry {
    uint64_t key;
    struct scene_covered_slice_pair value;
};

struct u64_video_media_slice_pair_map_entry {
    uint64_t key;
    struct video_media_slice_pair value;
};

struct u64_native_view_data_slice_pair_map_entry {
    uint64_t key;
    struct native_view_data_slice_pair value;
};

struct u64_scene_material_slice_pair_map_entry {
    uint64_t key;
    struct scene_material_slice_pair value;
};

struct u64_tab_bar_slice_pair_map_entry {
    uint64_t key;
    struct tab_bar_slice_pair value;
};

struct u64_tab_bar_accessory_slice_pair_map_entry {
    uint64_t key;
    struct tab_bar_accessory_slice_pair value;
};

struct u64_tab_bar_item_slice_pair_map_entry {
    uint64_t key;
    struct tab_bar_item_slice_pair value;
};

struct u64_scene_box_shadow_slice_pair_map_entry {
    uint64_t key;
    struct scene_box_shadow_slice_pair value;
};

struct u64_transform_slice_pair_map_entry {
    uint64_t key;
    struct transform_slice_pair value;
};

struct u64_menu_command_slice_pair_map_entry {
    uint64_t key;
    struct menu_command_slice_pair value;
};

struct u64_form_control_slice_pair_map_entry {
    uint64_t key;
    struct form_control_slice_pair value;
};

struct u64_shortcut_slice_pair_map_entry {
    uint64_t key;
    struct shortcut_slice_pair value;
};

struct u64_context_menu_slice_pair_map_entry {
    uint64_t key;
    struct context_menu_slice_pair value;
};

struct u64_document_title_slice_pair_map_entry {
    uint64_t key;
    struct document_title_slice_pair value;
};

struct u64_scene_colour_scope_slice_pair_map_entry {
    uint64_t key;
    struct scene_colour_scope_slice_pair value;
};

struct u64_vector_paint_slice_pair_map_entry {
    uint64_t key;
    struct vector_paint_slice_pair value;
};

struct u64_scroll_extent_slice_pair_map_entry {
    uint64_t key;
    struct scroll_extent_slice_pair value;
};

struct u64_glyph_lines_slice_pair_map_entry {
    uint64_t key;
    struct glyph_lines_slice_pair value;
};

struct u64_field_insets_slice_pair_map_entry {
    uint64_t key;
    struct field_insets_slice_pair value;
};

struct u64_web_view_source_slice_pair_map_entry {
    uint64_t key;
    struct web_view_source_slice_pair value;
};

struct u64_advisory_title_slice_pair_map_entry {
    uint64_t key;
    struct advisory_title_slice_pair value;
};

struct u64_pointer_target_slice_pair_map_entry {
    uint64_t key;
    struct pointer_target_slice_pair value;
};

struct u64_scene_drag_offer_slice_pair_map_entry {
    uint64_t key;
    struct scene_drag_offer_slice_pair value;
};

struct u64_drop_target_slice_pair_map_entry {
    uint64_t key;
    struct drop_target_slice_pair value;
};

struct u64_press_cue_slice_pair_map_entry {
    uint64_t key;
    struct press_cue_slice_pair value;
};

struct u64_foreground_blur_slice_pair_map_entry {
    uint64_t key;
    struct foreground_blur_slice_pair value;
};

struct u64_scroll_edge_slice_pair_map_entry {
    uint64_t key;
    struct scroll_edge_slice_pair value;
};

struct u64_scene_refresh_slice_pair_map_entry {
    uint64_t key;
    struct scene_refresh_slice_pair value;
};

struct u64_press_feedback_slice_pair_map_entry {
    uint64_t key;
    struct press_feedback_slice_pair value;
};

struct u64_keyframe_anim_slice_pair_map_entry {
    uint64_t key;
    struct keyframe_anim_slice_pair value;
};

struct u64_linear_gradient_slice_pair_map_entry {
    uint64_t key;
    struct linear_gradient_slice_pair value;
};

struct u64_text_selection_slice_pair_map_entry {
    uint64_t key;
    struct text_selection_slice_pair value;
};

struct u64_keyboard_hints_slice_pair_map_entry {
    uint64_t key;
    struct keyboard_hints_slice_pair value;
};

struct u64_scroll_placement_slice_pair_map_entry {
    uint64_t key;
    struct scroll_placement_slice_pair value;
};

struct u64_border_pattern_slice_pair_map_entry {
    uint64_t key;
    struct border_pattern_slice_pair value;
};

struct u64_system_bars_slice_pair_map_entry {
    uint64_t key;
    struct system_bars_slice_pair value;
};

struct u64_scene_scroll_policy_slice_pair_map_entry {
    uint64_t key;
    struct scene_scroll_policy_slice_pair value;
};

struct u64_view_margins_slice_pair_map_entry {
    uint64_t key;
    struct view_margins_slice_pair value;
};

struct u64_scene_controller_margins_slice_pair_map_entry {
    uint64_t key;
    struct scene_controller_margins_slice_pair value;
};

struct u64_scene_scroll_position_slice_pair_map_entry {
    uint64_t key;
    struct scene_scroll_position_slice_pair value;
};

struct u64_scene_markdown_runs_slice_pair_map_entry {
    uint64_t key;
    struct scene_markdown_runs_slice_pair value;
};

struct u64_audio_playback_slice_pair_map_entry {
    uint64_t key;
    struct audio_playback_slice_pair value;
};

struct u64_hatch_slice_pair_map_entry {
    uint64_t key;
    struct hatch_slice_pair value;
};

struct u64_paragraph_links_slice_pair_map_entry {
    uint64_t key;
    struct paragraph_links_slice_pair value;
};

struct u64_button_face_slice_pair_map_entry {
    uint64_t key;
    struct button_face_slice_pair value;
};

struct u64_field_decorations_slice_pair_map_entry {
    uint64_t key;
    struct field_decorations_slice_pair value;
};

struct u64_route_source_slice_pair_map_entry {
    uint64_t key;
    struct route_source_slice_pair value;
};

struct u64_access_actions_slice_pair_map_entry {
    uint64_t key;
    struct access_actions_slice_pair value;
};

struct u64_access_details_slice_pair_map_entry {
    uint64_t key;
    struct access_details_slice_pair value;
};

struct u64_access_set_slice_pair_map_entry {
    uint64_t key;
    struct access_set_slice_pair value;
};

struct u64_colour_roles_slice_pair_map_entry {
    uint64_t key;
    struct colour_roles_slice_pair value;
};

struct u64_row_template_slice_pair_map_entry {
    uint64_t key;
    struct row_template_slice_pair value;
};

struct u64_runtime_vector_slice_pair_map_entry {
    uint64_t key;
    struct runtime_vector_slice_pair value;
};

struct u64_vector_hit_target_slice_pair_map_entry {
    uint64_t key;
    struct vector_hit_target_slice_pair value;
};

struct u64_scene_text_language_slice_pair_map_entry {
    uint64_t key;
    struct scene_text_language_slice_pair value;
};

struct u64_scroll_clip_slice_pair_map_entry {
    uint64_t key;
    struct scroll_clip_slice_pair value;
};

struct u64_hover_feedback_slice_pair_map_entry {
    uint64_t key;
    struct hover_feedback_slice_pair value;
};

struct u64_scroll_zoom_slice_pair_map_entry {
    uint64_t key;
    struct scroll_zoom_slice_pair value;
};

struct u32_scene_node_ref_map_entry {
    uint32_t key;
    const struct scene_node *value;
};

struct u32_ancestry_map_entry {
    uint32_t key;
    struct ancestry value;
};

struct u32_scene_item_ref_u32_option_pair_map_entry {
    uint32_t key;
    struct scene_item_ref_u32_option_pair value;
};

#include "support.h"

// ---- exact-scene/out/scene-images-typography.rs ---

#if (EXACT_HATCHES && !EXACT_SCENE_ADMISSION && EXACT_AUDIO && EXACT_VECTORS && !EXACT_ACCESS_SETS && EXACT_NATIVE && EXACT_FIELD_DECORATIONS) || (!EXACT_TYPOGRAPHY && !EXACT_VECTORS && !EXACT_FIELD_DECORATIONS && !EXACT_ACCESS_SETS && (EXACT_NATIVE || !EXACT_SHORTCUTS) && !EXACT_HATCHES && !EXACT_AUDIO && (EXACT_NATIVE || !EXACT_MARKDOWN_LABELS) && (EXACT_NATIVE || !EXACT_ADVISORY)) || (EXACT_HATCHES && !EXACT_ACCESS_SETS && EXACT_VECTORS && EXACT_FIELD_DECORATIONS && EXACT_SCENE_ADMISSION && EXACT_AUDIO && (EXACT_NATIVE || !EXACT_SHORTCUTS)) || (EXACT_HATCHES && !EXACT_VECTORS && EXACT_AUDIO && EXACT_FIELD_DECORATIONS && !EXACT_ACCESS_SETS && EXACT_SCENE_ADMISSION && EXACT_NATIVE) || (EXACT_FIELD_DECORATIONS && !EXACT_HATCHES && EXACT_SCENE_ADMISSION && EXACT_VECTORS && EXACT_ACCESS_SETS && EXACT_AUDIO && (EXACT_NATIVE || !EXACT_CORE_PRODUCT) && (EXACT_NATIVE || EXACT_GEOMETRY_OBSERVERS))
enum : uint32_t { SCENE_SCHEMA = (EXACT_VECTORS ? (EXACT_SCENE_ADMISSION ? 345u : EXACT_NATIVE ? 344u : EXACT_TYPOGRAPHY ? 339u : 338u) : EXACT_TYPOGRAPHY ? (EXACT_SCENE_ADMISSION && EXACT_NATIVE ? 343u : EXACT_NATIVE ? 342u : 311u) : EXACT_CANVAS_IMAGES && !EXACT_TIER2_TEXT ? 322u : 309u) + EXACT_AUDIO * 65536u + EXACT_HATCHES * 131072u + (!EXACT_NATIVE && EXACT_SHORTCUTS) * 262144u + (!EXACT_NATIVE && EXACT_ADVISORY) * 524288u + (!EXACT_NATIVE && EXACT_MARKDOWN_LABELS) * 1048576u + EXACT_FIELD_DECORATIONS * 2097152u + EXACT_ACCESS_SETS * 4194304u };
#endif
#if EXACT_ACCESS_SETS
extern const enum scene_table ACCESS_SET_TABLE;
#endif
#define ACCESS_SET_BY_NODE true
#define ACCESS_SET_HAS_TEXT true
#if EXACT_ACCESS_SETS
uint64_t access_set_key(const struct access_set *self);
struct u32_u32_pair access_set_text(const struct access_set *self);
void access_set_set_text(struct access_set *self, struct u32_u32_pair at);
struct access_set_list access_set_rows(const struct scene_revision *r);
struct access_set_list *access_set_rows_mut(struct scene_revision *r);
struct u64_access_set_slice_pair_map access_set_of(const struct scene_sides *s);
struct u64_access_set_slice_pair_map *access_set_of_mut(struct scene_sides *s);
bool access_set_validate(const struct access_set *self, struct slice *error);
bool access_set_validate_text(const struct access_set *self, struct slice _text, struct slice *error);
#endif
#if (EXACT_NATIVE && EXACT_POPOVER_SIDE) || (EXACT_NATIVE && !EXACT_POPOVER_SIDE)
// The size and alignment of a published row.
enum : size_t { SCENE_DIALOG_LAYOUT_SIZE = sizeof(struct scene_dialog) };
#endif
#if (EXACT_NATIVE && EXACT_HATCHES) || (EXACT_NATIVE && !EXACT_HATCHES)
// The size and alignment of a published row.
enum : size_t { LINEAR_GRADIENT_LAYOUT_SIZE = sizeof(struct linear_gradient) };
#endif
#if EXACT_ACCESS_SETS
// The size and alignment of a published row.
enum : size_t { ACCESS_SET_LAYOUT_SIZE = sizeof(struct access_set) };
enum : size_t { ACCESS_SET_OFFSET_SIZE = offsetof(struct access_set, size) };
#endif
// ---- exact-scene/out/scene.rs ---

// The size and alignment of a published row.
enum : size_t { SCENE_TEXT_LAYOUT_SIZE = sizeof(struct scene_text) };
// The size and alignment of a published row.
enum : size_t { SCENE_ENTRY_LAYOUT_SIZE = sizeof(struct scene_entry) };
// The size and alignment of a published row.
enum : size_t { SCENE_SITE_LAYOUT_SIZE = sizeof(struct scene_site) };
// The size and alignment of a published row.
enum : size_t { SCENE_TEXT_STYLE_LAYOUT_SIZE = sizeof(struct scene_text_style) };
// The size and alignment of a published row.
enum : size_t { SCROLL_EXTENT_LAYOUT_SIZE = sizeof(struct scroll_extent) };
// ---- exact-scene/out/exgl.rs ---

extern const struct u8_list EXGL_MAGIC;
enum : uint16_t { FLAG_RTL = 1 };
enum : uint16_t { MAX_VERSION = 3 };
enum : size_t { HEADER_BASE_BYTES = 12 };
enum : size_t { LINE_BYTES = 24 };
enum : size_t { RUN_V3_BYTES = 17 };
enum : size_t { GLYPH_V2_BYTES = 22 };
// Encode a document into raw little-endian EXGL v3 bytes.
struct u8_list exgl_encode_v3(const struct exgl_document *doc);
// Encode arbitrary bytes as standard RFC 4648 base64 without line breaks.
struct slice exgl_encode_base64(struct u8_list input);
#define U8_COLLECT true
extern const bool BASE64_CURSOR_COLLECT;
// ---- exact-scene/out/motion.rs ---

enum : uint32_t { PRESS_FLAG_HAS_OPACITY = 1 };
enum : uint32_t { OPACITY_ABSOLUTE = 2 };
enum : uint32_t { PRESS_FLAG_HAS_SCALE = 4 };
enum : uint32_t { PRESS_FLAG_HAS_BG = 8 };
enum : uint32_t { UP_SHIFT = 4 };
enum : uint32_t { HAS_ENTER = 1 };
enum : uint32_t { HAS_EXIT = 2 };
extern const struct u8_list WIRE_MAGIC;
enum : uint8_t { WIRE_VERSION = 1 };
enum : size_t { WIRE_HEADER_BYTES = 7 };
enum : size_t { MAX_ANIMS = 8 };
enum : size_t { MOTION_MAX_STOPS = 32 };
enum : uint8_t { MAX_DIRECTION = 3 };
enum : uint8_t { MAX_FILL_MODE = 3 };
enum : uint8_t { ENTRY_INFINITE = 1 };
enum : uint8_t { ENTRY_PAUSED = 2 };
enum : uint8_t { TIMELINE_VERSION = 2 };
enum : uint8_t { AXIS_HORIZONTAL = 1 };
enum : uint8_t { AXIS_DRAG = 2 };
enum : size_t { MOTION_MAX_LINEAR_STOPS = 64 };
enum : uint8_t { ENTRY_VALID_MASK = 3 };
enum : uint8_t { PROP_OPACITY = 1 };
enum : uint8_t { PROP_TRANSLATE = 2 };
enum : uint8_t { PROP_SCALE = 4 };
enum : uint8_t { PROP_ROTATE = 8 };
enum : uint8_t { PROP_BACKGROUND = 16 };
// Follows `PROP_SCALE` when the height has a factor of its own.
enum : uint8_t { PROP_SCALE_Y = 32 };
enum : uint8_t { PROP_VALID_MASK = 63 };
bool wire_timeline_validate(const struct wire_timeline *self, struct slice *error);
bool motion_validate_easing(const struct wire_easing *e, struct slice *error);
bool motion_validate_anim(const struct wire_anim *a, struct slice *error);
void motion_push_f32(struct u8_list *out, float v);
void motion_push_u32(struct u8_list *out, uint32_t v);
void motion_push_easing(struct u8_list *out, const struct wire_easing *e);
bool motion_push_anim(struct u8_list *out, const struct wire_anim *a, struct slice *error);
bool motion_encode_motion(struct wire_anim_list enter, struct wire_anim_list exit, const struct wire_timeline *timeline, struct u8_list *out, struct slice *error);
struct slice motion_encode_base64(struct u8_list bytes);
bool motion_decode_base64(struct slice input, struct u8_list *out, struct slice *error);
bool wire_cursor_take(struct wire_cursor *self, size_t n, struct u8_list *out, struct slice *error);
bool wire_cursor_u8(struct wire_cursor *self, uint8_t *out, struct slice *error);
bool wire_cursor_u16(struct wire_cursor *self, uint16_t *out, struct slice *error);
bool wire_cursor_u32(struct wire_cursor *self, uint32_t *out, struct slice *error);
bool wire_cursor_f32(struct wire_cursor *self, float *out, struct slice *error);
bool wire_cursor_easing(struct wire_cursor *self, struct wire_easing *out, struct slice *error);
bool wire_cursor_anim(struct wire_cursor *self, struct wire_anim *out, struct slice *error);
bool motion_encode_base64_motion(struct wire_anim_list enter, struct wire_anim_list exit, const struct wire_timeline *timeline, struct slice *out, struct slice *error);
bool motion_decode_wire(struct u8_list bytes, struct wire_motion *out, struct slice *error);
// Whether the row names a timeline, read from its header alone.
bool motion_names_timeline(struct slice wire);
bool motion_decode_base64_wire(struct slice wire, struct wire_motion *out, struct slice *error);
enum : uint32_t { HOVER_FLAG_HAS_BG = 4 };
enum : uint32_t { HAS_INK = 8 };
enum : uint32_t { HOVER_FLAG_HAS_OPACITY = 1 };
enum : uint32_t { HOVER_FLAG_HAS_SCALE = 2 };
enum : uint32_t { HAS_SIDE_SHIFT = 4 };
enum : uint32_t { INK_SIDE_SHIFT = 8 };
// ---- exact-scene/out/scene-focus-layouts.rs ---

// The size and alignment of a published row.
enum : size_t { FOCUS_ENVELOPE_LAYOUT_SIZE = 8 };
// The size and alignment of a published row.
enum : size_t { FOCUS_ROW_LAYOUT_SIZE = 16 };
// The size and alignment of a published row.
enum : size_t { FOCUS_RANK_LAYOUT_SIZE = 8 };
// The size and alignment of a published row.
enum : size_t { FOCUS_COMPOSITE_LAYOUT_SIZE = 16 };
enum : size_t { FOCUS_COMPOSITE_OFFSET_START = 8 };
// The size and alignment of a published row.
enum : size_t { FOCUS_MEMBER_LAYOUT_SIZE = 8 };
// ---- exact-scene/out/scene-images-typography.rs ---

// Every spelling, in the order of the values.
#define TIER_SPELLINGS TEXT("Nothing Layer View")
// Every spelling, in the order of the values.
#define SCENE_ROLE_SPELLINGS TEXT("none text heading button textbox list image alert alertdialog application article banner blockquote caption cell checkbox code columnheader combobox comment complementary contentinfo definition deletion dialog directory document emphasis feed figure form generic graphics-document graphics-object graphics-symbol grid gridcell group insertion link listbox listitem log main mark marquee math menu menubar menuitem menuitemcheckbox menuitemradio meter navigation note option paragraph progressbar radio radiogroup region row rowgroup rowheader scrollbar search searchbox sectionfooter sectionheader separator slider spinbutton status strong subscript suggestion superscript switch tab table tablist tabpanel term time timer toolbar tooltip tree treegrid treeitem")
// This value's spelling in the table.
struct slice scene_role_name(enum scene_role self);
// The value a record carries.
struct scene_role_option scene_role_of(uint32_t value);
// Every spelling, in the order of the values.
#define SCENE_PRESENTATION_SPELLINGS TEXT("push sheet full-screen modal-on-compact inspector")
// Every spelling, in the order of the values.
#define HOST_SPELLINGS TEXT("uikit painted appkit")
// This value's spelling in the table.
struct slice host_name(enum host self);
// Every spelling, in the order of the values.
#define SCENE_KIND_SPELLINGS TEXT("Box Text Pressable Button Color Field Scroll Image Svg SvgPart Checkbox Switch Radio Select Range Stepper File Date Time DateTimeLocal Progress NativeView Canvas WebView Video Head")
// This value's spelling in the table.
struct slice scene_kind_name(enum scene_kind self);
// The value a record carries.
struct scene_kind_option scene_kind_of(uint32_t value);
// Every spelling, in the order of the values.
#define SCENE_TABLE_SPELLINGS TEXT("Node Text Label Authored Font Slop Entry Site Paint PaintOrder TextColour ClipRect Heading TextStyle ImageSource ImageStyle FieldHints Dialog DialogPart Invocation Effect SnapPort SnapArea Href Gesture Reorder Chrome ChromeItem ViewportFit Covered VideoMedia NativeViewData Material TabBar TabBarAccessory TabBarItem BoxShadow Transform MenuCommand FormControl Shortcut ContextMenu VectorPaint ScrollExtent FieldInsets WebViewSource AdvisoryTitle PointerTarget DragOffer DropTarget PressCue ForegroundBlur ScrollEdge Refresh PressFeedback KeyframeAnim LinearGradient TextSelection KeyboardHints ScrollPlacement BorderPattern SystemBars ScrollPolicy ViewMargins ControllerMargins ScrollPosition MarkdownRuns AudioPlayback Hatch ParagraphLinks ButtonFace FieldDecorations RouteSource AccessActions AccessDetails ColourRoles RowTemplate RuntimeVector VectorHitTarget TextLanguage ScrollClip HoverFeedback ScrollZoom")
// This value's spelling in the table.
struct slice scene_table_name(enum scene_table self);
// The value a record carries.
struct scene_table_option scene_table_of(uint32_t value);
// Every spelling, in the order of the values.
#define SCENE_PHASE_SPELLINGS TEXT("began changed cancelled completed")
// The value a record carries.
struct scene_phase_option scene_phase_of(uint32_t value);
// Every spelling, in the order of the values.
#define SCENE_OBSERVED_SPELLINGS TEXT("focus composition navigation scroll value naturalSize placement")
// The value a record carries.
struct scene_observed_option scene_observed_of(uint32_t value);
// Every spelling, in the order of the values.
#define COLOUR_ROLE_SPELLINGS TEXT("none Canvas CanvasText LinkText GrayText Highlight HighlightText AccentColor AccentColorText Field FieldText ButtonFace ButtonText label secondary-label tertiary-label quaternary-label placeholder separator opaque-separator link background secondary-background tertiary-background grouped-background secondary-grouped-background tertiary-grouped-background fill secondary-fill tertiary-fill quaternary-fill system-red system-orange system-yellow system-green system-mint system-teal system-cyan system-blue system-indigo system-purple system-pink system-brown system-gray symbol")
#if EXACT_SCENE_COLOURS
// The value a record carries.
struct colour_role_option colour_role_of(uint32_t value);
// The authored property and its role, in field order.
struct slice_colour_role_pair_list colour_roles_roles(const struct colour_roles *self);
#endif
// Every spelling, in the order of the values.
#define KERNEL_TEXT_ALIGN_SPELLINGS TEXT("left center right justify start end")
// Every spelling, in the order of the values.
#define KERNEL_FONT_STYLE_SPELLINGS TEXT("normal italic")
// Every spelling, in the order of the values.
#define KERNEL_DIRECTION_SPELLINGS TEXT("ltr rtl")
// Every spelling, in the order of the values.
#define KERNEL_BORDER_STYLE_SPELLINGS TEXT("none hidden solid inset dotted dashed")
// The value a record carries.
struct kernel_border_style_option kernel_border_style_of(uint32_t value);
// Every spelling, in the order of the values.
#define KERNEL_WHITE_SPACE_SPELLINGS TEXT("normal pre-wrap nowrap pre-line pre")
// Every spelling, in the order of the values.
#define KERNEL_TEXT_OVERFLOW_SPELLINGS TEXT("clip ellipsis -exact-middle")
// Every spelling, in the order of the values.
#define KERNEL_FONT_VARIANT_NUMERIC_SPELLINGS TEXT("normal tabular-nums")
// Every spelling, in the order of the values.
#define KERNEL_HYPHENS_SPELLINGS TEXT("none manual auto")
// Every spelling, in the order of the values.
#define KERNEL_TEXT_BOX_TRIM_SPELLINGS TEXT("none trim-start trim-end trim-both")
// Every spelling, in the order of the values.
#define KERNEL_TEXT_BOX_EDGE_SPELLINGS TEXT("auto text cap ex text-alphabetic cap-alphabetic ex-alphabetic")
#if EXACT_NATIVE
bool scene_is_zero(uint32_t n);
#endif
// Every spelling, in the order of the values.
#define NATIVE_EVENT_SPELLINGS TEXT("activate close request-close navigate focus blur key hover-enter hover-leave swipe-right swipe-left detent-release height-release transform-release double-tap long-press pan-release reorder-drop contextmenu control-input control-change load message submit transform-geometry pointer-down pointer-move pointer-up refresh pan drag-start drag-end local-drop local-enter local-over local-leave local-drop-previewed pan-cancel image-error intrinsic-size scroll-drag-start toggle   selection-change range-replacement wheel history-swipe file-cancel paste marked-input composition-end play pause ended media-error time-update duration-change picture-enter picture-leave picture-error reveal-end atom-press range-commit composition-start scroll-drag-end document-scroll scroll-snap-change accessibility-focus")
#if EXACT_NATIVE
// The value a record carries.
struct native_event_option native_event_of(uint32_t value);
uint32_t scene_dialog_command(enum dialog_action action);
bool scene_native_command(struct slice value, uint32_t *out, struct slice *error);
bool scene_field_capitalization(struct slice value, uint32_t *out, struct slice *error);
bool scene_field_content(struct slice value, uint32_t *out, struct slice *error);
bool scene_field_keyboard(struct slice value, uint32_t *out, struct slice *error);
bool scene_field_returnkey(struct slice value, uint32_t *out, struct slice *error);
#endif
enum : uint32_t { PRESSABLE = 1 };
enum : uint32_t { EDITABLE = 2 };
enum : uint32_t { FOCUSABLE = 4 };
enum : uint32_t { SCROLLS = 8 };
enum : uint32_t { FLAG_DISABLED = 16 };
enum : uint32_t { FIELDPOLICY = 32 };
enum : uint32_t { FIELDLITERAL = 64 };
enum : uint32_t { FIELDCOMPUTED = 128 };
enum : uint32_t { FIELDEDITABLE = 256 };
enum : uint32_t { FIELDREADONLY = 512 };
enum : uint32_t { FIELDINPUT = 1024 };
enum : uint32_t { FIELDCHANGE = 2048 };
enum : uint32_t { FIELDFOCUS = 4096 };
enum : uint32_t { FIELDBLUR = 8192 };
enum : uint32_t { FIELDKEY = 16384 };
enum : uint32_t { NATIVEHOVER = 32768 };
enum : uint32_t { FIELDSUBMIT = 65536 };
enum : uint32_t { AUTHOREDINERT = 131072 };
enum : uint32_t { LAYOUTRTL = 262144 };
enum : uint32_t { FIELDMULTILINE = 524288 };
enum : uint32_t { IMAGELAZY = 1048576 };
enum : uint32_t { AUTOFOCUS = 2097152 };
enum : uint32_t { NATIVECONTEXTMENU = 4194304 };
enum : uint32_t { SCROLLBARHIDDEN = 8388608 };
enum : uint32_t { SCROLLBARTHIN = 16777216 };
enum : uint32_t { SCROLLCHANGES = 33554432 };
enum : uint32_t { SCROLLCOMPLETION = 67108864 };
enum : uint32_t { SUPPRESSFOCUSRING = 134217728 };
enum : uint32_t { FIELDBARE = 268435456 };
enum : uint32_t { KEYCAPTURE = 536870912 };
enum : uint32_t { STICKYTOPHEADER = 1073741824 };
enum : uint32_t { HEIGHTDRAGPINNEDBOTTOM = 2147483648 };
// The role a node of this kind has unless its author names one.
enum scene_role scene_kind_role(enum scene_kind self);
uint32_t scene_kind_flags(enum scene_kind self);
bool scene_kind_decorative_when_unnamed(enum scene_kind self);
// The object a host makes for a node of this kind with these flags: the kind's column for the
// host, raised to what the host's responder needs for a focusable node.
enum tier scene_kind_tier(enum scene_kind self, enum host host, uint32_t flags);
// Whether `host` presents a node of this kind; one that does not refuses it by name.
bool scene_kind_presented(enum scene_kind self, enum host host);
// The kind a node presents as, given its schema node type and control kind.
struct scene_kind_option scene_kind_of_schema(enum generated_node_type node_type, struct control_kind_option control);
// Whether a node of this role is named by its text content when its author gave no label.
bool scene_role_from_content(enum scene_role self);
// Whether a person operates a node of this role: a widget role (WAI-ARIA 1.2 §5.3.2).
bool scene_role_control(enum scene_role self);
// Whether `host` presents a node of this role; one that does not refuses it by name.
bool scene_role_presented(enum scene_role self, enum host host);
#if EXACT_NATIVE
// A record of these values, its arena ranges empty.
struct scene_position scene_position_new(uint32_t node, float tx, float ty);
#endif
// A record of these values, its arena ranges empty.
struct scene_gradient_stop scene_gradient_stop_new(float at, uint32_t rgba);
#if EXACT_NATIVE
// A record of these values, its arena ranges empty.
struct gradient_layer gradient_layer_new(float start_x, float start_y, float end_x, float end_y, struct gradient_ramp light, struct gradient_ramp dark);
#endif
// A record of these values, its arena ranges empty.
struct removal removal_new(uint64_t key, uint32_t table);
// A record of these values, its arena ranges empty.
struct scene_target scene_target_new(uint64_t revision, uint32_t node, uint32_t generation);
// A record of these values, its arena ranges empty.
struct acknowledgement acknowledgement_new(uint64_t session, uint64_t revision, uint32_t generation);
// A record of these values, its arena ranges empty.
struct scene_metrics scene_metrics_new(float width, float height, float baseline);
// A record of these values, its arena ranges empty.
struct replace replace_new(uint32_t node, uint32_t from);
#if EXACT_NATIVE
// A record of these values, its arena ranges empty.
struct native_decision native_decision_new(uint64_t request, uint32_t node, uint32_t generation, uint32_t allowed);
#endif
// A record of these values, its arena ranges empty.
struct scene_node scene_node_new(uint32_t node, uint32_t generation, uint32_t kind, uint32_t flags, float x, float y, float width, float height);
// A record of these values, its arena ranges empty.
struct scene_text scene_text_new(uint32_t node);
// A record of these values, its arena ranges empty.
struct scene_label scene_label_new(uint32_t node);
// A record of these values, its arena ranges empty.
struct scene_authored scene_authored_new(uint32_t node, uint32_t role, uint32_t state, uint32_t value);
// A record of these values, its arena ranges empty.
struct scene_font scene_font_new(uint32_t node, float size);
// A record of these values, its arena ranges empty.
struct slop slop_new(uint32_t node, float top, float right, float bottom, float left);
// A record of these values, its arena ranges empty.
struct scene_entry scene_entry_new(uint64_t visit, uint32_t node, uint32_t outlet, uint32_t order, uint32_t presentation, uint32_t route, uint32_t modal_group, uint32_t column);
extern const uint32_t SCENE_ENTRY_BACK_GUARDED;
extern const uint32_t SCENE_ENTRY_PRESENTER_LIVE;
bool scene_entry_back_guarded(const struct scene_entry *self);
bool scene_entry_presenter_live(const struct scene_entry *self);
// The person hid this base page's pane. The page keeps its place in the layout.
bool scene_entry_pane_hidden(const struct scene_entry *self);
uint32_t scene_entry_stack_order(const struct scene_entry *self);
struct scene_entry scene_entry_with_back_guarded(struct scene_entry self, bool guarded);
struct scene_entry scene_entry_with_presenter_live(struct scene_entry self, bool live);
// A record of these values, its arena ranges empty.
struct scene_site scene_site_new(uint32_t node, uint32_t site);
// A record of these values, its arena ranges empty.
struct scene_paint scene_paint_new(uint32_t node, uint32_t background_light, uint32_t background_dark, float top, uint32_t top_light, uint32_t top_dark, float right, uint32_t right_light, uint32_t right_dark, float bottom, uint32_t bottom_light, uint32_t bottom_dark, float left, uint32_t left_light, uint32_t left_dark, float top_left_x, float top_left_y, float top_right_x, float top_right_y, float bottom_right_x, float bottom_right_y, float bottom_left_x, float bottom_left_y);
// A record of these values, its arena ranges empty.
struct scene_paint_order scene_paint_order_new(uint32_t node, int64_t rank, uint32_t isolated, uint32_t policy);
// A record of these values, its arena ranges empty.
struct text_colour text_colour_new(uint32_t node, uint32_t light, uint32_t dark);
// A record of these values, its arena ranges empty.
struct clip_rect clip_rect_new(uint32_t node, float x, float y, float width, float height);
// A record of these values, its arena ranges empty.
struct heading heading_new(uint32_t node, uint32_t level, float size, uint32_t weight);
#if EXACT_CANVAS_IMAGES
// A record of these values, its arena ranges empty.
struct image_source image_source_new(uint32_t node, uint32_t kind);
#endif
#if EXACT_NATIVE
// A record of these values, its arena ranges empty.
struct scene_dialog scene_dialog_new(uint32_t node, uint32_t kind, uint32_t commanded, uint32_t closedby, uint32_t has_detents, uint32_t grabber);
// A record of these values, its arena ranges empty.
struct dialog_part dialog_part_new(uint32_t node, uint32_t owner, uint32_t part, uint32_t style, uint32_t preferred);
// A record of these values, its arena ranges empty.
struct scene_invocation scene_invocation_new(uint32_t node, uint32_t target, uint32_t command, uint32_t menu_order);
// A record of these values, its arena ranges empty.
struct scene_effect scene_effect_new(uint32_t node, float opacity, uint32_t interactive, uint32_t disabled_styled);
// A record of these values, its arena ranges empty.
struct snap_port snap_port_new(uint32_t node, uint32_t axes, uint32_t mandatory, float padding_top, float padding_right, float padding_bottom, float padding_left);
// A record of these values, its arena ranges empty.
struct snap_area snap_area_new(uint32_t node, uint32_t owner, uint32_t stop_always, uint32_t x_align, uint32_t y_align, float x, float y, float width, float height);
// A record of these values, its arena ranges empty.
struct scene_href scene_href_new(uint32_t node, uint32_t external, uint32_t springload);
// A record of these values, its arena ranges empty.
struct gesture gesture_new(uint32_t node, uint32_t style_mask, float tx, float ty, float scale, float rotate, float opacity, float height, uint32_t target_depth);
// A record of these values, its arena ranges empty.
struct reorder reorder_new(uint32_t node, uint32_t role, uint32_t parent_list, uint32_t row_node, uint32_t flags, uint32_t index, uint32_t id_len, float first_y);
// A record of these values, its arena ranges empty.
struct chrome chrome_new(uint32_t node, uint32_t bar, uint32_t mode, uint32_t title_mode, uint32_t scroll, uint32_t header, uint32_t back, uint32_t title_weight, uint32_t subtitle, uint32_t implicit_backgrounds, uint32_t selected_detent, uint32_t detent_request, uint32_t sheet_grabber);
// A record of these values, its arena ranges empty.
struct chrome_item chrome_item_new(uint32_t node, uint32_t route, uint32_t header, uint32_t ordinal, uint32_t flags, uint32_t results);
// A record of these values, its arena ranges empty.
struct viewport_fit viewport_fit_new(uint32_t node, uint32_t cover);
// A record of these values, its arena ranges empty.
struct scene_covered scene_covered_new(uint32_t node, uint32_t whole);
// A record of these values, its arena ranges empty.
struct video_media video_media_new(uint32_t node, uint32_t flags, uint32_t fit, float volume, float rate, float position);
// A record of these values, its arena ranges empty.
struct native_view_data native_view_data_new(uint32_t node);
// A record of these values, its arena ranges empty.
struct tab_bar tab_bar_new(uint32_t node, uint32_t outlet, uint32_t accessory, uint32_t hidden, uint32_t selected_index, uint32_t item_count, uint32_t minimize, uint32_t adaptive);
// A record of these values, its arena ranges empty.
struct tab_bar_accessory tab_bar_accessory_new(uint32_t node, uint32_t bar);
// A record of these values, its arena ranges empty.
struct tab_bar_item tab_bar_item_new(uint32_t node, uint32_t bar, uint32_t ordinal, uint32_t flags);
// A record of these values, its arena ranges empty.
struct scene_box_shadow scene_box_shadow_new(uint32_t node);
// A record of these values, its arena ranges empty.
struct transform transform_new(uint32_t node, float tx, float ty, float tx_pct, float ty_pct, float tz, float scale, float scale_y, float angle, float axis_x, float axis_y, float axis_z, uint32_t continuous, uint32_t touch_action, uint32_t transitions, struct transition_timing scale_timing, struct transition_timing opacity_timing, struct transition_timing translate_timing, struct transition_timing height_timing, struct transition_timing layout_timing, struct transition_timing rotate_timing, struct transition_timing background_timing);
// A record of these values, its arena ranges empty.
struct menu_command menu_command_new(uint32_t node, uint32_t flags);
// A record of these values, its arena ranges empty.
struct form_control form_control_new(uint32_t node, uint32_t flags, float value, float min, float max, float step);
#endif
#if EXACT_NATIVE || EXACT_SHORTCUTS
// A record of these values, its arena ranges empty.
struct shortcut shortcut_new(uint32_t node);
#endif
#if EXACT_NATIVE
// A record of these values, its arena ranges empty.
struct context_menu context_menu_new(uint32_t node, uint32_t target, uint32_t menu_order);
#endif
#if EXACT_VECTORS
// A record of these values, its arena ranges empty.
struct vector_paint vector_paint_new(uint32_t node, uint32_t site, uint32_t current, uint32_t light, uint32_t dark, uint32_t fill, uint32_t fill_light, uint32_t fill_dark, uint32_t stroke, uint32_t stroke_light, uint32_t stroke_dark, float radius, float stroke_width, float stroke_opacity, float dash_offset);
#endif
// A record of these values, its arena ranges empty.
struct scroll_extent scroll_extent_new(uint32_t node, float width, float height, uint32_t keyboard_dismissal, uint32_t report_axis);
#if EXACT_NATIVE
// A record of these values, its arena ranges empty.
struct field_insets field_insets_new(uint32_t node, float top, float right, float bottom, float left);
// A record of these values, its arena ranges empty.
struct web_view_source web_view_source_new(uint32_t node);
#endif
#if EXACT_NATIVE || EXACT_ADVISORY
// A record of these values, its arena ranges empty.
struct advisory_title advisory_title_new(uint32_t node);
#endif
#if EXACT_NATIVE
// A record of these values, its arena ranges empty.
struct pointer_target pointer_target_new(uint32_t node, uint32_t down, uint32_t motion, uint32_t up, uint32_t wheel, uint32_t history, uint64_t history_visit);
// A record of these values, its arena ranges empty.
struct scene_drag_offer scene_drag_offer_new(uint32_t node, uint32_t plain_end, uint32_t html_end, uint32_t type_end, uint32_t data_end, uint32_t assets_end, uint32_t has_pictures, uint32_t drag_start, uint32_t drag_end, uint32_t lift_shape, float lift_inset, float lift_radius, uint32_t lift_ground);
// A record of these values, its arena ranges empty.
struct drop_target drop_target_new(uint32_t node, uint32_t type_end, uint32_t drag_enter, uint32_t drag_over, uint32_t drag_leave);
// A record of these values, its arena ranges empty.
struct press_cue press_cue_new(uint32_t node, uint32_t cue);
// A record of these values, its arena ranges empty.
struct foreground_blur foreground_blur_new(uint32_t node, float radius);
// A record of these values, its arena ranges empty.
struct scroll_edge scroll_edge_new(uint32_t node, uint32_t effect, uint32_t soft, uint32_t hard, uint32_t hidden);
// A record of these values, its arena ranges empty.
struct scene_refresh scene_refresh_new(uint32_t node, uint32_t flags);
// A record of these values, its arena ranges empty.
struct press_feedback press_feedback_new(uint32_t node, float opacity, float scale, uint32_t bg_light, uint32_t bg_dark, uint32_t flags);
// A record of these values, its arena ranges empty.
struct keyframe_anim keyframe_anim_new(uint32_t node, uint32_t flags);
// A record of these values, its arena ranges empty.
struct linear_gradient linear_gradient_new(uint32_t node, float start_x, float start_y, float end_x, float end_y, struct gradient_ramp light, struct gradient_ramp dark);
// A record of these values, its arena ranges empty.
struct text_selection text_selection_new(uint32_t node, uint32_t enabled);
// A record of these values, its arena ranges empty.
struct keyboard_hints keyboard_hints_new(uint32_t node, uint32_t flags, int64_t rank);
// A record of these values, its arena ranges empty.
struct scroll_placement scroll_placement_new(uint32_t node, uint32_t sequence, uint32_t input_epoch, uint32_t kind, uint32_t run, float total);
#endif
// A record of these values, its arena ranges empty.
struct border_pattern border_pattern_new(uint32_t node, uint32_t styles);
enum : uint32_t { BORDER_PATTERN_ACCENT_SHIFT = 27 };
#if EXACT_NATIVE
// A record of these values, its arena ranges empty.
struct system_bars system_bars_new(uint32_t node, uint32_t style, uint32_t visibility, uint32_t fade);
// A record of these values, its arena ranges empty.
struct scene_scroll_policy scene_scroll_policy_new(uint32_t node, uint32_t mode, uint32_t indicators, float content_top, float content_right, float content_bottom, float content_left, float vertical_top, float vertical_right, float vertical_bottom, float vertical_left, float horizontal_top, float horizontal_right, float horizontal_bottom, float horizontal_left);
// A record of these values, its arena ranges empty.
struct view_margins view_margins_new(uint32_t node, uint32_t mode, uint32_t preserve, uint32_t from_safe_area, float top, float right_or_leading, float bottom, float left_or_trailing);
// A record of these values, its arena ranges empty.
struct scene_controller_margins scene_controller_margins_new(uint32_t node, uint32_t minimum);
// A record of these values, its arena ranges empty.
struct scene_scroll_position scene_scroll_position_new(uint32_t node, uint32_t axes, float left, float top);
#endif
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
// A record of these values, its arena ranges empty.
struct scene_markdown_runs scene_markdown_runs_new(uint32_t node);
#endif
#if EXACT_AUDIO
// A record of these values, its arena ranges empty.
struct audio_playback audio_playback_new(uint32_t node, float volume, float rate);
#endif
#if EXACT_HATCHES
// A record of these values, its arena ranges empty.
struct hatch hatch_new(uint32_t node);
#endif
#if EXACT_NATIVE
// A record of these values, its arena ranges empty.
struct paragraph_links paragraph_links_new(uint32_t node);
#endif
#if EXACT_FIELD_DECORATIONS
// A record of these values, its arena ranges empty.
struct field_decorations field_decorations_new(uint32_t node);
#endif
#if EXACT_NATIVE
// A record of these values, its arena ranges empty.
struct route_source route_source_new(uint32_t node, uint32_t source);
// A record of these values, its arena ranges empty.
struct access_actions access_actions_new(uint32_t node);
// A record of these values, its arena ranges empty.
struct access_details access_details_new(uint32_t node);
#endif
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
// A record of these values, its arena ranges empty.
struct scene_text_language scene_text_language_new(uint32_t node);
#endif
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
// A record of these values, its arena ranges empty.
struct scroll_clip scroll_clip_new(uint32_t node, float x, float y);
#endif
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
// A record of these values, its arena ranges empty.
struct scroll_zoom scroll_zoom_new(uint32_t node, float max);
#endif
enum : uint32_t { STATE_SELECTED = 1 };
enum : uint32_t { STATE_CHECKED = 2 };
enum : uint32_t { PRESSED = 4 };
enum : uint32_t { STATE_HIDDEN = 16 };
enum : uint32_t { STATE_VALUED = 32 };
enum : uint32_t { DISPLAYNONE = 1024 };
enum : uint32_t { CUSTOMSEGMENTS = 16384 };
enum : uint32_t { BOUNDLIST = 131072 };
enum : uint32_t { SELECTIONMODE = 262144 };
// Every spelling, in the order of the values.
#define ARRAY_SPELLINGS TEXT("Nodes Texts Labels Roles Fonts Slops Entries Sites Paints Stacking Colours Clips Headings Typography Images Imagery Fields Dialogs Dialogparts Invocations Effects Snapports Snapareas Hrefs Gestures Reorders Chrome ChromeItems Viewports Covered Videos NativeViews Materials TabBars TabBarAccessories TabBarItems Shadows Transforms MenuCommands FormControls Shortcuts ContextMenus Vectors ScrollExtents FieldInsets WebviewSources AdvisoryTitles PointerTargets DragOffers DropTargets PressCues ForegroundBlurs ScrollEdges Refreshes PressFeedback KeyframeAnims Gradients TextSelections KeyboardHints ScrollPlacements BorderPatterns SystemBars ScrollPolicies ViewMargins ControllerMargins ScrollPositions MarkdownRuns AudioPlayback Hatches ParagraphLinks ButtonFaces FieldDecorations RouteSources AccessActions AccessDetails Children Removals Utf8 ColourRoles RowTemplates RuntimeVectors VectorHitTargets TextLanguages ScrollClips HoverFeedback ScrollZooms Replaces Positions")
// The value a record carries.
struct array_option array_of(uint32_t value);
bool scene_sparse_equal(const struct scene_sparse *self, const struct scene_sparse *other);
#if EXACT_SCENE_COLOURS || EXACT_TEXT_LANGUAGE || EXACT_SCROLL_CLIP || EXACT_HOVER_LOOK || EXACT_SCROLL_ZOOM
const struct sparse_sides *scene_sparse_deref(const struct scene_sparse *self);
struct sparse_sides *scene_sparse_deref_mut(struct scene_sparse *self);
#endif
// An array's elements for a C reader: their address and count.
struct u8_ref_size_pair scene_revision_array(const struct scene_revision *self, enum array array);
// The bytes a consumer reads: the header and every array.
size_t scene_revision_size(const struct scene_revision *self);
extern const enum scene_table SCENE_TEXT_TABLE;
#define SCENE_TEXT_BY_NODE true
#define SCENE_TEXT_HAS_TEXT true
uint64_t scene_text_key(struct scene_text self);
struct u32_u32_pair scene_text_text(struct scene_text self);
void scene_text_set_text(struct scene_text *self, struct u32_u32_pair at);
struct scene_text_list scene_text_rows(const struct scene_revision *r);
struct scene_text_list *scene_text_rows_mut(struct scene_revision *r);
struct u64_scene_text_slice_pair_map scene_text_of(const struct scene_sides *s);
struct u64_scene_text_slice_pair_map *scene_text_of_mut(struct scene_sides *s);
bool scene_text_validate(struct scene_text self, struct slice *error);
bool scene_text_validate_text(struct scene_text self, struct slice _text, struct slice *error);
extern const enum scene_table SCENE_LABEL_TABLE;
#define SCENE_LABEL_BY_NODE true
#define SCENE_LABEL_HAS_TEXT true
uint64_t scene_label_key(struct scene_label self);
struct u32_u32_pair scene_label_text(struct scene_label self);
void scene_label_set_text(struct scene_label *self, struct u32_u32_pair at);
struct scene_label_list scene_label_rows(const struct scene_revision *r);
struct scene_label_list *scene_label_rows_mut(struct scene_revision *r);
struct u64_scene_label_slice_pair_map scene_label_of(const struct scene_sides *s);
struct u64_scene_label_slice_pair_map *scene_label_of_mut(struct scene_sides *s);
bool scene_label_validate(struct scene_label self, struct slice *error);
bool scene_label_validate_text(struct scene_label self, struct slice _text, struct slice *error);
extern const enum scene_table SCENE_AUTHORED_TABLE;
#define SCENE_AUTHORED_BY_NODE true
#define SCENE_AUTHORED_HAS_TEXT false
uint64_t scene_authored_key(struct scene_authored self);
void scene_authored_set_text(struct scene_authored *self, struct u32_u32_pair at);
struct scene_authored_list scene_authored_rows(const struct scene_revision *r);
struct scene_authored_list *scene_authored_rows_mut(struct scene_revision *r);
struct u64_scene_authored_slice_pair_map scene_authored_of(const struct scene_sides *s);
struct u64_scene_authored_slice_pair_map *scene_authored_of_mut(struct scene_sides *s);
bool scene_authored_validate(struct scene_authored self, struct slice *error);
extern const enum scene_table SCENE_FONT_TABLE;
#define SCENE_FONT_BY_NODE true
#define SCENE_FONT_HAS_TEXT false
uint64_t scene_font_key(struct scene_font self);
void scene_font_set_text(struct scene_font *self, struct u32_u32_pair at);
struct scene_font_list scene_font_rows(const struct scene_revision *r);
struct scene_font_list *scene_font_rows_mut(struct scene_revision *r);
struct u64_scene_font_slice_pair_map scene_font_of(const struct scene_sides *s);
struct u64_scene_font_slice_pair_map *scene_font_of_mut(struct scene_sides *s);
bool scene_font_validate(struct scene_font self, struct slice *error);
extern const enum scene_table SLOP_TABLE;
#define SLOP_BY_NODE true
#define SLOP_HAS_TEXT false
uint64_t slop_key(struct slop self);
void slop_set_text(struct slop *self, struct u32_u32_pair at);
struct slop_list slop_rows(const struct scene_revision *r);
struct slop_list *slop_rows_mut(struct scene_revision *r);
struct u64_slop_slice_pair_map slop_of(const struct scene_sides *s);
struct u64_slop_slice_pair_map *slop_of_mut(struct scene_sides *s);
bool slop_validate(struct slop self, struct slice *error);
extern const enum scene_table SCENE_ENTRY_TABLE;
#define SCENE_ENTRY_BY_NODE false
#define SCENE_ENTRY_HAS_TEXT true
uint64_t scene_entry_key(const struct scene_entry *self);
struct u32_u32_pair scene_entry_text(const struct scene_entry *self);
void scene_entry_set_text(struct scene_entry *self, struct u32_u32_pair at);
struct scene_entry_list scene_entry_rows(const struct scene_revision *r);
struct scene_entry_list *scene_entry_rows_mut(struct scene_revision *r);
struct u64_scene_entry_slice_pair_map scene_entry_of(const struct scene_sides *s);
struct u64_scene_entry_slice_pair_map *scene_entry_of_mut(struct scene_sides *s);
bool scene_entry_validate(const struct scene_entry *self, struct slice *error);
bool scene_entry_validate_text(const struct scene_entry *self, struct slice _text, struct slice *error);
extern const enum scene_table SCENE_SITE_TABLE;
#define SCENE_SITE_BY_NODE true
#define SCENE_SITE_HAS_TEXT false
uint64_t scene_site_key(struct scene_site self);
void scene_site_set_text(struct scene_site *self, struct u32_u32_pair at);
struct scene_site_list scene_site_rows(const struct scene_revision *r);
struct scene_site_list *scene_site_rows_mut(struct scene_revision *r);
struct u64_scene_site_slice_pair_map scene_site_of(const struct scene_sides *s);
struct u64_scene_site_slice_pair_map *scene_site_of_mut(struct scene_sides *s);
bool scene_site_validate(struct scene_site self, struct slice *error);
extern const enum scene_table SCENE_PAINT_TABLE;
#define SCENE_PAINT_BY_NODE true
#define SCENE_PAINT_HAS_TEXT false
uint64_t scene_paint_key(const struct scene_paint *self);
void scene_paint_set_text(struct scene_paint *self, struct u32_u32_pair at);
struct scene_paint_list scene_paint_rows(const struct scene_revision *r);
struct scene_paint_list *scene_paint_rows_mut(struct scene_revision *r);
struct u64_scene_paint_slice_pair_map scene_paint_of(const struct scene_sides *s);
struct u64_scene_paint_slice_pair_map *scene_paint_of_mut(struct scene_sides *s);
bool scene_paint_validate(const struct scene_paint *self, struct slice *error);
extern const enum scene_table SCENE_PAINT_ORDER_TABLE;
#define SCENE_PAINT_ORDER_BY_NODE true
#define SCENE_PAINT_ORDER_HAS_TEXT false
uint64_t scene_paint_order_key(struct scene_paint_order self);
void scene_paint_order_set_text(struct scene_paint_order *self, struct u32_u32_pair at);
struct scene_paint_order_list scene_paint_order_rows(const struct scene_revision *r);
struct scene_paint_order_list *scene_paint_order_rows_mut(struct scene_revision *r);
struct u64_scene_paint_order_slice_pair_map scene_paint_order_of(const struct scene_sides *s);
struct u64_scene_paint_order_slice_pair_map *scene_paint_order_of_mut(struct scene_sides *s);
bool scene_paint_order_validate(struct scene_paint_order self, struct slice *error);
extern const enum scene_table TEXT_COLOUR_TABLE;
#define TEXT_COLOUR_BY_NODE true
#define TEXT_COLOUR_HAS_TEXT false
uint64_t text_colour_key(struct text_colour self);
void text_colour_set_text(struct text_colour *self, struct u32_u32_pair at);
struct text_colour_list text_colour_rows(const struct scene_revision *r);
struct text_colour_list *text_colour_rows_mut(struct scene_revision *r);
struct u64_text_colour_slice_pair_map text_colour_of(const struct scene_sides *s);
struct u64_text_colour_slice_pair_map *text_colour_of_mut(struct scene_sides *s);
bool text_colour_validate(struct text_colour self, struct slice *error);
extern const enum scene_table CLIP_RECT_TABLE;
#define CLIP_RECT_BY_NODE true
#define CLIP_RECT_HAS_TEXT false
uint64_t clip_rect_key(struct clip_rect self);
void clip_rect_set_text(struct clip_rect *self, struct u32_u32_pair at);
struct clip_rect_list clip_rect_rows(const struct scene_revision *r);
struct clip_rect_list *clip_rect_rows_mut(struct scene_revision *r);
struct u64_clip_rect_slice_pair_map clip_rect_of(const struct scene_sides *s);
struct u64_clip_rect_slice_pair_map *clip_rect_of_mut(struct scene_sides *s);
bool clip_rect_validate(struct clip_rect self, struct slice *error);
extern const enum scene_table HEADING_TABLE;
#define HEADING_BY_NODE true
#define HEADING_HAS_TEXT false
uint64_t heading_key(struct heading self);
void heading_set_text(struct heading *self, struct u32_u32_pair at);
struct heading_list heading_rows(const struct scene_revision *r);
struct heading_list *heading_rows_mut(struct scene_revision *r);
struct u64_heading_slice_pair_map heading_of(const struct scene_sides *s);
struct u64_heading_slice_pair_map *heading_of_mut(struct scene_sides *s);
bool heading_validate(struct heading self, struct slice *error);
extern const enum scene_table SCENE_TEXT_STYLE_TABLE;
#define SCENE_TEXT_STYLE_BY_NODE true
#define SCENE_TEXT_STYLE_HAS_TEXT false
uint64_t scene_text_style_key(const struct scene_text_style *self);
void scene_text_style_set_text(struct scene_text_style *self, struct u32_u32_pair at);
struct scene_text_style_list scene_text_style_rows(const struct scene_revision *r);
struct scene_text_style_list *scene_text_style_rows_mut(struct scene_revision *r);
struct u64_scene_text_style_slice_pair_map scene_text_style_of(const struct scene_sides *s);
struct u64_scene_text_style_slice_pair_map *scene_text_style_of_mut(struct scene_sides *s);
bool scene_text_style_validate(const struct scene_text_style *self, struct slice *error);
#if EXACT_CANVAS_IMAGES
extern const enum scene_table IMAGE_SOURCE_TABLE;
#endif
#define IMAGE_SOURCE_BY_NODE true
#define IMAGE_SOURCE_HAS_TEXT true
#if EXACT_CANVAS_IMAGES
uint64_t image_source_key(struct image_source self);
struct u32_u32_pair image_source_text(struct image_source self);
void image_source_set_text(struct image_source *self, struct u32_u32_pair at);
struct image_source_list image_source_rows(const struct scene_revision *r);
struct image_source_list *image_source_rows_mut(struct scene_revision *r);
struct u64_image_source_slice_pair_map image_source_of(const struct scene_sides *s);
struct u64_image_source_slice_pair_map *image_source_of_mut(struct scene_sides *s);
bool image_source_validate(struct image_source self, struct slice *error);
bool image_source_validate_text(struct image_source self, struct slice _text, struct slice *error);
extern const enum scene_table IMAGE_STYLE_TABLE;
#endif
#define IMAGE_STYLE_BY_NODE true
#define IMAGE_STYLE_HAS_TEXT false
#if EXACT_CANVAS_IMAGES
uint64_t image_style_key(const struct image_style *self);
void image_style_set_text(struct image_style *self, struct u32_u32_pair at);
struct image_style_list image_style_rows(const struct scene_revision *r);
struct image_style_list *image_style_rows_mut(struct scene_revision *r);
struct u64_image_style_slice_pair_map image_style_of(const struct scene_sides *s);
struct u64_image_style_slice_pair_map *image_style_of_mut(struct scene_sides *s);
bool image_style_validate(const struct image_style *self, struct slice *error);
#endif
#if EXACT_NATIVE
extern const enum scene_table FIELD_HINTS_TABLE;
#endif
#define FIELD_HINTS_BY_NODE true
#define FIELD_HINTS_HAS_TEXT true
#if EXACT_NATIVE
uint64_t field_hints_key(const struct field_hints *self);
struct u32_u32_pair field_hints_text(const struct field_hints *self);
void field_hints_set_text(struct field_hints *self, struct u32_u32_pair at);
struct field_hints_list field_hints_rows(const struct scene_revision *r);
struct field_hints_list *field_hints_rows_mut(struct scene_revision *r);
struct u64_field_hints_slice_pair_map field_hints_of(const struct scene_sides *s);
struct u64_field_hints_slice_pair_map *field_hints_of_mut(struct scene_sides *s);
bool field_hints_validate(const struct field_hints *self, struct slice *error);
bool field_hints_validate_text(const struct field_hints *self, struct slice _text, struct slice *error);
extern const enum scene_table SCENE_DIALOG_TABLE;
#endif
#define SCENE_DIALOG_BY_NODE true
#define SCENE_DIALOG_HAS_TEXT true
#if EXACT_NATIVE
uint64_t scene_dialog_key(const struct scene_dialog *self);
struct u32_u32_pair scene_dialog_text(const struct scene_dialog *self);
void scene_dialog_set_text(struct scene_dialog *self, struct u32_u32_pair at);
struct scene_dialog_list scene_dialog_rows(const struct scene_revision *r);
struct scene_dialog_list *scene_dialog_rows_mut(struct scene_revision *r);
struct u64_scene_dialog_slice_pair_map scene_dialog_of(const struct scene_sides *s);
struct u64_scene_dialog_slice_pair_map *scene_dialog_of_mut(struct scene_sides *s);
bool scene_dialog_validate(const struct scene_dialog *self, struct slice *error);
bool scene_dialog_validate_text(const struct scene_dialog *self, struct slice _text, struct slice *error);
extern const enum scene_table DIALOG_PART_TABLE;
#endif
#define DIALOG_PART_BY_NODE true
#define DIALOG_PART_HAS_TEXT false
#if EXACT_NATIVE
uint64_t dialog_part_key(struct dialog_part self);
void dialog_part_set_text(struct dialog_part *self, struct u32_u32_pair at);
struct dialog_part_list dialog_part_rows(const struct scene_revision *r);
struct dialog_part_list *dialog_part_rows_mut(struct scene_revision *r);
struct u64_dialog_part_slice_pair_map dialog_part_of(const struct scene_sides *s);
struct u64_dialog_part_slice_pair_map *dialog_part_of_mut(struct scene_sides *s);
bool dialog_part_validate(struct dialog_part self, struct slice *error);
extern const enum scene_table SCENE_INVOCATION_TABLE;
#endif
#define SCENE_INVOCATION_BY_NODE true
#define SCENE_INVOCATION_HAS_TEXT false
#if EXACT_NATIVE
uint64_t scene_invocation_key(struct scene_invocation self);
void scene_invocation_set_text(struct scene_invocation *self, struct u32_u32_pair at);
struct scene_invocation_list scene_invocation_rows(const struct scene_revision *r);
struct scene_invocation_list *scene_invocation_rows_mut(struct scene_revision *r);
struct u64_scene_invocation_slice_pair_map scene_invocation_of(const struct scene_sides *s);
struct u64_scene_invocation_slice_pair_map *scene_invocation_of_mut(struct scene_sides *s);
bool scene_invocation_validate(struct scene_invocation self, struct slice *error);
extern const enum scene_table SCENE_EFFECT_TABLE;
#endif
#define SCENE_EFFECT_BY_NODE true
#define SCENE_EFFECT_HAS_TEXT false
#if EXACT_NATIVE
uint64_t scene_effect_key(struct scene_effect self);
void scene_effect_set_text(struct scene_effect *self, struct u32_u32_pair at);
struct scene_effect_list scene_effect_rows(const struct scene_revision *r);
struct scene_effect_list *scene_effect_rows_mut(struct scene_revision *r);
struct u64_scene_effect_slice_pair_map scene_effect_of(const struct scene_sides *s);
struct u64_scene_effect_slice_pair_map *scene_effect_of_mut(struct scene_sides *s);
bool scene_effect_validate(struct scene_effect self, struct slice *error);
extern const enum scene_table SNAP_PORT_TABLE;
#endif
#define SNAP_PORT_BY_NODE true
#define SNAP_PORT_HAS_TEXT false
#if EXACT_NATIVE
uint64_t snap_port_key(struct snap_port self);
void snap_port_set_text(struct snap_port *self, struct u32_u32_pair at);
struct snap_port_list snap_port_rows(const struct scene_revision *r);
struct snap_port_list *snap_port_rows_mut(struct scene_revision *r);
struct u64_snap_port_slice_pair_map snap_port_of(const struct scene_sides *s);
struct u64_snap_port_slice_pair_map *snap_port_of_mut(struct scene_sides *s);
bool snap_port_validate(struct snap_port self, struct slice *error);
extern const enum scene_table SNAP_AREA_TABLE;
#endif
#define SNAP_AREA_BY_NODE true
#define SNAP_AREA_HAS_TEXT false
#if EXACT_NATIVE
uint64_t snap_area_key(const struct snap_area *self);
void snap_area_set_text(struct snap_area *self, struct u32_u32_pair at);
struct snap_area_list snap_area_rows(const struct scene_revision *r);
struct snap_area_list *snap_area_rows_mut(struct scene_revision *r);
struct u64_snap_area_slice_pair_map snap_area_of(const struct scene_sides *s);
struct u64_snap_area_slice_pair_map *snap_area_of_mut(struct scene_sides *s);
bool snap_area_validate(const struct snap_area *self, struct slice *error);
extern const enum scene_table SCENE_HREF_TABLE;
#endif
#define SCENE_HREF_BY_NODE true
#define SCENE_HREF_HAS_TEXT true
#if EXACT_NATIVE
uint64_t scene_href_key(struct scene_href self);
struct u32_u32_pair scene_href_text(struct scene_href self);
void scene_href_set_text(struct scene_href *self, struct u32_u32_pair at);
struct scene_href_list scene_href_rows(const struct scene_revision *r);
struct scene_href_list *scene_href_rows_mut(struct scene_revision *r);
struct u64_scene_href_slice_pair_map scene_href_of(const struct scene_sides *s);
struct u64_scene_href_slice_pair_map *scene_href_of_mut(struct scene_sides *s);
bool scene_href_validate(struct scene_href self, struct slice *error);
bool scene_href_validate_text(struct scene_href self, struct slice _text, struct slice *error);
extern const enum scene_table GESTURE_TABLE;
#endif
#define GESTURE_BY_NODE true
#define GESTURE_HAS_TEXT true
#if EXACT_NATIVE
uint64_t gesture_key(const struct gesture *self);
struct u32_u32_pair gesture_text(const struct gesture *self);
void gesture_set_text(struct gesture *self, struct u32_u32_pair at);
struct gesture_list gesture_rows(const struct scene_revision *r);
struct gesture_list *gesture_rows_mut(struct scene_revision *r);
struct u64_gesture_slice_pair_map gesture_of(const struct scene_sides *s);
struct u64_gesture_slice_pair_map *gesture_of_mut(struct scene_sides *s);
bool gesture_validate(const struct gesture *self, struct slice *error);
bool gesture_validate_text(const struct gesture *self, struct slice _text, struct slice *error);
extern const enum scene_table REORDER_TABLE;
#endif
#define REORDER_BY_NODE true
#define REORDER_HAS_TEXT true
#if EXACT_NATIVE
uint64_t reorder_key(const struct reorder *self);
struct u32_u32_pair reorder_text(const struct reorder *self);
void reorder_set_text(struct reorder *self, struct u32_u32_pair at);
struct reorder_list reorder_rows(const struct scene_revision *r);
struct reorder_list *reorder_rows_mut(struct scene_revision *r);
struct u64_reorder_slice_pair_map reorder_of(const struct scene_sides *s);
struct u64_reorder_slice_pair_map *reorder_of_mut(struct scene_sides *s);
bool reorder_validate(const struct reorder *self, struct slice *error);
bool reorder_validate_text(const struct reorder *self, struct slice _text, struct slice *error);
extern const enum scene_table CHROME_TABLE;
#endif
#define CHROME_BY_NODE true
#define CHROME_HAS_TEXT true
#if EXACT_NATIVE
uint64_t chrome_key(const struct chrome *self);
struct u32_u32_pair chrome_text(const struct chrome *self);
void chrome_set_text(struct chrome *self, struct u32_u32_pair at);
struct chrome_list chrome_rows(const struct scene_revision *r);
struct chrome_list *chrome_rows_mut(struct scene_revision *r);
struct u64_chrome_slice_pair_map chrome_of(const struct scene_sides *s);
struct u64_chrome_slice_pair_map *chrome_of_mut(struct scene_sides *s);
bool chrome_validate(const struct chrome *self, struct slice *error);
bool chrome_validate_text(const struct chrome *self, struct slice _text, struct slice *error);
extern const enum scene_table CHROME_ITEM_TABLE;
#endif
#define CHROME_ITEM_BY_NODE true
#define CHROME_ITEM_HAS_TEXT true
#if EXACT_NATIVE
uint64_t chrome_item_key(struct chrome_item self);
struct u32_u32_pair chrome_item_text(struct chrome_item self);
void chrome_item_set_text(struct chrome_item *self, struct u32_u32_pair at);
struct chrome_item_list chrome_item_rows(const struct scene_revision *r);
struct chrome_item_list *chrome_item_rows_mut(struct scene_revision *r);
struct u64_chrome_item_slice_pair_map chrome_item_of(const struct scene_sides *s);
struct u64_chrome_item_slice_pair_map *chrome_item_of_mut(struct scene_sides *s);
bool chrome_item_validate(struct chrome_item self, struct slice *error);
bool chrome_item_validate_text(struct chrome_item self, struct slice _text, struct slice *error);
extern const enum scene_table VIEWPORT_FIT_TABLE;
#endif
#define VIEWPORT_FIT_BY_NODE true
#define VIEWPORT_FIT_HAS_TEXT false
#if EXACT_NATIVE
uint64_t viewport_fit_key(struct viewport_fit self);
void viewport_fit_set_text(struct viewport_fit *self, struct u32_u32_pair at);
struct viewport_fit_list viewport_fit_rows(const struct scene_revision *r);
struct viewport_fit_list *viewport_fit_rows_mut(struct scene_revision *r);
struct u64_viewport_fit_slice_pair_map viewport_fit_of(const struct scene_sides *s);
struct u64_viewport_fit_slice_pair_map *viewport_fit_of_mut(struct scene_sides *s);
bool viewport_fit_validate(struct viewport_fit self, struct slice *error);
extern const enum scene_table SCENE_COVERED_TABLE;
#endif
#define SCENE_COVERED_BY_NODE true
#define SCENE_COVERED_HAS_TEXT false
#if EXACT_NATIVE
uint64_t scene_covered_key(struct scene_covered self);
void scene_covered_set_text(struct scene_covered *self, struct u32_u32_pair at);
struct scene_covered_list scene_covered_rows(const struct scene_revision *r);
struct scene_covered_list *scene_covered_rows_mut(struct scene_revision *r);
struct u64_scene_covered_slice_pair_map scene_covered_of(const struct scene_sides *s);
struct u64_scene_covered_slice_pair_map *scene_covered_of_mut(struct scene_sides *s);
bool scene_covered_validate(struct scene_covered self, struct slice *error);
extern const enum scene_table VIDEO_MEDIA_TABLE;
#endif
#define VIDEO_MEDIA_BY_NODE true
#define VIDEO_MEDIA_HAS_TEXT true
#if EXACT_NATIVE
uint64_t video_media_key(struct video_media self);
struct u32_u32_pair video_media_text(struct video_media self);
void video_media_set_text(struct video_media *self, struct u32_u32_pair at);
struct video_media_list video_media_rows(const struct scene_revision *r);
struct video_media_list *video_media_rows_mut(struct scene_revision *r);
struct u64_video_media_slice_pair_map video_media_of(const struct scene_sides *s);
struct u64_video_media_slice_pair_map *video_media_of_mut(struct scene_sides *s);
bool video_media_validate(struct video_media self, struct slice *error);
bool video_media_validate_text(struct video_media self, struct slice _text, struct slice *error);
extern const enum scene_table NATIVE_VIEW_DATA_TABLE;
#endif
#define NATIVE_VIEW_DATA_BY_NODE true
#define NATIVE_VIEW_DATA_HAS_TEXT true
#if EXACT_NATIVE
uint64_t native_view_data_key(struct native_view_data self);
struct u32_u32_pair native_view_data_text(struct native_view_data self);
void native_view_data_set_text(struct native_view_data *self, struct u32_u32_pair at);
struct native_view_data_list native_view_data_rows(const struct scene_revision *r);
struct native_view_data_list *native_view_data_rows_mut(struct scene_revision *r);
struct u64_native_view_data_slice_pair_map native_view_data_of(const struct scene_sides *s);
struct u64_native_view_data_slice_pair_map *native_view_data_of_mut(struct scene_sides *s);
bool native_view_data_validate(struct native_view_data self, struct slice *error);
bool native_view_data_validate_text(struct native_view_data self, struct slice _text, struct slice *error);
extern const enum scene_table SCENE_MATERIAL_TABLE;
#endif
#define SCENE_MATERIAL_BY_NODE true
#define SCENE_MATERIAL_HAS_TEXT false
#if EXACT_NATIVE
uint64_t scene_material_key(const struct scene_material *self);
void scene_material_set_text(struct scene_material *self, struct u32_u32_pair at);
struct scene_material_list scene_material_rows(const struct scene_revision *r);
struct scene_material_list *scene_material_rows_mut(struct scene_revision *r);
struct u64_scene_material_slice_pair_map scene_material_of(const struct scene_sides *s);
struct u64_scene_material_slice_pair_map *scene_material_of_mut(struct scene_sides *s);
bool scene_material_validate(const struct scene_material *self, struct slice *error);
extern const enum scene_table TAB_BAR_TABLE;
#endif
#define TAB_BAR_BY_NODE true
#define TAB_BAR_HAS_TEXT false
#if EXACT_NATIVE
uint64_t tab_bar_key(struct tab_bar self);
void tab_bar_set_text(struct tab_bar *self, struct u32_u32_pair at);
struct tab_bar_list tab_bar_rows(const struct scene_revision *r);
struct tab_bar_list *tab_bar_rows_mut(struct scene_revision *r);
struct u64_tab_bar_slice_pair_map tab_bar_of(const struct scene_sides *s);
struct u64_tab_bar_slice_pair_map *tab_bar_of_mut(struct scene_sides *s);
bool tab_bar_validate(struct tab_bar self, struct slice *error);
extern const enum scene_table TAB_BAR_ACCESSORY_TABLE;
#endif
#define TAB_BAR_ACCESSORY_BY_NODE true
#define TAB_BAR_ACCESSORY_HAS_TEXT false
#if EXACT_NATIVE
uint64_t tab_bar_accessory_key(struct tab_bar_accessory self);
void tab_bar_accessory_set_text(struct tab_bar_accessory *self, struct u32_u32_pair at);
struct tab_bar_accessory_list tab_bar_accessory_rows(const struct scene_revision *r);
struct tab_bar_accessory_list *tab_bar_accessory_rows_mut(struct scene_revision *r);
struct u64_tab_bar_accessory_slice_pair_map tab_bar_accessory_of(const struct scene_sides *s);
struct u64_tab_bar_accessory_slice_pair_map *tab_bar_accessory_of_mut(struct scene_sides *s);
bool tab_bar_accessory_validate(struct tab_bar_accessory self, struct slice *error);
extern const enum scene_table TAB_BAR_ITEM_TABLE;
#endif
#define TAB_BAR_ITEM_BY_NODE true
#define TAB_BAR_ITEM_HAS_TEXT true
#if EXACT_NATIVE
uint64_t tab_bar_item_key(struct tab_bar_item self);
struct u32_u32_pair tab_bar_item_text(struct tab_bar_item self);
void tab_bar_item_set_text(struct tab_bar_item *self, struct u32_u32_pair at);
struct tab_bar_item_list tab_bar_item_rows(const struct scene_revision *r);
struct tab_bar_item_list *tab_bar_item_rows_mut(struct scene_revision *r);
struct u64_tab_bar_item_slice_pair_map tab_bar_item_of(const struct scene_sides *s);
struct u64_tab_bar_item_slice_pair_map *tab_bar_item_of_mut(struct scene_sides *s);
bool tab_bar_item_validate(struct tab_bar_item self, struct slice *error);
bool tab_bar_item_validate_text(struct tab_bar_item self, struct slice _text, struct slice *error);
extern const enum scene_table SCENE_BOX_SHADOW_TABLE;
#endif
#define SCENE_BOX_SHADOW_BY_NODE true
#define SCENE_BOX_SHADOW_HAS_TEXT true
#if EXACT_NATIVE
uint64_t scene_box_shadow_key(struct scene_box_shadow self);
struct u32_u32_pair scene_box_shadow_text(struct scene_box_shadow self);
void scene_box_shadow_set_text(struct scene_box_shadow *self, struct u32_u32_pair at);
struct scene_box_shadow_list scene_box_shadow_rows(const struct scene_revision *r);
struct scene_box_shadow_list *scene_box_shadow_rows_mut(struct scene_revision *r);
struct u64_scene_box_shadow_slice_pair_map scene_box_shadow_of(const struct scene_sides *s);
struct u64_scene_box_shadow_slice_pair_map *scene_box_shadow_of_mut(struct scene_sides *s);
bool scene_box_shadow_validate(struct scene_box_shadow self, struct slice *error);
bool scene_box_shadow_validate_text(struct scene_box_shadow self, struct slice _text, struct slice *error);
extern const enum scene_table TRANSFORM_TABLE;
#endif
#define TRANSFORM_BY_NODE true
#define TRANSFORM_HAS_TEXT false
#if EXACT_NATIVE
uint64_t transform_key(const struct transform *self);
void transform_set_text(struct transform *self, struct u32_u32_pair at);
struct transform_list_items transform_rows(const struct scene_revision *r);
struct transform_list_items *transform_rows_mut(struct scene_revision *r);
struct u64_transform_slice_pair_map transform_of(const struct scene_sides *s);
struct u64_transform_slice_pair_map *transform_of_mut(struct scene_sides *s);
bool transform_validate(const struct transform *self, struct slice *error);
extern const enum scene_table MENU_COMMAND_TABLE;
#endif
#define MENU_COMMAND_BY_NODE true
#define MENU_COMMAND_HAS_TEXT true
#if EXACT_NATIVE
uint64_t menu_command_key(struct menu_command self);
struct u32_u32_pair menu_command_text(struct menu_command self);
void menu_command_set_text(struct menu_command *self, struct u32_u32_pair at);
struct menu_command_list menu_command_rows(const struct scene_revision *r);
struct menu_command_list *menu_command_rows_mut(struct scene_revision *r);
struct u64_menu_command_slice_pair_map menu_command_of(const struct scene_sides *s);
struct u64_menu_command_slice_pair_map *menu_command_of_mut(struct scene_sides *s);
bool menu_command_validate(struct menu_command self, struct slice *error);
bool menu_command_validate_text(struct menu_command self, struct slice _text, struct slice *error);
extern const enum scene_table FORM_CONTROL_TABLE;
#endif
#define FORM_CONTROL_BY_NODE true
#define FORM_CONTROL_HAS_TEXT false
#if EXACT_NATIVE
uint64_t form_control_key(struct form_control self);
void form_control_set_text(struct form_control *self, struct u32_u32_pair at);
struct form_control_list form_control_rows(const struct scene_revision *r);
struct form_control_list *form_control_rows_mut(struct scene_revision *r);
struct u64_form_control_slice_pair_map form_control_of(const struct scene_sides *s);
struct u64_form_control_slice_pair_map *form_control_of_mut(struct scene_sides *s);
bool form_control_validate(struct form_control self, struct slice *error);
#endif
#if EXACT_NATIVE || EXACT_SHORTCUTS
extern const enum scene_table SHORTCUT_TABLE;
#endif
#define SHORTCUT_BY_NODE true
#define SHORTCUT_HAS_TEXT true
#if EXACT_NATIVE || EXACT_SHORTCUTS
uint64_t shortcut_key(struct shortcut self);
struct u32_u32_pair shortcut_text(struct shortcut self);
void shortcut_set_text(struct shortcut *self, struct u32_u32_pair at);
struct shortcut_list shortcut_rows(const struct scene_revision *r);
struct shortcut_list *shortcut_rows_mut(struct scene_revision *r);
struct u64_shortcut_slice_pair_map shortcut_of(const struct scene_sides *s);
struct u64_shortcut_slice_pair_map *shortcut_of_mut(struct scene_sides *s);
bool shortcut_validate(struct shortcut self, struct slice *error);
bool shortcut_validate_text(struct shortcut self, struct slice _text, struct slice *error);
#endif
#if EXACT_NATIVE
extern const enum scene_table CONTEXT_MENU_TABLE;
#endif
#define CONTEXT_MENU_BY_NODE true
#define CONTEXT_MENU_HAS_TEXT false
#if EXACT_NATIVE
uint64_t context_menu_key(struct context_menu self);
void context_menu_set_text(struct context_menu *self, struct u32_u32_pair at);
struct context_menu_list context_menu_rows(const struct scene_revision *r);
struct context_menu_list *context_menu_rows_mut(struct scene_revision *r);
struct u64_context_menu_slice_pair_map context_menu_of(const struct scene_sides *s);
struct u64_context_menu_slice_pair_map *context_menu_of_mut(struct scene_sides *s);
bool context_menu_validate(struct context_menu self, struct slice *error);
#endif
#if EXACT_VECTORS
extern const enum scene_table VECTOR_PAINT_TABLE;
#endif
#define VECTOR_PAINT_BY_NODE true
#define VECTOR_PAINT_HAS_TEXT true
#if EXACT_VECTORS
uint64_t vector_paint_key(const struct vector_paint *self);
struct u32_u32_pair vector_paint_text(const struct vector_paint *self);
void vector_paint_set_text(struct vector_paint *self, struct u32_u32_pair at);
struct vector_paint_list vector_paint_rows(const struct scene_revision *r);
struct vector_paint_list *vector_paint_rows_mut(struct scene_revision *r);
struct u64_vector_paint_slice_pair_map vector_paint_of(const struct scene_sides *s);
struct u64_vector_paint_slice_pair_map *vector_paint_of_mut(struct scene_sides *s);
bool vector_paint_validate(const struct vector_paint *self, struct slice *error);
bool vector_paint_validate_text(const struct vector_paint *self, struct slice _text, struct slice *error);
#endif
extern const enum scene_table SCROLL_EXTENT_TABLE;
#define SCROLL_EXTENT_BY_NODE true
#define SCROLL_EXTENT_HAS_TEXT false
uint64_t scroll_extent_key(struct scroll_extent self);
void scroll_extent_set_text(struct scroll_extent *self, struct u32_u32_pair at);
struct scroll_extent_list scroll_extent_rows(const struct scene_revision *r);
struct scroll_extent_list *scroll_extent_rows_mut(struct scene_revision *r);
struct u64_scroll_extent_slice_pair_map scroll_extent_of(const struct scene_sides *s);
struct u64_scroll_extent_slice_pair_map *scroll_extent_of_mut(struct scene_sides *s);
bool scroll_extent_validate(struct scroll_extent self, struct slice *error);
#if EXACT_NATIVE
extern const enum scene_table FIELD_INSETS_TABLE;
#endif
#define FIELD_INSETS_BY_NODE true
#define FIELD_INSETS_HAS_TEXT false
#if EXACT_NATIVE
uint64_t field_insets_key(struct field_insets self);
void field_insets_set_text(struct field_insets *self, struct u32_u32_pair at);
struct field_insets_list field_insets_rows(const struct scene_revision *r);
struct field_insets_list *field_insets_rows_mut(struct scene_revision *r);
struct u64_field_insets_slice_pair_map field_insets_of(const struct scene_sides *s);
struct u64_field_insets_slice_pair_map *field_insets_of_mut(struct scene_sides *s);
bool field_insets_validate(struct field_insets self, struct slice *error);
extern const enum scene_table WEB_VIEW_SOURCE_TABLE;
#endif
#define WEB_VIEW_SOURCE_BY_NODE true
#define WEB_VIEW_SOURCE_HAS_TEXT true
#if EXACT_NATIVE
uint64_t web_view_source_key(struct web_view_source self);
struct u32_u32_pair web_view_source_text(struct web_view_source self);
void web_view_source_set_text(struct web_view_source *self, struct u32_u32_pair at);
struct web_view_source_list web_view_source_rows(const struct scene_revision *r);
struct web_view_source_list *web_view_source_rows_mut(struct scene_revision *r);
struct u64_web_view_source_slice_pair_map web_view_source_of(const struct scene_sides *s);
struct u64_web_view_source_slice_pair_map *web_view_source_of_mut(struct scene_sides *s);
bool web_view_source_validate(struct web_view_source self, struct slice *error);
bool web_view_source_validate_text(struct web_view_source self, struct slice _text, struct slice *error);
#endif
#if EXACT_NATIVE || EXACT_ADVISORY
extern const enum scene_table ADVISORY_TITLE_TABLE;
#endif
#define ADVISORY_TITLE_BY_NODE true
#define ADVISORY_TITLE_HAS_TEXT true
#if EXACT_NATIVE || EXACT_ADVISORY
uint64_t advisory_title_key(struct advisory_title self);
struct u32_u32_pair advisory_title_text(struct advisory_title self);
void advisory_title_set_text(struct advisory_title *self, struct u32_u32_pair at);
struct advisory_title_list advisory_title_rows(const struct scene_revision *r);
struct advisory_title_list *advisory_title_rows_mut(struct scene_revision *r);
struct u64_advisory_title_slice_pair_map advisory_title_of(const struct scene_sides *s);
struct u64_advisory_title_slice_pair_map *advisory_title_of_mut(struct scene_sides *s);
bool advisory_title_validate(struct advisory_title self, struct slice *error);
bool advisory_title_validate_text(struct advisory_title self, struct slice _text, struct slice *error);
#endif
#if EXACT_NATIVE
extern const enum scene_table POINTER_TARGET_TABLE;
#endif
#define POINTER_TARGET_BY_NODE true
#define POINTER_TARGET_HAS_TEXT true
#if EXACT_NATIVE
uint64_t pointer_target_key(const struct pointer_target *self);
struct u32_u32_pair pointer_target_text(const struct pointer_target *self);
void pointer_target_set_text(struct pointer_target *self, struct u32_u32_pair at);
struct pointer_target_list pointer_target_rows(const struct scene_revision *r);
struct pointer_target_list *pointer_target_rows_mut(struct scene_revision *r);
struct u64_pointer_target_slice_pair_map pointer_target_of(const struct scene_sides *s);
struct u64_pointer_target_slice_pair_map *pointer_target_of_mut(struct scene_sides *s);
bool pointer_target_validate(const struct pointer_target *self, struct slice *error);
bool pointer_target_validate_text(const struct pointer_target *self, struct slice _text, struct slice *error);
extern const enum scene_table SCENE_DRAG_OFFER_TABLE;
#endif
#define SCENE_DRAG_OFFER_BY_NODE true
#define SCENE_DRAG_OFFER_HAS_TEXT true
#if EXACT_NATIVE
uint64_t scene_drag_offer_key(const struct scene_drag_offer *self);
struct u32_u32_pair scene_drag_offer_text(const struct scene_drag_offer *self);
void scene_drag_offer_set_text(struct scene_drag_offer *self, struct u32_u32_pair at);
struct scene_drag_offer_list scene_drag_offer_rows(const struct scene_revision *r);
struct scene_drag_offer_list *scene_drag_offer_rows_mut(struct scene_revision *r);
struct u64_scene_drag_offer_slice_pair_map scene_drag_offer_of(const struct scene_sides *s);
struct u64_scene_drag_offer_slice_pair_map *scene_drag_offer_of_mut(struct scene_sides *s);
bool scene_drag_offer_validate(const struct scene_drag_offer *self, struct slice *error);
bool scene_drag_offer_validate_text(const struct scene_drag_offer *self, struct slice _text, struct slice *error);
extern const enum scene_table DROP_TARGET_TABLE;
#endif
#define DROP_TARGET_BY_NODE true
#define DROP_TARGET_HAS_TEXT true
#if EXACT_NATIVE
uint64_t drop_target_key(struct drop_target self);
struct u32_u32_pair drop_target_text(struct drop_target self);
void drop_target_set_text(struct drop_target *self, struct u32_u32_pair at);
struct drop_target_list drop_target_rows(const struct scene_revision *r);
struct drop_target_list *drop_target_rows_mut(struct scene_revision *r);
struct u64_drop_target_slice_pair_map drop_target_of(const struct scene_sides *s);
struct u64_drop_target_slice_pair_map *drop_target_of_mut(struct scene_sides *s);
bool drop_target_validate(struct drop_target self, struct slice *error);
bool drop_target_validate_text(struct drop_target self, struct slice _text, struct slice *error);
extern const enum scene_table PRESS_CUE_TABLE;
#endif
#define PRESS_CUE_BY_NODE true
#define PRESS_CUE_HAS_TEXT false
#if EXACT_NATIVE
uint64_t press_cue_key(struct press_cue self);
void press_cue_set_text(struct press_cue *self, struct u32_u32_pair at);
struct press_cue_list press_cue_rows(const struct scene_revision *r);
struct press_cue_list *press_cue_rows_mut(struct scene_revision *r);
struct u64_press_cue_slice_pair_map press_cue_of(const struct scene_sides *s);
struct u64_press_cue_slice_pair_map *press_cue_of_mut(struct scene_sides *s);
bool press_cue_validate(struct press_cue self, struct slice *error);
extern const enum scene_table FOREGROUND_BLUR_TABLE;
#endif
#define FOREGROUND_BLUR_BY_NODE true
#define FOREGROUND_BLUR_HAS_TEXT false
#if EXACT_NATIVE
uint64_t foreground_blur_key(struct foreground_blur self);
void foreground_blur_set_text(struct foreground_blur *self, struct u32_u32_pair at);
struct foreground_blur_list foreground_blur_rows(const struct scene_revision *r);
struct foreground_blur_list *foreground_blur_rows_mut(struct scene_revision *r);
struct u64_foreground_blur_slice_pair_map foreground_blur_of(const struct scene_sides *s);
struct u64_foreground_blur_slice_pair_map *foreground_blur_of_mut(struct scene_sides *s);
bool foreground_blur_validate(struct foreground_blur self, struct slice *error);
extern const enum scene_table SCROLL_EDGE_TABLE;
#endif
#define SCROLL_EDGE_BY_NODE true
#define SCROLL_EDGE_HAS_TEXT false
#if EXACT_NATIVE
uint64_t scroll_edge_key(struct scroll_edge self);
void scroll_edge_set_text(struct scroll_edge *self, struct u32_u32_pair at);
struct scroll_edge_list scroll_edge_rows(const struct scene_revision *r);
struct scroll_edge_list *scroll_edge_rows_mut(struct scene_revision *r);
struct u64_scroll_edge_slice_pair_map scroll_edge_of(const struct scene_sides *s);
struct u64_scroll_edge_slice_pair_map *scroll_edge_of_mut(struct scene_sides *s);
bool scroll_edge_validate(struct scroll_edge self, struct slice *error);
extern const enum scene_table SCENE_REFRESH_TABLE;
#endif
#define SCENE_REFRESH_BY_NODE true
#define SCENE_REFRESH_HAS_TEXT false
#if EXACT_NATIVE
uint64_t scene_refresh_key(struct scene_refresh self);
void scene_refresh_set_text(struct scene_refresh *self, struct u32_u32_pair at);
struct scene_refresh_list scene_refresh_rows(const struct scene_revision *r);
struct scene_refresh_list *scene_refresh_rows_mut(struct scene_revision *r);
struct u64_scene_refresh_slice_pair_map scene_refresh_of(const struct scene_sides *s);
struct u64_scene_refresh_slice_pair_map *scene_refresh_of_mut(struct scene_sides *s);
bool scene_refresh_validate(struct scene_refresh self, struct slice *error);
extern const enum scene_table PRESS_FEEDBACK_TABLE;
#endif
#define PRESS_FEEDBACK_BY_NODE true
#define PRESS_FEEDBACK_HAS_TEXT false
#if EXACT_NATIVE
uint64_t press_feedback_key(struct press_feedback self);
void press_feedback_set_text(struct press_feedback *self, struct u32_u32_pair at);
struct press_feedback_list press_feedback_rows(const struct scene_revision *r);
struct press_feedback_list *press_feedback_rows_mut(struct scene_revision *r);
struct u64_press_feedback_slice_pair_map press_feedback_of(const struct scene_sides *s);
struct u64_press_feedback_slice_pair_map *press_feedback_of_mut(struct scene_sides *s);
bool press_feedback_validate(struct press_feedback self, struct slice *error);
extern const enum scene_table KEYFRAME_ANIM_TABLE;
#endif
#define KEYFRAME_ANIM_BY_NODE true
#define KEYFRAME_ANIM_HAS_TEXT true
#if EXACT_NATIVE
uint64_t keyframe_anim_key(struct keyframe_anim self);
struct u32_u32_pair keyframe_anim_text(struct keyframe_anim self);
void keyframe_anim_set_text(struct keyframe_anim *self, struct u32_u32_pair at);
struct keyframe_anim_list keyframe_anim_rows(const struct scene_revision *r);
struct keyframe_anim_list *keyframe_anim_rows_mut(struct scene_revision *r);
struct u64_keyframe_anim_slice_pair_map keyframe_anim_of(const struct scene_sides *s);
struct u64_keyframe_anim_slice_pair_map *keyframe_anim_of_mut(struct scene_sides *s);
bool keyframe_anim_validate(struct keyframe_anim self, struct slice *error);
bool keyframe_anim_validate_text(struct keyframe_anim self, struct slice text, struct slice *error);
extern const enum scene_table LINEAR_GRADIENT_TABLE;
#endif
#define LINEAR_GRADIENT_BY_NODE true
#define LINEAR_GRADIENT_HAS_TEXT false
#if EXACT_NATIVE
uint64_t linear_gradient_key(const struct linear_gradient *self);
void linear_gradient_set_text(struct linear_gradient *self, struct u32_u32_pair at);
struct linear_gradient_list linear_gradient_rows(const struct scene_revision *r);
struct linear_gradient_list *linear_gradient_rows_mut(struct scene_revision *r);
struct u64_linear_gradient_slice_pair_map linear_gradient_of(const struct scene_sides *s);
struct u64_linear_gradient_slice_pair_map *linear_gradient_of_mut(struct scene_sides *s);
bool linear_gradient_validate(const struct linear_gradient *self, struct slice *error);
extern const enum scene_table TEXT_SELECTION_TABLE;
#endif
#define TEXT_SELECTION_BY_NODE true
#define TEXT_SELECTION_HAS_TEXT false
#if EXACT_NATIVE
uint64_t text_selection_key(struct text_selection self);
void text_selection_set_text(struct text_selection *self, struct u32_u32_pair at);
struct text_selection_list text_selection_rows(const struct scene_revision *r);
struct text_selection_list *text_selection_rows_mut(struct scene_revision *r);
struct u64_text_selection_slice_pair_map text_selection_of(const struct scene_sides *s);
struct u64_text_selection_slice_pair_map *text_selection_of_mut(struct scene_sides *s);
bool text_selection_validate(struct text_selection self, struct slice *error);
extern const enum scene_table KEYBOARD_HINTS_TABLE;
#endif
#define KEYBOARD_HINTS_BY_NODE true
#define KEYBOARD_HINTS_HAS_TEXT EXACT_MAC_TYPE_SELECT
#if EXACT_NATIVE
uint64_t keyboard_hints_key(struct keyboard_hints self);
struct u32_u32_pair keyboard_hints_text(struct keyboard_hints self);
void keyboard_hints_set_text(struct keyboard_hints *self, struct u32_u32_pair at);
struct keyboard_hints_list keyboard_hints_rows(const struct scene_revision *r);
struct keyboard_hints_list *keyboard_hints_rows_mut(struct scene_revision *r);
struct u64_keyboard_hints_slice_pair_map keyboard_hints_of(const struct scene_sides *s);
struct u64_keyboard_hints_slice_pair_map *keyboard_hints_of_mut(struct scene_sides *s);
bool keyboard_hints_validate(struct keyboard_hints self, struct slice *error);
bool keyboard_hints_validate_text(struct keyboard_hints self, struct slice _text, struct slice *error);
extern const enum scene_table SCROLL_PLACEMENT_TABLE;
#endif
#define SCROLL_PLACEMENT_BY_NODE true
#define SCROLL_PLACEMENT_HAS_TEXT false
#if EXACT_NATIVE
uint64_t scroll_placement_key(struct scroll_placement self);
void scroll_placement_set_text(struct scroll_placement *self, struct u32_u32_pair at);
struct scroll_placement_list scroll_placement_rows(const struct scene_revision *r);
struct scroll_placement_list *scroll_placement_rows_mut(struct scene_revision *r);
struct u64_scroll_placement_slice_pair_map scroll_placement_of(const struct scene_sides *s);
struct u64_scroll_placement_slice_pair_map *scroll_placement_of_mut(struct scene_sides *s);
bool scroll_placement_validate(struct scroll_placement self, struct slice *error);
#endif
extern const enum scene_table BORDER_PATTERN_TABLE;
#define BORDER_PATTERN_BY_NODE true
#define BORDER_PATTERN_HAS_TEXT false
uint64_t border_pattern_key(struct border_pattern self);
void border_pattern_set_text(struct border_pattern *self, struct u32_u32_pair at);
struct border_pattern_list border_pattern_rows(const struct scene_revision *r);
struct border_pattern_list *border_pattern_rows_mut(struct scene_revision *r);
struct u64_border_pattern_slice_pair_map border_pattern_of(const struct scene_sides *s);
struct u64_border_pattern_slice_pair_map *border_pattern_of_mut(struct scene_sides *s);
bool border_pattern_validate(struct border_pattern self, struct slice *error);
#if EXACT_NATIVE
extern const enum scene_table SYSTEM_BARS_TABLE;
#endif
#define SYSTEM_BARS_BY_NODE true
#define SYSTEM_BARS_HAS_TEXT false
#if EXACT_NATIVE
uint64_t system_bars_key(struct system_bars self);
void system_bars_set_text(struct system_bars *self, struct u32_u32_pair at);
struct system_bars_list system_bars_rows(const struct scene_revision *r);
struct system_bars_list *system_bars_rows_mut(struct scene_revision *r);
struct u64_system_bars_slice_pair_map system_bars_of(const struct scene_sides *s);
struct u64_system_bars_slice_pair_map *system_bars_of_mut(struct scene_sides *s);
bool system_bars_validate(struct system_bars self, struct slice *error);
extern const enum scene_table SCENE_SCROLL_POLICY_TABLE;
#endif
#define SCENE_SCROLL_POLICY_BY_NODE true
#define SCENE_SCROLL_POLICY_HAS_TEXT false
#if EXACT_NATIVE
uint64_t scene_scroll_policy_key(const struct scene_scroll_policy *self);
void scene_scroll_policy_set_text(struct scene_scroll_policy *self, struct u32_u32_pair at);
struct scene_scroll_policy_list scene_scroll_policy_rows(const struct scene_revision *r);
struct scene_scroll_policy_list *scene_scroll_policy_rows_mut(struct scene_revision *r);
struct u64_scene_scroll_policy_slice_pair_map scene_scroll_policy_of(const struct scene_sides *s);
struct u64_scene_scroll_policy_slice_pair_map *scene_scroll_policy_of_mut(struct scene_sides *s);
bool scene_scroll_policy_validate(const struct scene_scroll_policy *self, struct slice *error);
extern const enum scene_table VIEW_MARGINS_TABLE;
#endif
#define VIEW_MARGINS_BY_NODE true
#define VIEW_MARGINS_HAS_TEXT false
#if EXACT_NATIVE
uint64_t view_margins_key(struct view_margins self);
void view_margins_set_text(struct view_margins *self, struct u32_u32_pair at);
struct view_margins_list view_margins_rows(const struct scene_revision *r);
struct view_margins_list *view_margins_rows_mut(struct scene_revision *r);
struct u64_view_margins_slice_pair_map view_margins_of(const struct scene_sides *s);
struct u64_view_margins_slice_pair_map *view_margins_of_mut(struct scene_sides *s);
bool view_margins_validate(struct view_margins self, struct slice *error);
extern const enum scene_table SCENE_CONTROLLER_MARGINS_TABLE;
#endif
#define SCENE_CONTROLLER_MARGINS_BY_NODE true
#define SCENE_CONTROLLER_MARGINS_HAS_TEXT false
#if EXACT_NATIVE
uint64_t scene_controller_margins_key(struct scene_controller_margins self);
void scene_controller_margins_set_text(struct scene_controller_margins *self, struct u32_u32_pair at);
struct scene_controller_margins_list scene_controller_margins_rows(const struct scene_revision *r);
struct scene_controller_margins_list *scene_controller_margins_rows_mut(struct scene_revision *r);
struct u64_scene_controller_margins_slice_pair_map scene_controller_margins_of(const struct scene_sides *s);
struct u64_scene_controller_margins_slice_pair_map *scene_controller_margins_of_mut(struct scene_sides *s);
bool scene_controller_margins_validate(struct scene_controller_margins self, struct slice *error);
extern const enum scene_table SCENE_SCROLL_POSITION_TABLE;
#endif
#define SCENE_SCROLL_POSITION_BY_NODE true
#define SCENE_SCROLL_POSITION_HAS_TEXT false
#if EXACT_NATIVE
uint64_t scene_scroll_position_key(struct scene_scroll_position self);
void scene_scroll_position_set_text(struct scene_scroll_position *self, struct u32_u32_pair at);
struct scene_scroll_position_list scene_scroll_position_rows(const struct scene_revision *r);
struct scene_scroll_position_list *scene_scroll_position_rows_mut(struct scene_revision *r);
struct u64_scene_scroll_position_slice_pair_map scene_scroll_position_of(const struct scene_sides *s);
struct u64_scene_scroll_position_slice_pair_map *scene_scroll_position_of_mut(struct scene_sides *s);
bool scene_scroll_position_validate(struct scene_scroll_position self, struct slice *error);
#endif
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
extern const enum scene_table SCENE_MARKDOWN_RUNS_TABLE;
#endif
#define SCENE_MARKDOWN_RUNS_BY_NODE true
#define SCENE_MARKDOWN_RUNS_HAS_TEXT true
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
uint64_t scene_markdown_runs_key(struct scene_markdown_runs self);
struct u32_u32_pair scene_markdown_runs_text(struct scene_markdown_runs self);
void scene_markdown_runs_set_text(struct scene_markdown_runs *self, struct u32_u32_pair at);
struct scene_markdown_runs_list scene_markdown_runs_rows(const struct scene_revision *r);
struct scene_markdown_runs_list *scene_markdown_runs_rows_mut(struct scene_revision *r);
struct u64_scene_markdown_runs_slice_pair_map scene_markdown_runs_of(const struct scene_sides *s);
struct u64_scene_markdown_runs_slice_pair_map *scene_markdown_runs_of_mut(struct scene_sides *s);
bool scene_markdown_runs_validate(struct scene_markdown_runs self, struct slice *error);
bool scene_markdown_runs_validate_text(struct scene_markdown_runs self, struct slice _text, struct slice *error);
#endif
#if EXACT_AUDIO
extern const enum scene_table AUDIO_PLAYBACK_TABLE;
#endif
#define AUDIO_PLAYBACK_BY_NODE true
#define AUDIO_PLAYBACK_HAS_TEXT false
#if EXACT_AUDIO
uint64_t audio_playback_key(struct audio_playback self);
void audio_playback_set_text(struct audio_playback *self, struct u32_u32_pair at);
struct audio_playback_list audio_playback_rows(const struct scene_revision *r);
struct audio_playback_list *audio_playback_rows_mut(struct scene_revision *r);
struct u64_audio_playback_slice_pair_map audio_playback_of(const struct scene_sides *s);
struct u64_audio_playback_slice_pair_map *audio_playback_of_mut(struct scene_sides *s);
bool audio_playback_validate(struct audio_playback self, struct slice *error);
#endif
#if EXACT_HATCHES
extern const enum scene_table HATCH_TABLE;
#endif
#define HATCH_BY_NODE true
#define HATCH_HAS_TEXT true
#if EXACT_HATCHES
uint64_t hatch_key(struct hatch self);
struct u32_u32_pair hatch_text(struct hatch self);
void hatch_set_text(struct hatch *self, struct u32_u32_pair at);
struct hatch_list hatch_rows(const struct scene_revision *r);
struct hatch_list *hatch_rows_mut(struct scene_revision *r);
struct u64_hatch_slice_pair_map hatch_of(const struct scene_sides *s);
struct u64_hatch_slice_pair_map *hatch_of_mut(struct scene_sides *s);
bool hatch_validate(struct hatch self, struct slice *error);
bool hatch_validate_text(struct hatch self, struct slice _text, struct slice *error);
#endif
#if EXACT_NATIVE
extern const enum scene_table PARAGRAPH_LINKS_TABLE;
#endif
#define PARAGRAPH_LINKS_BY_NODE true
#define PARAGRAPH_LINKS_HAS_TEXT true
#if EXACT_NATIVE
uint64_t paragraph_links_key(struct paragraph_links self);
struct u32_u32_pair paragraph_links_text(struct paragraph_links self);
void paragraph_links_set_text(struct paragraph_links *self, struct u32_u32_pair at);
struct paragraph_links_list paragraph_links_rows(const struct scene_revision *r);
struct paragraph_links_list *paragraph_links_rows_mut(struct scene_revision *r);
struct u64_paragraph_links_slice_pair_map paragraph_links_of(const struct scene_sides *s);
struct u64_paragraph_links_slice_pair_map *paragraph_links_of_mut(struct scene_sides *s);
bool paragraph_links_validate(struct paragraph_links self, struct slice *error);
bool paragraph_links_validate_text(struct paragraph_links self, struct slice _text, struct slice *error);
extern const enum scene_table BUTTON_FACE_TABLE;
#endif
#define BUTTON_FACE_BY_NODE true
#define BUTTON_FACE_HAS_TEXT false
#if EXACT_NATIVE
uint64_t button_face_key(const struct button_face *self);
void button_face_set_text(struct button_face *self, struct u32_u32_pair at);
struct button_face_list button_face_rows(const struct scene_revision *r);
struct button_face_list *button_face_rows_mut(struct scene_revision *r);
struct u64_button_face_slice_pair_map button_face_of(const struct scene_sides *s);
struct u64_button_face_slice_pair_map *button_face_of_mut(struct scene_sides *s);
bool button_face_validate(const struct button_face *self, struct slice *error);
#endif
#if EXACT_FIELD_DECORATIONS
extern const enum scene_table FIELD_DECORATIONS_TABLE;
#endif
#define FIELD_DECORATIONS_BY_NODE true
#define FIELD_DECORATIONS_HAS_TEXT true
#if EXACT_FIELD_DECORATIONS
uint64_t field_decorations_key(struct field_decorations self);
struct u32_u32_pair field_decorations_text(struct field_decorations self);
void field_decorations_set_text(struct field_decorations *self, struct u32_u32_pair at);
struct field_decorations_list field_decorations_rows(const struct scene_revision *r);
struct field_decorations_list *field_decorations_rows_mut(struct scene_revision *r);
struct u64_field_decorations_slice_pair_map field_decorations_of(const struct scene_sides *s);
struct u64_field_decorations_slice_pair_map *field_decorations_of_mut(struct scene_sides *s);
bool field_decorations_validate(struct field_decorations self, struct slice *error);
bool field_decorations_validate_text(struct field_decorations self, struct slice _text, struct slice *error);
#endif
#if EXACT_NATIVE
extern const enum scene_table ROUTE_SOURCE_TABLE;
#endif
#define ROUTE_SOURCE_BY_NODE true
#define ROUTE_SOURCE_HAS_TEXT false
#if EXACT_NATIVE
uint64_t route_source_key(struct route_source self);
void route_source_set_text(struct route_source *self, struct u32_u32_pair at);
struct route_source_list route_source_rows(const struct scene_revision *r);
struct route_source_list *route_source_rows_mut(struct scene_revision *r);
struct u64_route_source_slice_pair_map route_source_of(const struct scene_sides *s);
struct u64_route_source_slice_pair_map *route_source_of_mut(struct scene_sides *s);
bool route_source_validate(struct route_source self, struct slice *error);
extern const enum scene_table ACCESS_ACTIONS_TABLE;
#endif
#define ACCESS_ACTIONS_BY_NODE true
#define ACCESS_ACTIONS_HAS_TEXT true
#if EXACT_NATIVE
uint64_t access_actions_key(struct access_actions self);
struct u32_u32_pair access_actions_text(struct access_actions self);
void access_actions_set_text(struct access_actions *self, struct u32_u32_pair at);
struct access_actions_list access_actions_rows(const struct scene_revision *r);
struct access_actions_list *access_actions_rows_mut(struct scene_revision *r);
struct u64_access_actions_slice_pair_map access_actions_of(const struct scene_sides *s);
struct u64_access_actions_slice_pair_map *access_actions_of_mut(struct scene_sides *s);
bool access_actions_validate(struct access_actions self, struct slice *error);
bool access_actions_validate_text(struct access_actions self, struct slice _text, struct slice *error);
extern const enum scene_table ACCESS_DETAILS_TABLE;
#endif
#define ACCESS_DETAILS_BY_NODE true
#define ACCESS_DETAILS_HAS_TEXT true
#if EXACT_NATIVE
uint64_t access_details_key(struct access_details self);
struct u32_u32_pair access_details_text(struct access_details self);
void access_details_set_text(struct access_details *self, struct u32_u32_pair at);
struct access_details_list access_details_rows(const struct scene_revision *r);
struct access_details_list *access_details_rows_mut(struct scene_revision *r);
struct u64_access_details_slice_pair_map access_details_of(const struct scene_sides *s);
struct u64_access_details_slice_pair_map *access_details_of_mut(struct scene_sides *s);
bool access_details_validate(struct access_details self, struct slice *error);
bool access_details_validate_text(struct access_details self, struct slice _text, struct slice *error);
#endif
#if EXACT_SCENE_COLOURS
extern const enum scene_table COLOUR_ROLES_TABLE;
#endif
#define COLOUR_ROLES_BY_NODE true
#define COLOUR_ROLES_HAS_TEXT false
#if EXACT_SCENE_COLOURS
uint64_t colour_roles_key(const struct colour_roles *self);
void colour_roles_set_text(struct colour_roles *self, struct u32_u32_pair at);
struct colour_roles_list colour_roles_rows(const struct scene_revision *r);
struct colour_roles_list *colour_roles_rows_mut(struct scene_revision *r);
struct u64_colour_roles_slice_pair_map colour_roles_of(const struct scene_sides *s);
struct u64_colour_roles_slice_pair_map *colour_roles_of_mut(struct scene_sides *s);
bool colour_roles_validate(const struct colour_roles *self, struct slice *error);
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
extern const enum scene_table ROW_TEMPLATE_TABLE;
#endif
#define ROW_TEMPLATE_BY_NODE true
#define ROW_TEMPLATE_HAS_TEXT false
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
uint64_t row_template_key(struct row_template self);
void row_template_set_text(struct row_template *self, struct u32_u32_pair at);
struct row_template_list row_template_rows(const struct scene_revision *r);
struct row_template_list *row_template_rows_mut(struct scene_revision *r);
struct u64_row_template_slice_pair_map row_template_of(const struct scene_sides *s);
struct u64_row_template_slice_pair_map *row_template_of_mut(struct scene_sides *s);
bool row_template_validate(struct row_template self, struct slice *error);
extern const enum scene_table RUNTIME_VECTOR_TABLE;
#endif
#define RUNTIME_VECTOR_BY_NODE true
#define RUNTIME_VECTOR_HAS_TEXT true
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
uint64_t runtime_vector_key(struct runtime_vector self);
struct u32_u32_pair runtime_vector_text(struct runtime_vector self);
void runtime_vector_set_text(struct runtime_vector *self, struct u32_u32_pair at);
struct runtime_vector_list runtime_vector_rows(const struct scene_revision *r);
struct runtime_vector_list *runtime_vector_rows_mut(struct scene_revision *r);
struct u64_runtime_vector_slice_pair_map runtime_vector_of(const struct scene_sides *s);
struct u64_runtime_vector_slice_pair_map *runtime_vector_of_mut(struct scene_sides *s);
bool runtime_vector_validate(struct runtime_vector self, struct slice *error);
bool runtime_vector_validate_text(struct runtime_vector self, struct slice _text, struct slice *error);
extern const enum scene_table VECTOR_HIT_TARGET_TABLE;
#endif
#define VECTOR_HIT_TARGET_BY_NODE true
#define VECTOR_HIT_TARGET_HAS_TEXT true
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
uint64_t vector_hit_target_key(struct vector_hit_target self);
struct u32_u32_pair vector_hit_target_text(struct vector_hit_target self);
void vector_hit_target_set_text(struct vector_hit_target *self, struct u32_u32_pair at);
struct vector_hit_target_list vector_hit_target_rows(const struct scene_revision *r);
struct vector_hit_target_list *vector_hit_target_rows_mut(struct scene_revision *r);
struct u64_vector_hit_target_slice_pair_map vector_hit_target_of(const struct scene_sides *s);
struct u64_vector_hit_target_slice_pair_map *vector_hit_target_of_mut(struct scene_sides *s);
bool vector_hit_target_validate(struct vector_hit_target self, struct slice *error);
bool vector_hit_target_validate_text(struct vector_hit_target self, struct slice _text, struct slice *error);
#endif
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
extern const enum scene_table SCENE_TEXT_LANGUAGE_TABLE;
#endif
#define SCENE_TEXT_LANGUAGE_BY_NODE true
#define SCENE_TEXT_LANGUAGE_HAS_TEXT true
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
uint64_t scene_text_language_key(struct scene_text_language self);
struct u32_u32_pair scene_text_language_text(struct scene_text_language self);
void scene_text_language_set_text(struct scene_text_language *self, struct u32_u32_pair at);
struct scene_text_language_list scene_text_language_rows(const struct scene_revision *r);
struct scene_text_language_list *scene_text_language_rows_mut(struct scene_revision *r);
struct u64_scene_text_language_slice_pair_map scene_text_language_of(const struct scene_sides *s);
struct u64_scene_text_language_slice_pair_map *scene_text_language_of_mut(struct scene_sides *s);
bool scene_text_language_validate(struct scene_text_language self, struct slice *error);
bool scene_text_language_validate_text(struct scene_text_language self, struct slice _text, struct slice *error);
#endif
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
extern const enum scene_table SCROLL_CLIP_TABLE;
#endif
#define SCROLL_CLIP_BY_NODE true
#define SCROLL_CLIP_HAS_TEXT false
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
uint64_t scroll_clip_key(struct scroll_clip self);
void scroll_clip_set_text(struct scroll_clip *self, struct u32_u32_pair at);
struct scroll_clip_list scroll_clip_rows(const struct scene_revision *r);
struct scroll_clip_list *scroll_clip_rows_mut(struct scene_revision *r);
struct u64_scroll_clip_slice_pair_map scroll_clip_of(const struct scene_sides *s);
struct u64_scroll_clip_slice_pair_map *scroll_clip_of_mut(struct scene_sides *s);
bool scroll_clip_validate(struct scroll_clip self, struct slice *error);
#endif
#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
extern const enum scene_table HOVER_FEEDBACK_TABLE;
#endif
#define HOVER_FEEDBACK_BY_NODE true
#define HOVER_FEEDBACK_HAS_TEXT false
#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
uint64_t hover_feedback_key(const struct hover_feedback *self);
void hover_feedback_set_text(struct hover_feedback *self, struct u32_u32_pair at);
struct hover_feedback_list hover_feedback_rows(const struct scene_revision *r);
struct hover_feedback_list *hover_feedback_rows_mut(struct scene_revision *r);
struct u64_hover_feedback_slice_pair_map hover_feedback_of(const struct scene_sides *s);
struct u64_hover_feedback_slice_pair_map *hover_feedback_of_mut(struct scene_sides *s);
bool hover_feedback_validate(const struct hover_feedback *self, struct slice *error);
#endif
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
extern const enum scene_table SCROLL_ZOOM_TABLE;
#endif
#define SCROLL_ZOOM_BY_NODE true
#define SCROLL_ZOOM_HAS_TEXT false
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
uint64_t scroll_zoom_key(struct scroll_zoom self);
void scroll_zoom_set_text(struct scroll_zoom *self, struct u32_u32_pair at);
struct scroll_zoom_list scroll_zoom_rows(const struct scene_revision *r);
struct scroll_zoom_list *scroll_zoom_rows_mut(struct scene_revision *r);
struct u64_scroll_zoom_slice_pair_map scroll_zoom_of(const struct scene_sides *s);
struct u64_scroll_zoom_slice_pair_map *scroll_zoom_of_mut(struct scene_sides *s);
bool scroll_zoom_validate(struct scroll_zoom self, struct slice *error);
#endif
// The node's tier on `host`: `own`, raised by the node's rows.
enum tier scene_sides_tier(const struct scene_sides *self, uint32_t node, enum host host, enum tier own);
#if EXACT_NATIVE
// The size and alignment of a published row.
enum : size_t { SCENE_POSITION_LAYOUT_SIZE = sizeof(struct scene_position) };
#endif
// The size and alignment of a published row.
enum : size_t { SCENE_GRADIENT_STOP_LAYOUT_SIZE = sizeof(struct scene_gradient_stop) };
// The size and alignment of a published row.
enum : size_t { GRADIENT_RAMP_LAYOUT_SIZE = sizeof(struct gradient_ramp) };
#if EXACT_NATIVE
// The size and alignment of a published row.
enum : size_t { GRADIENT_LAYER_LAYOUT_SIZE = sizeof(struct gradient_layer) };
enum : size_t { GRADIENT_LAYER_OFFSET_LIGHT = offsetof(struct gradient_layer, light) };
enum : size_t { GRADIENT_LAYER_OFFSET_DARK = offsetof(struct gradient_layer, dark) };
#endif
// The size and alignment of a published row.
enum : size_t { TRANSITION_TIMING_LAYOUT_SIZE = sizeof(struct transition_timing) };
// The size and alignment of a published row.
enum : size_t { SCENE_HEADER_LAYOUT_SIZE = sizeof(struct scene_header) };
// The size and alignment of a published row.
enum : size_t { REMOVAL_LAYOUT_SIZE = sizeof(struct removal) };
// The size and alignment of a published row.
enum : size_t { SCENE_TARGET_LAYOUT_SIZE = sizeof(struct scene_target) };
// The size and alignment of a published row.
enum : size_t { SCENE_OBSERVATION_LAYOUT_SIZE = sizeof(struct scene_observation) };
// The size and alignment of a published row.
enum : size_t { ACKNOWLEDGEMENT_LAYOUT_SIZE = sizeof(struct acknowledgement) };
// The size and alignment of a published row.
enum : size_t { SCENE_METRICS_LAYOUT_SIZE = sizeof(struct scene_metrics) };
// The size and alignment of a published row.
enum : size_t { RESOLVED_STYLE_LAYOUT_SIZE = sizeof(struct resolved_style) };
enum : size_t { RESOLVED_STYLE_OFFSET_SIZE = offsetof(struct resolved_style, size) };
enum : size_t { RESOLVED_STYLE_OFFSET_WEIGHT = offsetof(struct resolved_style, weight) };
enum : size_t { RESOLVED_STYLE_OFFSET_SLANT = offsetof(struct resolved_style, slant) };
enum : size_t { RESOLVED_STYLE_OFFSET_FAMILY = offsetof(struct resolved_style, family) };
enum : size_t { RESOLVED_STYLE_OFFSET_NUMERIC = offsetof(struct resolved_style, numeric) };
#if EXACT_FIELD_DECORATIONS
// The size and alignment of a published row.
enum : size_t { FIELD_SPAN_LAYOUT_SIZE = 28 };
enum : size_t { FIELD_SPAN_OFFSET_START = 0 };
enum : size_t { FIELD_SPAN_OFFSET_END = 4 };
enum : size_t { FIELD_SPAN_OFFSET_FLAGS = 8 };
enum : size_t { FIELD_SPAN_OFFSET_LIGHT = 12 };
enum : size_t { FIELD_SPAN_OFFSET_DARK = 16 };
enum : size_t { FIELD_SPAN_OFFSET_BACKGROUND_LIGHT = 20 };
enum : size_t { FIELD_SPAN_OFFSET_BACKGROUND_DARK = 24 };
#endif
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
// The size and alignment of a published row.
enum : size_t { MARKDOWN_RUN_LAYOUT_SIZE = 28 };
enum : size_t { MARKDOWN_RUN_OFFSET_LENGTH = 0 };
enum : size_t { MARKDOWN_RUN_OFFSET_SIZE = 4 };
enum : size_t { MARKDOWN_RUN_OFFSET_WEIGHT = 8 };
enum : size_t { MARKDOWN_RUN_OFFSET_FAMILY = 12 };
enum : size_t { MARKDOWN_RUN_OFFSET_SLANT = 16 };
enum : size_t { MARKDOWN_RUN_OFFSET_NUMERIC = 20 };
enum : size_t { MARKDOWN_RUN_OFFSET_DECORATION = 24 };
#endif
// The size and alignment of a published row.
enum : size_t { MEASURE_RUN_LAYOUT_SIZE = sizeof(struct measure_run) };
// The size and alignment of a published row.
enum : size_t { MEASURE_PARAGRAPH_LAYOUT_SIZE = sizeof(struct measure_paragraph) };
#if EXACT_CANVAS_IMAGES
// The size and alignment of a published row.
enum : size_t { NATURAL_IMAGE_SIZE_LAYOUT_SIZE = sizeof(struct natural_image_size) };
#endif
// The size and alignment of a published row.
enum : size_t { REPLACE_LAYOUT_SIZE = sizeof(struct replace) };
#if EXACT_NATIVE
// The size and alignment of a published row.
enum : size_t { NATIVE_DECISION_LAYOUT_SIZE = sizeof(struct native_decision) };
#endif
// The size and alignment of a published row.
enum : size_t { SCENE_NODE_LAYOUT_SIZE = sizeof(struct scene_node) };
enum : size_t { SCENE_NODE_OFFSET_FLAGS = offsetof(struct scene_node, flags) };
// The size and alignment of a published row.
enum : size_t { SCENE_LABEL_LAYOUT_SIZE = sizeof(struct scene_label) };
// The size and alignment of a published row.
enum : size_t { SCENE_AUTHORED_LAYOUT_SIZE = sizeof(struct scene_authored) };
// The size and alignment of a published row.
enum : size_t { SCENE_FONT_LAYOUT_SIZE = sizeof(struct scene_font) };
enum : size_t { SCENE_FONT_OFFSET_SIZE = offsetof(struct scene_font, size) };
// The size and alignment of a published row.
enum : size_t { SLOP_LAYOUT_SIZE = sizeof(struct slop) };
// The size and alignment of a published row.
enum : size_t { SCENE_PAINT_LAYOUT_SIZE = sizeof(struct scene_paint) };
enum : size_t { SCENE_PAINT_OFFSET_BACKGROUND_LIGHT = offsetof(struct scene_paint, background_light) };
enum : size_t { SCENE_PAINT_OFFSET_BACKGROUND_DARK = offsetof(struct scene_paint, background_dark) };
// The size and alignment of a published row.
enum : size_t { SCENE_PAINT_ORDER_LAYOUT_SIZE = sizeof(struct scene_paint_order) };
// The size and alignment of a published row.
enum : size_t { TEXT_COLOUR_LAYOUT_SIZE = sizeof(struct text_colour) };
enum : size_t { TEXT_COLOUR_OFFSET_LIGHT = offsetof(struct text_colour, light) };
enum : size_t { TEXT_COLOUR_OFFSET_DARK = offsetof(struct text_colour, dark) };
// The size and alignment of a published row.
enum : size_t { CLIP_RECT_LAYOUT_SIZE = sizeof(struct clip_rect) };
// The size and alignment of a published row.
enum : size_t { HEADING_LAYOUT_SIZE = sizeof(struct heading) };
enum : size_t { HEADING_OFFSET_SIZE = offsetof(struct heading, size) };
enum : size_t { HEADING_OFFSET_WEIGHT = offsetof(struct heading, weight) };
enum : size_t { SCENE_TEXT_STYLE_OFFSET_WEIGHT = offsetof(struct scene_text_style, weight) };
#if EXACT_TYPOGRAPHY
#if EXACT_TYPOGRAPHY
enum : size_t { SCENE_TEXT_STYLE_OFFSET_SLANT = offsetof(struct scene_text_style, slant) };
#endif
#if EXACT_TYPOGRAPHY
enum : size_t { SCENE_TEXT_STYLE_OFFSET_NUMERIC = offsetof(struct scene_text_style, numeric) };
#endif
#if EXACT_TYPOGRAPHY
enum : size_t { SCENE_TEXT_STYLE_OFFSET_DECORATION = offsetof(struct scene_text_style, decoration) };
#endif
#if EXACT_TYPOGRAPHY
enum : size_t { SCENE_TEXT_STYLE_OFFSET_FAMILY = offsetof(struct scene_text_style, family) };
#endif
#endif
#if EXACT_CANVAS_IMAGES
// The size and alignment of a published row.
enum : size_t { IMAGE_SOURCE_LAYOUT_SIZE = sizeof(struct image_source) };
// The size and alignment of a published row.
enum : size_t { IMAGE_STYLE_LAYOUT_SIZE = sizeof(struct image_style) };
enum : size_t { IMAGE_STYLE_OFFSET_LIGHT = offsetof(struct image_style, light) };
enum : size_t { IMAGE_STYLE_OFFSET_DARK = offsetof(struct image_style, dark) };
#endif
#if EXACT_NATIVE
// The size and alignment of a published row.
enum : size_t { FIELD_HINTS_LAYOUT_SIZE = sizeof(struct field_hints) };
enum : size_t { FIELD_HINTS_OFFSET_LIGHT = offsetof(struct field_hints, light) };
enum : size_t { FIELD_HINTS_OFFSET_DARK = offsetof(struct field_hints, dark) };
// The size and alignment of a published row.
enum : size_t { DIALOG_PART_LAYOUT_SIZE = sizeof(struct dialog_part) };
#endif
#if (EXACT_NATIVE && !EXACT_INTEREST) || (EXACT_NATIVE && EXACT_INTEREST)
// The size and alignment of a published row.
enum : size_t { SCENE_INVOCATION_LAYOUT_SIZE = sizeof(struct scene_invocation) };
#endif
#if EXACT_NATIVE
// The size and alignment of a published row.
enum : size_t { SCENE_EFFECT_LAYOUT_SIZE = sizeof(struct scene_effect) };
// The size and alignment of a published row.
enum : size_t { SNAP_PORT_LAYOUT_SIZE = sizeof(struct snap_port) };
// The size and alignment of a published row.
enum : size_t { SNAP_AREA_LAYOUT_SIZE = sizeof(struct snap_area) };
// The size and alignment of a published row.
enum : size_t { SCENE_HREF_LAYOUT_SIZE = sizeof(struct scene_href) };
// The size and alignment of a published row.
enum : size_t { GESTURE_LAYOUT_SIZE = sizeof(struct gesture) };
// The size and alignment of a published row.
enum : size_t { REORDER_LAYOUT_SIZE = sizeof(struct reorder) };
enum : size_t { REORDER_OFFSET_FLAGS = offsetof(struct reorder, flags) };
// The size and alignment of a published row.
enum : size_t { CHROME_LAYOUT_SIZE = sizeof(struct chrome) };
// The size and alignment of a published row.
enum : size_t { CHROME_ITEM_LAYOUT_SIZE = sizeof(struct chrome_item) };
enum : size_t { CHROME_ITEM_OFFSET_FLAGS = offsetof(struct chrome_item, flags) };
// The size and alignment of a published row.
enum : size_t { VIEWPORT_FIT_LAYOUT_SIZE = sizeof(struct viewport_fit) };
// The size and alignment of a published row.
enum : size_t { SCENE_COVERED_LAYOUT_SIZE = sizeof(struct scene_covered) };
// The size and alignment of a published row.
enum : size_t { VIDEO_MEDIA_LAYOUT_SIZE = sizeof(struct video_media) };
enum : size_t { VIDEO_MEDIA_OFFSET_FLAGS = offsetof(struct video_media, flags) };
// The size and alignment of a published row.
enum : size_t { NATIVE_VIEW_DATA_LAYOUT_SIZE = sizeof(struct native_view_data) };
// The size and alignment of a published row.
enum : size_t { SCENE_MATERIAL_LAYOUT_SIZE = sizeof(struct scene_material) };
// The size and alignment of a published row.
enum : size_t { TAB_BAR_LAYOUT_SIZE = sizeof(struct tab_bar) };
// The size and alignment of a published row.
enum : size_t { TAB_BAR_ACCESSORY_LAYOUT_SIZE = sizeof(struct tab_bar_accessory) };
// The size and alignment of a published row.
enum : size_t { TAB_BAR_ITEM_LAYOUT_SIZE = sizeof(struct tab_bar_item) };
enum : size_t { TAB_BAR_ITEM_OFFSET_FLAGS = offsetof(struct tab_bar_item, flags) };
// The size and alignment of a published row.
enum : size_t { SCENE_BOX_SHADOW_LAYOUT_SIZE = sizeof(struct scene_box_shadow) };
// The size and alignment of a published row.
enum : size_t { TRANSFORM_LAYOUT_SIZE = sizeof(struct transform) };
// The size and alignment of a published row.
enum : size_t { MENU_COMMAND_LAYOUT_SIZE = sizeof(struct menu_command) };
enum : size_t { MENU_COMMAND_OFFSET_FLAGS = offsetof(struct menu_command, flags) };
// The size and alignment of a published row.
enum : size_t { FORM_CONTROL_LAYOUT_SIZE = sizeof(struct form_control) };
enum : size_t { FORM_CONTROL_OFFSET_FLAGS = offsetof(struct form_control, flags) };
#endif
#if EXACT_NATIVE || EXACT_SHORTCUTS
// The size and alignment of a published row.
enum : size_t { SHORTCUT_LAYOUT_SIZE = sizeof(struct shortcut) };
#endif
#if EXACT_NATIVE
// The size and alignment of a published row.
enum : size_t { CONTEXT_MENU_LAYOUT_SIZE = sizeof(struct context_menu) };
#endif
#if EXACT_VECTORS
// The size and alignment of a published row.
enum : size_t { VECTOR_PAINT_LAYOUT_SIZE = sizeof(struct vector_paint) };
enum : size_t { VECTOR_PAINT_OFFSET_LIGHT = offsetof(struct vector_paint, light) };
enum : size_t { VECTOR_PAINT_OFFSET_DARK = offsetof(struct vector_paint, dark) };
#endif
#if EXACT_NATIVE
// The size and alignment of a published row.
enum : size_t { FIELD_INSETS_LAYOUT_SIZE = sizeof(struct field_insets) };
// The size and alignment of a published row.
enum : size_t { WEB_VIEW_SOURCE_LAYOUT_SIZE = sizeof(struct web_view_source) };
#endif
#if EXACT_NATIVE || EXACT_ADVISORY
// The size and alignment of a published row.
enum : size_t { ADVISORY_TITLE_LAYOUT_SIZE = sizeof(struct advisory_title) };
#endif
#if EXACT_NATIVE
// The size and alignment of a published row.
enum : size_t { POINTER_TARGET_LAYOUT_SIZE = sizeof(struct pointer_target) };
// The size and alignment of a published row.
enum : size_t { SCENE_DRAG_OFFER_LAYOUT_SIZE = sizeof(struct scene_drag_offer) };
// The size and alignment of a published row.
enum : size_t { DROP_TARGET_LAYOUT_SIZE = sizeof(struct drop_target) };
// The size and alignment of a published row.
enum : size_t { PRESS_CUE_LAYOUT_SIZE = sizeof(struct press_cue) };
// The size and alignment of a published row.
enum : size_t { FOREGROUND_BLUR_LAYOUT_SIZE = sizeof(struct foreground_blur) };
// The size and alignment of a published row.
enum : size_t { SCROLL_EDGE_LAYOUT_SIZE = sizeof(struct scroll_edge) };
// The size and alignment of a published row.
enum : size_t { SCENE_REFRESH_LAYOUT_SIZE = sizeof(struct scene_refresh) };
enum : size_t { SCENE_REFRESH_OFFSET_FLAGS = offsetof(struct scene_refresh, flags) };
// The size and alignment of a published row.
enum : size_t { PRESS_FEEDBACK_LAYOUT_SIZE = sizeof(struct press_feedback) };
enum : size_t { PRESS_FEEDBACK_OFFSET_FLAGS = offsetof(struct press_feedback, flags) };
// The size and alignment of a published row.
enum : size_t { KEYFRAME_ANIM_LAYOUT_SIZE = sizeof(struct keyframe_anim) };
enum : size_t { KEYFRAME_ANIM_OFFSET_FLAGS = offsetof(struct keyframe_anim, flags) };
enum : size_t { LINEAR_GRADIENT_OFFSET_LIGHT = offsetof(struct linear_gradient, light) };
enum : size_t { LINEAR_GRADIENT_OFFSET_DARK = offsetof(struct linear_gradient, dark) };
// The size and alignment of a published row.
enum : size_t { TEXT_SELECTION_LAYOUT_SIZE = sizeof(struct text_selection) };
#endif
#if (EXACT_NATIVE && !EXACT_HOST_APPKIT) || (EXACT_NATIVE && EXACT_HOST_APPKIT)
// The size and alignment of a published row.
enum : size_t { KEYBOARD_HINTS_LAYOUT_SIZE = sizeof(struct keyboard_hints) };
#endif
#if EXACT_NATIVE
enum : size_t { KEYBOARD_HINTS_OFFSET_FLAGS = offsetof(struct keyboard_hints, flags) };
// The size and alignment of a published row.
enum : size_t { SCROLL_PLACEMENT_LAYOUT_SIZE = sizeof(struct scroll_placement) };
#endif
// The size and alignment of a published row.
enum : size_t { BORDER_PATTERN_LAYOUT_SIZE = sizeof(struct border_pattern) };
#if EXACT_NATIVE
// The size and alignment of a published row.
enum : size_t { SYSTEM_BARS_LAYOUT_SIZE = sizeof(struct system_bars) };
// The size and alignment of a published row.
enum : size_t { SCENE_SCROLL_POLICY_LAYOUT_SIZE = sizeof(struct scene_scroll_policy) };
// The size and alignment of a published row.
enum : size_t { VIEW_MARGINS_LAYOUT_SIZE = sizeof(struct view_margins) };
// The size and alignment of a published row.
enum : size_t { SCENE_CONTROLLER_MARGINS_LAYOUT_SIZE = sizeof(struct scene_controller_margins) };
// The size and alignment of a published row.
enum : size_t { SCENE_SCROLL_POSITION_LAYOUT_SIZE = sizeof(struct scene_scroll_position) };
#endif
#if EXACT_NATIVE || EXACT_MARKDOWN_LABELS
// The size and alignment of a published row.
enum : size_t { SCENE_MARKDOWN_RUNS_LAYOUT_SIZE = sizeof(struct scene_markdown_runs) };
#endif
#if EXACT_AUDIO
// The size and alignment of a published row.
enum : size_t { AUDIO_PLAYBACK_LAYOUT_SIZE = sizeof(struct audio_playback) };
#endif
#if EXACT_HATCHES
// The size and alignment of a published row.
enum : size_t { HATCH_LAYOUT_SIZE = sizeof(struct hatch) };
#endif
#if EXACT_NATIVE
// The size and alignment of a published row.
enum : size_t { PARAGRAPH_LINKS_LAYOUT_SIZE = sizeof(struct paragraph_links) };
// The size and alignment of a published row.
enum : size_t { BUTTON_FACE_LAYOUT_SIZE = sizeof(struct button_face) };
enum : size_t { BUTTON_FACE_OFFSET_FLAGS = offsetof(struct button_face, flags) };
#endif
#if EXACT_FIELD_DECORATIONS
// The size and alignment of a published row.
enum : size_t { FIELD_DECORATIONS_LAYOUT_SIZE = sizeof(struct field_decorations) };
#endif
#if EXACT_NATIVE
// The size and alignment of a published row.
enum : size_t { ROUTE_SOURCE_LAYOUT_SIZE = sizeof(struct route_source) };
// The size and alignment of a published row.
enum : size_t { ACCESS_ACTIONS_LAYOUT_SIZE = sizeof(struct access_actions) };
// The size and alignment of a published row.
enum : size_t { ACCESS_DETAILS_LAYOUT_SIZE = sizeof(struct access_details) };
#endif
#if EXACT_SCENE_COLOURS
// The size and alignment of a published row.
enum : size_t { COLOUR_ROLES_LAYOUT_SIZE = sizeof(struct colour_roles) };
#endif
#if EXACT_SCENE_COLOURS && (EXACT_SDUI || !EXACT_ANDROID)
// The size and alignment of a published row.
enum : size_t { ROW_TEMPLATE_LAYOUT_SIZE = sizeof(struct row_template) };
// The size and alignment of a published row.
enum : size_t { RUNTIME_VECTOR_LAYOUT_SIZE = sizeof(struct runtime_vector) };
enum : size_t { RUNTIME_VECTOR_OFFSET_FLAGS = offsetof(struct runtime_vector, flags) };
// The size and alignment of a published row.
enum : size_t { VECTOR_HIT_TARGET_LAYOUT_SIZE = sizeof(struct vector_hit_target) };
#endif
#if (EXACT_TEXT_LANGUAGE || EXACT_SCENE_COLOURS) && (EXACT_TEXT_LANGUAGE || !EXACT_ANDROID)
// The size and alignment of a published row.
enum : size_t { SCENE_TEXT_LANGUAGE_LAYOUT_SIZE = sizeof(struct scene_text_language) };
#endif
#if (EXACT_SCROLL_CLIP || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_CLIP || !EXACT_ANDROID)
// The size and alignment of a published row.
enum : size_t { SCROLL_CLIP_LAYOUT_SIZE = sizeof(struct scroll_clip) };
#endif
#if (EXACT_HOVER_LOOK || EXACT_SCENE_COLOURS) && (EXACT_HOVER_LOOK || !EXACT_ANDROID)
// The size and alignment of a published row.
enum : size_t { HOVER_FEEDBACK_LAYOUT_SIZE = sizeof(struct hover_feedback) };
enum : size_t { HOVER_FEEDBACK_OFFSET_FLAGS = offsetof(struct hover_feedback, flags) };
#endif
#if (EXACT_SCROLL_ZOOM || EXACT_SCENE_COLOURS) && (EXACT_SCROLL_ZOOM || !EXACT_ANDROID)
// The size and alignment of a published row.
enum : size_t { SCROLL_ZOOM_LAYOUT_SIZE = sizeof(struct scroll_zoom) };
#endif
// ---- exact-scene/out/shadow.rs ---

extern const struct u8_list SHADOW_MAGIC;
enum : uint8_t { SHADOW_VERSION = 1 };
enum : size_t { SHADOW_MAX_LAYERS = 8 };
enum : size_t { MAX_DROPS = 9 };
enum : uint8_t { SHADOW_FLAG_INSET = 1 };
enum : uint8_t { SHADOW_FLAG_DROP = 2 };
enum : uint8_t { SHADOW_FLAG_GLYPH = 4 };
enum : size_t { SHADOW_HEADER_BYTES = 6 };
enum : size_t { SHADOW_LAYER_BYTES = 25 };
struct slice shadow_encode_base64(struct u8_list bytes);
bool shadow_decode_base64(struct slice input, struct u8_list *out, struct slice *error);
bool shadow_valid_layers(struct scene_shadow_shadow_layer_list layers);
bool shadow_encode_bytes(struct scene_shadow_shadow_layer_list layers, struct u8_list *out, struct slice *error);
bool shadow_encode_base64_wire(struct scene_shadow_shadow_layer_list layers, struct slice *out, struct slice *error);
bool shadow_decode_bytes(struct u8_list bytes, struct scene_shadow_shadow_layer_list *out, struct slice *error);
bool shadow_decode_base64_wire(struct slice wire, struct scene_shadow_shadow_layer_list *out, struct slice *error);
// ---- exact-scene/out/scene-images-typography.rs ---

// ---- exact-scene/out/scene-images-typography.rs ---

// Every spelling, in the order of the values.
#define SCOPE_SCHEME_SPELLINGS TEXT("inherit light dark")
// Every spelling, in the order of the values.
#define SCOPE_ACCENT_SPELLINGS TEXT("inherit auto rgba")
// Every spelling, in the order of the values.
#define SCOPE_CARET_SPELLINGS TEXT("inherit auto rgba role")
#if EXACT_SCENE_ADMISSION
// A record of these values, its arena ranges empty.
struct document_title document_title_new(uint32_t node);
// A record of these values, its arena ranges empty.
struct scene_colour_scope scene_colour_scope_new(uint32_t node, uint32_t scheme, uint32_t accent, uint32_t light, uint32_t dark, uint32_t caret, uint32_t caret_light, uint32_t caret_dark);
extern const enum scene_table DOCUMENT_TITLE_TABLE;
#endif
#define DOCUMENT_TITLE_BY_NODE true
#define DOCUMENT_TITLE_HAS_TEXT true
#if EXACT_SCENE_ADMISSION
uint64_t document_title_key(struct document_title self);
struct u32_u32_pair document_title_text(struct document_title self);
void document_title_set_text(struct document_title *self, struct u32_u32_pair at);
struct document_title_list document_title_rows(const struct scene_revision *r);
struct document_title_list *document_title_rows_mut(struct scene_revision *r);
struct u64_document_title_slice_pair_map document_title_of(const struct scene_sides *s);
struct u64_document_title_slice_pair_map *document_title_of_mut(struct scene_sides *s);
bool document_title_validate(struct document_title self, struct slice *error);
bool document_title_validate_text(struct document_title self, struct slice _text, struct slice *error);
extern const enum scene_table SCENE_COLOUR_SCOPE_TABLE;
#endif
#define SCENE_COLOUR_SCOPE_BY_NODE true
#define SCENE_COLOUR_SCOPE_HAS_TEXT false
#if EXACT_SCENE_ADMISSION
uint64_t scene_colour_scope_key(struct scene_colour_scope self);
void scene_colour_scope_set_text(struct scene_colour_scope *self, struct u32_u32_pair at);
struct scene_colour_scope_list scene_colour_scope_rows(const struct scene_revision *r);
struct scene_colour_scope_list *scene_colour_scope_rows_mut(struct scene_revision *r);
struct u64_scene_colour_scope_slice_pair_map scene_colour_scope_of(const struct scene_sides *s);
struct u64_scene_colour_scope_slice_pair_map *scene_colour_scope_of_mut(struct scene_sides *s);
bool scene_colour_scope_validate(struct scene_colour_scope self, struct slice *error);
#endif
#if EXACT_APPLE_CANVAS || EXACT_APPLE_WORLD
// Check a revision for a UIKit catalogue whose plan's canvases all have 2D drawers.
bool scene_revision_presentable_with_canvas(const struct scene_revision *self, enum host host, struct slice *error);
#endif
#if EXACT_SCENE_ADMISSION
// The size and alignment of a published row.
enum : size_t { DOCUMENT_TITLE_LAYOUT_SIZE = sizeof(struct document_title) };
// The size and alignment of a published row.
enum : size_t { SCENE_COLOUR_SCOPE_LAYOUT_SIZE = sizeof(struct scene_colour_scope) };
enum : size_t { SCENE_COLOUR_SCOPE_OFFSET_LIGHT = offsetof(struct scene_colour_scope, light) };
enum : size_t { SCENE_COLOUR_SCOPE_OFFSET_DARK = offsetof(struct scene_colour_scope, dark) };
#endif
// ---- exact-scene/out/scene-images-typography.rs ---

#if EXACT_TIER2_TEXT
// A record of these values, its arena ranges empty.
struct glyph_lines glyph_lines_new(uint32_t node, uint32_t flags);
extern const enum scene_table GLYPH_LINES_TABLE;
#endif
#define GLYPH_LINES_BY_NODE true
#define GLYPH_LINES_HAS_TEXT true
#if EXACT_TIER2_TEXT
uint64_t glyph_lines_key(struct glyph_lines self);
struct u32_u32_pair glyph_lines_text(struct glyph_lines self);
void glyph_lines_set_text(struct glyph_lines *self, struct u32_u32_pair at);
struct glyph_lines_list glyph_lines_rows(const struct scene_revision *r);
struct glyph_lines_list *glyph_lines_rows_mut(struct scene_revision *r);
struct u64_glyph_lines_slice_pair_map glyph_lines_of(const struct scene_sides *s);
struct u64_glyph_lines_slice_pair_map *glyph_lines_of_mut(struct scene_sides *s);
bool glyph_lines_validate(struct glyph_lines self, struct slice *error);
bool glyph_lines_validate_text(struct glyph_lines self, struct slice _text, struct slice *error);
// The size and alignment of a published row.
enum : size_t { GLYPH_LINES_LAYOUT_SIZE = sizeof(struct glyph_lines) };
enum : size_t { GLYPH_LINES_OFFSET_FLAGS = offsetof(struct glyph_lines, flags) };
#endif
// ---- scene/src/compact_map.rs ------------------------------------------------------------------

extern const uint32_t U32_EMPTY;
extern const struct f64_list ARRAY_EMPTY;
size_t compact_map_len(const struct compact_map *self);
size_t compact_map_f64_x2_len(const struct compact_map_f64_x2 *self);
struct u32_option compact_map_get(const struct compact_map *self, uint32_t key);
const struct f64_x2 *compact_map_f64_x2_get(const struct compact_map_f64_x2 *self, uint32_t key);
bool compact_map_contains_key(const struct compact_map *self, uint32_t key);
bool compact_map_f64_x2_contains_key(const struct compact_map_f64_x2 *self, uint32_t key);
struct u32_option compact_map_insert(struct compact_map *self, uint32_t key, uint32_t value);
struct f64_x2_option compact_map_f64_x2_insert(struct compact_map_f64_x2 *self, uint32_t key, struct f64_x2 value);
struct u32_option compact_map_remove(struct compact_map *self, uint32_t key);
struct f64_x2_option compact_map_f64_x2_remove(struct compact_map_f64_x2 *self, uint32_t key);
void compact_map_clear(struct compact_map *self);
void compact_map_f64_x2_clear(struct compact_map_f64_x2 *self);
// Size both stores before the first insert. One high number must not reserve a full sparse table
// beside an otherwise dense scene.
void compact_map_reset_for_whole(struct compact_map *self, size_t count, struct u32_list ids);
// Size both stores before the first insert. One high number must not reserve a full sparse table
// beside an otherwise dense scene.
void compact_map_f64_x2_reset_for_whole(struct compact_map_f64_x2 *self, size_t count, struct u32_list ids);
void compact_map_maybe_shrink(struct compact_map *self);
void compact_map_f64_x2_maybe_shrink(struct compact_map_f64_x2 *self);
struct size_option compact_map_dense_span(const struct compact_map *self, size_t count);
struct compact_map compact_map_from_dense(struct u32_list dense, size_t occupied);
void compact_map_reserve(struct compact_map *self, size_t additional);
void compact_map_retain(struct compact_map *self, bool (*keep)(void *context, uint32_t), void *context);
// ---- scene/src/entry_index.rs ------------------------------------------------------------------

int entry_index_key_compare(struct entry_index_key self, struct entry_index_key other);
#if !EXACT_IOS || EXACT_NATIVE
// (outlet, order, 0): the outlet's top order.
enum : uint64_t { TOP = 144115188075855872ull };
// (0, visit, node << 1 | sheet): what the placed entry does to its content.
enum : uint64_t { ENTRY_INDEX_EFFECT = 216172782113783808ull };
// (order, visit, outlet): a selected tab's entry.
enum : uint64_t { ENTRY_INDEX_SELECTED = 648518346341351424ull };
#endif
#if !EXACT_IOS && !EXACT_NATIVE
// (order, visit, outlet): a placed entry.
enum : uint64_t { ENTRY_INDEX_BOUND = 432345564227567616ull };
#endif
#if !EXACT_IOS || EXACT_NATIVE
struct small_u64_set small_u64_set_new(void);
void small_u64_set_insert(struct small_u64_set *self, uint64_t value);
void small_u64_set_extend(struct small_u64_set *self, struct u64_list iter);
#endif
struct compact_keys compact_keys_default(void);
bool compact_keys_equal(const struct compact_keys *self, const struct compact_keys *other);
#if !EXACT_IOS || EXACT_NATIVE
void compact_keys_insert(struct compact_keys *self, struct entry_index_key key);
void compact_keys_remove(struct compact_keys *self, struct entry_index_key key);
struct entry_index_key_list compact_keys_range(const struct compact_keys *self, struct entry_index_key_range keys);
struct entry_index_key_option compact_keys_first(const struct compact_keys *self, struct entry_index_key_range keys);
struct entry_index_key_option compact_keys_last(const struct compact_keys *self, struct entry_index_key_range keys);
void compact_keys_maybe_shrink(struct compact_keys *self);
// An entry's order in its outlet: stack order, then visit.
struct u64_u64_pair entry_index_order(struct scene_entry entry);
// An entry's `(outlet, column)` partition, and whether it sits in a selected tab's stack (`LLP
// 1212.000` D2).
uint64_t entry_index_outlet(struct scene_entry entry);
// The keys whose first word is `a`, and whose second is `b` when given.
struct entry_index_key_range entry_index_prefix(uint64_t a, struct u64_option b);
// Every key of a relation.
struct entry_index_key_range entry_index_relation(uint64_t tag);
void entry_index_set(struct entry_index *self, struct entry_index_key key, bool present);
struct entry_index_key_option entry_index_first(const struct entry_index *self, struct entry_index_key_range keys);
struct entry_index_key_option entry_index_last(const struct entry_index *self, struct entry_index_key_range keys);
// The visits whose entry names `node` as its content or outlet.
struct u64_list entry_index_referring(const struct entry_index *self, uint32_t node);
// Add or drop an entry's references and places, noting each outlet whose top can change.
void entry_index_place(struct entry_index *self, struct scene_entry entry, bool present, struct small_u64_set *affected);
struct u64_option entry_index_top(const struct entry_index *self, uint64_t outlet);
// `(tabbed, pending, modal_top)`: whether any tab is selected, whether the selected top waits for
// its outlet, and the top `(modal_group, stack_order)` among active modal-group entries (`LLP
// 1212` D3).
struct bool_bool_u32_u64_pair_option_triple entry_index_mode(const struct entry_index *self);
void entry_index_update(struct entry_index *self, struct scene_entry_option_scene_entry_option_pair_list changes, struct u64_scene_entry_slice_pair_map entries, struct u32_set *covered, struct u32_set *modals);
struct u32_list entry_index_references(struct scene_entry entry);
#endif
#if (!EXACT_IOS || EXACT_NATIVE) && (EXACT_LINUX || EXACT_WINDOWS || (EXACT_MACOS && !EXACT_HOST_APPKIT))
// (root order, parent, child index) restores the owner before the next delta.
enum : uint64_t { DESKTOP_LAYER = 792633534417207296ull };
#endif
// ---- scene/src/later.rs ------------------------------------------------------------------------

#if EXACT_LATER_ROWS
// The nodes that one later revision brings, up to the end of its last row. A page with fewer far
// nodes comes whole.
enum : size_t { LATER_STEP = 160 };
#endif
// The tables of plain content and of an ordinary scroller. A node with a row in any other table
// is not held back, because something besides its parent can refer to it.
#define LATER_PLAIN TEXT("Text Label Authored Font Slop Site Paint PaintOrder TextColour ClipRect Heading TextStyle ImageSource ImageStyle Effect Href BoxShadow BorderPattern LinearGradient GlyphLines PressFeedback PressCue ColourRoles ButtonFace ParagraphLinks ScrollExtent ScrollEdge ScrollPolicy Refresh TextLanguage ScrollClip HoverFeedback ScrollZoom")
#if EXACT_LATER_ROWS
void unplain_side(const struct side *side, struct unplain *self);
void without_side(const struct side *side, struct without *self);
void only_side(const struct side *side, struct only *self);
const struct scene_node *page_plain(const struct page *self, uint32_t id);
struct u32_list page_children(const struct page *self, const struct scene_node *node);
const struct scene_node *page_content(const struct page *self, uint32_t id);
// Find what waits in the plain scrollers of a page.
void page_open(const struct page *self, uint32_t id, struct u32_list *found, struct u32_u32_pair_list *rows);
// Whether all of this subtree can wait. Its nodes are then added to `found`.
bool page_waits(const struct page *self, uint32_t id, struct u32_list *found);
// Find what waits below `parent`. Something far that cannot wait comes with all it holds.
void page_walk(const struct page *self, const struct scene_node *parent, float top, struct u32_list *found, struct u32_u32_pair_list *rows);
// Note the pages that `r` opens on a navigation stack. A page in a sheet comes whole, because
// UIKit visits every view of a sheet for each view that it gets later.
void later_opens(struct later *self, const struct snapshot_snapshot *walked, const struct scene_revision *r);
// Take out of `r` what waits already and, where `more` rows can wait, the far rows of the pages
// it opens.
void later_hold(struct later *self, struct scene_revision *r, float window, bool more);
// The consumer does not remove what it never had, and what is gone does not wait.
void later_forget(struct later *self, struct scene_revision *r);
// What a later revision adds to a waiting row waits with it.
void later_follow(struct later *self, const struct page *page);
// The next rows and their parents. They no longer wait.
struct u32_set_u32_set_pair later_next(struct later *self, const struct snapshot_snapshot *shown);
// Whether the consumer does not have every node yet.
bool producer_waits(const struct producer *self);
// Bring everything that waits with the next part.
void producer_hurry(struct producer *self);
// Whether the last revision opens a page.
bool producer_opens_page(const struct producer *self);
// Leave the rows that wait out of the revision that was just taken. The far rows of the pages it
// opens wait too, where `more` can. `window` is the height of the window.
void producer_hold(struct producer *self, struct scene_revision *r, float window, bool more);
// The next waiting rows, for a take that found nothing else to publish. The first such take after
// a page or a part brings none, because the host makes it before its frame is out.
bool producer_later(struct producer *self, struct scene_revision_option *out, struct slice *error);
#endif
// ---- scene/src/lib.rs --------------------------------------------------------------------------

#if EXACT_NATIVE
// Scene invocation code, target generation, source node and source generation.
struct u32_u32_u32_u32_tuple dialog_command_native_arguments(struct dialog_command self);
#endif
// ---- scene/src/pixel_grid.rs -------------------------------------------------------------------

double pixel_grid_trunc(double value);
double pixel_grid_nearest(double value);
struct f64_x2_option pixel_grid_origin(const struct pixel_grid *self, const struct snapshot_snapshot *s, uint32_t id);
// Run after a successful apply. Supply the nodes whose local frame or parent changed. Return the
// placements invalidated by inherited changes.
struct u32_list pixel_grid_update(struct pixel_grid *self, const struct snapshot_snapshot *s, bool whole, double scale, struct u32_list dirty, struct u32_list removed);
// The rectangle is relative to the actual mount parent, which may skip viewless nodes. Snap both
// absolute edges before taking their difference.
struct f64_x4 pixel_grid_frame(const struct pixel_grid *self, struct u32_option parent, struct f64_x4 rect);
// ---- scene/src/placement.rs --------------------------------------------------------------------

// Undo the displayed placement, including each ancestor's scroll in its own axes.
struct f64_x2_option snapshot_snapshot_press_offset(const struct snapshot_snapshot *self, uint32_t node, struct f64_x2 arg2, struct f64_x2 (*travel)(void *context, uint32_t), void *context);
struct scene_placement_placement scene_placement_placement_at(double x, double y);
struct f64_x2 scene_placement_placement_vector(const struct scene_placement_placement *self, double x, double y);
void scene_placement_placement_shift(struct scene_placement_placement *self, double x, double y);
#if EXACT_NATIVE
void scene_placement_placement_transform(struct scene_placement_placement *self, const struct transform *row, double width, double height);
#endif
struct f64_x4 scene_placement_placement_frame(const struct scene_placement_placement *self, double width, double height);
// Compose a mounted node with its parent's transformed axes. The caller supplies the layout
// origin, including scroll travel up to this node.
struct scene_placement_placement_option scene_sides_placement(const struct scene_sides *self, struct scene_placement_placement_option placement, const struct scene_node *node, struct f64_x2 arg3);
// ---- scene/src/positions.rs --------------------------------------------------------------------

#if EXACT_NATIVE
// A changed run or a held overlay requires ordinary projection.
bool producer_publish_positions(struct producer *self, struct scene_tables *base, uint32_t first, struct f32_x2_list old, struct f32_x2_list next, struct scene_revision_option *out, struct slice *error);
bool snapshot_snapshot_apply_positions(struct snapshot_snapshot *self, const struct scene_revision *r, struct slice *error);
void scene_position_install(struct scene_position self, struct u64_transform_slice_pair_map *rows);
struct transform scene_position_transform(struct scene_position self);
void scene_sides_move_views(struct scene_sides *self, struct scene_position_list positions);
// The projection must already agree with the materialized field value.
bool snapshot_snapshot_plain_leaf(const struct snapshot_snapshot *self, uint32_t node, enum host host, struct f32_x2 arg3);
#endif
// ---- scene/src/producer.rs ---------------------------------------------------------------------

// The producer of one session's document generation; its first revision is whole.
bool producer_new(uint64_t session, uint32_t generation, struct producer *out, struct slice *error);
#if EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT)
void producer_inherit_modal_panels(struct producer *self, const struct snapshot_snapshot *shown);
#endif
// The immutable snapshot of the latest walked revision, including one in flight.
const struct snapshot_snapshot *producer_snapshot(const struct producer *self);
// `Producer::next`, holding what it takes as `Producer::snapshot`. A revision the snapshot
// refuses is not taken, so none is in flight and the next walk replaces it.
bool producer_walked(struct producer *self, struct scene_tables tables, struct scene_revision_option *out, struct slice *error);
// Compare a whole walk with the last projection when the caller owns the base.
bool producer_walked_from(struct producer *self, const struct scene_tables *projection, struct scene_tables tables, struct scene_revision_option *out, struct slice *error);
// The caller keeps borrowed tables as the next comparison base. An owned overlay can differ from
// that projection and stays with the producer.
bool producer_walk_projection(struct producer *self, const struct scene_tables *projection, struct scene_tables tables, struct scene_revision_option *out, struct slice *error);
// Offer a fresh walk and take what that publishes, for a caller that hands each revision to its
// consumer as it gets it. None while one is in flight or when nothing changed.
bool producer_next(struct producer *self, struct scene_tables tables, struct scene_revision_option *out, struct slice *error);
// The revision published and not yet taken; it is in flight from now on.
struct scene_revision_option producer_take(struct producer *self);
// Whether a delta can be published directly against an acknowledged base with nothing in flight.
bool producer_based(const struct producer *self);
// Restore `Tables` back to `self.acknowledged` if a direct delta attempt falls back or refuses.
void producer_restore_acknowledged_tables(struct producer *self, struct scene_tables tables);
// A fresh walk. With a revision in flight it waits for the acknowledgement; otherwise it is
// published, replacing a revision not taken. Nothing changed publishes nothing.
bool producer_offer(struct producer *self, struct scene_tables tables, struct slice *error);
// The consumer presented `ack.revision`, the one in flight; later changes are made against it,
// starting with what changed meanwhile.
bool producer_acknowledge(struct producer *self, struct acknowledgement ack, struct slice *error);
// The consumer refused a revision: the next is whole, even if nothing changed.
void producer_refused(struct producer *self);
// Avoid both indexes for field edits and a single insertion or deletion in preorder. A changed
// edge to a retained child can be a move. Let the indexed diff find its old and new parents, even
// if the child's own record is equal.
struct scene_item_ref_list_removal_list_pair_option producer_local_edits(struct scene_item_list old, struct scene_item_list new, size_t prefix, size_t suffix);
struct old_index_u32_u32_triple_option old_index_build(struct scene_item_list items);
struct u32_option old_index_get(const struct old_index *self, uint32_t id);
// Compute node upserts and removals in walk order.
bool producer_diff_items(const struct scene_tables *last, const struct scene_tables *tables, size_t prefix, size_t suffix, struct scene_item_ref_list_removal_list_pair *out, struct slice *error);
struct producer_placed producer_placed_of(const struct scene_tables *t);
struct scene_item_ref_u32_option_pair_option producer_placed_get(const struct producer_placed *self, uint32_t id);
// Publish an unchanged scene for an effect ordered by presentation.
bool producer_own_effect_revision(struct producer *self, struct scene_revision *out, struct slice *error);
bool scene_producer_effect_revision(const struct snapshot_snapshot *shown, uint64_t base, uint64_t last, struct scene_revision *out, struct slice *error);
#if EXACT_NATIVE
// The last revision that the consumer confirmed, if it still has a base.
uint64_t producer_acknowledged_revision(const struct producer *self);
#endif
// The acknowledged tables when the producer owns them.
const struct scene_tables *producer_acknowledged_tables(const struct producer *self);
uint64_t producer_session(const struct producer *self);
// ---- scene/src/read.rs -------------------------------------------------------------------------

bool read_input_read_bool(const struct walk_facts *facts, bool (*read)(void *context), void *context);
uint64_t read_input_read_u64(const struct walk_facts *facts, uint64_t (*read)(void *context), void *context);
const struct scene_item *read_input_read_scene_item_ref(const struct walk_facts *facts, const struct scene_item *(*read)(void *context), void *context);
const struct chrome_slice_pair *read_input_read_chrome_slice_pair_ref(const struct walk_facts *facts, const struct chrome_slice_pair *(*read)(void *context), void *context);
const struct chrome_item_slice_pair *read_input_read_chrome_item_slice_pair_ref(const struct walk_facts *facts, const struct chrome_item_slice_pair *(*read)(void *context), void *context);
struct scene_covered_slice_pair_option read_input_read_scene_covered_slice_pair_option(const struct walk_facts *facts, struct scene_covered_slice_pair_option (*read)(void *context), void *context);
const struct tab_bar_slice_pair *read_input_read_tab_bar_slice_pair_ref(const struct walk_facts *facts, const struct tab_bar_slice_pair *(*read)(void *context), void *context);
const struct tab_bar_item_slice_pair *read_input_read_tab_bar_item_slice_pair_ref(const struct walk_facts *facts, const struct tab_bar_item_slice_pair *(*read)(void *context), void *context);
struct u32_option read_input_read_u32_option(const struct walk_facts *facts, struct u32_option (*read)(void *context), void *context);
struct scene_role_option read_input_read_scene_role_option(const struct walk_facts *facts, struct scene_role_option (*read)(void *context), void *context);
struct bool_option read_inert_at(bool blocked, bool (*modal)(void *context), void *context);
struct u32_u64_pair stack_entry_order(const struct stack_entry *self);
int stack_entry_compare(const struct stack_entry *self, const struct stack_entry *other);
bool stack_entry_equal(const struct stack_entry *self, const struct stack_entry *other);
// Number of live nodes, including those without a platform view.
size_t snapshot_snapshot_node_count(const struct snapshot_snapshot *self);
// The node at a place in the store, whose order has no meaning.
const struct scene_item *snapshot_snapshot_item_at(const struct snapshot_snapshot *self, size_t place);
const struct scene_item *snapshot_snapshot_item(const struct snapshot_snapshot *self, uint32_t node);
// Scene roots in structural order, including covered entries.
struct u32_list snapshot_snapshot_roots(const struct snapshot_snapshot *self);
// The padding edge in the displayed border box.
struct f64_x2 snapshot_snapshot_padding_edge(const struct snapshot_snapshot *self, uint32_t node);
// The node's parent; none for a root.
struct u32_option snapshot_snapshot_parent(const struct snapshot_snapshot *self, uint32_t node);
// A node's row in a side table.
void *snapshot_snapshot_row(const struct side *side, const struct snapshot_snapshot *self, uint32_t node);
// Every row of a side table, borrowed: `Self::tables` clones the whole scene.
const struct side_map *snapshot_snapshot_rows(const struct side *side, const struct snapshot_snapshot *self);
// The navigation entries, each with its URL, in the router's order. Out of line: each host reads
// it after every apply.
struct scene_entry_slice_pair_ref_list snapshot_snapshot_entries(const struct snapshot_snapshot *self);
struct scene_entry_slice_pair_ref_list snapshot_snapshot_ordered_entries(const struct snapshot_snapshot *self);
// The applied tables, in preorder, as a fresh walk would make them.
struct scene_tables snapshot_snapshot_tables(const struct snapshot_snapshot *self);
// The authored role, else the kind's.
struct scene_role_option snapshot_snapshot_role(const struct snapshot_snapshot *self, uint32_t node);
// The object `host` makes for the node: its kind's tier, raised by its rows in the tables that
// raise one.
struct tier_option snapshot_snapshot_tier(const struct snapshot_snapshot *self, uint32_t node, enum host host);
// The accessible name: the authored label, else, for a role named by its content, its text in
// reading order. Paragraphs are separated by spaces, inline runs carry their own.
struct slice_option snapshot_snapshot_name(const struct snapshot_snapshot *self, uint32_t node);
struct slice_option snapshot_snapshot_name_in(const struct snapshot_snapshot *self, uint32_t node, bool live);
// Whether authored inertness or a covered entry prevents input and accessibility.
bool snapshot_snapshot_takes_input(const struct snapshot_snapshot *self, uint32_t node);
bool snapshot_snapshot_inert(const struct snapshot_snapshot *self, uint32_t node);
bool snapshot_snapshot_inert_reading(const struct snapshot_snapshot *self, uint32_t node, const struct walk_facts *facts, bool inherits);
bool snapshot_snapshot_inert_reading_skipping(const struct snapshot_snapshot *self, uint32_t node, const struct walk_facts *facts, bool inherits, bool coverage, struct u32_option skip_table_cover, bool (*boundary)(void *context, const struct snapshot_snapshot *, uint32_t), void *context);
// Whether a later entry or a platform cover hides this part of the scene.
bool snapshot_snapshot_navigation_covered(const struct snapshot_snapshot *self, uint32_t node);
#if EXACT_NATIVE
// The presenter gates closed dialogs separately. Inline alerts and popovers still inherit from
// their position in the document.
bool snapshot_snapshot_modal_dialog(const struct snapshot_snapshot *self, uint32_t node);
// A batch can close a dialog and reopen it in a different mode. Test the candidate presentation
// against the current ancestors.
bool snapshot_snapshot_dialog_can_open(const struct snapshot_snapshot *self, uint32_t node, bool modal);
#endif
bool snapshot_snapshot_inert_boundary(const struct snapshot_snapshot *self, uint32_t node);
bool snapshot_snapshot_has_inert_boundaries(const struct snapshot_snapshot *self);
// Authored inertness, including inheritance up to a modal boundary.
bool snapshot_snapshot_authored_inert(const struct snapshot_snapshot *self, uint32_t node);
// A companion presenter supplies the modal roots absent from the scene tables.
bool snapshot_snapshot_authored_inert_with(const struct snapshot_snapshot *self, uint32_t node, bool (*dialog)(void *context, uint32_t), void *context);
bool snapshot_snapshot_has_coverage(const struct snapshot_snapshot *self);
bool snapshot_snapshot_covered_at(const struct snapshot_snapshot *self, uint32_t id, const struct walk_facts *facts, struct u32_option _skip);
#if EXACT_NATIVE
bool snapshot_snapshot_presenter_blocked(const struct snapshot_snapshot *self);
#endif
// A disabled bar control remains discoverable until its presenter is covered.
bool snapshot_snapshot_native_chrome_control_exposed(const struct snapshot_snapshot *self, uint32_t id);
// Whether `node` is an active tab control projected onto a native `UITabBarController` item
// (`Table::TabBarItem` under a visible `Table::TabBar`), or an active header bar button projected
// onto a native `UINavigationBar` `UIBarButtonItem` (`Table::ChromeItem` under a visible
// `Table::Chrome`). Skips ONLY the bar's own native-chrome cover while preserving authored
// `inert`, open modals, and any other cover.
bool snapshot_snapshot_is_native_chrome_item(const struct snapshot_snapshot *self, uint32_t id, const struct walk_facts *facts, bool allow_disabled);
void snapshot_snapshot_walk_preorder(const struct snapshot_snapshot *self, uint32_t node, bool live, void (*visit)(void *context, size_t), void *visit_context, bool (*enter)(void *context, const struct scene_item *), void *enter_context);
void snapshot_snapshot_walk_preorder_with(const struct snapshot_snapshot *self, uint32_t node, bool live, struct u32_bool_pair_list *stack, void (*visit)(void *context, size_t), void *visit_context, bool (*enter)(void *context, const struct scene_item *), void *enter_context);
// Reading order, which is also sequential focus order: the child lists in preorder, without inert
// entries.
struct u32_list snapshot_snapshot_reading_order(const struct snapshot_snapshot *self);
// Reading order with one observation per traversal step, including covered roots.
struct u32_list snapshot_snapshot_reading_order_visiting(const struct snapshot_snapshot *self, void (*visit)(void *context), void *context);
// All nodes in structural reading order, including covered entries for inspection.
struct u32_list snapshot_snapshot_all_reading_order(const struct snapshot_snapshot *self);
// A frame in window coordinates before live scrolling or transforms.
struct f32_f32_f32_f32_tuple_option snapshot_snapshot_window_frame(const struct snapshot_snapshot *self, uint32_t node);
// The topmost node that takes input whose hit region (its frame and slop) holds the point inside
// every ancestor's clip, given each scroller's live offset, which the platform owns while it
// scrolls.
struct u32_option snapshot_snapshot_hit(const struct snapshot_snapshot *self, float x, float y, struct f32_f32_pair (*offset)(void *context, uint32_t), void *context);
struct u32_option snapshot_snapshot_hit_in(const struct snapshot_snapshot *self, uint32_t id, struct f32_f32_pair origin, struct f32_f32_pair at, struct f32_f32_pair (*offset)(void *context, uint32_t), void *context, bool inherited);
bool snapshot_snapshot_accepts_target(const struct snapshot_snapshot *self, struct scene_target target);
// `accepts_target` where `inert` also knows which dialog is open.
bool snapshot_snapshot_accepts_target_with(const struct snapshot_snapshot *self, struct scene_target target, bool (*inert)(void *context, uint32_t), void *context);
#if EXACT_NATIVE
// A platform Back button represents the named control without a ChromeItem. Only the cover of its
// own visible header can be crossed.
bool snapshot_snapshot_accepts_back_target(const struct snapshot_snapshot *self, struct scene_target target);
#endif
struct target_refusal_option snapshot_snapshot_target_refusal(const struct snapshot_snapshot *self, struct scene_target target, const struct walk_facts *facts, struct scene_observed_option observation);
bool read_takes(uint32_t flags);
#if EXACT_SCENE_ADMISSION
struct slice_option title_choice_resolve(const struct title_choice *self, const struct snapshot_snapshot *scene, struct u32_list (*order)(void *context), void *context);
// The deepest active title, with later structural document order winning a tie.
struct slice_option snapshot_snapshot_document_title(const struct snapshot_snapshot *self, struct u32_list (*order)(void *context), void *context);
// Resolve metadata within each mounted visit, including pages below the top. Emit an absent title
// too so a retained item can return to its native default.
void snapshot_snapshot_visit_titles(const struct snapshot_snapshot *self, struct u32_list (*order)(void *context), void *order_context, void (*emit)(void *context, uint64_t, struct slice_option), void *emit_context);
#endif
// The published entry for a visit.
const struct scene_entry *snapshot_snapshot_entry(const struct snapshot_snapshot *self, uint64_t visit);
// Whether the published field has an enabled single-line submit handler.
bool snapshot_snapshot_field_accepts_submit(const struct snapshot_snapshot *self, uint32_t node);
// ---- scene/src/reorder_payload.rs --------------------------------------------------------------

// Maximum UTF-8 byte length for a `ReorderDrop` wire payload (`LLP 1215.004` D2).
enum : size_t { REORDER_PAYLOAD_REORDER_DROP_MAX_PAYLOAD_BYTES = 1024 };
// Parses a strict JSON 4-tuple `[item_key, before_key_or_null, from_list_id, to_list_id]`
// enforcing the 1024-byte cap, non-empty list IDs, and `before_key != Some(item_key)`.
struct reorder_drop_payload_option reorder_payload_parse_reorder_drop_payload(struct slice raw);
// ---- scene/src/revision.rs ---------------------------------------------------------------------

// The `index`th of the space-separated spellings `all`, or empty.
struct slice scene_spelling(struct slice all, uint32_t index);
// The position of `name` among the space-separated spellings `all`, ASCII case-insensitively.
struct u32_option scene_spelled(struct slice all, struct slice name);
// A quick test for changed tables. Bit 63 covers every table numbered 63 or higher. The typed row
// arrays and removal records retain the exact identity.
uint64_t scene_header_table_bit(uint32_t table);
// A node's key: its id and its id's generation.
uint64_t scene_node_key(const struct scene_node *self);
bool scene_len32(size_t n, uint32_t *out, struct slice *error);
// Pack header, roots, nodes, and initial removals without side tables.
bool scene_encode_nodes_only(struct scene_header header, struct u32_list roots, struct scene_item_ref_list items, struct removal_list removals, struct scene_revision *out, struct slice *error);
// Pack the rows selected by the scene producer or the engine publisher. Borrow the items so
// counting their children can repeat the walk without copying them.
bool scene_encode_iter(struct scene_header header, struct u32_list roots, struct scene_item_ref_list items, const struct scene_sides *sides, struct removal_list removals, struct scene_revision *out, struct slice *error);
// Pack records and arenas: `items` and `sides` are the rows carried, `removals` the keys.
bool scene_encode(struct scene_header header, struct u32_list roots, struct scene_item_ref_list items, const struct scene_sides *sides, struct removal_list removals, struct scene_revision *out, struct slice *error);
// In a tabbed router's revision, a nonzero `presented_stack` names the selected stack and `order`
// orders its rows. A zero marks a retained, unpresented visit. Untabbed routers use zero
// throughout and group entries by their explicit outlet.
struct u32_option scene_entry_stack(const struct scene_entry *self);
// Refuse, by name, the first kind or authored role in this revision that `host` does not present,
// so that a host never shows a node it would draw or expose wrongly.
bool scene_revision_presentable(const struct scene_revision *self, enum host host, struct slice *error);
bool scene_revision_check_presentation(const struct scene_revision *self, enum host host, bool (*drawn)(void *context, enum scene_kind), void *context, struct slice *error);
struct slice scene_unpresented(enum host host, uint32_t node, struct slice_option name);
// ---- scene/src/row_pairs.rs --------------------------------------------------------------------

struct u32_scene_node_ref_map row_pairs_fast_map_with_capacity_u32_scene_node_ref(size_t cap);
struct u32_size_map row_pairs_fast_map_with_capacity_u32_size(size_t cap);
struct u64_size_map row_pairs_fast_map_with_capacity_u64_size(size_t cap);
struct u32_set row_pairs_fast_set_with_capacity(size_t cap);
struct size_range row_slot_shape_range(struct row_slot self);
struct rev_nodes_option rev_nodes_build(struct scene_node_list nodes);
const struct scene_node *rev_nodes_get(const struct rev_nodes *self, uint32_t id);
bool rev_nodes_contains_key(const struct rev_nodes *self, uint32_t id);
// Collect one-to-one `Replace { node, from }` row pairs across `(held, rev)` for active
// virtualized list containers in `list_parents`. A supplied index must include held list parents,
// removed nodes and any existing node gaining a list item role.
struct replace_list row_pairs_collect_from_revision(const struct scene_tables *held, const struct scene_revision *rev, struct u32_list list_parents, struct u32_size_pair_list_option held_pos);
// Look up a host node in the same projection that owns the held tables.
struct replace_list row_pairs_collect_indexed(const struct scene_tables *held, const struct scene_revision *rev, struct u32_list list_parents, struct size_option (*lookup)(void *context, uint32_t), void *context);
struct replace_list row_pairs_collect_inner(const struct scene_tables *held, const struct scene_revision *rev, struct u32_list list_parents, struct row_pairs_positions_option held_pos);
struct buckets buckets_default(void);
void buckets_reset(struct buckets *self, size_t rows);
bool buckets_is_empty(const struct buckets *self);
void buckets_prepend(struct buckets *self, uint64_t hash, size_t row);
struct size_option buckets_take(struct buckets *self, uint64_t hash, bool (*matches)(void *context, size_t), void *context);
bool row_pairs_is_held_listitem(const struct scene_tables *held, uint32_t node);
struct u32_list_option row_pairs_rev_children_slice(const struct scene_revision *rev, const struct scene_node *node);
// Walk a held subtree starting at its strict-preorder index `start` in `items`. Verifies
// parent/child preorder consistency and bounds nodes to `MAX_ROW_SUBTREE_NODES`.
struct size_range_option row_pairs_walk_held_subtree(struct scene_item_list items, size_t start, uint32_t root, struct shape_node_list *arena, struct u32_list *expected);
// Walk an entering subtree in `rev` via `rev_nodes` + `rev.children` in preorder.
struct size_range_option row_pairs_walk_rev_subtree(const struct scene_revision *rev, const struct rev_nodes *rev_nodes, uint32_t root, struct shape_node_list *arena, struct u32_list *stack);
struct size_range row_pairs_push_non_leaf_skeleton(struct shape_node_list shape, struct u32_u32_u32_triple_list *out);
// Append the subtree at `at` with each run of equal adjacent groups written once.
void row_pairs_push_outline(struct shape_node_list shape, size_t *at, struct shape_node_list *out);
// Verify that two preorder subtrees with identical non-leaf skeletons differ only by bounded
// symmetric leaf insertions/deletions at each parent (`<= max_per_parent` edits per parent, `<=
// max_total` edits across the whole row).
bool row_pairs_symmetric_leaf_edits_within(struct shape_node_list a, struct shape_node_list b, size_t max_per_parent, size_t max_total);
uint64_t row_pairs_hash_shape(struct shape_node_list shape);
uint64_t row_pairs_hash_skeleton(struct u32_u32_u32_triple_list skeleton);
// ---- scene/src/selection_payload.rs ------------------------------------------------------------

struct range_mode_option range_mode_parse(struct slice word);
struct selection_payload_plan_value_option selection_payload_plan_value_decode(struct slice raw, bool replacing, bool field, bool secure, struct plan_value (*fragment)(void *context, struct f64_x4), void *context);
struct selection_payload_unit_option selection_payload_unit_decode(struct slice raw, bool replacing, bool field, bool secure, void (*fragment)(void *context, struct f64_x4), void *context);
// ---- scene/src/sides.rs ------------------------------------------------------------------------

bool sides_range_u32(struct u32_list table, uint32_t offset, uint32_t count, struct u32_list *out, struct slice *error);
bool sides_range_u8(struct u8_list table, uint32_t offset, uint32_t count, struct u8_list *out, struct slice *error);
// The string of a row that was checked before.
struct slice sides_texts_at(struct sides_texts self, struct u32_u32_pair arg1);
// A row as a table holds it: without its place in the arena, and with its string.
void *sides_texts_pair(const struct side *side, struct sides_texts self, const void *row);
// Put rows into a table. The last of several rows with one key stays.
void sides_texts_put(const struct side *side, struct sides_texts self, struct side_map *held, const struct side_rows *rows);
struct u32_u32_pair_list sides_runs_as_slice(const struct sides_runs *self);
struct sides_runs sides_runs_from_sorted(struct u32_list ids);
struct sides_runs sides_runs_from_removals(struct removal_list removals);
void sides_runs_push(struct sides_runs *self, struct u32_u32_pair run);
struct gone_set gone_set_from_sorted(struct u32_list sorted);
bool gone_set_is_empty(const struct gone_set *self);
size_t gone_set_len(const struct gone_set *self);
#if EXACT_CHUNKED_ROWS
struct u32_u32_pair_list gone_set_runs(const struct gone_set *self);
#endif
struct u32_list gone_set_iter(const struct gone_set *self);
bool gone_set_contains(const struct gone_set *self, uint32_t node);
bool sides_in_runs_cursor(struct u32_u32_pair_list runs, size_t *idx, uint64_t key);
bool sides_push_side_row(const struct side *side, struct scene_revision *r, const void *row, struct slice text, uint64_t table_bit, struct slice *error);
void sides_feed_side(const struct side *side, struct sides_feed *self);
bool sides_accepts_side(enum scene_table table);
void validate_sides_side(const struct side *side, struct validate_sides *self);
struct slice sides_duplicate(enum scene_table table, uint64_t key);
bool sides_decode_nodes(const struct scene_revision *r, struct u32_list_scene_item_list_pair *out, struct slice *error);
bool sides_validate_sides(const struct scene_revision *r, struct u64_u64_scene_entry_slice_pair_map_slice_option_triple *out, struct slice *error);
void diff_encode_side(const struct side *side, struct diff_encode *self);
void sides_pass_side(const struct side *side, struct sides_pass *self);
// A side row's refusal, out of line so each table's visit carries only the call.
struct slice sides_refusal(enum scene_table table, uint64_t key, bool removal);
// A node removal retires all its side rows. A side removal touches just its table.
void scene_sides_remove(struct scene_sides *self, struct removal removal);
// Take over staged storage that fills an empty table or replaces every key of one that changes on
// every frame.
void scene_sides_merge(struct scene_sides *self, struct scene_sides src);
// Diff a single rebuilt node's side rows (`now`) against the held tables, recording upserts in
// `rows` and removals in `removals`. Drain the scratch rows used by an in-place edit. Structural
// changes keep their rebuilt rows to install after validation. Count the tables compared.
uint64_t scene_sides_diff_node(const struct scene_sides *self, uint64_t key, bool keep_order, struct scene_sides *now, bool drain, struct scene_sides *rows, struct removal_list *removals);
// Visit the side tables once for a group of distinct rebuilt nodes.
uint64_t scene_sides_diff_nodes(const struct scene_sides *self, struct u64_list keys, bool keep_order, struct scene_sides *now, bool drain, struct scene_sides *rows, struct removal_list *removals);
// Remove the rows of departing nodes before installing their replacements. Returns the number of
// candidate keys examined across node tables.
size_t scene_sides_remove_nodes(struct scene_sides *self, struct u32_set gone);
size_t scene_sides_remove_gone(struct scene_sides *self, const struct gone_set *gone);
void sides_pass_table(const struct side *side, struct sides_pass *self, bool commit);
// ---- scene/src/snapshot.rs ---------------------------------------------------------------------

size_t item_store_len(const struct item_store *self);
bool item_store_is_empty(const struct item_store *self);
const struct scene_item *item_store_at(const struct item_store *self, size_t place);
const struct scene_item *item_store_get(const struct item_store *self, uint32_t id);
bool item_store_contains_key(const struct item_store *self, uint32_t id);
struct scene_item_option item_store_insert(struct item_store *self, uint32_t id, struct scene_item item);
void item_store_reserve(struct item_store *self, size_t additional);
struct scene_item_option item_store_remove(struct item_store *self, uint32_t id);
void item_store_maybe_shrink(struct item_store *self);
const struct scene_item *item_store_index(const struct item_store *self, uint32_t id);
void snapshot_shrink_id_map_u32_f64_x2(struct u32_f64_x2_map *map);
void snapshot_shrink_id_map_u32_u32(struct u32_u32_map *map);
// Apply a revision entirely or not at all: a change whose base is the held revision, or a whole
// snapshot newer than it.
bool snapshot_snapshot_apply(struct snapshot_snapshot *self, const struct scene_revision *r, struct slice *error);
// Check a decoded revision against what is held, then commit it: nothing held changes before
// every check has passed, and the commit moves the revision's rows in place.
bool snapshot_snapshot_change(struct snapshot_snapshot *self, const struct scene_revision *r, struct u32_list_option_scene_item_list_u64_u64_scene_entry_slice_pair_map_slice_option_size_tuple arg2, const struct gone_set *gone, uint64_t removal_mask, struct slice *error);
// Smallest visit id of any post-apply `Entry` whose nonzero `node` or `outlet` has no node.
#if !EXACT_CANVAS_MEASURE
struct u64_option snapshot_snapshot_unbound_entry(const struct snapshot_snapshot *self, struct u64_scene_entry_slice_pair_map new_entries, struct removal_list removals, uint64_t removal_mask, const struct gone_set *gone, struct u32_ancestry_map ids, bool (*after)(void *context, uint32_t), void *context);
#else
struct u64_option snapshot_snapshot_unbound_entry(const struct snapshot_snapshot *self, struct u64_scene_entry_slice_pair_map new_entries, struct removal_list removals, uint64_t removal_mask, const struct gone_set *gone, struct u32_ancestry_map ids, bool (*after)(void *context, uint32_t), void *context, size_t *touched);
#endif
struct scene_entry_option_scene_entry_option_pair_list snapshot_snapshot_navigation_changes(const struct snapshot_snapshot *self, struct u64_scene_entry_slice_pair_map incoming, struct removal_list removals, uint64_t removal_mask);
void snapshot_snapshot_update_navigation(struct snapshot_snapshot *self, struct scene_entry_option_scene_entry_option_pair_list changes);
void snapshot_snapshot_clear_navigation(struct snapshot_snapshot *self);
// Whether this revision carries any authored inert flags.
bool snapshot_snapshot_has_authored_inert(const struct snapshot_snapshot *self);
// Whether this revision carries any platform-covered side rows.
bool snapshot_snapshot_has_covered(const struct snapshot_snapshot *self);
void snapshot_snapshot_put_item(struct snapshot_snapshot *self, struct scene_item item);
// The nodes a change removes, each held at the generation it names.
bool snapshot_snapshot_removed_nodes(const struct snapshot_snapshot *self, struct removal_list removals, struct gone_set *out, struct slice *error);
// A node's generation never goes back. A greater one replaces the held node: a whole snapshot
// replaces everything, and a change removes the old node in the same revision.
bool snapshot_snapshot_generations_check(const struct snapshot_snapshot *self, struct scene_item_list items, bool (*is_gone)(void *context, uint32_t), void *context, bool whole, size_t *out, struct slice *error);
// Covered content roots for a proposed set of retained entries. Predictive Back uses the same
// outlet, tab and modal rules as an applied revision.
struct u32_set snapshot_snapshot_covered_entry_roots(struct scene_entry_list entries);
// In each outlet only the top entry takes input; the content of the others is covered. When the
// selected top has no outlet yet, its previous content stays inert until placement.
void snapshot_snapshot_cover(struct snapshot_snapshot *self);
// Check that each live node has one listing and reaches a root. Return changed links, including
// promotions to roots. Keep out of line when linking both scene crates.
bool snapshot_tree(const struct snapshot_snapshot *scene, struct u32_list roots, struct scene_item_list items, struct u32_ancestry_map *upserts, const struct gone_set *gone, bool walk_all, struct u32_u32_option_map *out, struct slice *error);
// The entry rows whose references or coverage a change alters, as (held, incoming) pairs. Out of
// line for the same reason as `tree`.
struct scene_entry_option_scene_entry_option_pair_list snapshot_navigation_changes(struct u64_scene_entry_slice_pair_map held, struct u64_scene_entry_slice_pair_map incoming, struct removal_list removals, uint64_t removal_mask);
// ---- scene/src/snapshot_fast.rs ----------------------------------------------------------------

// Leave malformed trees to the full walker so it reports the same first refusal.
struct compact_map_u32_list_pair_option fast_validate_whole_tree(struct u32_list roots, struct scene_item_list items);
void snapshot_snapshot_install_parents(struct snapshot_snapshot *self, struct scene_item_list items, struct u32_list parents, size_t roots, const struct compact_map *index);
// Unchanged edges and generations let us reuse the held tree. Increasing dense positions also
// prove uniqueness without a set.
struct in_place_option snapshot_snapshot_in_place_indices(const struct snapshot_snapshot *self, const struct scene_revision *r);
void snapshot_snapshot_update_nodes(struct snapshot_snapshot *self, struct scene_node_list nodes, const struct in_place *in_place);
// ---- scene/src/stacking.rs ---------------------------------------------------------------------

bool stacking_inputs_has_effect(struct stacking_inputs self);
bool stacking_inputs_own_eq(struct stacking_inputs self, struct stacking_inputs other);
struct stacking stacking_with_capacity(size_t cap);
void stacking_visit(struct stacking *self, struct stacking_inputs inputs);
// Install the sparse ranks and return the number of child comparisons. `ORDER` says whether the
// product links CSS `order`.
uint64_t stacking_publish(struct stacking self, struct scene_tables *tables);
// ---- scene/src/symbol.rs -----------------------------------------------------------------------

#if EXACT_CANVAS_IMAGES
// Shared by direct scene publication and the image host's snapshot bridge.
struct image_style_option image_style_for_image(uint32_t node, uint32_t fit, uint32_t extend, struct u32_x2_option tint, uint32_t symbol_ink, uint32_t rendering, struct u32_x3_list palette);
#endif
// ---- scene/src/text.rs -------------------------------------------------------------------------

// The width a line may take in a box of `units` sixty-fourths of a pixel: a line within one unit
// of its box fits (LLP 1186). Layout measures at this width and painters break lines there.
int32_t text_line_offer(int32_t units);
// ---- scene/src/walk_stub.rs --------------------------------------------------------------------

void walk_facts_count_input(const struct walk_facts *self);
// ---- scene/src/wheel_payload.rs ----------------------------------------------------------------

#if EXACT_NATIVE
struct f64_option wheel_payload_number(struct slice field);
struct slice_option wheel_payload_phase(struct slice field);
struct history_swipe_payload_option history_swipe_payload_parse(struct slice value);
struct wheel_payload_option wheel_payload_parse(struct slice value);
#endif
bool u32_occupied(uint32_t self);
#endif
