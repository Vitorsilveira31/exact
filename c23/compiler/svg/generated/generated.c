// exact-svg-parse/out/generated.rs
#include "../svg.h"

static const struct slice IDS_COLOR_ROLES_1[] = {
    TEXT("Canvas"),
    TEXT("CanvasText"),
    TEXT("LinkText"),
    TEXT("GrayText"),
    TEXT("Highlight"),
    TEXT("HighlightText"),
    TEXT("AccentColor"),
    TEXT("AccentColorText"),
    TEXT("Field"),
    TEXT("FieldText"),
    TEXT("ButtonFace"),
    TEXT("ButtonText"),
    TEXT("label"),
    TEXT("secondary-label"),
    TEXT("tertiary-label"),
    TEXT("quaternary-label"),
    TEXT("placeholder"),
    TEXT("separator"),
    TEXT("opaque-separator"),
    TEXT("link"),
    TEXT("background"),
    TEXT("secondary-background"),
    TEXT("tertiary-background"),
    TEXT("grouped-background"),
    TEXT("secondary-grouped-background"),
    TEXT("tertiary-grouped-background"),
    TEXT("fill"),
    TEXT("secondary-fill"),
    TEXT("tertiary-fill"),
    TEXT("quaternary-fill"),
    TEXT("system-red"),
    TEXT("system-orange"),
    TEXT("system-yellow"),
    TEXT("system-green"),
    TEXT("system-mint"),
    TEXT("system-teal"),
    TEXT("system-cyan"),
    TEXT("system-blue"),
    TEXT("system-indigo"),
    TEXT("system-purple"),
    TEXT("system-pink"),
    TEXT("system-brown"),
    TEXT("system-gray"),
    TEXT("symbol"),
};
const struct slice_list IDS_COLOR_ROLES = {(void *)IDS_COLOR_ROLES_1, 44, 0};

// generated.rs:44-86
struct ids_node_type_option ids_node_type_from_wire(uint8_t wire) {
    switch (wire) {
    case 0:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_VIEW};
    case 1:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_TEXT};
    case 2:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_IMAGE};
    case 3:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SCROLL_VIEW};
    case 4:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_LIST};
    case 5:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_TEXT_INPUT};
    case 6:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_PRESSABLE};
    case 7:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG};
    case 8:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_CONTROL};
    case 9:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_NATIVE_VIEW};
    case 10:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_CANVAS};
    case 11:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_WEB_VIEW};
    case 12:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_VIDEO};
    case 13:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_HEAD};
    case 14:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_GROUP};
    case 15:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_PATH};
    case 16:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_POLYLINE};
    case 17:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_POLYGON};
    case 18:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_CIRCLE};
    case 19:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_LINE};
    case 20:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_RECT};
    case 21:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_ELLIPSE};
    case 22:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_VIEWPORT};
    case 23:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_DEFS};
    case 24:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_LINEAR_GRADIENT};
    case 25:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_RADIAL_GRADIENT};
    case 26:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_STOP};
    case 27:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_USE};
    case 28:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_SYMBOL};
    case 29:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_CLIP_PATH};
    case 30:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_TEXT};
    case 31:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_T_SPAN};
    case 32:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_MARKER};
    case 33:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_MASK};
    case 34:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_PATTERN};
    case 35:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_FOREIGN_OBJECT};
    case 36:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_FILTER};
    case 37:
        return (struct ids_node_type_option){true, IDS_NODE_TYPE_SVG_FE};
    default:
        return (struct ids_node_type_option){};
    }
}

