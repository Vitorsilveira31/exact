// vector/src/lower/gradient.rs
#include "vector.h"

struct fill_box {
    double x0, y0, x1, y1;
};

static void include_point(struct fill_box *box, double x, double y) {
    box->x0 = fmin(box->x0, x);
    box->y0 = fmin(box->y0, y);
    box->x1 = fmax(box->x1, x);
    box->y1 = fmax(box->y1, y);
}

// The fill box includes a cubic's extrema, which occur at roots of its derivative.
static size_t cubic_extrema(double p0, double p1, double p2, double p3, double *roots) {
    double a = -p0 + 3 * p1 - 3 * p2 + p3;
    double b = 2 * (p0 - 2 * p1 + p2);
    double c = p1 - p0;
    if (fabs(a) < 1e-12) {
        if (fabs(b) < 1e-12)
            return 0;
        roots[0] = -c / b;
        return 1;
    }
    double disc = b * b - 4 * a * c;
    if (disc < 0)
        return 0;
    double r = sqrt(disc);
    roots[0] = (-b + r) / (2 * a);
    roots[1] = (-b - r) / (2 * a);
    return 2;
}

static double cubic_at(double a, double b, double c, double d, double t) {
    double u = 1 - t;
    return u * u * u * a + 3 * u * u * t * b + 3 * u * t * t * c + t * t * t * d;
}

// svg-parse/src/path.rs, SVG 2 §8.10
static struct f32_x4_option path_bounds(struct record_seg_list path) {
    struct fill_box box = {INFINITY, INFINITY, -INFINITY, -INFINITY};
    double x = 0, y = 0;
    EACH (s, path) {
        switch (s->kind) {
        case RECORD_SEG_CLOSE:
            continue;
        case RECORD_SEG_MOVE:
            x = s->move.x;
            y = s->move.y;
            break;
        case RECORD_SEG_LINE:
            x = s->line.x;
            y = s->line.y;
            break;
        case RECORD_SEG_CUBIC: {
            if (!isfinite(s->cubic.x1) || !isfinite(s->cubic.y1)
                || !isfinite(s->cubic.x2) || !isfinite(s->cubic.y2)
                || !isfinite(s->cubic.x) || !isfinite(s->cubic.y))
                return (struct f32_x4_option){};
            include_point(&box, s->cubic.x, s->cubic.y);
            double roots[4];
            size_t count = cubic_extrema(x, s->cubic.x1, s->cubic.x2, s->cubic.x, roots);
            count += cubic_extrema(y, s->cubic.y1, s->cubic.y2, s->cubic.y, roots + count);
            for (size_t i = 0; i < count; i++) {
                double t = roots[i];
                if (t > 0 && t < 1)
                    include_point(&box, cubic_at(x, s->cubic.x1, s->cubic.x2, s->cubic.x, t),
                                  cubic_at(y, s->cubic.y1, s->cubic.y2, s->cubic.y, t));
            }
            x = s->cubic.x;
            y = s->cubic.y;
            continue;
        }
        }
        if (!isfinite(x) || !isfinite(y))
            return (struct f32_x4_option){};
        include_point(&box, x, y);
    }
    float width = box.x1 - box.x0, height = box.y1 - box.y0;
    if (box.x0 > box.x1 || !isfinite(width) || !isfinite(height))
        return (struct f32_x4_option){};
    return (struct f32_x4_option){true, {{box.x0, box.y0, width, height}}};
}

static struct f32_x4_option bounds(const struct record_geometry *geometry) {
    switch (geometry->kind) {
    case RECORD_GEOMETRY_ELLIPSE: {
        float rx = geometry->ellipse.rx, ry = geometry->ellipse.ry;
        return (struct f32_x4_option){true, {{geometry->ellipse.cx - rx, geometry->ellipse.cy - ry, 2 * rx, 2 * ry}}};
    }
    case RECORD_GEOMETRY_RECT:
        return (struct f32_x4_option){true, {{geometry->rect.x, geometry->rect.y, geometry->rect.w, geometry->rect.h}}};
    case RECORD_GEOMETRY_PATH:
        return path_bounds(geometry->path);
    }
    UNREACHABLE("unknown vector geometry");
}

