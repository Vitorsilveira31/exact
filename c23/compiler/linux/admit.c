// host/linux/src/host/{admit,headless}.rs. Admit only what this bitmap painter draws.
#include "host.h"
#include "../core-plan/core-plan.h"

static bool needs_host(void *, struct bytecode_instruction step) {
    if (step.op == OPCODE_COMMAND || step.op == OPCODE_SEND)
        return true;
    if (step.op != OPCODE_CALL)
        return false;
    switch (step.args.at[0]) {
    case STDLIB_FRAME:
    case STDLIB_MEASURE:
    case STDLIB_LANG_OF:
    case STDLIB_PERFORMANCE_NOW:
        return true;
    default:
        return false;
    }
}

static bool property(uint16_t id) {
    switch (id) {
    case GENERATED_PROP_ID_TEXT:
    case GENERATED_PROP_ID_ID:
    case GENERATED_PROP_ID_TEST_ID:
    case GENERATED_PROP_ID_ACCESSIBILITY_LABEL:
    case GENERATED_PROP_ID_ACCESSIBILITY_ROLE:
    case GENERATED_PROP_ID_ACCESSIBILITY_HEADING_LEVEL:
    case GENERATED_PROP_ID_ACCESSIBILITY_ELEMENTS_HIDDEN:
    case GENERATED_PROP_ID_SEMANTIC_TAG:
        return true;
    default:
        return false;
    }
}

static bool eligible_value(void *context, struct plan_value value) {
    enum generated_style_id style = *(enum generated_style_id *)context;
    struct slice_option text = plan_value_as_str(&value);
    if (!text.some)
        return false;
    switch (style) {
    case GENERATED_STYLE_ID_BORDER_STYLE_TOP:
    case GENERATED_STYLE_ID_BORDER_STYLE_RIGHT:
    case GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_STYLE_LEFT:
        return slice_in(text.value, "solid", "none");
    case GENERATED_STYLE_ID_DISPLAY:
        return slice_in(text.value, "block", "flex", "grid", "none");
    case GENERATED_STYLE_ID_TEXT_ALIGN:
        return slice_in(text.value, "start", "end", "left", "center", "right");
    case GENERATED_STYLE_ID_POSITION_TYPE:
        return slice_in(text.value, "static", "relative", "absolute");
    case GENERATED_STYLE_ID_OVERFLOW_X:
    case GENERATED_STYLE_ID_OVERFLOW_Y:
        return slice_in(text.value, "visible", "hidden", "clip");
    case GENERATED_STYLE_ID_OVERFLOW_WRAP:
        return slice_is(text.value, "normal");
    default:
        return false;
    }
}

