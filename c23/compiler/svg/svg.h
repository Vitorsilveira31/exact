// Zero-layout SVG path, transform, viewBox, paint, colour, and wire ID parsers shared by
// `exact-kernel` and `exact-vector` (P11, P15, LLP 1221.000 D2.1).
#ifndef COMPILER_SVG_H
#define COMPILER_SVG_H
#include "../color/color.h"

enum ids_node_type : uint8_t {
    IDS_NODE_TYPE_VIEW = 0,
    IDS_NODE_TYPE_TEXT = 1,
    IDS_NODE_TYPE_IMAGE = 2,
    IDS_NODE_TYPE_SCROLL_VIEW = 3,
    IDS_NODE_TYPE_LIST = 4,
    IDS_NODE_TYPE_TEXT_INPUT = 5,
    IDS_NODE_TYPE_PRESSABLE = 6,
    IDS_NODE_TYPE_SVG = 7,
    IDS_NODE_TYPE_CONTROL = 8,
    IDS_NODE_TYPE_NATIVE_VIEW = 9,
    IDS_NODE_TYPE_CANVAS = 10,
    IDS_NODE_TYPE_WEB_VIEW = 11,
    IDS_NODE_TYPE_VIDEO = 12,
    IDS_NODE_TYPE_HEAD = 13,
    IDS_NODE_TYPE_SVG_GROUP = 14,
    IDS_NODE_TYPE_SVG_PATH = 15,
    IDS_NODE_TYPE_SVG_POLYLINE = 16,
    IDS_NODE_TYPE_SVG_POLYGON = 17,
    IDS_NODE_TYPE_SVG_CIRCLE = 18,
    IDS_NODE_TYPE_SVG_LINE = 19,
    IDS_NODE_TYPE_SVG_RECT = 20,
    IDS_NODE_TYPE_SVG_ELLIPSE = 21,
    IDS_NODE_TYPE_SVG_VIEWPORT = 22,
    IDS_NODE_TYPE_SVG_DEFS = 23,
    IDS_NODE_TYPE_SVG_LINEAR_GRADIENT = 24,
    IDS_NODE_TYPE_SVG_RADIAL_GRADIENT = 25,
    IDS_NODE_TYPE_SVG_STOP = 26,
    IDS_NODE_TYPE_SVG_USE = 27,
    IDS_NODE_TYPE_SVG_SYMBOL = 28,
    IDS_NODE_TYPE_SVG_CLIP_PATH = 29,
    IDS_NODE_TYPE_SVG_TEXT = 30,
    IDS_NODE_TYPE_SVG_T_SPAN = 31,
    IDS_NODE_TYPE_SVG_MARKER = 32,
    IDS_NODE_TYPE_SVG_MASK = 33,
    IDS_NODE_TYPE_SVG_PATTERN = 34,
    IDS_NODE_TYPE_SVG_FOREIGN_OBJECT = 35,
    IDS_NODE_TYPE_SVG_FILTER = 36,
    IDS_NODE_TYPE_SVG_FE = 37,
};

