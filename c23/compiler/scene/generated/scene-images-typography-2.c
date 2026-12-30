// exact-scene/out/scene-images-typography.rs
#include "../scene.h"

// A token of the scene tables and its value.
struct token_value {
    const char *name;
    uint32_t value;
};

static bool token_value_of(struct slice value, const struct token_value *tokens, size_t count,
                           uint32_t *out) {
    for (size_t i = 0; i < count; i++) {
        if (slice_is(value, tokens[i].name)) {
            *out = tokens[i].value;
            return true;
        }
    }
    return false;
}

static const struct token_value KEYBOARDS[] = {
    {"text", 0}, {"none", 1},  {"numeric", 2}, {"number", 2}, {"decimal", 3},
    {"tel", 4},  {"email", 5}, {"url", 6},     {"search", 7},
};

static const struct token_value RETURN_KEYS[] = {
    {"enter", 0}, {"done", 1}, {"go", 2}, {"next", 3}, {"search", 4}, {"send", 5},
};

#if EXACT_NATIVE
// scene-images-typography.rs:1119-1127
bool scene_field_keyboard(struct slice value, uint32_t *out, struct slice *error) {
    if (token_value_of(value, KEYBOARDS, sizeof KEYBOARDS / sizeof *KEYBOARDS, out))
        return true;
    *error = format("keyboard `{}` has no UIKit meaning; use a token in scene/tables/scene.json", value);
    return false;
}

// scene-images-typography.rs:1128-1134
bool scene_field_returnkey(struct slice value, uint32_t *out, struct slice *error) {
    if (token_value_of(value, RETURN_KEYS, sizeof RETURN_KEYS / sizeof *RETURN_KEYS, out))
        return true;
    *error = format("returnkey `{}` has no UIKit meaning; use a token in scene/tables/scene.json", value);
    return false;
}
#endif

// The role a node of each kind has unless its author names one.
static const enum scene_role KIND_ROLE[] = {
    [SCENE_KIND_BOX] = SCENE_ROLE_NONE,
    [SCENE_KIND_TEXT] = SCENE_ROLE_TEXT,
    [SCENE_KIND_PRESSABLE] = SCENE_ROLE_BUTTON,
    [SCENE_KIND_BUTTON] = SCENE_ROLE_BUTTON,
    [SCENE_KIND_COLOR] = SCENE_ROLE_NONE,
    [SCENE_KIND_FIELD] = SCENE_ROLE_TEXTBOX,
    [SCENE_KIND_SCROLL] = SCENE_ROLE_NONE,
    [SCENE_KIND_IMAGE] = SCENE_ROLE_IMAGE,
    [SCENE_KIND_SVG] = SCENE_ROLE_IMAGE,
    [SCENE_KIND_SVG_PART] = SCENE_ROLE_NONE,
    [SCENE_KIND_CHECKBOX] = SCENE_ROLE_CHECKBOX,
    [SCENE_KIND_SWITCH] = SCENE_ROLE_SWITCH,
    [SCENE_KIND_RADIO] = SCENE_ROLE_RADIO,
    [SCENE_KIND_SELECT] = SCENE_ROLE_COMBOBOX,
    [SCENE_KIND_RANGE] = SCENE_ROLE_SLIDER,
    [SCENE_KIND_STEPPER] = SCENE_ROLE_SPINBUTTON,
    [SCENE_KIND_FILE] = SCENE_ROLE_BUTTON,
    [SCENE_KIND_DATE] = SCENE_ROLE_NONE,
    [SCENE_KIND_TIME] = SCENE_ROLE_NONE,
    [SCENE_KIND_DATE_TIME_LOCAL] = SCENE_ROLE_NONE,
    [SCENE_KIND_PROGRESS] = SCENE_ROLE_PROGRESSBAR,
    [SCENE_KIND_NATIVE_VIEW] = SCENE_ROLE_NONE,
    [SCENE_KIND_CANVAS] = SCENE_ROLE_NONE,
    [SCENE_KIND_WEB_VIEW] = SCENE_ROLE_NONE,
    [SCENE_KIND_VIDEO] = SCENE_ROLE_NONE,
    [SCENE_KIND_HEAD] = SCENE_ROLE_NONE,
};

