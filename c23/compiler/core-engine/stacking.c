// engine/core-engine/src/stacking.rs
#include "core-engine.h"

static bool stacking_has_id(const uint16_t *list, size_t count, uint16_t id) {
    for (size_t i = 0; i < count; i++) {
        if (list[i] == id)
            return true;
    }
    return false;
}

static bool stacking_flex_or_grid(enum value_display display) {
    return display == VALUE_DISPLAY_FLEX || display == VALUE_DISPLAY_GRID;
}

static int32_t stacking_clamp_z(int32_t z) {
    return z < -Z_MAX ? -Z_MAX : z > Z_MAX ? Z_MAX : z;
}

// stacking.rs:18-55
bool stacking_can_change(const struct plan *plan, struct sites_site site) {
    static const uint16_t STYLES[] = {
        GENERATED_STYLE_ID_POSITION_TYPE, GENERATED_STYLE_ID_DISPLAY, GENERATED_STYLE_ID_Z_INDEX,
        GENERATED_STYLE_ID_ORDER,         GENERATED_STYLE_ID_OPACITY, GENERATED_STYLE_ID_TINT_COLOR,
        GENERATED_STYLE_ID_TRANSLATE,     GENERATED_STYLE_ID_SCALE,   GENERATED_STYLE_ID_ROTATE,
    };
    static const uint16_t PROPS[] = {
        GENERATED_PROP_ID_SEMANTIC_TAG, GENERATED_PROP_ID_IMAGE_SOURCE,        GENERATED_PROP_ID_TYPE,
        GENERATED_PROP_ID_BUTTON_STYLE, GENERATED_PROP_ID_BACKGROUND_MATERIAL, GENERATED_PROP_ID_DISABLED,
        GENERATED_PROP_ID_POPOVER,
    };
    if (site.declaration == VIEW)
        return false;
    struct nodes_row node = plan_node(plan, site.declaration);
    EACH (id, bindings_range_iter(node.bindings)) {
        struct bindings_row b = plan_binding(plan, *id);
        bool style = b.kind == BINDING_KIND_STYLE;
        const uint16_t *list = style ? STYLES : PROPS;
        size_t count = style ? sizeof STYLES / sizeof STYLES[0] : sizeof PROPS / sizeof PROPS[0];
        if (stacking_has_id(list, count, b.id) && !computed_literal_value(plan, b).some)
            return true;
    }
    return false;
}

// stacking.rs:58-64
bool stacking_child_reads_item(const struct core_plan_paint_reader *core, const struct text_node *row,
                               struct sites_site site) {
    if (stacking_order(row) != 0)
        return true;
    if (row->layout.some && row->layout.value.relative)
        return false;
    struct paint_inputs_option paint =
        core_plan_paint_reader_paint(core, site.declaration, row, (struct f32_x2){});
    return paint.some && paint.value.z_index.some;
}

// stacking.rs:66-68
int32_t stacking_order(const struct text_node *row) {
    return row->layout.some ? layout_output_order(row->layout.value) : 0;
}

// stacking.rs:70-135
struct stacking_inputs stacking_read(const struct core_plan_paint_reader *core, const struct text_node *row,
                                     struct sites_site site, bool button) {
    struct layout_output_option layout = row->layout;
    bool positioned = layout.some && layout.value.relative;
    bool item = false;
    if (layout.some && layout.value.parent.some) {
        struct reader_projection reader = core_session_reader(core_plan_paint_reader_deref(core));
        struct text_node_option parent = reader_projection_get(&reader, layout.value.parent.value);
        item = parent.some && parent.value.layout.some
               && stacking_flex_or_grid(parent.value.layout.value.display);
    }
    struct paint_inputs_option paint =
        core_plan_paint_reader_paint(core, site.declaration, row, (struct f32_x2){});
    struct generated_node_type_option kind = generated_node_type_from_wire(site.node_type);
    bool tint = paint.some && paint.value.tint.some;
    struct scene_delta_text_option image_source =
        properties_properties_string(&row->properties, STRING_PROPERTY_IMAGE_SOURCE);
    bool symbol = image_source.some && slice_starts(image_source.value.value, TEXT("symbol:"));
    struct i32_option z = {};
    if (paint.some && paint.value.z_index.some && (positioned || item))
        z = (struct i32_option){true, stacking_clamp_z(paint.value.z_index.value)};
    bool authored = z.some || (layout.some && layout_output_sticky(layout.value));
    if (!authored && paint.some) {
        const struct paint_inputs *p = &paint.value;
        authored = (p->opacity.some && p->opacity.value < 1.0f) || p->translate.some || p->scale.some
                   || (p->rotation.some && p->rotation.value.kind == ROTATION_AXIS);
    }
    struct set *carried = properties_properties_carried(&row->properties);
    const struct columns_value *material =
        carried ? carried->get(carried->self, GENERATED_PROP_ID_BACKGROUND_MATERIAL) : nullptr;
    bool has_material =
        material && material->kind == COLUMNS_VALUE_STR && slice_list_has(MATERIALS, material->str.value);
    bool host_policy = button || has_material || (kind.some && kind.value == GENERATED_NODE_TYPE_CANVAS)
                       || (kind.some && kind.value == GENERATED_NODE_TYPE_IMAGE && (tint || symbol));
    // Closing a popover leaves it outside sibling order until its binding becomes none.
    struct scene_delta_text_option tag =
        properties_properties_string(&row->properties, STRING_PROPERTY_SEMANTIC_TAG);
    bool outside =
        (kind.some
         && (generated_node_type_is_metadata(kind.value) || generated_node_type_is_svg_element(kind.value)))
        || (tag.some && slice_is(tag.value.value, "dialog"))
        || (carried && carried->get(carried->self, GENERATED_PROP_ID_POPOVER) != nullptr);
    struct paint_order_own own = {};
    if (outside) {
        own.outside = true;
    } else {
        own.positioned = positioned;
        own.z = z;
        own.stacks = authored || host_policy;
        own.policy = host_policy && !authored;
        own.outside = outside;
        own.order = item ? stacking_order(row) : 0;
    }
    return (struct stacking_inputs){own, layout.some && stacking_flex_or_grid(layout.value.display)};
}