enum ids_prop_id : uint16_t {
    IDS_PROP_ID_DECODING = 312,
    IDS_PROP_ID_SAFE_AREA_EXTEND = 313,
    IDS_PROP_ID_SMART_QUOTES = 314,
    IDS_PROP_ID_SMART_DASHES = 315,
    IDS_PROP_ID_TEXT_REPLACEMENT = 316,
    IDS_PROP_ID_SEARCH_RESULTS_PLACEMENT = 317,
    IDS_PROP_ID_SPRINGLOAD = 318,
    IDS_PROP_ID_DRAGGABLE = 319,
    IDS_PROP_ID_TRANSFER_TEXT = 320,
    IDS_PROP_ID_TRANSFER_HTML = 321,
    IDS_PROP_ID_TRANSFER_TYPE = 322,
    IDS_PROP_ID_TRANSFER_DATA = 323,
    IDS_PROP_ID_DROP_ACCEPT = 324,
    IDS_PROP_ID_DROP_REJECT = 325,
    IDS_PROP_ID_LIFT_INSET = 326,
    IDS_PROP_ID_LIFT_RADIUS = 327,
    IDS_PROP_ID_LIFT_BACKGROUND = 328,
    IDS_PROP_ID_TRANSFER_PICTURES = 329,
    IDS_PROP_ID_TRANSFER_FILES = 330,
    IDS_PROP_ID_TRANSFER_NAMES = 331,
    IDS_PROP_ID_SCROLL_INSET_ADJUSTMENT = 332,
    IDS_PROP_ID_SCROLL_INDICATOR_ADJUSTMENT = 333,
    IDS_PROP_ID_SCROLL_CONTENT_INSET = 334,
    IDS_PROP_ID_SCROLL_VERTICAL_INDICATOR_INSETS = 335,
    IDS_PROP_ID_SCROLL_HORIZONTAL_INDICATOR_INSETS = 336,
    IDS_PROP_ID_LAYOUT_MARGINS = 337,
    IDS_PROP_ID_DIRECTIONAL_LAYOUT_MARGINS = 338,
    IDS_PROP_ID_PRESERVES_SUPERVIEW_LAYOUT_MARGINS = 339,
    IDS_PROP_ID_INSETS_LAYOUT_MARGINS_FROM_SAFE_AREA = 340,
    IDS_PROP_ID_RESPECTS_SYSTEM_MINIMUM_LAYOUT_MARGINS = 341,
    IDS_PROP_ID_LOADING = 310,
    IDS_PROP_ID_FETCHPRIORITY = 311,
    IDS_PROP_ID_TEXT = 0,
    IDS_PROP_ID_IMAGE_SOURCE = 1,
    IDS_PROP_ID_PLACEHOLDER = 2,
    IDS_PROP_ID_ACCESSIBILITY_LABEL = 3,
    IDS_PROP_ID_CHECKED = 4,
    IDS_PROP_ID_DISABLED = 5,
    IDS_PROP_ID_SHOWS_SCROLL_INDICATOR = 6,
    IDS_PROP_ID_SELECTABLE = 7,
    IDS_PROP_ID_GROUPED_ROW_SEPARATOR = 8,
    IDS_PROP_ID_LANG = 9,
    IDS_PROP_ID_FOCUSABLE = 10,
    IDS_PROP_ID_TEST_ID = 11,
    IDS_PROP_ID_NATIVE_ID = 12,
    IDS_PROP_ID_TAB_INDEX = 13,
    IDS_PROP_ID_HREF = 14,
    IDS_PROP_ID_TYPE = 15,
    IDS_PROP_ID_EDITABLE = 16,
    IDS_PROP_ID_VALUE = 17,
    IDS_PROP_ID_SCROLL_LOCKED = 19,
    IDS_PROP_ID_INERT = 20,
    IDS_PROP_ID_ACCESSIBILITY_ROLE = 21,
    IDS_PROP_ID_ACCESSIBILITY_HINT = 22,
    IDS_PROP_ID_ACCESSIBILITY_VALUE_TEXT = 23,
    IDS_PROP_ID_ACCESSIBILITY_CHECKED = 24,
    IDS_PROP_ID_ACCESSIBILITY_SELECTED = 25,
    IDS_PROP_ID_ACCESSIBILITY_EXPANDED = 26,
    IDS_PROP_ID_ACCESSIBILITY_DISABLED = 27,
    IDS_PROP_ID_ACCESSIBILITY_LIVE = 28,
    IDS_PROP_ID_ACCESSIBILITY_BUSY = 29,
    IDS_PROP_ID_ACCESSIBILITY_HEADING_LEVEL = 30,
    IDS_PROP_ID_ACCESSIBILITY_ELEMENTS_HIDDEN = 31,
    IDS_PROP_ID_ACCESSIBILITY_MODAL = 32,
    IDS_PROP_ID_SEMANTIC_TAG = 33,
    IDS_PROP_ID_NATIVE_VIEW_MODULE_NAME = 34,
    IDS_PROP_ID_NATIVE_VIEW_PROPS = 35,
    IDS_PROP_ID_SCROLL_TOP = 36,
    IDS_PROP_ID_VIRTUALIZED = 37,
    IDS_PROP_ID_INPUT_MODE = 39,
    IDS_PROP_ID_VIEWPORT_FIT = 40,
    IDS_PROP_ID_INTERACTIVE_WIDGET = 41,
    IDS_PROP_ID_SRC = 42,
    IDS_PROP_ID_SANDBOX = 43,
    IDS_PROP_ID_ID = 44,
    IDS_PROP_ID_POPOVER = 45,
    IDS_PROP_ID_POPOVERTARGET = 46,
    IDS_PROP_ID_POPOVERTARGETACTION = 47,
    IDS_PROP_ID_ACCESSIBILITY_KEY_SHORTCUTS = 48,
    IDS_PROP_ID_SCROLL_FOLLOW_END = 49,
    IDS_PROP_ID_KEYBOARD_DISMISS_MODE = 50,
    IDS_PROP_ID_NAVIGATION_KEY = 51,
    IDS_PROP_ID_NAVIGATION_BACK = 52,
    IDS_PROP_ID_CONTEXT_TARGET = 53,
    IDS_PROP_ID_BACKGROUND_MATERIAL = 54,
    IDS_PROP_ID_RETAIN_FOCUS = 55,
    IDS_PROP_ID_SWIPE_INDICATOR = 56,
    IDS_PROP_ID_AUTOCAPITALIZE = 57,
    IDS_PROP_ID_AUTOCORRECT = 58,
    IDS_PROP_ID_SCROLL_LEFT = 59,
    IDS_PROP_ID_NAVIGATION_PRESENTATION = 60,
    IDS_PROP_ID_CLOSEDBY = 61,
    IDS_PROP_ID_SPELLCHECK = 62,
    IDS_PROP_ID_EMOJI_PICKER = 63,
    IDS_PROP_ID_CONTEXT_MAGNIFY = 64,
    IDS_PROP_ID_SWIPE_CONTENT = 65,
    IDS_PROP_ID_SWIPE_LEADING = 66,
    IDS_PROP_ID_SWIPE_TRAILING = 67,
    IDS_PROP_ID_DESTRUCTIVE = 68,
    IDS_PROP_ID_COMMANDFOR = 69,
    IDS_PROP_ID_COMMAND = 70,
    IDS_PROP_ID_NAVIGATION_SOURCE = 71,
    IDS_PROP_ID_NAVIGATION_DETENT = 72,
    IDS_PROP_ID_ACCESSIBILITY_ORIENTATION = 73,
    IDS_PROP_ID_TOOLBAR_PLACEMENT = 74,
    IDS_PROP_ID_HEIGHT_DRAG_FOR = 75,
    IDS_PROP_ID_TRANSFORM_DRAG_FOR = 76,
    IDS_PROP_ID_REORDER_FOR = 77,
    IDS_PROP_ID_LIST_ITEM_KEY = 78,
    IDS_PROP_ID_ESTIMATED_ITEM_HEIGHT = 79,
    IDS_PROP_ID_ESTIMATED_ITEM_WIDTH = 208,
    IDS_PROP_ID_INITIAL_ITEM_COUNT = 215,
    IDS_PROP_ID_DATASET = 219,
    IDS_PROP_ID_NAVIGATION_SCROLL = 220,
    IDS_PROP_ID_NAVIGATION_SPLIT = 262,
    IDS_PROP_ID_ACCESSIBILITY_CONTROLS = 221,
    IDS_PROP_ID_ACCESSIBILITY_ACTIVE_DESCENDANT = 309,
    IDS_PROP_ID_HATCH = 222,
    IDS_PROP_ID_SCROLL_RESTORATION = 214,
    IDS_PROP_ID_SCROLL_START = 223,
    IDS_PROP_ID_ACCESSIBILITY_PRESSED = 224,
    IDS_PROP_ID_ACCESSIBILITY_POS_IN_SET = 81,
    IDS_PROP_ID_ACCESSIBILITY_SET_SIZE = 82,
    IDS_PROP_ID_POSTER = 83,
    IDS_PROP_ID_AUTOPLAY = 84,
    IDS_PROP_ID_CONTROLS = 85,
    IDS_PROP_ID_LOOP = 86,
    IDS_PROP_ID_MUTED = 87,
    IDS_PROP_ID_PRELOAD = 88,
    IDS_PROP_ID_PLAYSINLINE = 89,
    IDS_PROP_ID_CROSSORIGIN = 90,
    IDS_PROP_ID_CONTROLSLIST = 91,
    IDS_PROP_ID_DISABLEPICTUREINPICTURE = 92,
    IDS_PROP_ID_DISABLEREMOTEPLAYBACK = 93,
    IDS_PROP_ID_VOLUME = 94,
    IDS_PROP_ID_PLAYBACK_RATE = 95,
    IDS_PROP_ID_CURRENT_TIME = 96,
    IDS_PROP_ID_PAUSED = 97,
    IDS_PROP_ID_PRESERVES_PITCH = 98,
    IDS_PROP_ID_ALLOWS_PICTURE_IN_PICTURE_PLAYBACK = 99,
    IDS_PROP_ID_CAN_START_PICTURE_IN_PICTURE_AUTOMATICALLY_FROM_INLINE = 100,
    IDS_PROP_ID_ENTERS_FULL_SCREEN_WHEN_PLAYBACK_BEGINS = 101,
    IDS_PROP_ID_EXITS_FULL_SCREEN_WHEN_PLAYBACK_ENDS = 102,
    IDS_PROP_ID_SHOWS_TIMECODES = 103,
    IDS_PROP_ID_ALLOWS_VIDEO_FRAME_ANALYSIS = 104,
    IDS_PROP_ID_REQUIRES_LINEAR_PLAYBACK = 105,
    IDS_PROP_ID_PREFERRED_PEAK_BIT_RATE = 106,
    IDS_PROP_ID_PREFERRED_FORWARD_BUFFER_DURATION = 107,
    IDS_PROP_ID_AUTOMATICALLY_WAITS_TO_MINIMIZE_STALLING = 108,
    IDS_PROP_ID_PREVENTS_DISPLAY_SLEEP_DURING_VIDEO_PLAYBACK = 109,
    IDS_PROP_ID_PLAYBACK_VISIBILITY_THRESHOLD = 110,
    IDS_PROP_ID_MARKUP = 111,
    IDS_PROP_ID_AUTOFOCUS = 112,
    IDS_PROP_ID_ACTION = 113,
    IDS_PROP_ID_HEAD_TITLE = 114,
    IDS_PROP_ID_HEAD_DESCRIPTION = 115,
    IDS_PROP_ID_HEAD_IMAGE = 116,
    IDS_PROP_ID_HEAD_CANONICAL = 117,
    IDS_PROP_ID_HEAD_ROBOTS = 118,
    IDS_PROP_ID_SCROLL_DOCUMENT = 119,
    IDS_PROP_ID_HEAD_STATUS = 120,
    IDS_PROP_ID_REFRESHING = 121,
    IDS_PROP_ID_VIEW_BOX = 122,
    IDS_PROP_ID_PRESERVE_ASPECT_RATIO = 123,
    IDS_PROP_ID_POINTS = 124,
    IDS_PROP_ID_D = 125,
    IDS_PROP_ID_PATH_LENGTH = 126,
    IDS_PROP_ID_X1 = 129,
    IDS_PROP_ID_Y1 = 130,
    IDS_PROP_ID_X2 = 131,
    IDS_PROP_ID_Y2 = 132,
    IDS_PROP_ID_BITMAP_WIDTH = 133,
    IDS_PROP_ID_BITMAP_HEIGHT = 134,
    IDS_PROP_ID_FX = 135,
    IDS_PROP_ID_FY = 136,
    IDS_PROP_ID_FR = 137,
    IDS_PROP_ID_GRADIENT_UNITS = 138,
    IDS_PROP_ID_GRADIENT_TRANSFORM = 139,
    IDS_PROP_ID_SPREAD_METHOD = 140,
    IDS_PROP_ID_OFFSET = 141,
    IDS_PROP_ID_CLIP_PATH_UNITS = 142,
    IDS_PROP_ID_TEXT_X = 143,
    IDS_PROP_ID_TEXT_Y = 144,
    IDS_PROP_ID_TEXT_DX = 145,
    IDS_PROP_ID_TEXT_DY = 146,
    IDS_PROP_ID_MARKER_WIDTH = 147,
    IDS_PROP_ID_MARKER_HEIGHT = 148,
    IDS_PROP_ID_REF_X = 149,
    IDS_PROP_ID_REF_Y = 150,
    IDS_PROP_ID_ORIENT = 151,
    IDS_PROP_ID_MARKER_UNITS = 152,
    IDS_PROP_ID_MASK_UNITS = 153,
    IDS_PROP_ID_MASK_CONTENT_UNITS = 154,
    IDS_PROP_ID_PATTERN_UNITS = 155,
    IDS_PROP_ID_PATTERN_CONTENT_UNITS = 156,
    IDS_PROP_ID_PATTERN_TRANSFORM = 157,
    IDS_PROP_ID_FE = 158,
    IDS_PROP_ID_IN = 159,
    IDS_PROP_ID_IN2 = 160,
    IDS_PROP_ID_RESULT = 161,
    IDS_PROP_ID_STD_DEVIATION = 162,
    IDS_PROP_ID_FE_DX = 163,
    IDS_PROP_ID_FE_DY = 164,
    IDS_PROP_ID_OPERATOR = 165,
    IDS_PROP_ID_K1 = 166,
    IDS_PROP_ID_K2 = 167,
    IDS_PROP_ID_K3 = 168,
    IDS_PROP_ID_K4 = 169,
    IDS_PROP_ID_MODE = 170,
    IDS_PROP_ID_VALUES = 171,
    IDS_PROP_ID_EDGE_MODE = 172,
    IDS_PROP_ID_FE_RADIUS = 173,
    IDS_PROP_ID_TABLE_VALUES = 174,
    IDS_PROP_ID_SLOPE = 175,
    IDS_PROP_ID_INTERCEPT = 176,
    IDS_PROP_ID_AMPLITUDE = 177,
    IDS_PROP_ID_EXPONENT = 178,
    IDS_PROP_ID_BASE_FREQUENCY = 179,
    IDS_PROP_ID_NUM_OCTAVES = 180,
    IDS_PROP_ID_SEED = 181,
    IDS_PROP_ID_STITCH_TILES = 182,
    IDS_PROP_ID_FE_SCALE = 183,
    IDS_PROP_ID_X_CHANNEL_SELECTOR = 184,
    IDS_PROP_ID_Y_CHANNEL_SELECTOR = 185,
    IDS_PROP_ID_FE_ORDER = 186,
    IDS_PROP_ID_KERNEL_MATRIX = 187,
    IDS_PROP_ID_DIVISOR = 188,
    IDS_PROP_ID_BIAS = 189,
    IDS_PROP_ID_TARGET_X = 190,
    IDS_PROP_ID_TARGET_Y = 191,
    IDS_PROP_ID_PRESERVE_ALPHA = 192,
    IDS_PROP_ID_SURFACE_SCALE = 193,
    IDS_PROP_ID_DIFFUSE_CONSTANT = 194,
    IDS_PROP_ID_SPECULAR_CONSTANT = 195,
    IDS_PROP_ID_SPECULAR_EXPONENT = 196,
    IDS_PROP_ID_AZIMUTH = 197,
    IDS_PROP_ID_ELEVATION = 198,
    IDS_PROP_ID_LIGHT_X = 199,
    IDS_PROP_ID_LIGHT_Y = 200,
    IDS_PROP_ID_LIGHT_Z = 201,
    IDS_PROP_ID_POINTS_AT_X = 202,
    IDS_PROP_ID_POINTS_AT_Y = 203,
    IDS_PROP_ID_POINTS_AT_Z = 204,
    IDS_PROP_ID_LIMITING_CONE_ANGLE = 205,
    IDS_PROP_ID_FILTER_UNITS = 206,
    IDS_PROP_ID_PRIMITIVE_UNITS = 207,
    IDS_PROP_ID_ACCEPT = 209,
    IDS_PROP_ID_MULTIPLE = 210,
    IDS_PROP_ID_MIN = 211,
    IDS_PROP_ID_MAX = 212,
    IDS_PROP_ID_STEP = 213,
    IDS_PROP_ID_GLASS_GROUP = 216,
    IDS_PROP_ID_BUTTON_STYLE = 217,
    IDS_PROP_ID_SYMBOL_EFFECT_VALUE = 218,
    IDS_PROP_ID_LIST_STYLE = 225,
    IDS_PROP_ID_SHARED_ELEMENT = 226,
    IDS_PROP_ID_ROWS = 227,
    IDS_PROP_ID_MAXLENGTH = 228,
    IDS_PROP_ID_TARGET = 229,
    IDS_PROP_ID_ENTER_KEY_HINT = 230,
    IDS_PROP_ID_ACCESSIBILITY_INVALID = 231,
    IDS_PROP_ID_ACCESSIBILITY_DESCRIBED_BY = 232,
    IDS_PROP_ID_ACCESSIBILITY_REQUIRED = 233,
    IDS_PROP_ID_ACCESSIBILITY_HAS_POPUP = 234,
    IDS_PROP_ID_ACCESSIBILITY_LABELLED_BY = 235,
    IDS_PROP_ID_HEAD_EDITED = 236,
    IDS_PROP_ID_TITLE = 237,
    IDS_PROP_ID_CONTEXT_POPOVER = 238,
    IDS_PROP_ID_CONTEXT_PREVIEW = 239,
    IDS_PROP_ID_ACCESSIBILITY_CURRENT = 240,
    IDS_PROP_ID_REORDER_GROUP = 241,
    IDS_PROP_ID_FOCUS_GUIDE = 242,
    IDS_PROP_ID_NAME = 243,
    IDS_PROP_ID_MEDIA_TITLE = 244,
    IDS_PROP_ID_MEDIA_ARTIST = 245,
    IDS_PROP_ID_MEDIA_ALBUM = 246,
    IDS_PROP_ID_MEDIA_ARTWORK = 247,
    IDS_PROP_ID_SEEKBACKWARD_OFFSET = 248,
    IDS_PROP_ID_SEEKFORWARD_OFFSET = 249,
    IDS_PROP_ID_COLOR_SPACE = 250,
    IDS_PROP_ID_COLOR_TYPE = 251,
    IDS_PROP_ID_AUTOCOMPLETE = 252,
    IDS_PROP_ID_STATUS_BAR_STYLE = 254,
    IDS_PROP_ID_STATUS_BAR_ANIMATION = 255,
    IDS_PROP_ID_ACCESSIBILITY_VALUE_NOW = 256,
    IDS_PROP_ID_ACCESSIBILITY_VALUE_MIN = 257,
    IDS_PROP_ID_ACCESSIBILITY_VALUE_MAX = 258,
    IDS_PROP_ID_NAVIGATION_BAR = 259,
    IDS_PROP_ID_INTERSECT_MARGIN = 260,
    IDS_PROP_ID_MENU_PLACEMENT = 261,
    IDS_PROP_ID_MENU_REMOVE = 263,
    IDS_PROP_ID_LIST_ROWS = 264,
    IDS_PROP_ID_DISABLED_STYLED = 265,
    IDS_PROP_ID_NAVIGATION_GRABBER = 266,
    IDS_PROP_ID_ACCESSIBILITY_ATOMIC = 267,
    IDS_PROP_ID_WAKELOCK = 268,
    IDS_PROP_ID_MIDI_INPUTS = 269,
    IDS_PROP_ID_FONT_SHORTHAND = 270,
    IDS_PROP_ID_NAVIGATION_INITIAL_DETENT = 271,
    IDS_PROP_ID_DATETIME = 272,
    IDS_PROP_ID_TIME_FORMAT = 273,
    IDS_PROP_ID_START = 274,
    IDS_PROP_ID_END = 275,
    IDS_PROP_ID_TEXT_RESERVATION = 276,
    IDS_PROP_ID_DECORATIONS = 277,
    IDS_PROP_ID_DECORATION_STYLES = 278,
    IDS_PROP_ID_ALERT_PART = 279,
    IDS_PROP_ID_DEFAULT_SURFACE = 280,
    IDS_PROP_ID_GROUPED_ACTION = 281,
    IDS_PROP_ID_PARTITION = 282,
    IDS_PROP_ID_APPLE_ALLOWS_BACK_FORWARD_NAVIGATION_GESTURES = 283,
    IDS_PROP_ID_APPLE_ALLOWS_MAGNIFICATION = 284,
    IDS_PROP_ID_APPLE_INACTIVE_SCHEDULING_POLICY = 285,
    IDS_PROP_ID_ATOMS = 286,
    IDS_PROP_ID_ATOM_STYLES = 287,
    IDS_PROP_ID_ATOM_FACES = 288,
    IDS_PROP_ID_REACH_MARGIN = 289,
    IDS_PROP_ID_ORIENTATIONLOCK = 290,
    IDS_PROP_ID_KEEP_MOUNTED = 291,
    IDS_PROP_ID_MENU_KEYS = 292,
    IDS_PROP_ID_PARAGRAPH_DIRS = 293,
    IDS_PROP_ID_ACCESSIBILITY_SORT = 294,
    IDS_PROP_ID_COL_SPAN = 295,
    IDS_PROP_ID_ROW_SPAN = 296,
    IDS_PROP_ID_SCOPE = 297,
    IDS_PROP_ID_NAVIGATION_HISTORY = 298,
    IDS_PROP_ID_RETURN_PRESSES = 299,
    IDS_PROP_ID_SYSTEM_BARS_HIDDEN = 300,
    IDS_PROP_ID_SVG_RELATIVE_FONT_WEIGHT = 301,
    IDS_PROP_ID_MENU_ORDER = 302,
    IDS_PROP_ID_GLASS_INTERACTIVE = 303,
    IDS_PROP_ID_REL = 304,
    IDS_PROP_ID_TIP = 305,
    IDS_PROP_ID_TIP_MESSAGE = 306,
    IDS_PROP_ID_TIP_IMAGE = 307,
    IDS_PROP_ID_TIP_DONE = 308,
    IDS_PROP_ID_TAB_BAR_MINIMIZE = 342,
    IDS_PROP_ID_NAVIGATION_SELECTED_DETENT = 343,
    IDS_PROP_ID_NAVIGATION_DETENT_REQUEST = 344,
    IDS_PROP_ID_PROGRESSIVE_BLUR_RADIUS = 345,
    IDS_PROP_ID_KERNEL_UNIT_LENGTH = 346,
    IDS_PROP_ID_TYPE_SELECT = 347,
    IDS_PROP_ID_INTERESTFOR = 348,
    IDS_PROP_ID_AUDIOVISUAL_BACKGROUND_PLAYBACK_POLICY = 349,
    IDS_PROP_ID_ACCESSIBILITY_MULTI_SELECTABLE = 350,
    IDS_PROP_ID_ACCESSIBILITY_READ_ONLY = 351,
    IDS_PROP_ID_ACCESSIBILITY_ROW_COUNT = 352,
    IDS_PROP_ID_ACCESSIBILITY_COL_COUNT = 353,
    IDS_PROP_ID_ACCESSIBILITY_ROW_INDEX = 354,
    IDS_PROP_ID_ACCESSIBILITY_COL_INDEX = 355,
    IDS_PROP_ID_ACCESSIBILITY_ROLE_DESCRIPTION = 356,
    IDS_PROP_ID_ACCESSIBILITY_DEFAULT_FOCUS = 357,
    IDS_PROP_ID_ANCHOR_NAME = 358,
    IDS_PROP_ID_POSITION_ANCHOR = 359,
    IDS_PROP_ID_BUTTON_ROLE = 360,
    IDS_PROP_ID_NEUTRAL_VALUE = 361,
    IDS_PROP_ID_ACCESSIBILITY_ACTIONS = 362,
    IDS_PROP_ID_SEARCH_SCOPE_ACTIVATION = 363,
    IDS_PROP_ID_SEARCH_BAR_PLACEMENT = 364,
    IDS_PROP_ID_MESSAGE_ORIGINS = 365,
    IDS_PROP_ID_WRITING_SUGGESTIONS = 366,
    IDS_PROP_ID_ACCESSIBILITY_SPEAK_AS = 367,
    IDS_PROP_ID_ACCESSIBILITY_DETAILS = 368,
    IDS_PROP_ID_SEVERITY = 369,
    IDS_PROP_ID_SCROLL_CLIP_MARGIN = 370,
    IDS_PROP_ID_TEXT_AXIS = 371,
    IDS_PROP_ID_ACCESSIBILITY_INPUT_LABELS = 372,
    IDS_PROP_ID_ACCESSIBILITY_ACTIVATION_POINT = 373,
    IDS_PROP_ID_APP_REGION = 374,
    IDS_PROP_ID_ALPHA = 375,
    IDS_PROP_ID_LIST = 376,
    IDS_PROP_ID_START_TIME = 377,
    IDS_PROP_ID_END_TIME = 378,
    IDS_PROP_ID_TRANSFER_EFFECT = 379,
    IDS_PROP_ID_ACCESSIBILITY_VALUE = 380,
    IDS_PROP_ID_MAX_ZOOM = 381,
};

