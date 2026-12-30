// kernel/schema/src/node.rs
#include "schema.h"

// node.rs:147-158
bool generated_node_type_is_svg_shape(enum generated_node_type self) {
    switch (self) {
    case GENERATED_NODE_TYPE_SVG_PATH:
    case GENERATED_NODE_TYPE_SVG_POLYLINE:
    case GENERATED_NODE_TYPE_SVG_POLYGON:
    case GENERATED_NODE_TYPE_SVG_CIRCLE:
    case GENERATED_NODE_TYPE_SVG_LINE:
    case GENERATED_NODE_TYPE_SVG_RECT:
    case GENERATED_NODE_TYPE_SVG_ELLIPSE:
        return true;
    default:
        return false;
    }
}

// node.rs:206-235
struct slice_option generated_node_type_svg_tag(enum generated_node_type self) {
    switch (self) {
    case GENERATED_NODE_TYPE_SVG:
    case GENERATED_NODE_TYPE_SVG_VIEWPORT:
        return (struct slice_option){true, TEXT("svg")};
    case GENERATED_NODE_TYPE_SVG_GROUP:
        return (struct slice_option){true, TEXT("g")};
    case GENERATED_NODE_TYPE_SVG_PATH:
        return (struct slice_option){true, TEXT("path")};
    case GENERATED_NODE_TYPE_SVG_POLYLINE:
        return (struct slice_option){true, TEXT("polyline")};
    case GENERATED_NODE_TYPE_SVG_POLYGON:
        return (struct slice_option){true, TEXT("polygon")};
    case GENERATED_NODE_TYPE_SVG_CIRCLE:
        return (struct slice_option){true, TEXT("circle")};
    case GENERATED_NODE_TYPE_SVG_LINE:
        return (struct slice_option){true, TEXT("line")};
    case GENERATED_NODE_TYPE_SVG_RECT:
        return (struct slice_option){true, TEXT("rect")};
    case GENERATED_NODE_TYPE_SVG_ELLIPSE:
        return (struct slice_option){true, TEXT("ellipse")};
    case GENERATED_NODE_TYPE_SVG_DEFS:
        return (struct slice_option){true, TEXT("defs")};
    case GENERATED_NODE_TYPE_SVG_LINEAR_GRADIENT:
        return (struct slice_option){true, TEXT("linearGradient")};
    case GENERATED_NODE_TYPE_SVG_RADIAL_GRADIENT:
        return (struct slice_option){true, TEXT("radialGradient")};
    case GENERATED_NODE_TYPE_SVG_STOP:
        return (struct slice_option){true, TEXT("stop")};
    case GENERATED_NODE_TYPE_SVG_USE:
        return (struct slice_option){true, TEXT("use")};
    case GENERATED_NODE_TYPE_SVG_SYMBOL:
        return (struct slice_option){true, TEXT("symbol")};
    case GENERATED_NODE_TYPE_SVG_CLIP_PATH:
        return (struct slice_option){true, TEXT("clipPath")};
    case GENERATED_NODE_TYPE_SVG_TEXT:
        return (struct slice_option){true, TEXT("text")};
    case GENERATED_NODE_TYPE_SVG_T_SPAN:
        return (struct slice_option){true, TEXT("tspan")};
    case GENERATED_NODE_TYPE_SVG_MARKER:
        return (struct slice_option){true, TEXT("marker")};
    case GENERATED_NODE_TYPE_SVG_MASK:
        return (struct slice_option){true, TEXT("mask")};
    case GENERATED_NODE_TYPE_SVG_PATTERN:
        return (struct slice_option){true, TEXT("pattern")};
    case GENERATED_NODE_TYPE_SVG_FOREIGN_OBJECT:
        return (struct slice_option){true, TEXT("foreignObject")};
    case GENERATED_NODE_TYPE_SVG_FILTER:
        return (struct slice_option){true, TEXT("filter")};
    case GENERATED_NODE_TYPE_SVG_FE:
        return (struct slice_option){true, TEXT("fe")};
    default:
        return (struct slice_option){};
    }
}