struct coordinate {
    float value;
    bool fraction;
};

struct vector_gradient_source {
    bool radial, user_space;
    struct coordinate at[4];
    struct f32_x6 transform;
    struct record_stop_list stops;
};

static bool coordinate(struct lower_value value, struct coordinate *out) {
    struct slice n;
    if (value.kind == LOWER_VALUE_STR && slice_strip_suffix(slice_trim(value.str), TEXT("%"), &n)) {
        float number;
        if (!slice_f32(n, &number) || !isfinite(number))
            return false;
        *out = (struct coordinate){number / 100, true};
        return true;
    }
    struct f32_option length = lower_length(value);
    if (length.some)
        *out = (struct coordinate){length.value, false};
    return length.some;
}

static bool unit(struct lower_value value, float *out) {
    struct coordinate c;
    if (!coordinate(value, &c))
        return false;
    *out = c.value < 0 ? 0 : c.value > 1 ? 1 : c.value;
    return true;
}

enum gradient_fill { GRADIENT_NOTHING, GRADIENT_LAST, GRADIENT_MATRIX, GRADIENT_NO_VIEW, GRADIENT_RANGE };

static enum gradient_fill gradient_matrix(const struct vector_gradient_source *source,
                                          const struct record_geometry *geometry,
                                          struct f32_x4_option view, struct f32_x6 *out) {
    struct f32_x6 units = {{1, 0, 0, 1, 0, 0}};
    float width = 1, height = 1;
    if (source->user_space) {
        if (view.some) {
            width = view.value.at[2];
            height = view.value.at[3];
        }
    } else {
        struct f32_x4_option box = bounds(geometry);
        if (!box.some || !(box.value.at[2] > 0 && box.value.at[3] > 0))
            return GRADIENT_NOTHING;
        units = (struct f32_x6){{box.value.at[2], 0, 0, box.value.at[3], box.value.at[0], box.value.at[1]}};
    }
    float at[4];
    for (size_t i = 0; i < 4; i++) {
        struct coordinate c = source->at[i];
        if (!c.fraction) {
            at[i] = c.value;
        } else if (c.value == 0) {
            at[i] = 0;
        } else if (source->user_space && !view.some) {
            return GRADIENT_NO_VIEW;
        } else if (i == 2 && source->radial) {
            at[i] = c.value * sqrtf((width * width + height * height) / 2);
        } else {
            at[i] = c.value * (i % 2 ? height : width);
        }
    }
    float a = at[0], b = at[1], c = at[2], d = at[3];
    struct f32_x6 line = source->radial ? (struct f32_x6){{c, 0, 0, c, a, b}}
                                        : (struct f32_x6){{c - a, d - b, b - d, c - a, a, b}};
    struct f32_x6 outer = transform_mul(units, source->transform);
    *out = transform_mul(outer, line);
    for (size_t i = 0; i < 6; i++)
        if (!(fabsf(out->at[i]) <= RUNTIME_MAX_COORD))
            return GRADIENT_RANGE;
    if (outer.at[0] * outer.at[3] - outer.at[1] * outer.at[2] == 0)
        return GRADIENT_NOTHING;
    if (line.at[0] == 0 && line.at[1] == 0)
        return GRADIENT_LAST;
    return GRADIENT_MATRIX;
}