// The flags of each kind: PRESSABLE, EDITABLE, FOCUSABLE and SCROLLS.
static const uint32_t KIND_FLAGS[] = {
    [SCENE_KIND_BOX] = 0,
    [SCENE_KIND_TEXT] = 0,
    [SCENE_KIND_PRESSABLE] = PRESSABLE | FOCUSABLE,
    [SCENE_KIND_BUTTON] = PRESSABLE | FOCUSABLE,
    [SCENE_KIND_COLOR] = PRESSABLE | FOCUSABLE,
    [SCENE_KIND_FIELD] = EDITABLE | FOCUSABLE,
    [SCENE_KIND_SCROLL] = SCROLLS,
    [SCENE_KIND_IMAGE] = 0,
    [SCENE_KIND_SVG] = 0,
    [SCENE_KIND_SVG_PART] = 0,
    [SCENE_KIND_CHECKBOX] = PRESSABLE | FOCUSABLE,
    [SCENE_KIND_SWITCH] = PRESSABLE | FOCUSABLE,
    [SCENE_KIND_RADIO] = PRESSABLE | FOCUSABLE,
    [SCENE_KIND_SELECT] = PRESSABLE | FOCUSABLE,
    [SCENE_KIND_RANGE] = FOCUSABLE,
    [SCENE_KIND_STEPPER] = FOCUSABLE,
    [SCENE_KIND_FILE] = PRESSABLE | FOCUSABLE,
    [SCENE_KIND_DATE] = PRESSABLE | FOCUSABLE,
    [SCENE_KIND_TIME] = PRESSABLE | FOCUSABLE,
    [SCENE_KIND_DATE_TIME_LOCAL] = PRESSABLE | FOCUSABLE,
    [SCENE_KIND_PROGRESS] = 0,
    [SCENE_KIND_NATIVE_VIEW] = 0,
    [SCENE_KIND_CANVAS] = 0,
    [SCENE_KIND_WEB_VIEW] = 0,
    [SCENE_KIND_VIDEO] = 0,
    [SCENE_KIND_HEAD] = 0,
};

// Whether a node of each kind is decorative when its author gives it no label.
static const bool KIND_DECORATIVE[] = {
    [SCENE_KIND_IMAGE] = true,
    [SCENE_KIND_SVG] = true,
};

// scene-images-typography.rs:1436-1463
enum scene_role scene_kind_role(enum scene_kind self) {
    return KIND_ROLE[self];
}

// scene-images-typography.rs:1465-1492
uint32_t scene_kind_flags(enum scene_kind self) {
    return KIND_FLAGS[self];
}

// scene-images-typography.rs:1493-1520
bool scene_kind_decorative_when_unnamed(enum scene_kind self) {
    return KIND_DECORATIVE[self];
}

// The tier of each kind on each host, in the order UIKit, Painted, AppKit.
static const enum tier KIND_TIERS[][3] = {
    [SCENE_KIND_BOX] = {TIER_NOTHING, TIER_NOTHING, TIER_NOTHING},
    [SCENE_KIND_TEXT] = {TIER_VIEW, TIER_LAYER, TIER_VIEW},
    [SCENE_KIND_PRESSABLE] = {TIER_VIEW, TIER_NOTHING, TIER_VIEW},
    [SCENE_KIND_BUTTON] = {TIER_VIEW, TIER_LAYER, TIER_VIEW},
    [SCENE_KIND_COLOR] = {TIER_VIEW, TIER_VIEW, TIER_VIEW},
    [SCENE_KIND_FIELD] = {TIER_VIEW, TIER_VIEW, TIER_VIEW},
    [SCENE_KIND_SCROLL] = {TIER_VIEW, TIER_LAYER, TIER_VIEW},
    [SCENE_KIND_IMAGE] = {TIER_VIEW, TIER_LAYER, TIER_VIEW},
    [SCENE_KIND_SVG] = {TIER_VIEW, TIER_LAYER, TIER_VIEW},
    [SCENE_KIND_SVG_PART] = {TIER_NOTHING, TIER_NOTHING, TIER_NOTHING},
    [SCENE_KIND_CHECKBOX] = {TIER_VIEW, TIER_VIEW, TIER_VIEW},
    [SCENE_KIND_SWITCH] = {TIER_VIEW, TIER_VIEW, TIER_VIEW},
    [SCENE_KIND_RADIO] = {TIER_VIEW, TIER_VIEW, TIER_VIEW},
    [SCENE_KIND_SELECT] = {TIER_VIEW, TIER_VIEW, TIER_VIEW},
    [SCENE_KIND_RANGE] = {TIER_VIEW, TIER_VIEW, TIER_VIEW},
    [SCENE_KIND_STEPPER] = {TIER_VIEW, TIER_VIEW, TIER_VIEW},
    [SCENE_KIND_FILE] = {TIER_VIEW, TIER_VIEW, TIER_VIEW},
    [SCENE_KIND_DATE] = {TIER_VIEW, TIER_VIEW, TIER_VIEW},
    [SCENE_KIND_TIME] = {TIER_VIEW, TIER_VIEW, TIER_VIEW},
    [SCENE_KIND_DATE_TIME_LOCAL] = {TIER_VIEW, TIER_VIEW, TIER_VIEW},
    [SCENE_KIND_PROGRESS] = {TIER_VIEW, TIER_VIEW, TIER_VIEW},
    [SCENE_KIND_NATIVE_VIEW] = {TIER_VIEW, TIER_VIEW, TIER_VIEW},
    [SCENE_KIND_CANVAS] = {TIER_VIEW, TIER_LAYER, TIER_VIEW},
    [SCENE_KIND_WEB_VIEW] = {TIER_VIEW, TIER_VIEW, TIER_VIEW},
    [SCENE_KIND_VIDEO] = {TIER_VIEW, TIER_LAYER, TIER_VIEW},
    [SCENE_KIND_HEAD] = {TIER_NOTHING, TIER_NOTHING, TIER_NOTHING},
};

