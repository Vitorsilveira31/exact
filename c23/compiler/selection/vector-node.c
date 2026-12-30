// vector/src/lower.rs
#include "vector.h"
#include "../schema/schema.h"

const enum ids_style_id VECTOR_GEOMETRY[9] = {
    IDS_STYLE_ID_CX, IDS_STYLE_ID_CY, IDS_STYLE_ID_R,     IDS_STYLE_ID_RX,    IDS_STYLE_ID_RY,
    IDS_STYLE_ID_X,  IDS_STYLE_ID_Y,  IDS_STYLE_ID_WIDTH, IDS_STYLE_ID_HEIGHT,
};

struct slice vector_prop_debug(enum ids_prop_id prop) {
    struct builder b = {};
    generated_debug_pascal(generated_prop_id_name((enum generated_prop_id)prop), &b);
    return built(&b);
}

struct slice vector_style_debug(enum ids_style_id style) {
    struct builder b = {};
    generated_style_id_debug(&b, (enum generated_style_id)style);
    return built(&b);
}

struct slice vector_node_debug(enum ids_node_type ty) {
    return generated_node_type_name((enum generated_node_type)ty);
}

struct slice vector_value_debug(struct lower_value value) {
    switch (value.kind) {
    case LOWER_VALUE_STR:
        return format("Str({:?})", value.str);
    case LOWER_VALUE_NUM:
        return format("Num({:?})", value.num);
    case LOWER_VALUE_BOOL:
        return value.bool_ ? TEXT("Bool(true)") : TEXT("Bool(false)");
    case LOWER_VALUE_BOUND:
        return TEXT("Bound");
    }
}

struct slice vector_attribute_name(struct slice name) {
    struct builder b = {};
    for (uint32_t i = 0; i < name.length; i++) {
        char c = name.at[i];
        if (c >= 'A' && c <= 'Z') {
            if (i)
                put_byte(&b, '-');
            c += 'a' - 'A';
        }
        put_byte(&b, c);
    }
    return built(&b);
}

struct slice vector_tag(enum ids_node_type ty) {
    struct slice_option tag = generated_node_type_svg_tag((enum generated_node_type)ty);
    return tag.some ? tag.value : TEXT("?");
}

struct u16_option vector_next_node(struct vector_lowering *l, uint32_t site, uint16_t more) {
    uint32_t count = l->scratch.record.nodes.count;
    if (count < (uint32_t)UINT16_MAX - more)
        return (struct u16_option){true, (uint16_t)count};
    if (!l->scratch.node_limit_refused) {
        l->scratch.node_limit_refused = true;
        vector_refuse(l, site, TEXT("svg has more than 65535 nodes"),
                      TEXT("Simplify the svg to at most 65,535 groups and shapes"));
    }
    return (struct u16_option){};
}

static void shape_node(struct vector_lowering *l, struct record_node node, struct u16_option gradient,
                       struct vector_paint_motion moves) {
    uint16_t index = l->scratch.record.nodes.count;
    if (gradient.some)
        PUSH(&l->scratch.painted, (struct u16_u16_pair){index, gradient.value});
    if (node.shape)
        vector_moves_paint(l, index, node.shape, moves);
    PUSH(&l->scratch.record.nodes, node);
}

void vector_define(struct vector_lowering *l, uint32_t site, enum ids_node_type kind, struct slice_option name,
                   struct record_outline_list shapes, struct vector_gradient_source *gradient) {
    struct slice problem;
    if (name.some && name.value.length) {
        bool fresh;
        struct vector_definition *d = vector_definitions_entry(&l->scratch.definitions, name.value, &fresh);
        *d = (struct vector_definition){site, kind, shapes, gradient, false};
        if (fresh)
            return;
        problem = format("duplicate id {:?}", name.value);
    } else {
        problem = format("<{}> without a literal id", vector_tag(kind));
    }
    vector_refuse_binding(l, site, BINDING_KIND_PROP, IDS_PROP_ID_ID, problem,
                          TEXT("Give each definition a unique literal id"));
}