static struct slice gradient_property(struct vector_gradient_source *source, struct slice_option *name,
                                      uint16_t id, struct lower_value value) {
    struct slice text = value.kind == LOWER_VALUE_STR ? value.str : (struct slice){};
    switch (id) {
    case IDS_PROP_ID_TEST_ID:
        return (struct slice){};
    case IDS_PROP_ID_ID:
        if (value.kind == LOWER_VALUE_STR)
            *name = (struct slice_option){true, text};
        return (struct slice){};
    case IDS_PROP_ID_GRADIENT_UNITS:
        if (!slice_in(text, "userSpaceOnUse", "objectBoundingBox"))
            return TEXT("Write objectBoundingBox or userSpaceOnUse");
        source->user_space = slice_is(text, "userSpaceOnUse");
        return (struct slice){};
    case IDS_PROP_ID_SPREAD_METHOD:
        if (slice_is(text, "pad"))
            return (struct slice){};
        return TEXT("Repeat the stops, or remove it: the end colours fill the rest");
    case IDS_PROP_ID_GRADIENT_TRANSFORM: {
        if (value.kind != LOWER_VALUE_STR)
            break;
        struct transform_list_option list = transform_list_parse(text);
        struct slice fix = TEXT("Write translate, scale, rotate, skewX, skewY or matrix");
        if (!list.some)
            return fix;
        struct f32_x6 matrix = transform_list_matrix(&list.value);
        for (size_t i = 0; i < 6; i++)
            if (!isfinite(matrix.at[i]))
                return fix;
        source->transform = matrix;
        return (struct slice){};
    }
    case IDS_PROP_ID_FX:
    case IDS_PROP_ID_FY:
    case IDS_PROP_ID_FR:
        return TEXT("Remove it: the vector catalogue starts a radial gradient at cx and cy");
    case IDS_PROP_ID_X1:
    case IDS_PROP_ID_Y1:
    case IDS_PROP_ID_X2:
    case IDS_PROP_ID_Y2:
        if (source->radial)
            break;
        size_t axis = id == IDS_PROP_ID_X1 ? 0 : id == IDS_PROP_ID_Y1 ? 1 : id == IDS_PROP_ID_X2 ? 2 : 3;
        if (!coordinate(value, &source->at[axis]))
            return TEXT("Write a literal number or percentage");
        return (struct slice){};
    }
    return TEXT("Remove it");
}

static struct record_paint current_color(struct vector_lowering *lower, uint32_t site,
                                         struct lower_value value, struct record_paint inherited) {
    struct record_paint out;
    struct record_dynamic color = {.kind = RECORD_DYNAMIC_COLOR};
    return vector_color(lower, site, color, value, inherited, &out) ? out : inherited;
}

static void gradient_refuse(struct vector_lowering *lower, uint32_t site, enum binding_kind kind,
                            uint16_t id, struct lower_value value, struct slice tag, struct slice fix) {
    struct slice name;
    if (kind == BINDING_KIND_PROP) {
        struct ids_prop_id_option prop = ids_prop_id_from_wire(id);
        name = prop.some ? vector_attribute_name(vector_prop_debug(prop.value)) : format("property id {}", id);
    } else {
        struct ids_style_id_option style = ids_style_id_from_bit(id);
        name = style.some ? vector_attribute_name(vector_style_debug(style.value)) : format("style id {}", id);
    }
    struct slice what = format("{} {} on <{}>", name, vector_value_debug(value), tag);
    vector_refuse_binding(lower, site, kind, id, what, fix);
}

