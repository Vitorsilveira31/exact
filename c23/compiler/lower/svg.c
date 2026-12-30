// contract/lower/src/svg.rs
#include "lower.h"

static const struct slice FE_1[] = {
    TEXT("feBlend"),
    TEXT("feColorMatrix"),
    TEXT("feComponentTransfer"),
    TEXT("feComposite"),
    TEXT("feConvolveMatrix"),
    TEXT("feDiffuseLighting"),
    TEXT("feDisplacementMap"),
    TEXT("feDropShadow"),
    TEXT("feFlood"),
    TEXT("feFuncR"),
    TEXT("feFuncG"),
    TEXT("feFuncB"),
    TEXT("feFuncA"),
    TEXT("feGaussianBlur"),
    TEXT("feMerge"),
    TEXT("feMergeNode"),
    TEXT("feMorphology"),
    TEXT("feOffset"),
    TEXT("feSpecularLighting"),
    TEXT("feTile"),
    TEXT("feTurbulence"),
    TEXT("feDistantLight"),
    TEXT("fePointLight"),
    TEXT("feSpotLight"),
};
const struct slice_list FE = {(void *)FE_1, 24, 0};
static const struct slice FE_ATTRS_1[] = {
    TEXT("in"),
    TEXT("in2"),
    TEXT("result"),
    TEXT("stdDeviation"),
    TEXT("feDx"),
    TEXT("feDy"),
    TEXT("operator"),
    TEXT("k1"),
    TEXT("k2"),
    TEXT("k3"),
    TEXT("k4"),
    TEXT("mode"),
    TEXT("values"),
    TEXT("edgeMode"),
    TEXT("feRadius"),
    TEXT("tableValues"),
    TEXT("slope"),
    TEXT("intercept"),
    TEXT("amplitude"),
    TEXT("exponent"),
    TEXT("baseFrequency"),
    TEXT("numOctaves"),
    TEXT("seed"),
    TEXT("stitchTiles"),
    TEXT("feScale"),
    TEXT("xChannelSelector"),
    TEXT("yChannelSelector"),
    TEXT("feOrder"),
    TEXT("kernelMatrix"),
    TEXT("kernelUnitLength"),
    TEXT("divisor"),
    TEXT("bias"),
    TEXT("targetX"),
    TEXT("targetY"),
    TEXT("preserveAlpha"),
    TEXT("surfaceScale"),
    TEXT("diffuseConstant"),
    TEXT("specularConstant"),
    TEXT("specularExponent"),
    TEXT("azimuth"),
    TEXT("elevation"),
    TEXT("lightX"),
    TEXT("lightY"),
    TEXT("lightZ"),
    TEXT("pointsAtX"),
    TEXT("pointsAtY"),
    TEXT("pointsAtZ"),
    TEXT("limitingConeAngle"),
};
static const struct slice_list FE_ATTRS = {(void *)FE_ATTRS_1, 48, 0};

// svg.rs:48-73
bool svg_is_element(struct slice tag) {
    return slice_list_has(FE, tag)
           || slice_in(tag, "g", "path", "polyline", "polygon", "circle", "ellipse", "line", "rect", "defs",
                       "linearGradient", "radialGradient", "stop", "use", "symbol", "clipPath", "marker",
                       "mask", "pattern", "foreignObject", "filter", "tspan");
}

// svg.rs:77-101
bool svg_in_svg(bool inside, struct slice_option parent_tag) {
    return inside && parent_tag.some
           && slice_in(parent_tag.value, "svg", "g", "defs", "symbol", "linearGradient", "radialGradient",
                       "clipPath", "marker", "mask", "pattern", "filter", "feMerge", "feComponentTransfer",
                       "feDiffuseLighting", "feSpecularLighting", "text", "tspan");
}

