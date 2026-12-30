// engine/core-engine/src/native.rs
#include "dialogs.h"

#if EXACT_NATIVE && (EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT))
// The carried columns of a node's row, when the session has that row.
static struct set *core_engine_core_engine_node_carried(struct core_engine_core_engine *self, uint32_t node) {
    if (!self->session.some)
        return nullptr;
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    struct slot_id_option slot = node_numbers_resolve(&self->view.numbers, &reader, node);
    if (!slot.some)
        return nullptr;
    struct text_node_option row = reader_projection_get(&reader, slot.value);
    if (!row.some)
        return nullptr;
    return properties_properties_carried(&row.value.properties);
}

// native.rs:157-160
void core_engine_core_engine_inherit_modal_panels(struct core_engine_core_engine *self,
                                                  const struct snapshot_snapshot *shown) {
    producer_inherit_modal_panels(&self->view.scene, shown);
    covered_covered_clear(&self->view.covered);
}

// native.rs:163-170
// The mode that `popover` has now, as [`popover_mode`] counts it.
uint32_t core_engine_core_engine_popover_mode(struct core_engine_core_engine *self, uint32_t node) {
    struct set *props = core_engine_core_engine_node_carried(self, node);
    return props ? native_popover_mode(props->get(props->self, GENERATED_PROP_ID_POPOVER)) : 0;
}

// native.rs:173-187
// On the Android canvas, the scene carries the modal policy. Only a popover opening uses HTML mode defaults.
uint32_t core_engine_core_engine_popover_closedby(struct core_engine_core_engine *self,
                                                  const struct scene_dialog *row) {
    // An edit that sends no revision leaves the projection's facts behind.
    struct set *props = core_engine_core_engine_node_carried(self, row->node);
    if (!props)
        return row->closedby;
    if (props->get(props->self, GENERATED_PROP_ID_CLOSEDBY))
        return row->closedby;
    return native_popover_default_closedby(props->get(props->self, GENERATED_PROP_ID_POPOVER));
}
#endif

#if EXACT_NATIVE && (EXACT_POPOVERS || (EXACT_ANDROID_CANVAS && !EXACT_CORE_PRODUCT))                        \
    && EXACT_ANDROID_CANVAS && EXACT_POPOVER_ANCHOR
// native.rs:191-212
// The area of a popover with a `position-anchor`, as `anchors::area` writes it.
struct u32_option core_engine_core_engine_popover_area(struct core_engine_core_engine *self,
                                                       uint32_t popover) {
    if (!self->session.some)
        return (struct u32_option){};
    struct state_session *session = &self->session.value;
    const struct core_session *core = state_session_core(session);
    struct reader_projection reader = state_session_reader(session);
    struct slot_id_option slot = node_numbers_resolve(&self->view.numbers, &reader, popover);
    if (!slot.some)
        return (struct u32_option){};
    struct text_node_option row = reader_projection_get(&reader, slot.value);
    if (!row.some)
        return (struct u32_option){};
    struct set *columns = properties_properties_carried(&row.value.properties);
    if (!columns || !columns->get(columns->self, GENERATED_PROP_ID_POSITION_ANCHOR))
        return (struct u32_option){};
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, core, slot.value);
    if (!site.some)
        return (struct u32_option){};
    struct nodes_row declaration = plan_node(self->plan, site.value.second.declaration);
    struct slice_option area = {};
    EACH (binding, sites_node_bindings(self->plan, &declaration)) {
        if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_POSITION_AREA)) {
            area = bindings_row_direct_text(*binding, self->plan);
            break;
        }
    }
    // The root of the layout chain above the popover, which decides the direction.
    struct slot_id root = slot.value;
    for (;;) {
        struct layout_output_option output = core_session_layout_output(core, root);
        if (!output.some || !output.value.parent.some)
            break;
        root = output.value.parent.value;
    }
    const struct computed_style *root_style = core_session_computed_style(core, root);
    bool rtl = root_style && root_style->direction == VALUE_DIRECTION_RTL;
    struct slice words = TEXT("block-end span-inline-end");
    if (area.some && !slice_is(area.value, "none"))
        words = area.value;
    return (struct u32_option){true, anchors_area(words, rtl)};
}
#endif