enum ids_style_id : uint16_t {
    IDS_STYLE_ID_WIDTH = 0,
    IDS_STYLE_ID_HEIGHT = 1,
    IDS_STYLE_ID_MIN_WIDTH = 2,
    IDS_STYLE_ID_MIN_HEIGHT = 3,
    IDS_STYLE_ID_MAX_WIDTH = 4,
    IDS_STYLE_ID_MAX_HEIGHT = 5,
    IDS_STYLE_ID_PADDING_TOP = 6,
    IDS_STYLE_ID_PADDING_RIGHT = 7,
    IDS_STYLE_ID_PADDING_BOTTOM = 8,
    IDS_STYLE_ID_PADDING_LEFT = 9,
    IDS_STYLE_ID_MARGIN_TOP = 10,
    IDS_STYLE_ID_MARGIN_RIGHT = 11,
    IDS_STYLE_ID_MARGIN_BOTTOM = 12,
    IDS_STYLE_ID_MARGIN_LEFT = 13,
    IDS_STYLE_ID_FLEX_DIRECTION = 14,
    IDS_STYLE_ID_FLEX_WRAP = 15,
    IDS_STYLE_ID_JUSTIFY_CONTENT = 16,
    IDS_STYLE_ID_ALIGN_ITEMS = 17,
    IDS_STYLE_ID_ALIGN_SELF = 18,
    IDS_STYLE_ID_ALIGN_CONTENT = 19,
    IDS_STYLE_ID_FLEX_GROW = 20,
    IDS_STYLE_ID_FLEX_SHRINK = 21,
    IDS_STYLE_ID_FLEX_BASIS = 22,
    IDS_STYLE_ID_POSITION_TYPE = 23,
    IDS_STYLE_ID_TOP = 24,
    IDS_STYLE_ID_RIGHT = 25,
    IDS_STYLE_ID_BOTTOM = 26,
    IDS_STYLE_ID_LEFT = 27,
    IDS_STYLE_ID_ROW_GAP = 28,
    IDS_STYLE_ID_COLUMN_GAP = 29,
    IDS_STYLE_ID_ASPECT_RATIO = 30,
    IDS_STYLE_ID_DISPLAY = 31,
    IDS_STYLE_ID_BOX_SIZING = 32,
    IDS_STYLE_ID_OVERFLOW_X = 33,
    IDS_STYLE_ID_OVERFLOW_Y = 34,
    IDS_STYLE_ID_Z_INDEX = 35,
    IDS_STYLE_ID_GRID_AUTO_FLOW = 36,
    IDS_STYLE_ID_GRID_TEMPLATE_COLUMNS = 37,
    IDS_STYLE_ID_GRID_TEMPLATE_ROWS = 38,
    IDS_STYLE_ID_GRID_COLUMN = 39,
    IDS_STYLE_ID_GRID_ROW = 40,
    IDS_STYLE_ID_JUSTIFY_ITEMS = 41,
    IDS_STYLE_ID_DIRECTION = 42,
    IDS_STYLE_ID_BORDER_WIDTH_TOP = 43,
    IDS_STYLE_ID_BORDER_WIDTH_RIGHT = 44,
    IDS_STYLE_ID_BORDER_WIDTH_BOTTOM = 45,
    IDS_STYLE_ID_BORDER_WIDTH_LEFT = 46,
    IDS_STYLE_ID_BACKGROUND_COLOR = 47,
    IDS_STYLE_ID_OPACITY = 48,
    IDS_STYLE_ID_BORDER_RADIUS_TOP_LEFT = 49,
    IDS_STYLE_ID_BORDER_RADIUS_TOP_RIGHT = 50,
    IDS_STYLE_ID_BORDER_RADIUS_BOTTOM_RIGHT = 51,
    IDS_STYLE_ID_BORDER_RADIUS_BOTTOM_LEFT = 52,
    IDS_STYLE_ID_BORDER_COLOR_TOP = 53,
    IDS_STYLE_ID_BORDER_COLOR_RIGHT = 54,
    IDS_STYLE_ID_BORDER_COLOR_BOTTOM = 55,
    IDS_STYLE_ID_BORDER_COLOR_LEFT = 56,
    IDS_STYLE_ID_BOX_SHADOW = 57,
    IDS_STYLE_ID_CARET_COLOR = 58,
    IDS_STYLE_ID_BACKDROP_FILTER = 59,
    IDS_STYLE_ID_TRANSLATE = 60,
    IDS_STYLE_ID_SCALE = 61,
    IDS_STYLE_ID_ROTATE = 62,
    IDS_STYLE_ID_OBJECT_FIT = 63,
    IDS_STYLE_ID_FONT_SIZE = 64,
    IDS_STYLE_ID_FONT_WEIGHT = 65,
    IDS_STYLE_ID_FONT_STYLE = 66,
    IDS_STYLE_ID_FONT_FAMILY = 67,
    IDS_STYLE_ID_TEXT_ALIGN = 68,
    IDS_STYLE_ID_LINE_HEIGHT = 69,
    IDS_STYLE_ID_LETTER_SPACING = 70,
    IDS_STYLE_ID_TEXT_DECORATION_LINE = 71,
    IDS_STYLE_ID_FONT_VARIANT_NUMERIC = 72,
    IDS_STYLE_ID_LINE_CLAMP = 73,
    IDS_STYLE_ID_TEXT_OVERFLOW = 74,
    IDS_STYLE_ID_TEXT_COLOR = 75,
    IDS_STYLE_ID_TRANSITION = 76,
    IDS_STYLE_ID_WHITE_SPACE = 77,
    IDS_STYLE_ID_OVERSCROLL_BEHAVIOR_X = 78,
    IDS_STYLE_ID_OVERSCROLL_BEHAVIOR_Y = 79,
    IDS_STYLE_ID_FIELD_SIZING = 80,
    IDS_STYLE_ID_SCROLL_SNAP_TYPE = 81,
    IDS_STYLE_ID_SCROLL_SNAP_ALIGN = 82,
    IDS_STYLE_ID_TOUCH_ACTION = 83,
    IDS_STYLE_ID_CLIP_PATH = 84,
    IDS_STYLE_ID_SCROLLBAR_WIDTH = 85,
    IDS_STYLE_ID_TINT_COLOR = 86,
    IDS_STYLE_ID_OVERFLOW_WRAP = 87,
    IDS_STYLE_ID_BORDER_STYLE_TOP = 88,
    IDS_STYLE_ID_BORDER_STYLE_RIGHT = 89,
    IDS_STYLE_ID_BORDER_STYLE_BOTTOM = 90,
    IDS_STYLE_ID_BORDER_STYLE_LEFT = 91,
    IDS_STYLE_ID_WRAP_FLOW = 92,
    IDS_STYLE_ID_SHAPE_OUTSIDE = 93,
    IDS_STYLE_ID_SHAPE_MARGIN = 94,
    IDS_STYLE_ID_INTERPOLATE_SIZE = 95,
    IDS_STYLE_ID_SCROLL_BEHAVIOR = 96,
    IDS_STYLE_ID_FILL = 97,
    IDS_STYLE_ID_STROKE = 98,
    IDS_STYLE_ID_STROKE_WIDTH = 99,
    IDS_STYLE_ID_STROKE_LINECAP = 100,
    IDS_STYLE_ID_STROKE_LINEJOIN = 101,
    IDS_STYLE_ID_STROKE_MITERLIMIT = 102,
    IDS_STYLE_ID_STROKE_DASHARRAY = 103,
    IDS_STYLE_ID_STROKE_DASHOFFSET = 104,
    IDS_STYLE_ID_FILL_OPACITY = 105,
    IDS_STYLE_ID_STROKE_OPACITY = 106,
    IDS_STYLE_ID_FILL_RULE = 107,
    IDS_STYLE_ID_CX = 108,
    IDS_STYLE_ID_CY = 109,
    IDS_STYLE_ID_R = 110,
    IDS_STYLE_ID_ANIMATION = 111,
    IDS_STYLE_ID_X = 112,
    IDS_STYLE_ID_Y = 113,
    IDS_STYLE_ID_RX = 114,
    IDS_STYLE_ID_RY = 115,
    IDS_STYLE_ID_TRANSFORM = 116,
    IDS_STYLE_ID_TRANSFORM_ORIGIN = 117,
    IDS_STYLE_ID_TRANSFORM_BOX = 118,
    IDS_STYLE_ID_VECTOR_EFFECT = 119,
    IDS_STYLE_ID_VISIBILITY = 120,
    IDS_STYLE_ID_STOP_COLOR = 121,
    IDS_STYLE_ID_STOP_OPACITY = 122,
    IDS_STYLE_ID_PAINT_ORDER = 123,
    IDS_STYLE_ID_CLIP_RULE = 124,
    IDS_STYLE_ID_TEXT_ANCHOR = 125,
    IDS_STYLE_ID_DOMINANT_BASELINE = 126,
    IDS_STYLE_ID_POINTER_EVENTS = 127,
    IDS_STYLE_ID_MARKER_START = 128,
    IDS_STYLE_ID_MARKER_MID = 129,
    IDS_STYLE_ID_MARKER_END = 130,
    IDS_STYLE_ID_SVG_MASK = 131,
    IDS_STYLE_ID_MASK_TYPE = 132,
    IDS_STYLE_ID_FILTER = 133,
    IDS_STYLE_ID_FLOOD_COLOR = 134,
    IDS_STYLE_ID_FLOOD_OPACITY = 135,
    IDS_STYLE_ID_LIGHTING_COLOR = 136,
    IDS_STYLE_ID_COLOR_INTERPOLATION_FILTERS = 137,
    IDS_STYLE_ID_MIX_BLEND_MODE = 138,
    IDS_STYLE_ID_ISOLATION = 139,
    IDS_STYLE_ID_TEXT_TRANSFORM = 140,
    IDS_STYLE_ID_BACKGROUND_IMAGE = 141,
    IDS_STYLE_ID_EXIT_ANIMATION = 142,
    IDS_STYLE_ID_LAYOUT_TRANSITION = 143,
    IDS_STYLE_ID_PRESS_SCALE = 144,
    IDS_STYLE_ID_ACCENT_COLOR = 145,
    IDS_STYLE_ID_APPEARANCE = 146,
    IDS_STYLE_ID_DRAG_TIMELINE = 147,
    IDS_STYLE_ID_ANIMATION_TIMELINE = 148,
    IDS_STYLE_ID_ANIMATION_RANGE = 149,
    IDS_STYLE_ID_TIMELINE_SCOPE = 150,
    IDS_STYLE_ID_TEXT_SHADOW = 151,
    IDS_STYLE_ID_MASK_IMAGE = 152,
    IDS_STYLE_ID_CORNER_SHAPE = 153,
    IDS_STYLE_ID_TEXT_STROKE_WIDTH = 154,
    IDS_STYLE_ID_TEXT_STROKE_COLOR = 155,
    IDS_STYLE_ID_BACKGROUND_CLIP = 156,
    IDS_STYLE_ID_ROTATE_AXIS = 157,
    IDS_STYLE_ID_TRANSLATE_Z = 158,
    IDS_STYLE_ID_PERSPECTIVE = 159,
    IDS_STYLE_ID_PERSPECTIVE_ORIGIN = 160,
    IDS_STYLE_ID_BACKFACE_VISIBILITY = 161,
    IDS_STYLE_ID_SYMBOL_RENDERING = 162,
    IDS_STYLE_ID_SYMBOL_PALETTE = 163,
    IDS_STYLE_ID_SYMBOL_VALUE = 164,
    IDS_STYLE_ID_SYMBOL_EFFECT = 165,
    IDS_STYLE_ID_PRESS_HAPTIC = 166,
    IDS_STYLE_ID_CONTENT_TRANSITION = 167,
    IDS_STYLE_ID_SCROLL_EDGE_EFFECT = 168,
    IDS_STYLE_ID_HOVER_EFFECT = 169,
    IDS_STYLE_ID_SMART_INVERT = 170,
    IDS_STYLE_ID_BACKGROUND_ATTACHMENT = 171,
    IDS_STYLE_ID_CURSOR = 172,
    IDS_STYLE_ID_RESIZE = 173,
    IDS_STYLE_ID_USER_SELECT = 174,
    IDS_STYLE_ID_ORDER = 175,
    IDS_STYLE_ID_POSITION_AREA = 176,
    IDS_STYLE_ID_TEXT_INDENT = 177,
    IDS_STYLE_ID_HYPHENS = 178,
    IDS_STYLE_ID_TRANSLATE_PERCENT = 179,
    IDS_STYLE_ID_COLUMN_COUNT = 180,
    IDS_STYLE_ID_COLUMN_WIDTH = 181,
    IDS_STYLE_ID_COLUMN_FILL = 182,
    IDS_STYLE_ID_COLUMN_RULE_WIDTH = 183,
    IDS_STYLE_ID_COLUMN_RULE_STYLE = 184,
    IDS_STYLE_ID_COLUMN_RULE_COLOR = 185,
    IDS_STYLE_ID_WIDOWS = 186,
    IDS_STYLE_ID_ORPHANS = 187,
    IDS_STYLE_ID_BREAK_BEFORE = 188,
    IDS_STYLE_ID_BREAK_AFTER = 189,
    IDS_STYLE_ID_BREAK_INSIDE = 190,
    IDS_STYLE_ID_DYNAMIC_RANGE_LIMIT = 191,
    IDS_STYLE_ID_COLOR_SCHEME = 192,
    IDS_STYLE_ID_ANIMATION_TRIGGER = 193,
    IDS_STYLE_ID_SCROLL_PADDING_TOP = 194,
    IDS_STYLE_ID_SCROLL_PADDING_RIGHT = 195,
    IDS_STYLE_ID_SCROLL_PADDING_BOTTOM = 196,
    IDS_STYLE_ID_SCROLL_PADDING_LEFT = 197,
    IDS_STYLE_ID_CONTROL_SIZE = 198,
    IDS_STYLE_ID_CONTROL_CORNER_STYLE = 199,
    IDS_STYLE_ID_FIT = 200,
    IDS_STYLE_ID_TEXT_BOX_TRIM = 201,
    IDS_STYLE_ID_TEXT_BOX_EDGE = 202,
    IDS_STYLE_ID_OUTLINE_STYLE = 203,
    IDS_STYLE_ID_TEXT_WRAP_STYLE = 204,
    IDS_STYLE_ID_PLACEHOLDER_COLOR = 205,
    IDS_STYLE_ID_POSITION_TRY_FALLBACKS = 206,
    IDS_STYLE_ID_SCROLL_MARGIN_TOP = 207,
    IDS_STYLE_ID_SCROLL_MARGIN_RIGHT = 208,
    IDS_STYLE_ID_SCROLL_MARGIN_BOTTOM = 209,
    IDS_STYLE_ID_SCROLL_MARGIN_LEFT = 210,
    IDS_STYLE_ID_MODE = 211,
    IDS_STYLE_ID_PRESS_OPACITY = 212,
    IDS_STYLE_ID_PRESS_BACKGROUND_COLOR = 213,
    IDS_STYLE_ID_PRESS_COLOR = 214,
    IDS_STYLE_ID_PRESS_OPACITY_TO = 215,
    IDS_STYLE_ID_FONT_STRETCH = 216,
    IDS_STYLE_ID_FONT_VARIATION_SETTINGS = 217,
    IDS_STYLE_ID_FONT_OPTICAL_SIZING = 218,
    IDS_STYLE_ID_ZOOM = 219,
    IDS_STYLE_ID_VERTICAL_ALIGN = 220,
    IDS_STYLE_ID_BASELINE_SHIFT = 221,
    IDS_STYLE_ID_FONT_SMOOTHING = 222,
    IDS_STYLE_ID_BORDER_SPACING = 223,
    IDS_STYLE_ID_FONT_VARIANT_LIGATURES = 224,
    IDS_STYLE_ID_OUTLINE_WIDTH = 225,
    IDS_STYLE_ID_OUTLINE_COLOR = 226,
    IDS_STYLE_ID_OUTLINE_OFFSET = 227,
    IDS_STYLE_ID_TINT_ADJUSTMENT = 228,
    IDS_STYLE_ID_HIT_SLOP_TOP = 229,
    IDS_STYLE_ID_HIT_SLOP_RIGHT = 230,
    IDS_STYLE_ID_HIT_SLOP_BOTTOM = 231,
    IDS_STYLE_ID_HIT_SLOP_LEFT = 232,
    IDS_STYLE_ID_FONT_FEATURE_SETTINGS = 233,
    IDS_STYLE_ID_GLASS_TINT = 234,
    IDS_STYLE_ID_TRANSLATE_VELOCITY = 235,
    IDS_STYLE_ID_SCROLL_TIMELINE_NAME = 236,
    IDS_STYLE_ID_SCROLL_TIMELINE_AXIS = 237,
    IDS_STYLE_ID_VIEW_TIMELINE_NAME = 238,
    IDS_STYLE_ID_VIEW_TIMELINE_AXIS = 239,
    IDS_STYLE_ID_VIEW_TIMELINE_INSET = 240,
    IDS_STYLE_ID_SCROLL_SNAP_STOP = 241,
    IDS_STYLE_ID_SAFE_AREA = 242,
    IDS_STYLE_ID_LOCAL_INSET_TOP = 243,
    IDS_STYLE_ID_LOCAL_INSET_RIGHT = 244,
    IDS_STYLE_ID_LOCAL_INSET_BOTTOM = 245,
    IDS_STYLE_ID_LOCAL_INSET_LEFT = 246,
    IDS_STYLE_ID_IMAGE_RENDERING = 247,
    IDS_STYLE_ID_INSET_BLOCK_START = 248,
    IDS_STYLE_ID_INSET_BLOCK_END = 249,
    IDS_STYLE_ID_INSET_INLINE_START = 250,
    IDS_STYLE_ID_INSET_INLINE_END = 251,
    IDS_STYLE_ID_CONTENT_VISIBILITY = 252,
    IDS_STYLE_ID_CONTAIN_INTRINSIC_HEIGHT = 253,
    IDS_STYLE_ID_PRESS_CURSOR = 254,
    IDS_STYLE_ID_SCROLL_EDGE_EFFECT_HIDDEN = 255,
    IDS_STYLE_ID_WRITING_MODE = 256,
    IDS_STYLE_ID_PADDING_INLINE_START = 257,
    IDS_STYLE_ID_PADDING_INLINE_END = 258,
    IDS_STYLE_ID_MARGIN_INLINE_START = 259,
    IDS_STYLE_ID_MARGIN_INLINE_END = 260,
};