// svg.rs:105-133
bool svg_holds(struct slice parent, struct slice child) {
    if (slice_in(parent, "text", "tspan"))
        return slice_is(child, "tspan");
    if (slice_in(parent, "linearGradient", "radialGradient"))
        return slice_is(child, "stop");
    if (slice_is(parent, "filter"))
        return slice_list_has(FE, child) && !slice_starts(child, TEXT("feFunc"))
               && !slice_ends(child, TEXT("Light")) && !slice_is(child, "feMergeNode");
    if (slice_is(parent, "feMerge"))
        return slice_is(child, "feMergeNode");
    if (slice_is(parent, "feComponentTransfer"))
        return slice_starts(child, TEXT("feFunc"));
    if (slice_in(parent, "feDiffuseLighting", "feSpecularLighting"))
        return slice_ends(child, TEXT("Light"));
    if (slice_in(parent, "svg", "g", "defs", "symbol", "marker", "mask", "pattern"))
        return !slice_list_has(FE, child) && !slice_is(child, "stop")
               && !(slice_is(child, "foreignObject") && slice_in(parent, "defs", "mask", "pattern"))
               && !slice_is(child, "tspan") && (svg_is_element(child) || slice_in(child, "svg", "text"));
    // A clip's children are its geometry: shapes and `use`.
    if (slice_is(parent, "clipPath"))
        return slice_in(child, "path", "polyline", "polygon", "circle", "ellipse", "line", "rect", "use");
    return false;
}

// svg.rs:137-157
bool svg_is_length_prop(struct slice attr) {
    return slice_in(attr, "x1", "y1", "x2", "y2", "fx", "fy", "fr", "offset", "textX", "textY", "textDx",
                    "textDy", "markerWidth", "markerHeight", "refX", "refY", "orient")
           || slice_list_has(FE_ATTRS, attr);
}

// svg.rs:215-218
bool svg_only_prop(struct slice attr) {
    struct attr_target_option target = tags_attr(attr);
    return (svg_owners(attr).some || svg_is_length_prop(attr)) && target.some
           && target.value.kind == ATTR_TARGET_PROP;
}

