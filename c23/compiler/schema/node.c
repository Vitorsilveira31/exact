// kernel/schema/src/node.rs
#include "schema.h"

// node.rs:11-38
bool generated_node_type_can_hold_children(enum generated_node_type self) {
    switch (self) {
    case GENERATED_NODE_TYPE_VIEW:
    case GENERATED_NODE_TYPE_SCROLL_VIEW:
    case GENERATED_NODE_TYPE_LIST:
    case GENERATED_NODE_TYPE_PRESSABLE:
    case GENERATED_NODE_TYPE_TEXT:
    case GENERATED_NODE_TYPE_CONTROL:
    case GENERATED_NODE_TYPE_CANVAS:
    case GENERATED_NODE_TYPE_SVG:
    case GENERATED_NODE_TYPE_SVG_GROUP:
    case GENERATED_NODE_TYPE_SVG_VIEWPORT:
    case GENERATED_NODE_TYPE_SVG_DEFS:
    case GENERATED_NODE_TYPE_SVG_SYMBOL:
    case GENERATED_NODE_TYPE_SVG_LINEAR_GRADIENT:
    case GENERATED_NODE_TYPE_SVG_RADIAL_GRADIENT:
    case GENERATED_NODE_TYPE_SVG_CLIP_PATH:
    case GENERATED_NODE_TYPE_SVG_TEXT:
    case GENERATED_NODE_TYPE_SVG_T_SPAN:
    case GENERATED_NODE_TYPE_SVG_MARKER:
    case GENERATED_NODE_TYPE_SVG_MASK:
    case GENERATED_NODE_TYPE_SVG_PATTERN:
    case GENERATED_NODE_TYPE_SVG_FOREIGN_OBJECT:
    case GENERATED_NODE_TYPE_SVG_FILTER:
    case GENERATED_NODE_TYPE_SVG_FE:
        return true;
    default:
        return false;
    }
}

// node.rs:47-49
bool generated_node_type_is_text_leaf(enum generated_node_type self) {
    return self == GENERATED_NODE_TYPE_TEXT || self == GENERATED_NODE_TYPE_TEXT_INPUT;
}

// node.rs:103-105
bool generated_node_type_scrolls_by_default(enum generated_node_type self) {
    return self == GENERATED_NODE_TYPE_SCROLL_VIEW || self == GENERATED_NODE_TYPE_LIST;
}

// node.rs:110-112
bool generated_node_type_is_metadata(enum generated_node_type self) {
    return self == GENERATED_NODE_TYPE_HEAD;
}

// node.rs:116-144
bool generated_node_type_is_svg_element(enum generated_node_type self) {
    switch (self) {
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
        return true;
    default:
        return false;
    }
}

static struct bool_slice_list_pair_option svg_length_spec(bool list, struct slice_list keywords) {
    return (struct bool_slice_list_pair_option){true, {list, keywords}};
}

// node.rs:241-264
struct bool_slice_list_pair_option generated_prop_id_svg_attribute_length_spec(enum generated_prop_id self) {
    switch (self) {
    case GENERATED_PROP_ID_TEXT_X:
    case GENERATED_PROP_ID_TEXT_Y:
    case GENERATED_PROP_ID_TEXT_DX:
    case GENERATED_PROP_ID_TEXT_DY:
        return svg_length_spec(true, (struct slice_list){});
    case GENERATED_PROP_ID_X1:
    case GENERATED_PROP_ID_Y1:
    case GENERATED_PROP_ID_X2:
    case GENERATED_PROP_ID_Y2:
    case GENERATED_PROP_ID_FX:
    case GENERATED_PROP_ID_FY:
    case GENERATED_PROP_ID_FR:
    case GENERATED_PROP_ID_MARKER_WIDTH:
    case GENERATED_PROP_ID_MARKER_HEIGHT:
        return svg_length_spec(false, (struct slice_list){});
    case GENERATED_PROP_ID_REF_X:
        return svg_length_spec(false,
                               LIST_OF(struct slice_list, TEXT("left"), TEXT("center"), TEXT("right")));
    case GENERATED_PROP_ID_REF_Y:
        return svg_length_spec(false,
                               LIST_OF(struct slice_list, TEXT("top"), TEXT("center"), TEXT("bottom")));
    default:
        return (struct bool_slice_list_pair_option){};
    }
}