enum parsed_color_kind : uint8_t {
    PARSED_COLOR_FIXED,
    PARSED_COLOR_LIGHT_DARK,
    PARSED_COLOR_UNSUPPORTED,
};
// A parsed SVG colour value for build-time vector lowering.
struct parsed_color {
    enum parsed_color_kind kind;
    union {
        // One fixed sRGB `0xRRGGBBAA` colour.
        uint32_t fixed;
        // `light-dark(light, dark)` pair of sRGB `0xRRGGBBAA` colours.
        struct {
            uint32_t light;
            uint32_t dark;
        } light_dark;
        // A CSS role, platform colour, profiled colour, or wide-gamut space that static
        // vector records refuse.
        struct slice unsupported;
    };
};

// One authored SVG path command made absolute for motion interpolation.
struct authored_command {
    // Uppercase SVG command byte (`M`, `L`, `H`, `V`, `C`, `S`, `Q`, `T`, `A`, `Z`).
    uint8_t verb;
    // Up to seven numeric arguments in absolute coordinates.
    struct f64_x7 args;
};

enum seg_kind : uint8_t {
    SEG_MOVE,
    SEG_LINE,
    SEG_CUBIC,
    SEG_CLOSE,
};
// One absolute path segment.
struct seg {
    enum seg_kind kind;
    union {
        // Start a subpath.
        struct {
            float x;
            float y;
        } move;
        // A straight line to a point.
        struct {
            float x;
            float y;
        } line;
        // A cubic Bézier: two control points, then the end.
        struct {
            float x1;
            float y1;
            float x2;
            float y2;
            float x;
            float y;
        } cubic;
    };
};