static const struct f32_x6 identity = {.at = {1, 0, 0, 1, 0, 0}};

static bool finite_matrix(struct f32_x6 m) {
    for (uint32_t i = 0; i < 6; i++)
        if (!isfinite(m.at[i]))
            return false;
    return true;
}

static bool is_identity(struct f32_x6 m) {
    for (uint32_t i = 0; i < 6; i++)
        if (m.at[i] != identity.at[i])
            return false;
    return true;
}

struct node_attributes {
    uint32_t site;
    enum ids_node_type ty;
    bool container, definition, metrics;
    bool dash_list, radius, width, alpha, dash_offset, live_path;
    struct slice_option name;
    struct vector_value_option reference;
    enum ids_style_id reference_style;
    struct vector_value_option text[6];
    struct f32_option lengths[9], path_length;
    float opacity;
    struct f32_x6_option transform;
};

static bool take_metric(struct vector_bindings *b, enum ids_style_id id) {
    for (uint32_t i = 0; i < b->styles.count; i++) {
        struct vector_binding binding = b->styles.at[i];
        if (binding.id == id && binding.value.kind == LOWER_VALUE_BOUND) {
            REMOVE(&b->styles, i, 1);
            return true;
        }
    }
    return false;
}

static void property(struct vector_lowering *l, struct node_attributes *a, struct vector_binding binding) {
    uint32_t site = a->site;
    enum ids_node_type ty = a->ty;
    struct lower_value v = binding.value;
    struct ids_prop_id_option prop = ids_prop_id_from_wire(binding.id);
    if (!prop.some) {
        vector_refuse(l, site, format("property id {}", binding.id), TEXT("Rebuild with this toolchain"));
        return;
    }
    enum ids_prop_id p = prop.value;
    if (p == IDS_PROP_ID_TEST_ID)
        return;
    if (p == IDS_PROP_ID_ID && (ty == IDS_NODE_TYPE_SVG_MASK || ty == IDS_NODE_TYPE_SVG_CLIP_PATH)) {
        if (v.kind == LOWER_VALUE_STR)
            a->name = (struct slice_option){true, v.str};
        return;
    }
    if (p == IDS_PROP_ID_CLIP_PATH_UNITS || p == IDS_PROP_ID_MASK_CONTENT_UNITS || p == IDS_PROP_ID_MASK_UNITS) {
        enum ids_node_type owner = p == IDS_PROP_ID_CLIP_PATH_UNITS ? IDS_NODE_TYPE_SVG_CLIP_PATH
                                                                    : IDS_NODE_TYPE_SVG_MASK;
        struct slice units = p == IDS_PROP_ID_MASK_UNITS ? TEXT("objectBoundingBox") : TEXT("userSpaceOnUse");
        if (ty != owner || v.kind != LOWER_VALUE_STR || !slice_equal(v.str, units))
            vector_refuse_binding(l, site, BINDING_KIND_PROP, binding.id,
                                  format("{}={}", vector_prop_debug(p), vector_value_debug(v)),
                                  TEXT("Omit the units and use literal geometry in user space"));
        return;
    }
    if (!a->container) {
        for (uint32_t i = 0; i < LOWER_PROPS.count; i++) {
            if (LOWER_PROPS.at[i] != p)
                continue;
            if (v.kind == LOWER_VALUE_BOUND) {
                if (a->metrics && lower_path_attribute(ty, p))
                    a->live_path = true;
                else
                    vector_refuse_binding(l, site, BINDING_KIND_PROP, binding.id,
                                          format("a dynamic {}", vector_attribute_name(vector_prop_debug(p))),
                                          TEXT("Use literal geometry. You can bind fill, stroke or color "
                                               "to state."));
            } else if (v.kind == LOWER_VALUE_BOOL) {
                vector_refuse(l, site, format("a boolean {}", vector_attribute_name(vector_prop_debug(p))),
                              TEXT("Write a number"));
            } else {
                a->text[i] = (struct vector_value_option){true, v};
            }
            return;
        }
    }
    if (p == IDS_PROP_ID_PATH_LENGTH) {
        if (!a->metrics) {
            vector_refuse(l, site, format("pathLength on <{}>", vector_tag(ty)),
                          TEXT("Write stroke-dasharray and stroke-dashoffset as literals in user units"));
            return;
        }
        struct f32_option n = lower_length(v);
        if (n.some && n.value > 0)
            a->path_length = n;
        else
            vector_refuse_binding(l, site, BINDING_KIND_PROP, binding.id,
                                  v.kind == LOWER_VALUE_BOUND ? TEXT("a dynamic pathLength")
                                                              : format("pathLength {}", vector_value_debug(v)),
                                  TEXT("Write a literal number above 0"));
        return;
    }
    vector_refuse(l, site, format("the {} property on <{}>", vector_prop_debug(p), vector_tag(ty)),
                  TEXT("Remove it"));
}