static void gradient_stop(struct vector_lowering *lower, uint32_t site, struct record_paint inherited,
                          struct record_stop_list *stops) {
    vector_refuse_regions(lower, site, vector_inside(site), false);
    vector_transitions(lower, site, IDS_NODE_TYPE_SVG_STOP, true);
    struct vector_bindings b = vector_bindings(lower->plan, site);
    struct record_stop stop = {.opacity = 1, .paint = {.kind = RECORD_PAINT_COLOR, .color = {0xff, 0xff}}};
    EACH (p, b.props) {
        if (p->id == IDS_PROP_ID_ID || p->id == IDS_PROP_ID_TEST_ID)
            continue;
        if (p->id == IDS_PROP_ID_OFFSET && unit(p->value, &stop.offset))
            continue;
        gradient_refuse(lower, site, BINDING_KIND_PROP, p->id, p->value, TEXT("stop"),
                        TEXT("Write a literal offset from 0 to 1 or a percentage"));
    }
    // currentColor reads this stop's color regardless of declaration order.
    struct record_paint current = inherited;
    EACH (s, b.styles) {
        if (s->id == IDS_STYLE_ID_TEXT_COLOR && s->value.kind != LOWER_VALUE_BOUND)
            current = current_color(lower, site, s->value, inherited);
    }
    const struct lower_value *paint = nullptr;
    EACH (s, b.styles) {
        if (s->id == IDS_STYLE_ID_TRANSITION)
            continue;
        if (s->value.kind != LOWER_VALUE_BOUND) {
            if (s->id == IDS_STYLE_ID_TEXT_COLOR)
                continue;
            if (s->id == IDS_STYLE_ID_STOP_COLOR) {
                paint = &s->value;
                continue;
            }
        }
        if (s->id == IDS_STYLE_ID_STOP_OPACITY && unit(s->value, &stop.opacity))
            continue;
        gradient_refuse(lower, site, BINDING_KIND_STYLE, s->id, s->value, TEXT("stop"),
                        TEXT("Write a literal stop-color and a literal stop-opacity from 0 to 1. "
                             "For a color that changes, write stop-color=\"currentColor\" and set color on the svg"));
    }
    if (paint)
        stop.paint = current_color(lower, site, *paint, current);
    if (stops->count)
        stop.offset = fmaxf(stops->at[stops->count - 1].offset, stop.offset);
    PUSH(stops, stop);
}

void vector_gradient(struct vector_lowering *lower, uint32_t site, enum ids_node_type ty,
                     const struct vector_inherited *inherited) {
    vector_refuse_regions(lower, site, vector_inside(site), false);
    struct vector_bindings b = vector_bindings(lower->plan, site);
    struct vector_gradient_source *source = NEW(struct vector_gradient_source);
    bool radial = ty == IDS_NODE_TYPE_SVG_RADIAL_GRADIENT;
    struct slice tag = vector_tag(ty);
    float full = radial ? 0.5f : 0;
    *source = (struct vector_gradient_source){
        .radial = radial,
        .at = {{full, true}, {full, true}, {radial ? 0.5f : 1, true}, {0, true}},
        .transform = {{1, 0, 0, 1, 0, 0}},
    };
    struct slice_option name = {};
    EACH (p, b.props) {
        struct slice fix = gradient_property(source, &name, p->id, p->value);
        if (fix.length)
            gradient_refuse(lower, site, BINDING_KIND_PROP, p->id, p->value, tag, fix);
    }
    vector_transitions(lower, site, ty, true);
    struct record_paint current = inherited->current;
    EACH (s, b.styles) {
        if (s->id == IDS_STYLE_ID_TRANSITION)
            continue;
        if (s->id == IDS_STYLE_ID_TEXT_COLOR && s->value.kind != LOWER_VALUE_BOUND) {
            current = current_color(lower, site, s->value, current);
            continue;
        }
        struct slice fix = TEXT("Remove it, or write a literal color");
        if (radial && (s->id == IDS_STYLE_ID_CX || s->id == IDS_STYLE_ID_CY || s->id == IDS_STYLE_ID_R)) {
            size_t axis = s->id == IDS_STYLE_ID_CX ? 0 : s->id == IDS_STYLE_ID_CY ? 1 : 2;
            if (coordinate(s->value, &source->at[axis]))
                continue;
            fix = TEXT("Write a literal number or percentage");
        }
        gradient_refuse(lower, site, BINDING_KIND_STYLE, s->id, s->value, tag, fix);
    }
    EACH (child, vector_tree_nodes(lower->tree, site))
        gradient_stop(lower, *child, current, &source->stops);
    vector_define(lower, site, ty, name, (struct record_outline_list){}, source);
}