struct seg_list {
    struct seg *at;
    uint32_t count, room;
};

// An absolute path.
struct path {
    struct seg_list value;
};

struct path_lexer {
    struct u8_list s;
    size_t i;
};

enum transform_fn_kind : uint8_t {
    TRANSFORM_FN_MATRIX,
    TRANSFORM_FN_TRANSLATE,
    TRANSFORM_FN_SCALE,
    TRANSFORM_FN_ROTATE,
    TRANSFORM_FN_SKEW,
    TRANSFORM_FN_SKEW_X,
    TRANSFORM_FN_SKEW_Y,
};
// One transform function.
struct transform_fn {
    enum transform_fn_kind kind;
    union {
        // `matrix(a, b, c, d, e, f)`.
        struct f32_x6 matrix;
        // `translate(x, y)`, `translateX`, `translateY`.
        struct {
            float x;
            float y;
        } translate;
        // `scale(x, y)`, `scaleX`, `scaleY`.
        struct {
            float x;
            float y;
        } scale;
        // `rotate(a)` in degrees, or SVG's `rotate(a cx cy)`.
        struct {
            float degrees;
            float x;
            float y;
        } rotate;
        // `skew(ax, ay)`, in degrees.
        struct {
            float x;
            float y;
        } skew;
        // `skewX(a)`. CSS interpolates it with another `skewX()` only.
        float skew_x;
        // `skewY(a)`.
        float skew_y;
    };
};