static void style(struct vector_lowering *l, struct node_attributes *a, struct vector_binding binding) {
    uint32_t site = a->site;
    struct lower_value v = binding.value;
    struct ids_style_id_option id = ids_style_id_from_bit(binding.id);
    if (!id.some) {
        vector_refuse(l, site, format("style id {}", binding.id), TEXT("Rebuild with this toolchain"));
        return;
    }
    enum ids_style_id s = id.value;
    if (s == IDS_STYLE_ID_CLIP_PATH || s == IDS_STYLE_ID_SVG_MASK) {
        if (a->definition) {
            vector_bad_clip(l, site, s, TEXT("nested inside a definition"));
        } else {
            if (a->reference.some)
                vector_bad_clip(l, site, s, TEXT("combined with clip-path on the same node"));
            a->reference = (struct vector_value_option){true, v};
            a->reference_style = s;
        }
        return;
    }
    if (s == IDS_STYLE_ID_TRANSITION)
        return;
    if (a->definition && v.kind == LOWER_VALUE_BOUND) {
        vector_dynamic_style(l, site, s, TEXT("Write a literal inside the definition"));
        return;
    }
    if (vector_is_paint(s))
        return;
    if (s == IDS_STYLE_ID_OPACITY && v.kind == LOWER_VALUE_NUM && !a->container) {
        float n = (float)v.num;
        a->opacity = n < 0 ? 0 : n > 1 ? 1 : n;
        return;
    }
    if (s == IDS_STYLE_ID_TRANSFORM && v.kind == LOWER_VALUE_STR &&
        (!a->container || a->ty == IDS_NODE_TYPE_SVG_CLIP_PATH)) {
        struct transform_list_option list = transform_list_parse(v.str);
        if (list.some) {
            struct f32_x6 m = transform_list_matrix(&list.value);
            if (finite_matrix(m)) {
                a->transform = (struct f32_x6_option){!is_identity(m), m};
                return;
            }
        }
        vector_refuse(l, site, format("transform {:?}", v.str),
                      TEXT("Write translate, scale, rotate, skewX, skewY or matrix"));
        return;
    }
    if (!a->container) {
        for (uint32_t i = 0; i < 9; i++) {
            if (VECTOR_GEOMETRY[i] != s)
                continue;
            if (v.kind == LOWER_VALUE_BOUND) {
                if (a->metrics && lower_live_length(a->ty, s))
                    a->live_path = true;
                else
                    vector_dynamic_style(l, site, s, TEXT("Write the shape's geometry as a literal"));
            } else {
                struct f32_option n = lower_length(v);
                if (n.some)
                    a->lengths[i] = n;
                else
                    vector_refuse(l, site, format("{} {}", vector_attribute_name(vector_style_debug(s)),
                                                   vector_value_debug(v)),
                                  TEXT("Write a number of user units (px); percentages are not built"));
            }
            return;
        }
    }
    if ((s == IDS_STYLE_ID_OPACITY || s == IDS_STYLE_ID_TRANSFORM) && v.kind == LOWER_VALUE_BOUND) {
        vector_dynamic_style(l, site, s, TEXT("Write it as a literal"));
        return;
    }
    vector_refuse(l, site, format("{} {} on <{}>", vector_attribute_name(vector_style_debug(s)),
                                  vector_value_debug(v), vector_tag(a->ty)),
                  format("Remove it: the vector catalogue does not include it (refused: {})",
                         slice_join(LOWER_REFUSED, TEXT(", "))));
}