// generated.rs:470-850
struct ids_prop_id_option ids_prop_id_from_wire(uint16_t wire) {
    switch (wire) {
    case 312:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_DECODING};
    case 313:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SAFE_AREA_EXTEND};
    case 314:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SMART_QUOTES};
    case 315:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SMART_DASHES};
    case 316:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TEXT_REPLACEMENT};
    case 317:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SEARCH_RESULTS_PLACEMENT};
    case 318:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SPRINGLOAD};
    case 319:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_DRAGGABLE};
    case 320:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TRANSFER_TEXT};
    case 321:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TRANSFER_HTML};
    case 322:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TRANSFER_TYPE};
    case 323:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TRANSFER_DATA};
    case 324:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_DROP_ACCEPT};
    case 325:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_DROP_REJECT};
    case 326:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_LIFT_INSET};
    case 327:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_LIFT_RADIUS};
    case 328:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_LIFT_BACKGROUND};
    case 329:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TRANSFER_PICTURES};
    case 330:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TRANSFER_FILES};
    case 331:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TRANSFER_NAMES};
    case 332:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SCROLL_INSET_ADJUSTMENT};
    case 333:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SCROLL_INDICATOR_ADJUSTMENT};
    case 334:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SCROLL_CONTENT_INSET};
    case 335:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SCROLL_VERTICAL_INDICATOR_INSETS};
    case 336:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SCROLL_HORIZONTAL_INDICATOR_INSETS};
    case 337:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_LAYOUT_MARGINS};
    case 338:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_DIRECTIONAL_LAYOUT_MARGINS};
    case 339:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PRESERVES_SUPERVIEW_LAYOUT_MARGINS};
    case 340:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_INSETS_LAYOUT_MARGINS_FROM_SAFE_AREA};
    case 341:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_RESPECTS_SYSTEM_MINIMUM_LAYOUT_MARGINS};
    case 310:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_LOADING};
    case 311:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_FETCHPRIORITY};
    case 0:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TEXT};
    case 1:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_IMAGE_SOURCE};
    case 2:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PLACEHOLDER};
    case 3:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_LABEL};
    case 4:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_CHECKED};
    case 5:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_DISABLED};
    case 6:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SHOWS_SCROLL_INDICATOR};
    case 7:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SELECTABLE};
    case 8:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_GROUPED_ROW_SEPARATOR};
    case 9:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_LANG};
    case 10:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_FOCUSABLE};
    case 11:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TEST_ID};
    case 12:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NATIVE_ID};
    case 13:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TAB_INDEX};
    case 14:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_HREF};
    case 15:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TYPE};
    case 16:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_EDITABLE};
    case 17:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_VALUE};
    case 19:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SCROLL_LOCKED};
    case 20:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_INERT};
    case 21:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_ROLE};
    case 22:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_HINT};
    case 23:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_VALUE_TEXT};
    case 24:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_CHECKED};
    case 25:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_SELECTED};
    case 26:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_EXPANDED};
    case 27:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_DISABLED};
    case 28:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_LIVE};
    case 29:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_BUSY};
    case 30:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_HEADING_LEVEL};
    case 31:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_ELEMENTS_HIDDEN};
    case 32:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_MODAL};
    case 33:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SEMANTIC_TAG};
    case 34:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NATIVE_VIEW_MODULE_NAME};
    case 35:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NATIVE_VIEW_PROPS};
    case 36:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SCROLL_TOP};
    case 37:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_VIRTUALIZED};
    case 39:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_INPUT_MODE};
    case 40:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_VIEWPORT_FIT};
    case 41:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_INTERACTIVE_WIDGET};
    case 42:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SRC};
    case 43:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SANDBOX};
    case 44:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ID};
    case 45:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_POPOVER};
    case 46:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_POPOVERTARGET};
    case 47:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_POPOVERTARGETACTION};
    case 48:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_KEY_SHORTCUTS};
    case 49:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SCROLL_FOLLOW_END};
    case 50:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_KEYBOARD_DISMISS_MODE};
    case 51:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NAVIGATION_KEY};
    case 52:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NAVIGATION_BACK};
    case 53:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_CONTEXT_TARGET};
    case 54:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_BACKGROUND_MATERIAL};
    case 55:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_RETAIN_FOCUS};
    case 56:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SWIPE_INDICATOR};
    case 57:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_AUTOCAPITALIZE};
    case 58:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_AUTOCORRECT};
    case 59:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SCROLL_LEFT};
    case 60:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NAVIGATION_PRESENTATION};
    case 61:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_CLOSEDBY};
    case 62:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SPELLCHECK};
    case 63:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_EMOJI_PICKER};
    case 64:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_CONTEXT_MAGNIFY};
    case 65:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SWIPE_CONTENT};
    case 66:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SWIPE_LEADING};
    case 67:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SWIPE_TRAILING};
    case 68:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_DESTRUCTIVE};
    case 69:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_COMMANDFOR};
    case 70:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_COMMAND};
    case 71:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NAVIGATION_SOURCE};
    case 72:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NAVIGATION_DETENT};
    case 73:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_ORIENTATION};
    case 74:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TOOLBAR_PLACEMENT};
    case 75:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_HEIGHT_DRAG_FOR};
    case 76:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TRANSFORM_DRAG_FOR};
    case 77:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_REORDER_FOR};
    case 78:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_LIST_ITEM_KEY};
    case 79:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ESTIMATED_ITEM_HEIGHT};
    case 208:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ESTIMATED_ITEM_WIDTH};
    case 215:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_INITIAL_ITEM_COUNT};
    case 219:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_DATASET};
    case 220:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NAVIGATION_SCROLL};
    case 262:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NAVIGATION_SPLIT};
    case 221:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_CONTROLS};
    case 309:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_ACTIVE_DESCENDANT};
    case 222:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_HATCH};
    case 214:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SCROLL_RESTORATION};
    case 223:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SCROLL_START};
    case 224:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_PRESSED};
    case 81:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_POS_IN_SET};
    case 82:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_SET_SIZE};
    case 83:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_POSTER};
    case 84:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_AUTOPLAY};
    case 85:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_CONTROLS};
    case 86:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_LOOP};
    case 87:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MUTED};
    case 88:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PRELOAD};
    case 89:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PLAYSINLINE};
    case 90:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_CROSSORIGIN};
    case 91:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_CONTROLSLIST};
    case 92:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_DISABLEPICTUREINPICTURE};
    case 93:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_DISABLEREMOTEPLAYBACK};
    case 94:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_VOLUME};
    case 95:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PLAYBACK_RATE};
    case 96:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_CURRENT_TIME};
    case 97:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PAUSED};
    case 98:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PRESERVES_PITCH};
    case 99:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ALLOWS_PICTURE_IN_PICTURE_PLAYBACK};
    case 100:
        return (struct ids_prop_id_option){
            true, IDS_PROP_ID_CAN_START_PICTURE_IN_PICTURE_AUTOMATICALLY_FROM_INLINE};
    case 101:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ENTERS_FULL_SCREEN_WHEN_PLAYBACK_BEGINS};
    case 102:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_EXITS_FULL_SCREEN_WHEN_PLAYBACK_ENDS};
    case 103:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SHOWS_TIMECODES};
    case 104:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ALLOWS_VIDEO_FRAME_ANALYSIS};
    case 105:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_REQUIRES_LINEAR_PLAYBACK};
    case 106:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PREFERRED_PEAK_BIT_RATE};
    case 107:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PREFERRED_FORWARD_BUFFER_DURATION};
    case 108:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_AUTOMATICALLY_WAITS_TO_MINIMIZE_STALLING};
    case 109:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PREVENTS_DISPLAY_SLEEP_DURING_VIDEO_PLAYBACK};
    case 110:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PLAYBACK_VISIBILITY_THRESHOLD};
    case 111:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MARKUP};
    case 112:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_AUTOFOCUS};
    case 113:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACTION};
    case 114:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_HEAD_TITLE};
    case 115:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_HEAD_DESCRIPTION};
    case 116:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_HEAD_IMAGE};
    case 117:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_HEAD_CANONICAL};
    case 118:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_HEAD_ROBOTS};
    case 119:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SCROLL_DOCUMENT};
    case 120:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_HEAD_STATUS};
    case 121:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_REFRESHING};
    case 122:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_VIEW_BOX};
    case 123:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PRESERVE_ASPECT_RATIO};
    case 124:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_POINTS};
    case 125:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_D};
    case 126:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PATH_LENGTH};
    case 129:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_X1};
    case 130:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_Y1};
    case 131:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_X2};
    case 132:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_Y2};
    case 133:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_BITMAP_WIDTH};
    case 134:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_BITMAP_HEIGHT};
    case 135:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_FX};
    case 136:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_FY};
    case 137:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_FR};
    case 138:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_GRADIENT_UNITS};
    case 139:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_GRADIENT_TRANSFORM};
    case 140:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SPREAD_METHOD};
    case 141:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_OFFSET};
    case 142:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_CLIP_PATH_UNITS};
    case 143:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TEXT_X};
    case 144:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TEXT_Y};
    case 145:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TEXT_DX};
    case 146:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TEXT_DY};
    case 147:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MARKER_WIDTH};
    case 148:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MARKER_HEIGHT};
    case 149:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_REF_X};
    case 150:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_REF_Y};
    case 151:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ORIENT};
    case 152:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MARKER_UNITS};
    case 153:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MASK_UNITS};
    case 154:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MASK_CONTENT_UNITS};
    case 155:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PATTERN_UNITS};
    case 156:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PATTERN_CONTENT_UNITS};
    case 157:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PATTERN_TRANSFORM};
    case 158:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_FE};
    case 159:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_IN};
    case 160:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_IN2};
    case 161:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_RESULT};
    case 162:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_STD_DEVIATION};
    case 163:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_FE_DX};
    case 164:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_FE_DY};
    case 165:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_OPERATOR};
    case 166:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_K1};
    case 167:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_K2};
    case 168:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_K3};
    case 169:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_K4};
    case 170:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MODE};
    case 171:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_VALUES};
    case 172:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_EDGE_MODE};
    case 173:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_FE_RADIUS};
    case 174:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TABLE_VALUES};
    case 175:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SLOPE};
    case 176:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_INTERCEPT};
    case 177:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_AMPLITUDE};
    case 178:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_EXPONENT};
    case 179:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_BASE_FREQUENCY};
    case 180:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NUM_OCTAVES};
    case 181:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SEED};
    case 182:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_STITCH_TILES};
    case 183:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_FE_SCALE};
    case 184:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_X_CHANNEL_SELECTOR};
    case 185:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_Y_CHANNEL_SELECTOR};
    case 186:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_FE_ORDER};
    case 187:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_KERNEL_MATRIX};
    case 188:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_DIVISOR};
    case 189:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_BIAS};
    case 190:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TARGET_X};
    case 191:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TARGET_Y};
    case 192:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PRESERVE_ALPHA};
    case 193:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SURFACE_SCALE};
    case 194:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_DIFFUSE_CONSTANT};
    case 195:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SPECULAR_CONSTANT};
    case 196:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SPECULAR_EXPONENT};
    case 197:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_AZIMUTH};
    case 198:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ELEVATION};
    case 199:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_LIGHT_X};
    case 200:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_LIGHT_Y};
    case 201:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_LIGHT_Z};
    case 202:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_POINTS_AT_X};
    case 203:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_POINTS_AT_Y};
    case 204:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_POINTS_AT_Z};
    case 205:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_LIMITING_CONE_ANGLE};
    case 206:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_FILTER_UNITS};
    case 207:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PRIMITIVE_UNITS};
    case 209:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCEPT};
    case 210:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MULTIPLE};
    case 211:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MIN};
    case 212:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MAX};
    case 213:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_STEP};
    case 216:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_GLASS_GROUP};
    case 217:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_BUTTON_STYLE};
    case 218:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SYMBOL_EFFECT_VALUE};
    case 225:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_LIST_STYLE};
    case 226:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SHARED_ELEMENT};
    case 227:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ROWS};
    case 228:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MAXLENGTH};
    case 229:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TARGET};
    case 230:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ENTER_KEY_HINT};
    case 231:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_INVALID};
    case 232:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_DESCRIBED_BY};
    case 233:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_REQUIRED};
    case 234:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_HAS_POPUP};
    case 235:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_LABELLED_BY};
    case 236:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_HEAD_EDITED};
    case 237:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TITLE};
    case 238:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_CONTEXT_POPOVER};
    case 239:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_CONTEXT_PREVIEW};
    case 240:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_CURRENT};
    case 241:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_REORDER_GROUP};
    case 242:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_FOCUS_GUIDE};
    case 243:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NAME};
    case 244:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MEDIA_TITLE};
    case 245:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MEDIA_ARTIST};
    case 246:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MEDIA_ALBUM};
    case 247:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MEDIA_ARTWORK};
    case 248:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SEEKBACKWARD_OFFSET};
    case 249:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SEEKFORWARD_OFFSET};
    case 250:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_COLOR_SPACE};
    case 251:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_COLOR_TYPE};
    case 252:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_AUTOCOMPLETE};
    case 254:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_STATUS_BAR_STYLE};
    case 255:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_STATUS_BAR_ANIMATION};
    case 256:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_VALUE_NOW};
    case 257:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_VALUE_MIN};
    case 258:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_VALUE_MAX};
    case 259:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NAVIGATION_BAR};
    case 260:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_INTERSECT_MARGIN};
    case 261:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MENU_PLACEMENT};
    case 263:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MENU_REMOVE};
    case 264:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_LIST_ROWS};
    case 265:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_DISABLED_STYLED};
    case 266:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NAVIGATION_GRABBER};
    case 267:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_ATOMIC};
    case 268:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_WAKELOCK};
    case 269:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MIDI_INPUTS};
    case 270:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_FONT_SHORTHAND};
    case 271:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NAVIGATION_INITIAL_DETENT};
    case 272:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_DATETIME};
    case 273:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TIME_FORMAT};
    case 274:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_START};
    case 275:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_END};
    case 276:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TEXT_RESERVATION};
    case 277:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_DECORATIONS};
    case 278:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_DECORATION_STYLES};
    case 279:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ALERT_PART};
    case 280:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_DEFAULT_SURFACE};
    case 281:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_GROUPED_ACTION};
    case 282:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PARTITION};
    case 283:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_APPLE_ALLOWS_BACK_FORWARD_NAVIGATION_GESTURES};
    case 284:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_APPLE_ALLOWS_MAGNIFICATION};
    case 285:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_APPLE_INACTIVE_SCHEDULING_POLICY};
    case 286:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ATOMS};
    case 287:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ATOM_STYLES};
    case 288:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ATOM_FACES};
    case 289:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_REACH_MARGIN};
    case 290:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ORIENTATIONLOCK};
    case 291:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_KEEP_MOUNTED};
    case 292:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MENU_KEYS};
    case 293:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PARAGRAPH_DIRS};
    case 294:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_SORT};
    case 295:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_COL_SPAN};
    case 296:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ROW_SPAN};
    case 297:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SCOPE};
    case 298:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NAVIGATION_HISTORY};
    case 299:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_RETURN_PRESSES};
    case 300:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SYSTEM_BARS_HIDDEN};
    case 301:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SVG_RELATIVE_FONT_WEIGHT};
    case 302:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MENU_ORDER};
    case 303:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_GLASS_INTERACTIVE};
    case 304:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_REL};
    case 305:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TIP};
    case 306:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TIP_MESSAGE};
    case 307:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TIP_IMAGE};
    case 308:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TIP_DONE};
    case 342:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TAB_BAR_MINIMIZE};
    case 343:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NAVIGATION_SELECTED_DETENT};
    case 344:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NAVIGATION_DETENT_REQUEST};
    case 345:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_PROGRESSIVE_BLUR_RADIUS};
    case 346:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_KERNEL_UNIT_LENGTH};
    case 347:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TYPE_SELECT};
    case 348:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_INTERESTFOR};
    case 349:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_AUDIOVISUAL_BACKGROUND_PLAYBACK_POLICY};
    case 350:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_MULTI_SELECTABLE};
    case 351:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_READ_ONLY};
    case 352:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_ROW_COUNT};
    case 353:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_COL_COUNT};
    case 354:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_ROW_INDEX};
    case 355:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_COL_INDEX};
    case 356:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_ROLE_DESCRIPTION};
    case 357:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_DEFAULT_FOCUS};
    case 358:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ANCHOR_NAME};
    case 359:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_POSITION_ANCHOR};
    case 360:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_BUTTON_ROLE};
    case 361:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_NEUTRAL_VALUE};
    case 362:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_ACTIONS};
    case 363:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SEARCH_SCOPE_ACTIVATION};
    case 364:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SEARCH_BAR_PLACEMENT};
    case 365:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MESSAGE_ORIGINS};
    case 366:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_WRITING_SUGGESTIONS};
    case 367:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_SPEAK_AS};
    case 368:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_DETAILS};
    case 369:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SEVERITY};
    case 370:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_SCROLL_CLIP_MARGIN};
    case 371:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TEXT_AXIS};
    case 372:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_INPUT_LABELS};
    case 373:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_ACTIVATION_POINT};
    case 374:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_APP_REGION};
    case 375:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ALPHA};
    case 376:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_LIST};
    case 377:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_START_TIME};
    case 378:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_END_TIME};
    case 379:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_TRANSFER_EFFECT};
    case 380:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_ACCESSIBILITY_VALUE};
    case 381:
        return (struct ids_prop_id_option){true, IDS_PROP_ID_MAX_ZOOM};
    default:
        return (struct ids_prop_id_option){};
    }
}