struct transform_fn_list {
    struct transform_fn *at;
    uint32_t count, room;
};

// CSS `transform` (`none` is empty).
struct transform_list {
    struct transform_fn_list value;
};

// A parsed `viewBox`.
struct view_box {
    // min-x.
    float x;
    // min-y.
    float y;
    // width.
    float width;
    // height.
    float height;
};

struct parsed_color_option {
    bool some;
    struct parsed_color value;
};

struct path_option {
    bool some;
    struct path value;
};

struct authored_command_list {
    struct authored_command *at;
    uint32_t count, room;
};

struct path_size_list_bool_authored_command_list_tuple {
    struct path first;
    struct size_list second;
    bool third;
    struct authored_command_list fourth;
};

struct transform_fn_option {
    bool some;
    struct transform_fn value;
};

struct view_box_option {
    bool some;
    struct view_box value;
};

struct ids_prop_id_option {
    bool some;
    enum ids_prop_id value;
};

struct ids_style_id_option {
    bool some;
    enum ids_style_id value;
};

struct ids_node_type_option {
    bool some;
    enum ids_node_type value;
};

struct transform_list_option {
    bool some;
    struct transform_list value;
};

struct transform_list_ref_list {
    const struct transform_list **at;
    uint32_t count, room;
};

struct transform_list_list {
    struct transform_list *at;
    uint32_t count, room;
};

