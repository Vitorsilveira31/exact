// engine/core-plan/src/translate.rs
#include "core-plan.h"

// The derived Debug text of a layout refusal key.
static struct slice scene_layout_refusal_text(enum layout_refusal_key key) {
    switch (key) {
    case LAYOUT_REFUSAL_KEY_GRID_TRACK_LIMIT:
        return TEXT("GridTrackLimit");
    case LAYOUT_REFUSAL_KEY_WRITING_MODE:
        return TEXT("WritingMode");
    case LAYOUT_REFUSAL_KEY_UNLINKED_FLEX:
        return TEXT("UnlinkedFlex");
    case LAYOUT_REFUSAL_KEY_UNLINKED_GRID:
        return TEXT("UnlinkedGrid");
    case LAYOUT_REFUSAL_KEY_UNLINKED_INLINE:
        return TEXT("UnlinkedInline");
    case LAYOUT_REFUSAL_KEY_UNLINKED_COLUMNS:
        return TEXT("UnlinkedColumns");
    case LAYOUT_REFUSAL_KEY_UNLINKED_SOLVER:
        return TEXT("UnlinkedSolver");
    case LAYOUT_REFUSAL_KEY_SPACE:
        return TEXT("Space");
    case LAYOUT_REFUSAL_KEY_FRAGMENTATION:
        return TEXT("Fragmentation");
    case LAYOUT_REFUSAL_KEY_LENGTH:
        return TEXT("Length");
    case LAYOUT_REFUSAL_KEY_LEAF:
        return TEXT("Leaf");
    case LAYOUT_REFUSAL_KEY_NODE:
        return TEXT("Node");
    case LAYOUT_REFUSAL_KEY_FONT_RANGE:
        return TEXT("FontRange");
    case LAYOUT_REFUSAL_KEY_REVERSE_SCROLL:
        return TEXT("ReverseScroll");
#if EXACT_LAYOUT_DIAGNOSTICS
    case LAYOUT_REFUSAL_KEY_UNSTABLE_INSETS:
        return TEXT("UnstableInsets");
#endif
    }
    UNREACHABLE("layout refusal key");
}

// The derived Debug text of a CoreFault.
static struct slice scene_fault_text(struct core_fault fault) {
    switch (fault.kind) {
    case CORE_FAULT_DIV_BY_ZERO:
        return TEXT("DivByZero");
    case CORE_FAULT_CYCLE_DETECTED:
        return TEXT("CycleDetected");
    case CORE_FAULT_INVALID_PHASE:
        return TEXT("InvalidPhase");
    case CORE_FAULT_STEP_BUDGET_EXCEEDED:
        return TEXT("StepBudgetExceeded");
    case CORE_FAULT_DEPTH_BUDGET_EXCEEDED:
        return TEXT("DepthBudgetExceeded");
    case CORE_FAULT_TYPE_MISMATCH:
        return TEXT("TypeMismatch");
    case CORE_FAULT_OUT_OF_BOUNDS:
        return TEXT("OutOfBounds");
    case CORE_FAULT_ALLOCATION_REFUSED:
        return TEXT("AllocationRefused");
    case CORE_FAULT_RESOURCE_EXHAUSTED:
        return TEXT("ResourceExhausted");
    case CORE_FAULT_INVALID_PLAN:
        return TEXT("InvalidPlan");
    case CORE_FAULT_MALFORMED_RECORD:
        return TEXT("MalformedRecord");
    case CORE_FAULT_MALFORMED_STYLE:
        return TEXT("MalformedStyle");
    case CORE_FAULT_INTEGER_OVERFLOW:
        return TEXT("IntegerOverflow");
    case CORE_FAULT_STALE_SLOT:
        return TEXT("StaleSlot");
    case CORE_FAULT_STALE_BASE:
        return TEXT("StaleBase");
    case CORE_FAULT_BUDGET_EXCEEDED:
        return TEXT("BudgetExceeded");
    case CORE_FAULT_STALE_SCOPE:
        return TEXT("StaleScope");
    case CORE_FAULT_SENDS_WAITING:
        return TEXT("SendsWaiting");
    case CORE_FAULT_LAYOUT_REFUSED:
        return format("LayoutRefused({})", scene_layout_refusal_text(fault.layout_refused));
    }
    UNREACHABLE("core fault");
}

// Whether a node of `nodes` has the node `id` as its parent.
static bool scene_has_child(const struct plan *p, struct u32_list nodes, uint32_t id) {
    EACH (other, nodes) {
        struct nodes_row node = plan_node(p, *other);
        if (node.parent.some && node.parent.value == id)
            return true;
    }
    return false;
}