static bool drawable(const struct plan *plan, struct bindings_row binding, enum generated_style_id style) {
    switch (style) {
#if EXACT_NATIVE
    case GENERATED_STYLE_ID_BORDER_STYLE_TOP:
    case GENERATED_STYLE_ID_BORDER_STYLE_RIGHT:
    case GENERATED_STYLE_ID_BORDER_STYLE_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_STYLE_LEFT:
#endif
    case GENERATED_STYLE_ID_DISPLAY:
    case GENERATED_STYLE_ID_POSITION_TYPE:
    case GENERATED_STYLE_ID_TEXT_ALIGN:
    case GENERATED_STYLE_ID_OVERFLOW_X:
    case GENERATED_STYLE_ID_OVERFLOW_Y:
    case GENERATED_STYLE_ID_OVERFLOW_WRAP:
        return code_binding_closed_values(plan, binding, eligible_value, &style);
    case GENERATED_STYLE_ID_WIDTH:
    case GENERATED_STYLE_ID_HEIGHT:
    case GENERATED_STYLE_ID_MIN_WIDTH:
    case GENERATED_STYLE_ID_MIN_HEIGHT:
    case GENERATED_STYLE_ID_MAX_WIDTH:
    case GENERATED_STYLE_ID_MAX_HEIGHT:
    case GENERATED_STYLE_ID_ASPECT_RATIO:
    case GENERATED_STYLE_ID_BOX_SIZING:
    case GENERATED_STYLE_ID_TOP:
    case GENERATED_STYLE_ID_RIGHT:
    case GENERATED_STYLE_ID_BOTTOM:
    case GENERATED_STYLE_ID_LEFT:
    case GENERATED_STYLE_ID_MARGIN_TOP:
    case GENERATED_STYLE_ID_MARGIN_RIGHT:
    case GENERATED_STYLE_ID_MARGIN_BOTTOM:
    case GENERATED_STYLE_ID_MARGIN_LEFT:
    case GENERATED_STYLE_ID_MARGIN_INLINE_START:
    case GENERATED_STYLE_ID_MARGIN_INLINE_END:
    case GENERATED_STYLE_ID_INSET_INLINE_START:
    case GENERATED_STYLE_ID_INSET_INLINE_END:
    case GENERATED_STYLE_ID_FLEX_DIRECTION:
    case GENERATED_STYLE_ID_FLEX_WRAP:
    case GENERATED_STYLE_ID_FLEX_GROW:
    case GENERATED_STYLE_ID_FLEX_SHRINK:
    case GENERATED_STYLE_ID_FLEX_BASIS:
    case GENERATED_STYLE_ID_JUSTIFY_CONTENT:
    case GENERATED_STYLE_ID_JUSTIFY_ITEMS:
    case GENERATED_STYLE_ID_ALIGN_ITEMS:
    case GENERATED_STYLE_ID_ALIGN_SELF:
    case GENERATED_STYLE_ID_ALIGN_CONTENT:
    case GENERATED_STYLE_ID_ROW_GAP:
    case GENERATED_STYLE_ID_COLUMN_GAP:
    case GENERATED_STYLE_ID_ORDER:
    case GENERATED_STYLE_ID_Z_INDEX:
    case GENERATED_STYLE_ID_GRID_AUTO_FLOW:
    case GENERATED_STYLE_ID_GRID_TEMPLATE_COLUMNS:
    case GENERATED_STYLE_ID_GRID_TEMPLATE_ROWS:
    case GENERATED_STYLE_ID_GRID_COLUMN:
    case GENERATED_STYLE_ID_GRID_ROW:
#if EXACT_NATIVE
    case GENERATED_STYLE_ID_PADDING_TOP:
    case GENERATED_STYLE_ID_PADDING_RIGHT:
    case GENERATED_STYLE_ID_PADDING_BOTTOM:
    case GENERATED_STYLE_ID_PADDING_LEFT:
    case GENERATED_STYLE_ID_PADDING_INLINE_START:
    case GENERATED_STYLE_ID_PADDING_INLINE_END:
    case GENERATED_STYLE_ID_BORDER_WIDTH_TOP:
    case GENERATED_STYLE_ID_BORDER_WIDTH_RIGHT:
    case GENERATED_STYLE_ID_BORDER_WIDTH_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_WIDTH_LEFT:
    case GENERATED_STYLE_ID_BORDER_COLOR_TOP:
    case GENERATED_STYLE_ID_BORDER_COLOR_RIGHT:
    case GENERATED_STYLE_ID_BORDER_COLOR_BOTTOM:
    case GENERATED_STYLE_ID_BORDER_COLOR_LEFT:
    case GENERATED_STYLE_ID_OPACITY:
#endif
    case GENERATED_STYLE_ID_BACKGROUND_COLOR:
    case GENERATED_STYLE_ID_FONT_SIZE:
    case GENERATED_STYLE_ID_TEXT_COLOR:
#if EXACT_TYPOGRAPHY
    case GENERATED_STYLE_ID_WHITE_SPACE:
#endif
        return true;
    default:
        return false;
    }
}

bool linux_host_admit(struct plan *plan, struct slice *error) {
    if (plan->router.some || plan->routes.count || plan_root_settings_required(plan)
        || plan->sources.count || admission_support_needs_data(plan) || plan->mutations.count
        || plan->timers.count || plan->keyframes.count || plan->sequences.count || plan_has_timeouts(plan)
        || plan->module_events.count || plan->tools.count || plan->modules.count || plan->views.count
        || plan->hatches.count || queries_needs_dialogs(plan) || code_any_instruction(plan, needs_host, nullptr)) {
        *error = TEXT("Use local state without routes, dialogs, external calls or a clock in the bitmap host");
        return false;
    }
    EACH (node, plan->nodes) {
        if (node->node_type != GENERATED_NODE_TYPE_VIEW && node->node_type != GENERATED_NODE_TYPE_TEXT) {
            *error = TEXT("Use boxes and text in the bitmap host");
            return false;
        }
    }
    EACH (binding, plan->bindings) {
        if (binding->kind == BINDING_KIND_PROP && property(binding->id))
            continue;
        struct generated_style_id_option style = bindings_row_style_id(*binding);
        if (style.some && drawable(plan, *binding, style.value))
            continue;
        struct generated_prop_id_option prop = generated_prop_id_from_wire(binding->id);
        struct slice name = style.some ? generated_style_id_name(style.value)
                          : binding->kind == BINDING_KIND_PROP && prop.some ? generated_prop_id_name(prop.value)
                          : TEXT("unknown binding");
        *error = format("Remove {} from the bitmap template", name);
        return false;
    }
    return true;
}