struct ids_prop_id_x6 {
    enum ids_prop_id at[6];
};

struct ids_style_id_x9 {
    enum ids_style_id at[9];
};

struct ids_prop_id_list {
    enum ids_prop_id *at;
    uint32_t count, room;
};

struct ids_style_id_list {
    enum ids_style_id *at;
    uint32_t count, room;
};

#include "support.h"

// ---- exact-svg-parse/out/generated.rs ---

struct ids_node_type_option ids_node_type_from_wire(uint8_t wire);
struct ids_prop_id_option ids_prop_id_from_wire(uint16_t wire);
struct ids_style_id_option ids_style_id_from_bit(uint32_t bit);
extern const struct slice_list IDS_COLOR_ROLES;
// ---- svg-parse/src/color.rs --------------------------------------------------------------------

// Parse CSS hex notation: `#rgb`, `#rgba`, `#rrggbb`, `#rrggbbaa`.
struct u32_option color_parse_hex(struct slice text);
// Parse a legacy 8-bit sRGB CSS colour: hex, `rgb()`, `hsl()`, `hwb()`, named colours, or
// `transparent`.
struct u32_option color_parse_srgb(struct slice text);
// The comma between two colours, not one inside an `rgb(...)`.
struct size_option color_top_level_comma(struct slice inner);
// The text inside `light-dark(…)`, its name in any ASCII case as CSS reads a function's name (CSS
// Syntax 3 §4.3.4).
struct slice_option color_light_dark_args(struct slice text);
// A local paint server and the text of its optional fallback, after `url(`.
struct slice_slice_pair_option color_paint_url(struct slice body);
// ---- svg-parse/src/lib.rs ----------------------------------------------------------------------

