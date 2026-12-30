// android/hybrid/compile/plan.rs and child_order.rs
#include "android.h"
#include "../plan/format.h"

bool android_fixed_text(const struct plan *plan) {
    struct plan decoded;
    struct plan_error error;
    return selection_plain_text_root(plan)
           && plan_decode_admitted(plan_encode(plan), TEXT_ROOT_TABLES, &decoded, &error);
}

bool android_gestures(const struct plan *plan) {
    struct u32_set drawn = {};
    EACH (node, plan->nodes) {
        if (presentation_may_have_gesture(plan, node))
            return true;
        // The drawing plays transitions of its shapes. The SVG root has its own presenter.
        struct generated_node_type_option type = generated_node_type_from_wire(node->node_type);
        if (type.some && type.value != GENERATED_NODE_TYPE_SVG
            && generated_node_type_svg_tag(type.value).some)
            EACH (id, bindings_range_iter(node->bindings))
                u32_set_add(&drawn, *id);
    }
    EACH (handler, plan->handlers)
        if (handler->event == EVENT_KIND_REORDERDROP)
            return true;
    for (uint32_t i = 0; i < plan->bindings.count; i++) {
        struct bindings_row b = plan_binding(plan, i);
        if (bindings_row_is_prop(b, GENERATED_PROP_ID_REORDER_FOR)
            || bindings_row_is_prop(b, GENERATED_PROP_ID_REORDER_GROUP)
            || bindings_row_is_prop(b, GENERATED_PROP_ID_TRANSFORM_DRAG_FOR)
            || bindings_row_is_prop(b, GENERATED_PROP_ID_HEIGHT_DRAG_FOR)
            || bindings_row_is_style(b, GENERATED_STYLE_ID_SCALE)
            || (bindings_row_is_style(b, GENERATED_STYLE_ID_TRANSITION) && !u32_set_has(drawn, i)))
            return true;
    }
    return select_keyframes(plan);
}

bool android_keyboard(const struct plan *plan) {
    EACH (node, plan->nodes) {
        if (node->node_type == GENERATED_NODE_TYPE_TEXT_INPUT)
            return true;
        if (node->node_type != GENERATED_NODE_TYPE_CANVAS || !sites_handles(plan, node, EVENT_KIND_KEY))
            continue;
        bool tab_index = false, input_mode = false;
        EACH (b, sites_node_bindings(plan, node)) {
            tab_index |= bindings_row_is_prop(*b, GENERATED_PROP_ID_TAB_INDEX);
            input_mode |= bindings_row_is_prop(*b, GENERATED_PROP_ID_INPUT_MODE);
        }
        if (tab_index && input_mode)
            return true;
    }
    return false;
}

bool android_viewport_scheme(const struct plan *plan) {
    EACH (resource, plan->resources)
        if (slice_is(plan_str(plan, resource->source), "exactViewport")
            && plan_field_index(plan, resource->ty, TEXT("prefersColorScheme")).some)
            return true;
    return false;
}

static bool active_glass_tint(struct computed_declaration_option decl) {
    if (!decl.some)
        return true;
    if (decl.value.kind == COMPUTED_DECLARATION_CLEAR)
        return false;
    if (decl.value.kind != COMPUTED_DECLARATION_PAINT || decl.value.paint.value.kind != PAINT_VALUE_PAIR)
        return true;
    for (uint32_t i = 0; i < 2; i++) {
        uint32_t alpha = decl.value.paint.value.pair.at[i] & 255;
        if (alpha > 0 && alpha < 255)
            return true;
    }
    return false;
}

static bool ranking_style(struct computed_declaration_option decl) {
    if (!decl.some)
        return true;
    switch (decl.value.kind) {
    case COMPUTED_DECLARATION_CLEAR:
        return false;
    case COMPUTED_DECLARATION_SET: {
        struct value_style_value value = decl.value.set;
        return !(value.kind == VALUE_STYLE_VALUE_KEYWORD && !value.keyword)
               && !(value.kind == VALUE_STYLE_VALUE_INTEGER && !value.integer);
    }
    case COMPUTED_DECLARATION_PAINT: {
        struct paint_value value = decl.value.paint.value;
        if (value.kind == PAINT_VALUE_OPACITY)
            return bits_float(value.opacity) < 1.0f;
        return value.kind != PAINT_VALUE_NONE && !(value.kind == PAINT_VALUE_INDEX && !value.index.some);
    }
    default:
        return true;
    }
}

enum condition {
    GLASS_TINT,
    GLASS_MATERIAL,
    SYMBOL_SOURCE,
    BACKGROUND_MATERIAL,
    DISABLED_CONTROL,
    BUTTON_STYLE,
    DISABLED_BUTTON_STYLE,
    FLEX_OR_GRID,
    RANKING_STYLE,
};

struct binding_test {
    const struct plan *plan;
    struct bindings_row binding;
    enum condition condition;
};

static bool inactive(void *context, struct plan_value value) {
    const struct binding_test *test = context;
    if (test->condition == GLASS_TINT || test->condition == RANKING_STYLE) {
        struct computed_declaration_option decl = style_parse_with_roles(
            test->plan, test->binding, &value, style_roles_read((struct metrics_column_option){}));
        return test->condition == GLASS_TINT ? !active_glass_tint(decl) : !ranking_style(decl);
    }
    if (test->condition == DISABLED_CONTROL)
        return value.kind != PLAN_VALUE_BOOL || !value.bool_;
    struct slice_option text = plan_value_as_str(&value);
    if (!text.some)
        return true;
    switch (test->condition) {
    case GLASS_MATERIAL:
        return !slice_in(text.value, "glass", "glass-clear");
    case SYMBOL_SOURCE:
        return !slice_starts(text.value, TEXT("symbol:"));
    case BACKGROUND_MATERIAL:
        return !generated_material(text.value).some;
    case BUTTON_STYLE:
    case DISABLED_BUTTON_STYLE:
        return !paint_order_button_policy(text.value, test->condition == DISABLED_BUTTON_STYLE);
    case FLEX_OR_GRID:
        return !slice_in(text.value, "flex", "grid");
    default:
        UNREACHABLE("not a text condition");
    }
}