static bool is_gradient(enum ids_node_type ty) {
    return ty == IDS_NODE_TYPE_SVG_LINEAR_GRADIENT || ty == IDS_NODE_TYPE_SVG_RADIAL_GRADIENT;
}

static void container_nodes(struct vector_lowering *l, const struct node_attributes *a,
                            const struct vector_inherited *paint) {
    struct u32_list kids = vector_tree_nodes(l->tree, a->site);
    if (a->ty == IDS_NODE_TYPE_SVG_DEFS && !kids.count) {
        vector_refuse(l, a->site, TEXT("an empty <defs>"), TEXT("Remove the empty container"));
        return;
    }
    struct record_outline_list shapes = {};
    struct vector_clip clip = {a->ty, a->transform.some ? a->transform.value : identity, &shapes};
    EACH (child, kids) {
        if (a->ty != IDS_NODE_TYPE_SVG_DEFS) {
            vector_node(l, *child, (struct u16_option){}, paint, &clip);
            continue;
        }
        struct ids_node_type_option ty = ids_node_type_from_wire(plan_node(l->plan, *child).node_type);
        if (ty.some && (ty.value == IDS_NODE_TYPE_SVG_CLIP_PATH || ty.value == IDS_NODE_TYPE_SVG_MASK ||
                        is_gradient(ty.value))) {
            vector_node(l, *child, (struct u16_option){}, paint, nullptr);
        } else {
            struct slice_option tag = ty.some ? generated_node_type_svg_tag((enum generated_node_type)ty.value)
                                              : (struct slice_option){};
            vector_refuse(l, *child, format("<{}> inside <defs>", tag.some ? tag.value : TEXT("unknown")),
                          TEXT("Keep only referenced clipPath, mask and gradient definitions inside defs"));
        }
    }
    if (a->ty != IDS_NODE_TYPE_SVG_DEFS)
        vector_define(l, a->site, a->ty, a->name, shapes, nullptr);
}

static bool strokes(const struct record_shape *shape) {
    return shape->width > 0 && shape->stroke.kind != RECORD_PAINT_NONE;
}

static void clip_outline(struct vector_lowering *l, const struct node_attributes *a,
                         const struct vector_inherited *paint, struct vector_clip *clip,
                         struct record_geometry geometry) {
    struct f32_x6 m = transform_mul(clip->transform, a->transform.some ? a->transform.value : identity);
    if (!finite_matrix(m)) {
        vector_refuse(l, a->site, TEXT("overflowing clip transform"), TEXT("Reduce the transform"));
        return;
    }
    bool even_odd = paint->clip_even_odd;
    if (clip->kind == IDS_NODE_TYPE_SVG_MASK) {
        const struct record_shape *s = &paint->shape;
        if (s->fill.kind != RECORD_PAINT_COLOR || s->fill.color.light != UINT32_MAX ||
            s->fill.color.dark != UINT32_MAX || strokes(s) || s->fill_opacity != 1 || a->opacity != 1) {
            vector_refuse(l, a->site, TEXT("a mask with paint other than opaque white fills"),
                          TEXT("Use solid white shapes without strokes or supply an image"));
            return;
        }
        even_odd = s->even_odd;
    }
    PUSH(clip->out, (struct record_outline){m, even_odd, geometry});
}

