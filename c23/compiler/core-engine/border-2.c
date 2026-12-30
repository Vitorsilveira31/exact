// engine/core-engine/src/border.rs
#include "core-engine.h"

static struct u8_list_option border_shape_outline(const struct plan *plan, enum scene_kind kind,
                                                  struct sites_site site, const struct text_node *row,
                                                  const struct paint_inputs *paint,
                                                  const struct core_plan_paint_reader *core);
static struct u8_list_option border_vector_path(uint8_t ty, const struct properties_properties *properties);

// The table of a scene side, which `publication_side` and `publication_insert` take with the row.
static const struct side *border_side(enum scene_table table) {
    EACH_SIDE(side)
    if (side->table == table)
        return side;
    UNREACHABLE("scene table without a side");
}

// Whether a colour role is a label colour, which a vector paint draws as black.
static bool border_is_label(uint8_t id) {
    const struct color_role *role = metrics_role_of(id);
    return role && slice_in(role->name, "CanvasText", "label");
}

// border.rs:234-291
static bool border_resolve_colour(struct vector_color colour, struct u32_u32_u32_triple current,
                                  struct u32_u32_u32_triple *out, struct slice *error) {
    switch (colour.kind) {
    case VECTOR_COLOR_NONE:
        *out = (struct u32_u32_u32_triple){1, 0, 0};
        return true;
    case VECTOR_COLOR_CURRENT:
        *out = current;
        return true;
    case VECTOR_COLOR_PAIR:
        *out = (struct u32_u32_u32_triple){1, colour.pair.at[0], colour.pair.at[1]};
        return true;
    case VECTOR_COLOR_ROLE:
        if (border_is_label((uint8_t)(colour.role - 1))) {
            *out = (struct u32_u32_u32_triple){};
            return true;
        }
#if CORE_ENGINE_VECTOR_ROLES
        *out = (struct u32_u32_u32_triple){2, colour.role, colour.role};
        return true;
#endif
        break;
    }
    *error = TEXT("vector paint needs sRGB or light-dark colours; replace the platform or wide-gamut colour");
    return false;
}

#if (EXACT_VECTORS && (!EXACT_CORE_PRODUCT || EXACT_BOUND_PATH)) || CORE_ENGINE_SHAPE_VALUES
// The reads of an outline that follows state: the paint of the row and its layout.
struct border_outline_reads {
    const struct paint_inputs *paint;
    const struct core_plan_paint_reader *core;
    const struct text_node *row;
};

// The Rust closure of `shape_outline`: a size is a paint metric or the computed width or height.
static struct f32_option border_shape_read(void *context, uint16_t key) {
    const struct border_outline_reads *reads = context;
    struct generated_style_id_option id = generated_style_id_from_bit(key);
    if (!id.some)
        return (struct f32_option){};
    struct paint_field_option field = paint_field_field(generated_style_id_name(id.value));
    if (field.some && field.value.kind == PAINT_FIELD_VECTOR_METRIC) {
        if (!reads->paint)
            return (struct f32_option){};
        return (struct f32_option){true, reads->paint->vector_metrics.at[field.value.vector_metric]};
    }
    const struct computed_style *style = core_session_computed_style(reads->core->core, reads->row->id);
    if (!style)
        return (struct f32_option){};
    struct value_style_value size = id.value == GENERATED_STYLE_ID_WIDTH ? style->width : style->height;
    switch (size.kind) {
    case VALUE_STYLE_VALUE_LENGTH:
        return (struct f32_option){true, (float)size.length / 64.0f};
    case VALUE_STYLE_VALUE_POINTS:
        return (struct f32_option){true, bits_float(size.points)};
    default:
        return (struct f32_option){};
    }
}
#endif