// svg.rs:221-277
struct slice_list_option svg_owners(struct slice attr) {
    if (slice_in(attr, "viewBox", "preserveAspectRatio")) {
        static const struct slice OWNERS[] = {TEXT("svg"), TEXT("symbol"), TEXT("marker"), TEXT("pattern")};
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    if (slice_in(attr, "markerWidth", "markerHeight", "refX", "refY", "orient", "markerUnits")) {
        static const struct slice OWNERS[] = {TEXT("marker")};
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    if (slice_is(attr, "points")) {
        static const struct slice OWNERS[] = {TEXT("polyline"), TEXT("polygon")};
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    if (slice_is(attr, "d")) {
        static const struct slice OWNERS[] = {TEXT("path")};
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    if (slice_is(attr, "pathLength") || slice_is(attr, "vector-effect")) {
        static const struct slice OWNERS[] = {TEXT("path"),   TEXT("polyline"), TEXT("polygon"),
                                              TEXT("circle"), TEXT("ellipse"),  TEXT("line"),
                                              TEXT("rect")};
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    if (slice_in(attr, "x", "y")) {
        static const struct slice OWNERS[] = {
            TEXT("rect"),
            TEXT("svg"),
            TEXT("use"),
            TEXT("mask"),
            TEXT("pattern"),
            TEXT("foreignObject"),
            TEXT("filter"),
            TEXT("feBlend"),
            TEXT("feColorMatrix"),
            TEXT("feComponentTransfer"),
            TEXT("feComposite"),
            TEXT("feConvolveMatrix"),
            TEXT("feDiffuseLighting"),
            TEXT("feDisplacementMap"),
            TEXT("feDropShadow"),
            TEXT("feFlood"),
            TEXT("feGaussianBlur"),
            TEXT("feMerge"),
            TEXT("feMorphology"),
            TEXT("feOffset"),
            TEXT("feSpecularLighting"),
            TEXT("feTile"),
            TEXT("feTurbulence"),
        };
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    if (slice_in(attr, "filterUnits", "primitiveUnits")) {
        static const struct slice OWNERS[] = {TEXT("filter")};
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    if (slice_in(attr, "rx", "ry")) {
        static const struct slice OWNERS[] = {TEXT("rect"), TEXT("ellipse")};
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    if (slice_in(attr, "x1", "y1", "x2", "y2")) {
        static const struct slice OWNERS[] = {TEXT("line"), TEXT("linearGradient")};
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    if (slice_in(attr, "cx", "cy")) {
        static const struct slice OWNERS[] = {TEXT("circle"), TEXT("ellipse"), TEXT("radialGradient")};
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    if (slice_is(attr, "r")) {
        static const struct slice OWNERS[] = {TEXT("circle"), TEXT("radialGradient")};
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    if (slice_in(attr, "fx", "fy", "fr")) {
        static const struct slice OWNERS[] = {TEXT("radialGradient")};
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    if (slice_in(attr, "gradientUnits", "gradientTransform", "spreadMethod")) {
        static const struct slice OWNERS[] = {TEXT("linearGradient"), TEXT("radialGradient")};
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    if (slice_in(attr, "stop-color", "stop-opacity")) {
        static const struct slice OWNERS[] = {TEXT("stop")};
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    if (slice_is(attr, "offset")) {
        static const struct slice OWNERS[] = {TEXT("stop"), TEXT("feFuncR"), TEXT("feFuncG"), TEXT("feFuncB"),
                                              TEXT("feFuncA")};
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    if (slice_is(attr, "clipPathUnits")) {
        static const struct slice OWNERS[] = {TEXT("clipPath")};
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    if (slice_in(attr, "maskUnits", "maskContentUnits", "mask-type")) {
        static const struct slice OWNERS[] = {TEXT("mask")};
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    if (slice_in(attr, "patternUnits", "patternContentUnits", "patternTransform")) {
        static const struct slice OWNERS[] = {TEXT("pattern")};
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    if (slice_in(attr, "textX", "textY", "textDx", "textDy", "text-anchor", "dominant-baseline")) {
        static const struct slice OWNERS[] = {TEXT("text"), TEXT("tspan")};
        return (struct slice_list_option){true, LIST_AT(struct slice_list, OWNERS)};
    }
    return (struct slice_list_option){};
}

// svg.rs:281-334
bool svg_shared(struct slice attr) {
    return slice_in(attr, "fill", "stroke", "stroke-width", "stroke-linecap", "stroke-linejoin",
                    "stroke-miterlimit", "stroke-dasharray", "stroke-dashoffset", "fill-opacity",
                    "stroke-opacity", "fill-rule", "opacity", "color", "transform", "transform-origin",
                    "transform-box", "translate", "rotate", "scale", "visibility", "display", "paint-order",
                    "clip-path", "clip-rule", "mask", "filter", "flood-color", "flood-opacity",
                    "lighting-color", "color-interpolation-filters", "mix-blend-mode", "isolation",
                    "font-size", "font-weight", "font-style", "font-family", "letter-spacing", "text-anchor",
                    "dominant-baseline", "pointer-events", "marker", "marker-start", "marker-mid",
                    "marker-end", "animation", "-exact-animation-trigger", "transition", "testId", "id");
}

// svg.rs:337-353
struct slice_option svg_refused_tag(struct slice tag) {
    if (slice_is(tag, "textPath"))
        return (struct slice_option){
            true, TEXT("`textPath` (text on a path) is not in exact3's SVG yet; use `text` "
                       "with `x` and `y` inside `svg`, with `tspan` for runs")};
    if (slice_is(tag, "feImage"))
        return (struct slice_option){true, TEXT("not in exact3's SVG yet: a later stage builds it")};
    if (slice_in(tag, "hatch", "hatchpath", "mesh", "meshgradient", "solidcolor"))
        return (struct slice_option){true, TEXT("refused: Chrome does not implement it")};
    if (slice_in(tag, "animate", "animateTransform", "animateMotion", "set"))
        return (struct slice_option){true, TEXT("SMIL is refused: declare `keyframes` and set `animation`")};
    return (struct slice_option){};
}