// Whether each kind is presented on each host, in the order UIKit, Painted, AppKit.
static const bool KIND_PRESENTED[][3] = {
    [SCENE_KIND_BOX] = {true, true, true},        [SCENE_KIND_TEXT] = {true, true, true},
    [SCENE_KIND_PRESSABLE] = {true, true, true},  [SCENE_KIND_BUTTON] = {true, true, true},
    [SCENE_KIND_COLOR] = {true, false, true},     [SCENE_KIND_FIELD] = {true, true, true},
    [SCENE_KIND_SCROLL] = {true, true, true},     [SCENE_KIND_IMAGE] = {true, false, true},
    [SCENE_KIND_SVG] = {true, false, true},       [SCENE_KIND_SVG_PART] = {true, false, true},
    [SCENE_KIND_CHECKBOX] = {false, false, true}, [SCENE_KIND_SWITCH] = {true, false, true},
    [SCENE_KIND_RADIO] = {false, false, false},   [SCENE_KIND_SELECT] = {true, false, true},
    [SCENE_KIND_RANGE] = {true, false, true},     [SCENE_KIND_STEPPER] = {true, false, true},
    [SCENE_KIND_FILE] = {true, false, true},      [SCENE_KIND_DATE] = {true, false, true},
    [SCENE_KIND_TIME] = {true, false, true},      [SCENE_KIND_DATE_TIME_LOCAL] = {true, false, true},
    [SCENE_KIND_PROGRESS] = {true, false, true},  [SCENE_KIND_NATIVE_VIEW] = {true, false, true},
    [SCENE_KIND_CANVAS] = {false, false, false},  [SCENE_KIND_WEB_VIEW] = {true, false, true},
    [SCENE_KIND_VIDEO] = {true, false, true},     [SCENE_KIND_HEAD] = {false, false, false},
};

// scene-images-typography.rs:1552-1639
enum tier scene_kind_tier(enum scene_kind self, enum host host, uint32_t flags) {
    enum tier t = KIND_TIERS[self][host];
    // A focusable node is raised to what the host's responder needs.
    enum tier floor_tier = host == HOST_PAINTED ? TIER_NOTHING : TIER_VIEW;
    if ((flags & FOCUSABLE) && floor_tier > t)
        return floor_tier;
    return t;
}

// scene-images-typography.rs:1645-1724
bool scene_kind_presented(enum scene_kind self, enum host host) {
    return KIND_PRESENTED[self][host];
}

static struct scene_kind_option some_kind(enum scene_kind kind) {
    return (struct scene_kind_option){true, kind};
}

static struct scene_kind_option kind_of_control(struct control_kind_option control) {
    if (!control.some)
        return (struct scene_kind_option){};
    switch (control.value) {
    case CONTROL_KIND_BUTTON:
        return some_kind(SCENE_KIND_BUTTON);
    case CONTROL_KIND_CHECKBOX:
        return some_kind(SCENE_KIND_CHECKBOX);
    case CONTROL_KIND_SWITCH:
        return some_kind(SCENE_KIND_SWITCH);
    case CONTROL_KIND_RADIO:
        return some_kind(SCENE_KIND_RADIO);
    case CONTROL_KIND_SELECT:
        return some_kind(SCENE_KIND_SELECT);
    case CONTROL_KIND_RANGE:
        return some_kind(SCENE_KIND_RANGE);
    case CONTROL_KIND_STEPPER:
        return some_kind(SCENE_KIND_STEPPER);
    case CONTROL_KIND_FILE:
        return some_kind(SCENE_KIND_FILE);
    case CONTROL_KIND_DATE:
        return some_kind(SCENE_KIND_DATE);
    case CONTROL_KIND_TIME:
        return some_kind(SCENE_KIND_TIME);
    case CONTROL_KIND_DATE_TIME_LOCAL:
        return some_kind(SCENE_KIND_DATE_TIME_LOCAL);
    case CONTROL_KIND_PROGRESS:
    case CONTROL_KIND_PROGRESS_BAR:
        return some_kind(SCENE_KIND_PROGRESS);
    default:
        return (struct scene_kind_option){};
    }
}