// border.rs:226-302
bool border_resolve_vector_paint(enum scene_kind kind, struct sites_site site, const struct text_node *row,
                                 const struct paint_inputs *paint, const struct core_plan_paint_reader *core,
                                 struct sites_site_option (*parent_site)(void *context, struct slot_id),
                                 void *parent_site_context,
                                 struct vector_color (*inherit)(void *context, struct vector_color),
                                 void *inherit_context, struct vector_paint_data *out, struct slice *error) {
    const struct layout_output *layout = row->layout.some ? &row->layout.value : nullptr;
    struct u32_u32_u32_triple current = {};
    if (layout && text_presentation_role_ink(layout->text)) {
        if (!border_is_label((uint8_t)(layout->color - 1))) {
#if CORE_ENGINE_VECTOR_ROLES
            current = (struct u32_u32_u32_triple){2, layout->color, layout->color};
#else
            *error = TEXT(
                "vector paint needs sRGB or light-dark colours; replace the platform or wide-gamut colour");
            return false;
#endif
        }
    } else if (layout && text_presentation_paired_ink(layout->text)) {
        current = (struct u32_u32_u32_triple){1, layout->color, layout->dark};
    } else if (layout && text_presentation_colour(layout->text)) {
        current = (struct u32_u32_u32_triple){1, layout->color, layout->color};
    }
    struct vector_color_option fill = paint ? paint->fill : (struct vector_color_option){};
    struct vector_color_option stroke = paint ? paint->stroke : (struct vector_color_option){};
    if (kind == SCENE_KIND_SVG_PART && (!fill.some || !stroke.some)) {
        struct slot_id_option parent = layout ? layout->parent : (struct slot_id_option){};
        while (parent.some) {
            struct reader_projection reader = core_session_reader(core->core);
            struct text_node_option prow = reader_projection_get(&reader, parent.value);
            if (!prow.some)
                break;
            struct sites_site_option parent_declaration = parent_site(parent_site_context, parent.value);
            if (parent_declaration.some) {
                struct paint_inputs_option parent_paint = core_plan_paint_reader_paint(
                    core, parent_declaration.value.declaration, &prow.value, (struct f32_x2){});
                if (parent_paint.some) {
                    if (!fill.some && parent_paint.value.fill.some)
                        fill = (struct vector_color_option){
                            true, inherit(inherit_context, parent_paint.value.fill.value)};
                    if (!stroke.some && parent_paint.value.stroke.some)
                        stroke = (struct vector_color_option){
                            true, inherit(inherit_context, parent_paint.value.stroke.value)};
                }
            }
            if (fill.some && stroke.some)
                break;
            const struct layout_output *parent_layout =
                prow.value.layout.some ? &prow.value.layout.value : nullptr;
            parent = parent_layout ? parent_layout->parent : (struct slot_id_option){};
        }
    }
    struct vector_color fill_colour =
        fill.some ? fill.value : (struct vector_color){.kind = VECTOR_COLOR_CURRENT};
    struct vector_color stroke_colour =
        stroke.some ? stroke.value : (struct vector_color){.kind = VECTOR_COLOR_NONE};
    struct u32_u32_u32_triple fill_rgb = {};
    struct u32_u32_u32_triple stroke_rgb = {};
    if (!border_resolve_colour(fill_colour, current, &fill_rgb, error))
        return false;
    if (!border_resolve_colour(stroke_colour, current, &stroke_rgb, error))
        return false;
#if EXACT_VECTORS
    // The radius, stroke width, stroke opacity and dash offset, in field order.
    static const uint32_t METRIC_FIELDS[4] = {0, 1, 2, 9};
    struct f32_x4 metrics = {};
    if (paint)
        for (uint32_t i = 0; i < 4; i++)
            metrics.at[i] = paint->vector_metrics.at[METRIC_FIELDS[i]];
    *out = (struct vector_paint_data){
        .site = site.declaration,
        .current = current,
        .fill = fill_rgb,
        .stroke = stroke_rgb,
        .metrics = metrics,
    };
#else
    *out = (struct vector_paint_data){
        .site = site.declaration,
        .current = current,
        .fill = fill_rgb,
        .stroke = stroke_rgb,
    };
#endif
    return true;
}

// The readers of `with_str`, which give the text of a line, of a path and of a point list.
static float border_read_line(void *context, struct slice text) {
    (void)context;
    return lower_line_coordinate(text);
}

static struct u8_list_option border_read_path(void *context, struct slice d) {
    (void)context;
    return lower_path_wire(d);
}

static struct u8_list_option border_read_points(void *context, struct slice points) {
    return lower_points_wire(points, *(const bool *)context);
}