// translate.rs:357-362
struct value_style_value_option translate_linked_literal(const struct plan *p, struct bindings_row b,
                                                         struct core_plan_links links) {
    struct computed_declaration_option declaration = translate_linked_declaration(p, b, links);
    if (declaration.some && declaration.value.kind == COMPUTED_DECLARATION_SET)
        return (struct value_style_value_option){true, declaration.value.set};
    return (struct value_style_value_option){};
}

// translate.rs:365-378
struct computed_declaration_option translate_linked_declaration(const struct plan *p, struct bindings_row b,
                                                                struct core_plan_links links) {
    if (b.kind != BINDING_KIND_STYLE)
        return (struct computed_declaration_option){};
    struct support_lower_option rule = columns_rule_of(b, nullptr);
    if (!rule.some || rule.value.kind != SUPPORT_LOWER_STYLE)
        return (struct computed_declaration_option){};
    struct code_value_option v = code_scan_scalar(plan_code_at(p, b.expr));
    if (!v.some)
        return (struct computed_declaration_option){};
    struct translate_binding_option bound = translate_binding(STYLED, p, b, rule.value, v.value, links);
    if (!bound.some)
        return (struct computed_declaration_option){};
    switch (bound.value.kind) {
    case TRANSLATE_BINDING_LINKED:
        return (struct computed_declaration_option){
            true, {.kind = COMPUTED_DECLARATION_SET, .set = bound.value.linked.second}};
    case TRANSLATE_BINDING_CLEAR:
        return (struct computed_declaration_option){true, {.kind = COMPUTED_DECLARATION_CLEAR}};
    default:
        return (struct computed_declaration_option){};
    }
}