struct u16_option vector_gradient_reference(struct vector_lowering *lower, uint32_t site,
                                            enum ids_style_id style, struct lower_value value) {
    if (value.kind != LOWER_VALUE_STR || !lower->apple)
        return (struct u16_option){};
    struct slice_option id = vector_paint_url(value.str);
    if (!id.some)
        return (struct u16_option){};
    struct slice prefix, rest;
    if (slice_split_once(value.str, TEXT(")"), &prefix, &rest) && slice_trim(rest).length) {
        struct slice name = vector_attribute_name(vector_style_debug(style));
        vector_refuse_binding(lower, site, BINDING_KIND_STYLE, style,
                              format("the fallback colour in {} {:?}", name, value.str),
                              TEXT("Write url(#id) alone"));
    }
    uint32_t index = lower->scratch.paints.count;
    if (index > UINT16_MAX) {
        vector_refuse(lower, site, TEXT("more than 65,535 gradient references"),
                      TEXT("Set the paint once on a group"));
        return (struct u16_option){};
    }
    PUSH(&lower->scratch.paints, ((struct vector_paint_reference){site, style, id.value}));
    return (struct u16_option){true, (uint16_t)index};
}

struct record_gradient_list vector_resolve_gradients(struct vector_lowering *lower) {
    struct vector_scratch *scratch = &lower->scratch;
    struct vector_paint_reference_list paints = TAKE(&scratch->paints);
    EACH (ref, paints) {
        struct vector_definition *def = vector_definitions_get(scratch->definitions, ref->id);
        if (def && def->gradient) {
            def->used = true;
            continue;
        }
        struct slice name = vector_attribute_name(vector_style_debug(ref->style));
        vector_refuse_binding(lower, ref->site, BINDING_KIND_STYLE, ref->style,
                              format("{} with missing gradient {:?}", name, ref->id),
                              TEXT("Define one linearGradient or radialGradient with that id in the same svg"));
    }

    struct record_gradient_list out = {};
    uint32_t budget = UINT16_MAX;
    EACH (pair, TAKE(&scratch->painted)) {
        uint16_t node = pair->first;
        const struct vector_paint_reference *ref = &paints.at[pair->second];
        const struct vector_definition *def = vector_definitions_get(scratch->definitions, ref->id);
        if (!def || !def->gradient)
            continue;
        struct record_shape *shape = scratch->record.nodes.at[node].shape;
        const struct vector_gradient_source *source = def->gradient;
        struct f32_x6 matrix;
        enum gradient_fill fill = gradient_matrix(source, &shape->geometry, scratch->record.view_box, &matrix);
        if (fill == GRADIENT_NO_VIEW || fill == GRADIENT_RANGE) {
            struct slice what = fill == GRADIENT_NO_VIEW
                                    ? TEXT("a gradient percentage in user space without a viewBox")
                                    : TEXT("a gradient outside the drawing's coordinate range");
            vector_refuse(lower, ref->site, what, TEXT("Add a viewBox and keep coordinates within 100,000 user units"));
            continue;
        }
        uint32_t count = source->stops.count;
        if (fill == GRADIENT_MATRIX && count > 1) {
            if (count > budget) {
                vector_refuse(lower, ref->site, TEXT("more than 65,535 gradient stops across its shapes"),
                              TEXT("Use fewer stops"));
                return out;
            }
            budget -= count;
            PUSH(&out, ((struct record_gradient){node, source->radial, matrix, COPY(source->stops)}));
            continue;
        }
        struct record_paint paint = {.kind = RECORD_PAINT_NONE};
        float opacity = 1;
        if (fill != GRADIENT_NOTHING && count) {
            struct record_stop last = source->stops.at[count - 1];
            paint = last.paint;
            opacity = last.opacity;
        }
        if (shape->fill.kind == RECORD_PAINT_NONE) {
            shape->stroke = paint;
            shape->stroke_opacity *= opacity;
        } else {
            shape->fill = paint;
            shape->fill_opacity *= opacity;
        }
    }
    return out;
}