// One coordinate of a line element: a number as it is, or a length in text.
static float border_line_coordinate(const struct set *set, enum generated_prop_id key) {
    const struct columns_value *value = set->get(set->self, key);
    if (!value)
        return 0.0f;
    switch (value->kind) {
    case COLUMNS_VALUE_INT:
        return (float)value->int_;
    case COLUMNS_VALUE_FLOAT:
        return (float)bits_double(value->float_);
    case COLUMNS_VALUE_STR:
        return scene_delta_text_with_str_f32(&value->str, border_read_line, nullptr);
    default:
        return 0.0f;
    }
}

#if (((EXACT_VECTORS && (!EXACT_CORE_PRODUCT || EXACT_BOUND_PATH)) || CORE_ENGINE_SHAPE_VALUES)              \
     && !CORE_ENGINE_DEVELOPMENT)                                                                            \
    || (((EXACT_VECTORS && (!EXACT_CORE_PRODUCT || EXACT_BOUND_PATH)) || CORE_ENGINE_SHAPE_VALUES)           \
        && CORE_ENGINE_DEVELOPMENT)
// border.rs:309-347
// The bounded record of an outline that follows state. `None` for a literal outline too.
static struct u8_list_option border_shape_outline(const struct plan *plan, enum scene_kind kind,
                                                  struct sites_site site, const struct text_node *row,
                                                  const struct paint_inputs *paint,
                                                  const struct core_plan_paint_reader *core) {
    if (kind != SCENE_KIND_SVG_PART || !lower_has_bound_path(plan, site.declaration))
        return (struct u8_list_option){};
    uint8_t ty = plan_node(plan, site.declaration).node_type;
    struct generated_node_type_option node_type = generated_node_type_from_wire(ty);
    if (node_type.some
        && (node_type.value == GENERATED_NODE_TYPE_SVG_RECT
            || node_type.value == GENERATED_NODE_TYPE_SVG_CIRCLE
            || node_type.value == GENERATED_NODE_TYPE_SVG_ELLIPSE)) {
        struct border_outline_reads reads = {paint, core, row};
        return lower_shape_wire(plan, site.declaration, border_shape_read, &reads);
    }
    return border_vector_path(ty, &row->properties);
}
#endif

#if EXACT_VECTORS
// border.rs:369-418
bool border_project_vector_paint(const struct plan *_plan, struct scene_sides *sides, uint32_t node,
                                 enum scene_kind kind, struct sites_site site, const struct text_node *row,
                                 const struct paint_inputs *paint, const struct core_plan_paint_reader *core,
                                 struct sites_site_option (*parent_site)(void *context, struct slot_id),
                                 void *parent_site_context,
                                 struct vector_color (*inherit)(void *context, struct vector_color),
                                 void *inherit_context, struct slice *error) {
#if !EXACT_CORE_PRODUCT || EXACT_BOUND_PATH
    struct u8_list_option outline = border_shape_outline(_plan, kind, site, row, paint, core);
    struct slice path = outline.some ? exgl_encode_base64(outline.value) : (struct slice){};
#else
    struct slice path = {};
#endif
    // A `;` ends the outline, which cannot hold one, so a host reads again only the part that changed.
    if (paint && paint->dashes.some)
        path = format("{};{}", path, paint->dashes.value);
    struct vector_paint_data data = {};
    TRY(border_resolve_vector_paint(kind, site, row, paint, core, parent_site, parent_site_context, inherit,
                                    inherit_context, &data, error));
    struct vector_paint painted = vector_paint_new(
        node, data.site, data.current.first, data.current.second, data.current.third, data.fill.first,
        data.fill.second, data.fill.third, data.stroke.first, data.stroke.second, data.stroke.third,
        data.metrics.at[0], data.metrics.at[1], data.metrics.at[2], data.metrics.at[3]);
    publication_insert(border_side(SCENE_TABLE_VECTOR_PAINT), sides, &painted, path);
    return true;
}
#endif