// CSS Values 4 §6.2, in pixels per unit.
extern const struct slice_f64_pair_list ABSOLUTE_UNITS;
struct f64_option svg_pixels_per_unit(struct slice unit);
// SVG also admits a bare number of user units. Keep the direct rounding of unitless coordinates
// and scale physical lengths before narrowing.
struct f32_option svg_absolute_length(struct slice text, bool unitless);
// ---- svg-parse/src/path.rs ---------------------------------------------------------------------

struct f64_option path_parse_f64_fast(struct slice text);
// Whether every coordinate is a finite number inside ±`range`.
bool seg_within(struct seg self, float range);
void path_lexer_skip(struct path_lexer *self);
struct f32_option path_lexer_number(struct path_lexer *self);
struct bool_option path_lexer_flag(struct path_lexer *self);
struct u8_option path_lexer_command(struct path_lexer *self);
// `d` with no error in it, or `None`: CSS's `path()` refuses the whole declaration where an SVG
// `path` renders up to the error.
struct path_option path_parse_d_whole(struct slice d);
// The path, its commands' ends, whether every byte of `d` was read, and the commands made
// absolute.
struct path_size_list_bool_authored_command_list_tuple path_parse(struct slice d);
// `p` reflected in `c`. In `f64`: twice `c` can be past `f32` where the point is not.
float path_reflect(float c, float p);
// A quadratic as the cubic that draws it. In `f64`: each control point lies between two of the
// quadratic's points, whose difference can be past `f32`.
struct seg path_quad(float x0, float y0, float qx, float qy, float x, float y);
// An elliptical arc as cubics (SVG 2 Implementation Notes §B.2.4–B.2.5).
void path_arc(struct seg_list *out, struct f32_f32_pair arg1, float rx, float ry, float rotation, bool large, bool sweep, struct f32_f32_pair arg7);
// Parse `points`: pairs of numbers; an odd trailing coordinate is dropped, and a syntax error
// ends the list, as browsers do.
struct f32_f32_pair_list path_parse_points(struct slice text);
bool path_finite(struct seg_list segments);
// A polyline, or a closed polygon.
struct path path_polyline(struct f32_f32_pair_list points, bool close);
// ---- svg-parse/src/transform.rs ----------------------------------------------------------------

// The identity.
extern const struct f32_list IDENTITY;
// `a · b`: apply `b`, then `a`.
struct f32_x6 transform_mul(struct f32_x6 a, struct f32_x6 b);
// A translation.
struct f32_x6 transform_translate(float x, float y);
// A scale.
struct f32_x6 transform_scale(float x, float y);
// A rotation by `deg` degrees, clockwise in SVG's y-down space.
struct f32_x6 transform_rotate(float deg);
// The function's matrix.
struct f32_x6 transform_fn_matrix(struct transform_fn self);
// Most functions a list may carry.
enum : size_t { TRANSFORM_LIST_MAX = 32 };
// CSS's grammar (`rotate(45deg) translate(10px, 5px)`) or SVG's attribute grammar (`rotate(45 10
// 10), translate(10 5)`): numbers with or without units, separated by commas and/or whitespace;
// functions separated by whitespace and/or commas. Translations take user units or `px`; angles
// `deg` (or unitless), `rad`, `grad`, `turn`. Percentages in `translate` are refused.
struct transform_list_option transform_list_parse(struct slice css);
// The list in CSS's grammar, which the web host emits as the CSS property (SVG's `rotate(a cx
// cy)` becomes its three CSS functions).
struct slice transform_list_css(const struct transform_list *self);
// The list's matrix: the functions multiplied left to right.
struct f32_x6 transform_list_matrix(const struct transform_list *self);
// Whether both lists name the same functions in the same order, or one is `none`, so that each
// argument interpolates by itself.
bool transform_list_matches(const struct transform_list *self, const struct transform_list *other);
// Whether every number is finite.
bool transform_list_is_finite(const struct transform_list *self);
struct transform_fn_option transform_function(struct slice name, struct slice_option_x6 args);
struct f32_option transform_number(struct slice text);
// CSS Values 4 §5.4 makes unit identifiers ASCII case-insensitive.
struct slice_option transform_strip_unit(struct slice text, struct slice unit);
struct f32_option transform_parse_length(struct slice text);
struct f32_option transform_angle(struct slice text);
// ---- svg-parse/src/view_box.rs -----------------------------------------------------------------

// Parse an `svg`'s `viewBox` string: four numbers separated by whitespace and/or a comma. A
// negative width or height invalidates it (`None`).
struct view_box_option view_box_parse_view_box(struct slice text);
#endif