#if EXACT_NATIVE
// native.rs:377 the closure of `context_menu`: the first node of the target set that the id names.
static struct u32_option dialogs_context_target(void *context, struct slice id) {
    const struct dialogs *self = context;
    struct u32_set *targets = slice_u32_set_map_get(self->targets, id);
    if (!targets || !targets->count)
        return (struct u32_option){};
    return (struct u32_option){true, targets->at[0]};
}

// native.rs:372-379
struct context_menu_option dialogs_context_menu(const struct dialogs *self, uint32_t node,
                                                const struct properties_properties *props) {
    struct set *columns = properties_properties_carried(props);
    if (!columns)
        return (struct context_menu_option){};
    const struct columns_value *value = columns->get(columns->self, GENERATED_PROP_ID_CONTEXT_POPOVER);
    if (!value || value->kind != COLUMNS_VALUE_STR)
        return (struct context_menu_option){};
    struct u32_option target =
        scene_delta_text_with_str_u32_option(&value->str, dialogs_context_target, (void *)self);
    if (!target.some)
        return (struct context_menu_option){};
    return (struct context_menu_option){true, context_menu_new(node, target.value, 0)};
}
#endif

#if EXACT_NATIVE && EXACT_SCENE_ADMISSION
// The table of the colour scope side, which `publication_side` takes with the row.
static const struct side *colour_scope_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_COLOUR_SCOPE)
            return side;
    }
    UNREACHABLE("scene table without a side");
}

// native.rs:969-974 the `resolve` closure of `native_record_colour_scope`: the kind, light and dark
// values of an accent or a caret. The numbers follow the `SCOPE_*_SPELLINGS` order of `ScopeAccent`
// and `ScopeCaret`: inherit 0, auto 1, rgba 2, and role 3 (caret only).
static void native_scope_colour(struct scope_color color, uint32_t *kind, uint32_t *light, uint32_t *dark) {
    *light = 0;
    *dark = 0;
    switch (color.kind) {
    case SCOPE_COLOR_ROLE:
        *kind = 3;
        *light = color.role;
        break;
    case SCOPE_COLOR_AUTO:
        *kind = 1;
        break;
    case SCOPE_COLOR_PAIR:
        *kind = 2;
        *light = color.pair.at[0];
        *dark = color.pair.at[1];
        break;
    case SCOPE_COLOR_INHERIT:
        *kind = 0;
        break;
    }
}

// native.rs:950-990
void native_record_colour_scope(struct scene_sides *sides, uint32_t node, const struct paint_inputs *paint) {
    if (!paint)
        return;
    struct colour_scope_option scope = paint_inputs_colour_scope(paint);
    if (!scope.some)
        return;
    // Some(false) is light, Some(true) is dark, and None inherits.
    uint32_t scheme = 0;
    if (scope.value.dark.some)
        scheme = scope.value.dark.value ? 2 : 1;
    // No other host masks these bits from the scheme.
#if EXACT_FONT_SMOOTHING || (EXACT_HOST_APPKIT && (EXACT_CORE_DYNAMIC || !EXACT_CORE_PRODUCT))
    scheme |= scope.value.smoothing << 2;
#endif
    uint32_t accent, light, dark, caret, caret_light, caret_dark;
    native_scope_colour(scope.value.accent, &accent, &light, &dark);
    native_scope_colour(scope.value.caret, &caret, &caret_light, &caret_dark);
    struct scene_colour_scope row =
        scene_colour_scope_new(node, scheme, accent, light, dark, caret, caret_light, caret_dark);
    publication_side(colour_scope_side(), sides, &row);
}
#endif