// border.rs:421-437
struct tint border_resolved_tint(const struct text_node *row, struct tint tint) {
    if (tint.kind != TINT_CURRENT)
        return tint;
    const struct layout_output *layout = row->layout.some ? &row->layout.value : nullptr;
    if (layout && text_presentation_role_ink(layout->text))
        return (struct tint){.kind = TINT_ROLE, .role = (uint8_t)layout->color};
    if (layout && text_presentation_colour(layout->text))
        return (struct tint){.kind = TINT_PAIR,
                             .pair = text_presentation_ink(layout->text, layout->color, layout->dark)};
#if EXACT_IOS || EXACT_NO_SCENE_COLOURS
    return (struct tint){.kind = TINT_CURRENT};
#else
    return (struct tint){.kind = TINT_ROLE, .role = COLOUR_ROLE_CANVAS_TEXT};
#endif
}

#if EXACT_CANVAS_IMAGES
// border.rs:440-472
bool border_image_tint(struct scene_sides *sides, uint32_t node, const struct text_node *row,
                       struct tint tint, struct u32_x2 *out, struct slice *error) {
    (void)sides;
    (void)node;
    struct tint resolved = border_resolved_tint(row, tint);
    if (resolved.kind == TINT_PAIR) {
        *out = resolved.pair;
        return true;
    }
    if (resolved.kind == TINT_CURRENT) {
        *error = TEXT("raster tint needs a scene colour role");
        return false;
    }
#if EXACT_IOS || EXACT_NO_SCENE_COLOURS
    *error = format("raster tint requires colour role {}", resolved.role);
    return false;
#else
    bool fresh = false;
    struct colour_roles_slice_pair *entry =
        u64_colour_roles_slice_pair_map_entry(colour_roles_of_mut(sides), node, &fresh);
    if (fresh)
        entry->first.node = node;
    struct colour_role_option role = colour_role_of(resolved.role);
    if (!role.some) {
        *error = TEXT("unknown raster tint role");
        return false;
    }
    entry->first.tint = role.value;
    *out = (struct u32_x2){};
    return true;
#endif
}
#endif

#if (((EXACT_VECTORS && (!EXACT_CORE_PRODUCT || EXACT_BOUND_PATH)) || CORE_ENGINE_SHAPE_VALUES)              \
     && !CORE_ENGINE_DEVELOPMENT)                                                                            \
    || (((EXACT_VECTORS && (!EXACT_CORE_PRODUCT || EXACT_BOUND_PATH)) || CORE_ENGINE_SHAPE_VALUES)           \
        && CORE_ENGINE_DEVELOPMENT)
// border.rs:517-541
// The path row transports a bounded, parsed record. Empty means no outline.
static struct u8_list_option border_vector_path(uint8_t ty, const struct properties_properties *properties) {
    struct set *set = properties_properties_carried(properties);
    if (!set)
        return (struct u8_list_option){};
    struct generated_node_type_option node_type = generated_node_type_from_wire(ty);
    if (node_type.some && node_type.value == GENERATED_NODE_TYPE_SVG_LINE) {
        struct f32_x4 coordinates = {};
        enum generated_prop_id keys[4] = {GENERATED_PROP_ID_X1, GENERATED_PROP_ID_Y1, GENERATED_PROP_ID_X2,
                                          GENERATED_PROP_ID_Y2};
        for (uint32_t i = 0; i < 4; i++)
            coordinates.at[i] = border_line_coordinate(set, keys[i]);
        return lower_line_wire(coordinates);
    }
    if (node_type.some
        && (node_type.value == GENERATED_NODE_TYPE_SVG_POLYGON
            || node_type.value == GENERATED_NODE_TYPE_SVG_POLYLINE)) {
        const struct columns_value *points = set->get(set->self, GENERATED_PROP_ID_POINTS);
        if (!points || points->kind != COLUMNS_VALUE_STR)
            return (struct u8_list_option){};
        bool closed = node_type.value == GENERATED_NODE_TYPE_SVG_POLYGON;
        return scene_delta_text_with_str_u8_list_option(&points->str, border_read_points, &closed);
    }
    const struct columns_value *d = set->get(set->self, GENERATED_PROP_ID_D);
    if (!d || d->kind != COLUMNS_VALUE_STR)
        return (struct u8_list_option){};
    return scene_delta_text_with_str_u8_list_option(&d->str, border_read_path, nullptr);
}
#endif