static void reference(struct vector_lowering *l, const struct node_attributes *a, bool visible,
                      struct vector_inherited *paint) {
    struct lower_value v = a->reference.value;
    struct slice_option id = v.kind == LOWER_VALUE_STR ? vector_paint_url(v.str) : (struct slice_option){};
    if (!id.some) {
        vector_bad_clip(l, a->site, a->reference_style, TEXT("with a non-local or dynamic reference"));
        return;
    }
    uint32_t next = l->scratch.record.nodes.count;
    struct u16_option target = {};
    if (visible && next <= UINT16_MAX)
        target = (struct u16_option){true, (uint16_t)next};
    PUSH(&l->scratch.references, (struct vector_reference){a->site, target, a->reference_style, id.value});
    paint->masked |= a->reference_style == IDS_STYLE_ID_SVG_MASK;
}

static void dynamic_rows(struct vector_lowering *l, const struct node_attributes *a, bool dashed,
                         uint16_t index, uint16_t stroked) {
    // The host needs the dash list and offset before it measures a moving outline.
    if (a->dash_list && dashed)
        vector_row(l, a->site, (struct record_dynamic){RECORD_DYNAMIC_DASHES, stroked});
    if (a->dash_offset && dashed)
        vector_row(l, a->site, (struct record_dynamic){RECORD_DYNAMIC_DASH_OFFSET, stroked});
    if (a->live_path)
        vector_row(l, a->site, (struct record_dynamic){RECORD_DYNAMIC_PATH, index});
    else if (a->radius)
        vector_row(l, a->site, (struct record_dynamic){RECORD_DYNAMIC_RADIUS, index});
    if (a->width)
        vector_row(l, a->site, (struct record_dynamic){RECORD_DYNAMIC_STROKE_WIDTH, stroked});
    if (a->alpha)
        vector_row(l, a->site, (struct record_dynamic){RECORD_DYNAMIC_STROKE_OPACITY, stroked});
}