// translate.rs:403-517
bool translate_scene(const struct plan *p, struct constraints space,
                     struct support_lower_option (*lookup)(void *context, struct slice), void *context,
                     struct core_plan_links links, bool defer_properties, struct u32_list nodes,
                     struct launch_scene *out, struct slice *error) {
    struct u32_list indices = {};
    for (uint32_t i = 0; i < p->nodes.count; i++)
        PUSH(&indices, 0);
    struct launch_scene launch = launch_scene_new(space);
    bool fixed = core_plan_links_measures_fixed(&links, p);
    for (uint32_t index = 0; index < nodes.count; index++) {
        uint32_t id = nodes.at[index];
        struct nodes_row n = plan_node(p, id);
        struct slice key = style_selection_ordinal(TEXT("node"), NODES, n.node_type);
        struct support_lower_option found = lookup(context, key);
        enum layout_kind base_kind;
        if (found.some && found.value.kind == SUPPORT_LOWER_NODE) {
            base_kind = found.value.node;
        } else if (links.property_mask & LINKS_CONTROLS) {
            base_kind = LAYOUT_KIND_CONTAINER;
        } else if (links.columns && links.columns->authored) {
            struct support_lower_option node = support_node(n.node_type);
            base_kind =
                node.some && node.value.kind == SUPPORT_LOWER_NODE ? node.value.node : LAYOUT_KIND_CONTAINER;
        } else {
            *error = key;
            return false;
        }
        indices.at[id] = index;
        struct u32_option parent = {};
        if (n.parent.some)
            parent = (struct u32_option){true, indices.at[n.parent.value]};
        struct str_id_option text = {};
        struct style_rule_list rules = {};
        PUSH(&rules, style_rule_initial_content_box());
        tags_defaults(false, p, &n, &rules);
        if (fixed && tags_contains_fixed(p, &n))
            tags_implied(&rules, STYLE_PROP_ID_FIXED_CONTAINER,
                         (struct value_style_value){VALUE_STYLE_VALUE_KEYWORD, .keyword = 1});
        EACH (b, sites_node_bindings(p, &n)) {
            if (defer_properties || buttons_implicit_control_size(*b))
                continue;
            struct slice binding_key = style_selection_binding_name(*b);
            struct code_scan scan = {};
            struct code_value v = {};
            struct expression_error expression = {};
            if (!code_scan_literal(&scan, plan_code_at(p, b->expr), &v, &expression)) {
                if (expression.kind == EXPRESSION_ERROR_OPCODE) {
                    struct builder message = {};
                    put(&message, TEXT("translation lacks opcode."));
                    opcode_debug(&message, expression.opcode);
                    *error = built(&message);
                } else {
                    *error = format("invalid literal expression for {}", binding_key);
                }
                return false;
            }
            struct translate_binding_option bound = {};
            struct support_lower_option rule = lookup(context, binding_key);
            if (rule.some)
                bound = translate_binding(UINT32_MAX, p, *b, rule.value, v, links);
            if (!bound.some
                && ((links.property_mask & LINKS_CONTROLS) || (links.columns && links.columns->authored)))
                bound = (struct translate_binding_option){true, {.kind = TRANSLATE_BINDING_NO_LAYOUT}};
            if (!bound.some) {
                *error = binding_key;
                return false;
            }
            switch (bound.value.kind) {
            case TRANSLATE_BINDING_NO_LAYOUT:
            case TRANSLATE_BINDING_PAINT:
                break;
            case TRANSLATE_BINDING_CLEAR:
                RETAIN(r, &rules, !style_prop_id_equal(r->property, bound.value.clear));
                break;
            case TRANSLATE_BINDING_TEXT:
                text = (struct str_id_option){true, bound.value.text};
                break;
            case TRANSLATE_BINDING_STYLE:
            case TRANSLATE_BINDING_LINKED: {
                bool linked = bound.value.kind == TRANSLATE_BINDING_LINKED;
                struct style_prop_id property = linked ? bound.value.linked.first : bound.value.style.id;
                struct value_style_value value = linked ? bound.value.linked.second : bound.value.style.value;
                PUSH(&rules, ((struct style_rule){.selector = {},
                                                  .specificity = 0,
                                                  .order = rules.count,
                                                  .property = property,
                                                  .operand = style_operand_binding(value, b->written)}));
                break;
            }
            }
        }
        if (links.property_mask & LISTS)
            cells_rules(p, id, &links, &rules);
        enum layout_kind kind = base_kind;
        struct layout_kind_option special = sites_progress(p, &n);
        if (!special.some)
            special = sites_form_control(p, &n);
        if (!special.some)
            special = sites_view_kind(p, &n);
        if (special.some) {
            kind = special.value;
        } else if (base_kind == LAYOUT_KIND_TEXT && (links.property_mask & LINKS_CONTROLS)
                   && scene_has_child(p, nodes, id)
                   && !(sites_literal_prop(p, &n, GENERATED_PROP_ID_SEMANTIC_TAG).some
                        && slice_is(
                            plan_str(p, sites_literal_prop(p, &n, GENERATED_PROP_ID_SEMANTIC_TAG).value),
                            "time"))) {
            kind = LAYOUT_KIND_CONTAINER;
        } else if (base_kind == LAYOUT_KIND_TEXT && !text.some) {
            kind = LAYOUT_KIND_ABSENT_TEXT;
        } else if (sites_button(p, &n)) {
            kind = LAYOUT_KIND_BUTTON;
        } else if (sites_button_box(p, &n)) {
            kind = LAYOUT_KIND_BUTTON_BOX;
        }
        struct slice text_slice = text.some ? plan_str(p, text.value) : (struct slice){};
        struct core_fault fault = {};
        if (!launch_scene_push(&launch, kind, parent, text_slice, rules, &fault)) {
            *error = format("style: {}", scene_fault_text(fault));
            return false;
        }
    }
    struct core_fault fault = {};
    if (!launch_scene_check(launch, out, &fault)) {
        *error = format("core descriptor: {}", scene_fault_text(fault));
        return false;
    }
    return true;
}

// translate.rs:519-532
struct plan_value translate_resolve_theme_literal(const struct plan *plan, struct bindings_row binding,
                                                  const struct core_plan_links *links,
                                                  struct plan_value value) {
    if (!links->theme.some)
        return value;
    if (value.kind == PLAN_VALUE_STR && theme_follows_accent(links, plan, value.str))
        return value;
    struct properties_field field = {.kind = PROPERTIES_FIELD_HOST_STYLE, .host_style = binding.id};
    return links->theme.value.themed(plan, (struct u32_list){}, field, value);
}

// translate.rs:535-537
struct u32_list translate_mount_order(const struct plan *p, struct region_links_option regions) {
    return translate_schedule(p, regions).first;
}

// translate.rs:541-553
struct u32_list_u32_size_pair_option_pair translate_schedule(const struct plan *p,
                                                             struct region_links_option regions) {
    struct schedule_interval_u32_option span = {};
    if (regions.some)
        span = regions.value.interval(p);
    struct u32_u32_option_u32_triple_list nodes = {};
    for (uint32_t i = 0; i < p->nodes.count; i++) {
        const struct nodes_row *n = &p->nodes.at[i];
        if (!n->arm.some)
            PUSH(&nodes, ((struct u32_u32_option_u32_triple){i, n->parent, n->order}));
    }
    return schedule(nodes, span);
}