// scene-images-typography.rs:1727-1783
struct scene_kind_option scene_kind_of_schema(enum generated_node_type node_type,
                                              struct control_kind_option control) {
    switch (node_type) {
    case GENERATED_NODE_TYPE_VIEW:
        return some_kind(SCENE_KIND_BOX);
    case GENERATED_NODE_TYPE_TEXT:
        return some_kind(SCENE_KIND_TEXT);
    case GENERATED_NODE_TYPE_PRESSABLE:
        return some_kind(SCENE_KIND_PRESSABLE);
    case GENERATED_NODE_TYPE_CONTROL:
        return kind_of_control(control);
    case GENERATED_NODE_TYPE_TEXT_INPUT:
        if (control.some && control.value == CONTROL_KIND_COLOR)
            return some_kind(SCENE_KIND_COLOR);
        return some_kind(SCENE_KIND_FIELD);
    case GENERATED_NODE_TYPE_SCROLL_VIEW:
    case GENERATED_NODE_TYPE_LIST:
        return some_kind(SCENE_KIND_SCROLL);
    case GENERATED_NODE_TYPE_IMAGE:
        return some_kind(SCENE_KIND_IMAGE);
    case GENERATED_NODE_TYPE_SVG:
        return some_kind(SCENE_KIND_SVG);
    case GENERATED_NODE_TYPE_SVG_GROUP:
    case GENERATED_NODE_TYPE_SVG_PATH:
    case GENERATED_NODE_TYPE_SVG_POLYLINE:
    case GENERATED_NODE_TYPE_SVG_POLYGON:
    case GENERATED_NODE_TYPE_SVG_CIRCLE:
    case GENERATED_NODE_TYPE_SVG_LINE:
    case GENERATED_NODE_TYPE_SVG_RECT:
    case GENERATED_NODE_TYPE_SVG_ELLIPSE:
    case GENERATED_NODE_TYPE_SVG_VIEWPORT:
    case GENERATED_NODE_TYPE_SVG_DEFS:
    case GENERATED_NODE_TYPE_SVG_LINEAR_GRADIENT:
    case GENERATED_NODE_TYPE_SVG_RADIAL_GRADIENT:
    case GENERATED_NODE_TYPE_SVG_STOP:
    case GENERATED_NODE_TYPE_SVG_USE:
    case GENERATED_NODE_TYPE_SVG_SYMBOL:
    case GENERATED_NODE_TYPE_SVG_CLIP_PATH:
    case GENERATED_NODE_TYPE_SVG_TEXT:
    case GENERATED_NODE_TYPE_SVG_T_SPAN:
    case GENERATED_NODE_TYPE_SVG_MARKER:
    case GENERATED_NODE_TYPE_SVG_MASK:
    case GENERATED_NODE_TYPE_SVG_PATTERN:
    case GENERATED_NODE_TYPE_SVG_FOREIGN_OBJECT:
    case GENERATED_NODE_TYPE_SVG_FILTER:
    case GENERATED_NODE_TYPE_SVG_FE:
        return some_kind(SCENE_KIND_SVG_PART);
    case GENERATED_NODE_TYPE_NATIVE_VIEW:
        return some_kind(SCENE_KIND_NATIVE_VIEW);
    case GENERATED_NODE_TYPE_CANVAS:
        return some_kind(SCENE_KIND_CANVAS);
    case GENERATED_NODE_TYPE_WEB_VIEW:
        return some_kind(SCENE_KIND_WEB_VIEW);
    case GENERATED_NODE_TYPE_VIDEO:
        return some_kind(SCENE_KIND_VIDEO);
    case GENERATED_NODE_TYPE_HEAD:
        return some_kind(SCENE_KIND_HEAD);
    default:
        return (struct scene_kind_option){};
    }
}

// scene-images-typography.rs:1844-1935
bool scene_role_from_content(enum scene_role self) {
    switch (self) {
    case SCENE_ROLE_TEXT:
    case SCENE_ROLE_HEADING:
    case SCENE_ROLE_BUTTON:
    case SCENE_ROLE_CELL:
    case SCENE_ROLE_CHECKBOX:
    case SCENE_ROLE_COLUMNHEADER:
    case SCENE_ROLE_GRIDCELL:
    case SCENE_ROLE_LINK:
    case SCENE_ROLE_MENUITEM:
    case SCENE_ROLE_MENUITEMCHECKBOX:
    case SCENE_ROLE_MENUITEMRADIO:
    case SCENE_ROLE_OPTION:
    case SCENE_ROLE_RADIO:
    case SCENE_ROLE_ROW:
    case SCENE_ROLE_ROWHEADER:
    case SCENE_ROLE_SWITCH:
    case SCENE_ROLE_TAB:
    case SCENE_ROLE_TOOLTIP:
    case SCENE_ROLE_TREEITEM:
        return true;
    default:
        return false;
    }
}