static void emit_node(struct vector_lowering *l, const struct node_attributes *a, struct u16_option parent,
                      struct vector_inherited *paint, struct record_geometry *geometry, bool live,
                      struct native_timing_option outline_motion, struct native_timing_option dash_motion) {
    uint32_t site = a->site;
    struct record_shape *shape = &paint->shape;
    bool has_stroke = strokes(shape);
    bool filled = shape->fill.kind != RECORD_PAINT_NONE;
    if (paint->masked && geometry && has_stroke) {
        vector_refuse(l, site, TEXT("a stroke inside a masked drawing"),
                      TEXT("Use clip-path for a stroked target"));
        return;
    }
    struct f32_option measured = live ? a->path_length : (struct f32_option){};
    if (geometry && has_stroke) {
        struct slice error;
        bool ok = measured.some && shape->dashes.count
                      ? record_check_dash_count(measured.value, shape->dashes, &error)
                      : record_check_dash_budget(geometry, shape->dashes, &error);
        if (!ok) {
            vector_refuse(l, site, error,
                          TEXT("Use a larger dash period or fewer dashes (at most 1,000 computed dashes)"));
            return;
        }
    }
    struct u16_option fill = geometry && filled ? paint->gradients[0] : (struct u16_option){};
    struct u16_option stroke = geometry && has_stroke ? paint->gradients[1] : (struct u16_option){};
    bool gradient = fill.some || stroke.some;
    bool bound_stroke = a->width || a->alpha || a->dash_offset || a->dash_list;
    if ((gradient && (a->live_path || a->radius)) || (stroke.some && bound_stroke)) {
        vector_refuse(l, site, TEXT("a gradient on bound geometry or a bound stroke"),
                      TEXT("Use literal geometry, or a colour in place of the gradient"));
        return;
    }
    bool dashed = has_stroke && (a->dash_list || shape->dashes.count);
    if (outline_motion.some && dashed && measured.some) {
        vector_refuse_transition(
            l, site, format("bound geometry on <{}> that moves with pathLength", vector_tag(a->ty)),
            TEXT("Write the dashes in user units without pathLength, or remove the transition"));
        return;
    }
    // Gradients use their layer's mask. Cutting dashes into an outline also consumes its fill.
    bool cut = l->apple && dashed && !live && geometry && a->ty != IDS_NODE_TYPE_SVG_LINE;
    bool split = (gradient && a->reference.some) || ((gradient || cut) && filled && has_stroke);
    struct u16_option next = vector_next_node(l, site, split ? 2 : 0);
    if (!next.some)
        return;
    uint16_t index = next.value;
    uint16_t stroked = index + (split ? 1 + filled : 0);
    if (measured.some && dashed)
        PUSH(&l->scratch.path_lengths, (struct u16_f32_pair){stroked, measured.value});
    dynamic_rows(l, a, dashed, index, stroked);
    vector_moves(l, index, RECORD_MOVING_OUTLINE, outline_motion);
    vector_moves(l, stroked, RECORD_MOVING_DASH_OFFSET, dashed ? dash_motion : (struct native_timing_option){});
    struct record_node node = {parent, a->transform, a->opacity, nullptr};
    if (!geometry) {
        PUSH(&l->scratch.record.nodes, node);
        vector_part(l, site, index);
        vector_draw(l, site, vector_inside(site), next, paint);
        return;
    }
    shape->geometry = *geometry;
    if (shape->width <= 0)
        shape->stroke = (struct record_paint){.kind = RECORD_PAINT_NONE};
    if (split) {
        PUSH(&l->scratch.record.nodes, node);
        struct record_node part = {.parent = next, .opacity = 1};
        if (filled) {
            part.shape = BOX(*shape);
            part.shape->stroke = (struct record_paint){.kind = RECORD_PAINT_NONE};
            shape_node(l, part, fill, paint->motion);
        }
        if (shape->stroke.kind != RECORD_PAINT_NONE || bound_stroke) {
            part.shape = BOX(*shape);
            part.shape->fill = (struct record_paint){.kind = RECORD_PAINT_NONE};
            shape_node(l, part, stroke, paint->motion);
        }
    } else {
        node.shape = BOX(*shape);
        shape_node(l, node, fill.some ? fill : stroke, paint->motion);
    }
    vector_part(l, site, index);
}

