// web/src/nodes.rs and props.rs
#include "vector.h"
#include "../lower/lower.h"

bool web_filter_tag(struct slice_option primitive, struct slice *tag, struct slice *error) {
    if (!primitive.some) {
        *error = TEXT("missing SVG filter primitive");
        return false;
    }
    struct tag_option known = tags_tag(primitive.value);
    if (!known.some || known.value.node_type != GENERATED_NODE_TYPE_SVG_FE) {
        *error = format("unknown SVG filter primitive `{}`", primitive.value);
        return false;
    }
    *tag = primitive.value;
    return true;
}

static bool accepts(struct slice tag, enum generated_prop_id id) {
    switch (id) {
    case GENERATED_PROP_ID_VIEW_BOX:
        return slice_in(tag, "svg", "symbol", "marker", "pattern");
    case GENERATED_PROP_ID_PRESERVE_ASPECT_RATIO:
        return slice_in(tag, "svg", "symbol", "image", "marker", "pattern");
    case GENERATED_PROP_ID_POINTS:
        return slice_in(tag, "polyline", "polygon");
    case GENERATED_PROP_ID_D:
        return slice_is(tag, "path");
    case GENERATED_PROP_ID_PATH_LENGTH:
        return slice_in(tag, "path", "circle", "ellipse", "rect", "line", "polyline", "polygon");
    case GENERATED_PROP_ID_X1:
    case GENERATED_PROP_ID_X2:
    case GENERATED_PROP_ID_Y1:
    case GENERATED_PROP_ID_Y2:
        return slice_in(tag, "line", "linearGradient");
    case GENERATED_PROP_ID_FX:
    case GENERATED_PROP_ID_FY:
    case GENERATED_PROP_ID_FR:
        return slice_is(tag, "radialGradient");
    case GENERATED_PROP_ID_GRADIENT_UNITS:
    case GENERATED_PROP_ID_GRADIENT_TRANSFORM:
    case GENERATED_PROP_ID_SPREAD_METHOD:
        return slice_in(tag, "linearGradient", "radialGradient");
    case GENERATED_PROP_ID_CLIP_PATH_UNITS:
        return slice_is(tag, "clipPath");
    case GENERATED_PROP_ID_TEXT_X:
    case GENERATED_PROP_ID_TEXT_Y:
    case GENERATED_PROP_ID_TEXT_DX:
    case GENERATED_PROP_ID_TEXT_DY:
        return slice_in(tag, "text", "tspan");
    case GENERATED_PROP_ID_MARKER_WIDTH:
    case GENERATED_PROP_ID_MARKER_HEIGHT:
    case GENERATED_PROP_ID_REF_X:
    case GENERATED_PROP_ID_REF_Y:
    case GENERATED_PROP_ID_ORIENT:
    case GENERATED_PROP_ID_MARKER_UNITS:
        return slice_is(tag, "marker");
    case GENERATED_PROP_ID_MASK_UNITS:
    case GENERATED_PROP_ID_MASK_CONTENT_UNITS:
        return slice_is(tag, "mask");
    case GENERATED_PROP_ID_PATTERN_UNITS:
    case GENERATED_PROP_ID_PATTERN_CONTENT_UNITS:
    case GENERATED_PROP_ID_PATTERN_TRANSFORM:
        return slice_is(tag, "pattern");
    case GENERATED_PROP_ID_FILTER_UNITS:
    case GENERATED_PROP_ID_PRIMITIVE_UNITS:
        return slice_is(tag, "filter");
    case GENERATED_PROP_ID_IN:
        return slice_in(tag, "feBlend", "feColorMatrix", "feComponentTransfer", "feComposite",
                        "feConvolveMatrix", "feDiffuseLighting", "feDisplacementMap", "feDropShadow",
                        "feGaussianBlur", "feMergeNode", "feMorphology", "feOffset", "feSpecularLighting",
                        "feTile");
    case GENERATED_PROP_ID_IN2:
        return slice_in(tag, "feBlend", "feComposite", "feDisplacementMap");
    case GENERATED_PROP_ID_RESULT:
        return slice_in(tag, "feBlend", "feColorMatrix", "feComponentTransfer", "feComposite",
                        "feConvolveMatrix", "feDiffuseLighting", "feDisplacementMap", "feDropShadow",
                        "feFlood", "feGaussianBlur", "feMerge", "feMorphology", "feOffset",
                        "feSpecularLighting", "feTile", "feTurbulence");
    case GENERATED_PROP_ID_STD_DEVIATION:
        return slice_in(tag, "feGaussianBlur", "feDropShadow");
    case GENERATED_PROP_ID_FE_DX:
    case GENERATED_PROP_ID_FE_DY:
        return slice_in(tag, "feOffset", "feDropShadow");
    case GENERATED_PROP_ID_OPERATOR:
        return slice_in(tag, "feComposite", "feMorphology");
    case GENERATED_PROP_ID_K1:
    case GENERATED_PROP_ID_K2:
    case GENERATED_PROP_ID_K3:
    case GENERATED_PROP_ID_K4:
        return slice_is(tag, "feComposite");
    case GENERATED_PROP_ID_MODE:
        return slice_is(tag, "feBlend");
    case GENERATED_PROP_ID_VALUES:
        return slice_is(tag, "feColorMatrix");
    case GENERATED_PROP_ID_EDGE_MODE:
        return slice_in(tag, "feGaussianBlur", "feConvolveMatrix");
    case GENERATED_PROP_ID_FE_RADIUS:
        return slice_is(tag, "feMorphology");
    case GENERATED_PROP_ID_TYPE:
        return slice_in(tag, "feColorMatrix", "feTurbulence", "feFuncR", "feFuncG", "feFuncB", "feFuncA");
    case GENERATED_PROP_ID_OFFSET:
        return slice_is(tag, "stop") || slice_in(tag, "feFuncR", "feFuncG", "feFuncB", "feFuncA");
    case GENERATED_PROP_ID_TABLE_VALUES:
    case GENERATED_PROP_ID_SLOPE:
    case GENERATED_PROP_ID_INTERCEPT:
    case GENERATED_PROP_ID_AMPLITUDE:
    case GENERATED_PROP_ID_EXPONENT:
        return slice_in(tag, "feFuncR", "feFuncG", "feFuncB", "feFuncA");
    case GENERATED_PROP_ID_BASE_FREQUENCY:
    case GENERATED_PROP_ID_NUM_OCTAVES:
    case GENERATED_PROP_ID_SEED:
    case GENERATED_PROP_ID_STITCH_TILES:
        return slice_is(tag, "feTurbulence");
    case GENERATED_PROP_ID_FE_SCALE:
    case GENERATED_PROP_ID_X_CHANNEL_SELECTOR:
    case GENERATED_PROP_ID_Y_CHANNEL_SELECTOR:
        return slice_is(tag, "feDisplacementMap");
    case GENERATED_PROP_ID_FE_ORDER:
    case GENERATED_PROP_ID_KERNEL_MATRIX:
    case GENERATED_PROP_ID_DIVISOR:
    case GENERATED_PROP_ID_BIAS:
    case GENERATED_PROP_ID_TARGET_X:
    case GENERATED_PROP_ID_TARGET_Y:
    case GENERATED_PROP_ID_PRESERVE_ALPHA:
        return slice_is(tag, "feConvolveMatrix");
    case GENERATED_PROP_ID_KERNEL_UNIT_LENGTH:
        return slice_in(tag, "feConvolveMatrix", "feDiffuseLighting", "feSpecularLighting");
    case GENERATED_PROP_ID_SURFACE_SCALE:
        return slice_in(tag, "feDiffuseLighting", "feSpecularLighting");
    case GENERATED_PROP_ID_DIFFUSE_CONSTANT:
        return slice_is(tag, "feDiffuseLighting");
    case GENERATED_PROP_ID_SPECULAR_CONSTANT:
        return slice_is(tag, "feSpecularLighting");
    case GENERATED_PROP_ID_SPECULAR_EXPONENT:
        return slice_in(tag, "feSpecularLighting", "feSpotLight");
    case GENERATED_PROP_ID_AZIMUTH:
    case GENERATED_PROP_ID_ELEVATION:
        return slice_is(tag, "feDistantLight");
    case GENERATED_PROP_ID_LIGHT_X:
    case GENERATED_PROP_ID_LIGHT_Y:
    case GENERATED_PROP_ID_LIGHT_Z:
        return slice_in(tag, "fePointLight", "feSpotLight");
    case GENERATED_PROP_ID_POINTS_AT_X:
    case GENERATED_PROP_ID_POINTS_AT_Y:
    case GENERATED_PROP_ID_POINTS_AT_Z:
    case GENERATED_PROP_ID_LIMITING_CONE_ANGLE:
        return slice_is(tag, "feSpotLight");
    default:
        return false;
    }
}

struct slice web_vector_attribute(struct slice tag, enum generated_prop_id id) {
    if (!accepts(tag, id))
        return (struct slice){};
    switch (id) {
    case GENERATED_PROP_ID_LIGHT_X:
    case GENERATED_PROP_ID_TEXT_X:
        return TEXT("x");
    case GENERATED_PROP_ID_LIGHT_Y:
    case GENERATED_PROP_ID_TEXT_Y:
        return TEXT("y");
    case GENERATED_PROP_ID_LIGHT_Z:
        return TEXT("z");
    case GENERATED_PROP_ID_TEXT_DX:
    case GENERATED_PROP_ID_FE_DX:
        return TEXT("dx");
    case GENERATED_PROP_ID_TEXT_DY:
    case GENERATED_PROP_ID_FE_DY:
        return TEXT("dy");
    case GENERATED_PROP_ID_FE_RADIUS:
        return TEXT("radius");
    case GENERATED_PROP_ID_FE_ORDER:
        return TEXT("order");
    case GENERATED_PROP_ID_FE_SCALE:
        return TEXT("scale");
    default:
        return generated_prop_id_name(id);
    }
}