// An open binding can produce an active value on a later turn.
static bool possible(const struct plan *plan, struct bindings_row binding, enum condition condition) {
    struct binding_test test = {plan, binding, condition};
    return !code_binding_closed_values(plan, binding, inactive, &test);
}

bool android_material_backdrop(const struct plan *plan) {
    EACH (node, plan->nodes) {
        bool tint = false, glass = false;
        EACH (b, sites_node_bindings(plan, node)) {
            if (!tint && bindings_row_is_style(*b, GENERATED_STYLE_ID_GLASS_TINT))
                tint = possible(plan, *b, GLASS_TINT);
            if (!glass && bindings_row_is_prop(*b, GENERATED_PROP_ID_BACKGROUND_MATERIAL))
                glass = possible(plan, *b, GLASS_MATERIAL);
            if (tint && glass)
                return true;
        }
    }
    return false;
}

static bool dialog(const struct plan *plan, struct bindings_row_list bindings) {
    EACH (b, bindings) {
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_SEMANTIC_TAG)) {
            struct slice_option tag = bindings_row_direct_text(*b, plan);
            return tag.some && slice_is(tag.value, "dialog");
        }
    }
    return false;
}

static void ignore_word(void *, struct slice) {}

static bool permanent_popover(const struct plan *plan, struct bindings_row_list bindings) {
    EACH (b, bindings)
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_POPOVER)
            && code_closed_string_words(plan, *b, ignore_word, nullptr))
            return true;
    return false;
}

static bool can_disable(const struct plan *plan, struct bindings_row_list bindings) {
    EACH (b, bindings)
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_DISABLED) && possible(plan, *b, DISABLED_CONTROL))
            return true;
    return false;
}

static bool flex_or_grid(const struct plan *plan, const struct nodes_row *parent) {
    EACH (b, sites_node_bindings(plan, parent))
        if (bindings_row_is_style(*b, GENERATED_STYLE_ID_DISPLAY) && possible(plan, *b, FLEX_OR_GRID))
            return true;
    return false;
}

static bool can_rank(const struct plan *plan, const struct nodes_row *node, const struct nodes_row *parent) {
    struct generated_node_type_option type = generated_node_type_from_wire(node->node_type);
    if (!type.some || generated_node_type_is_metadata(type.value)
        || generated_node_type_is_svg_element(type.value))
        return false;
    struct bindings_row_list bindings = sites_node_bindings(plan, node);
    if (dialog(plan, bindings))
        return false;
    if (type.value == GENERATED_NODE_TYPE_CANVAS)
        return true;
    bool popover = permanent_popover(plan, bindings);
    EACH (b, bindings) {
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_IMAGE_SOURCE) && possible(plan, *b, SYMBOL_SOURCE))
            return true;
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_BACKGROUND_MATERIAL)
            && possible(plan, *b, BACKGROUND_MATERIAL))
            return true;
        if (type.value == GENERATED_NODE_TYPE_CONTROL
            && bindings_row_is_prop(*b, GENERATED_PROP_ID_BUTTON_STYLE)
            && possible(plan, *b, can_disable(plan, bindings) ? DISABLED_BUTTON_STYLE : BUTTON_STYLE))
            return true;
        struct generated_style_id_option style = bindings_row_style_id(*b);
        if (!style.some)
            continue;
        // Permanent popovers still participate in position and image tint publication.
        if (style.value == GENERATED_STYLE_ID_TINT_COLOR && type.value == GENERATED_NODE_TYPE_IMAGE) {
            if (possible(plan, *b, RANKING_STYLE))
                return true;
            continue;
        }
        if (popover) {
            if (style.value == GENERATED_STYLE_ID_POSITION_TYPE) {
                struct slice_option position = bindings_row_direct_text(*b, plan);
                if (!position.some || !slice_is(position.value, "static"))
                    return true;
            }
            continue;
        }
        switch (style.value) {
        case GENERATED_STYLE_ID_Z_INDEX:
        case GENERATED_STYLE_ID_ORDER:
            if (!flex_or_grid(plan, parent))
                continue;
            break;
        case GENERATED_STYLE_ID_POSITION_TYPE:
        case GENERATED_STYLE_ID_OPACITY:
        case GENERATED_STYLE_ID_TRANSLATE:
        case GENERATED_STYLE_ID_SCALE:
        case GENERATED_STYLE_ID_ROTATE:
            break;
        default:
            continue;
        }
        if (possible(plan, *b, RANKING_STYLE))
            return true;
    }
    return false;
}

struct rank_selection {
    const struct plan *plan;
    bool selected;
};

static void visit_child(void *context, uint32_t child, uint32_t parent, uint32_t) {
    struct rank_selection *check = context;
    if (!check->selected)
        check->selected =
            can_rank(check->plan, &check->plan->nodes.at[child], &check->plan->nodes.at[parent]);
}

bool android_child_order(const struct plan *plan) {
    struct component_cache index = {};
    struct mounts_mounts mounts = mounts_mounts_new(plan, &index);
    struct rank_selection check = {.plan = plan};
    mounts_mounts_visit_child_sites(&mounts, visit_child, &check);
    return check.selected;
}