void vector_node(struct vector_lowering *l, uint32_t site, struct u16_option parent,
                 const struct vector_inherited *inherited, struct vector_clip *clip) {
    struct ids_node_type_option kind = ids_node_type_from_wire(plan_node(l->plan, site).node_type);
    if (!kind.some || !generated_node_type_is_svg_element((enum generated_node_type)kind.value)) {
        struct slice what = kind.some ? format("Some({})", vector_node_debug(kind.value)) : TEXT("None");
        vector_refuse(l, site, format("{} inside an svg", what),
                      TEXT("Only g, path, circle, ellipse, rect, line, polyline and polygon draw inside an svg"));
        return;
    }
    enum ids_node_type ty = kind.value;
    bool container = ty == IDS_NODE_TYPE_SVG_DEFS || ty == IDS_NODE_TYPE_SVG_CLIP_PATH ||
                     ty == IDS_NODE_TYPE_SVG_MASK;
    bool group = ty == IDS_NODE_TYPE_SVG_GROUP;
    bool supported = group || generated_node_type_is_svg_shape((enum generated_node_type)ty);
    if (l->scratch.in_loop && (container || is_gradient(ty))) {
        vector_refuse(l, site, format("<{}> inside a loop", vector_tag(ty)),
                      TEXT("Write the definition once, beside the loop"));
        return;
    }
    if (is_gradient(ty) && !clip && l->apple) {
        vector_gradient(l, site, ty, inherited);
        return;
    }
    if (clip && (!supported || group)) {
        vector_refuse(l, site, TEXT("a definition containing more than plain shapes"),
                      TEXT("Use literal shape geometry"));
        return;
    }
    if (!supported && !container) {
        struct slice tag = vector_tag(ty);
        vector_refuse(l, site, format("<{}> is not drawn by the vector catalogue", tag),
                      format("Remove <{}>, or draw the icon as an image (refused: {})", tag,
                             slice_join(LOWER_REFUSED, TEXT(", "))));
        return;
    }
    vector_refuse_regions(l, site, vector_inside(site), l->apple && group);
    struct vector_bindings b = vector_bindings(l->plan, site);
    struct node_attributes a = {.site = site, .ty = ty, .container = container,
                                .definition = container || clip, .opacity = 1};
    // A bound scalar needs one retained shape. A group's metric can feed many children.
    a.metrics = !a.definition && !group;
    if (a.metrics) {
        a.dash_list = take_metric(&b, IDS_STYLE_ID_STROKE_DASHARRAY);
        a.radius = ty == IDS_NODE_TYPE_SVG_CIRCLE && take_metric(&b, IDS_STYLE_ID_R);
        a.width = take_metric(&b, IDS_STYLE_ID_STROKE_WIDTH);
        a.alpha = take_metric(&b, IDS_STYLE_ID_STROKE_OPACITY);
        a.dash_offset = take_metric(&b, IDS_STYLE_ID_STROKE_DASHOFFSET);
    }
    EACH (p, b.props)
        property(l, &a, *p);
    EACH (s, b.styles)
        style(l, &a, *s);
    if (!l->apple && (container || a.reference.some)) {
        vector_refuse(l, site, format("<{}> with SVG definitions, clip-path or mask, available only on UIKit",
                                      vector_tag(ty)),
                      TEXT("Remove the local reference and its definition or use an image"));
        return;
    }
    // A unit circle preserves its centre even when the first radius is zero.
    if (a.radius)
        a.lengths[2] = (struct f32_option){true, 1};
    uint32_t rows = l->scratch.record.rows.count;
    struct vector_inherited paint = vector_paint(l, site, &b, inherited);
    struct transitions list = vector_transitions(l, site, ty, a.definition);
    paint.motion = vector_paint_motion(&b, &list, inherited->motion);
    struct native_timing_option outline = vector_outline_motion(l, site, ty, &b, a.radius, &list);
    struct native_timing_option dash = {};
    if (a.dash_offset)
        dash = vector_timing(&list, PROPERTY_PROPERTY_STROKE_DASHOFFSET);
    if (container) {
        container_nodes(l, &a, &paint);
        return;
    }
    if (a.width)
        paint.shape.width = 1;
    if (a.alpha)
        paint.shape.stroke_opacity = 1;
    if (a.dash_list)
        paint.shape.dashes = (struct f32_list){};
    struct record_geometry geometry = {.kind = RECORD_GEOMETRY_PATH};
    bool has_geometry = a.live_path || (!group && vector_geometry(l, site, ty, a.text, a.lengths, &geometry));
    bool live = a.live_path || a.radius || a.dash_offset || a.dash_list;
    if (!live && a.path_length.some && has_geometry)
        vector_dashes_to_user_units(&paint.shape, &geometry, a.path_length.value, 0);
    if (clip) {
        if (has_geometry)
            clip_outline(l, &a, &paint, clip, geometry);
        return;
    }
    bool visible = group || has_geometry;
    if (a.reference.some)
        reference(l, &a, visible, &paint);
    if (!visible) {
        if (l->scratch.in_loop)
            l->scratch.record.rows.count = rows;
        return;
    }
    emit_node(l, &a, parent, &paint, has_geometry ? &geometry : nullptr, live, outline, dash);
}
