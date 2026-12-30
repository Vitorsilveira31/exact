// apple/tool/src/build/window_hooks.rs, owner_policy
#include "ios-links.h"
#include "../apple/apple.h"

static bool measure(void *, struct bytecode_instruction instruction) {
    return instruction.op == OPCODE_CALL && instruction.args.at[0] == STDLIB_SCROLL_METRICS;
}

static bool read_style(void *context, uint16_t id, struct plan_code, struct slice text) {
    struct ios_owner *o = context;
    o->bar_width |= env_reads_bar_inset(text);
    o->controller_margins |= id == GENERATED_STYLE_ID_SAFE_AREA && slice_starts(text, TEXT("controller "));
    o->view_geometry |= slice_equal(text, READABLE_ROW_INSET) ||
                        ((slice_contains(text, TEXT("--exact-layout-margins-")) ||
                          slice_contains(text, TEXT("--exact-readable-content-"))) && env_reads_local_region(text));
    EACH (region, REGION_ALL)
        o->document_regions |= slice_contains(text, region_prefix(*region));
    return false;
}

static void smooth_reveals(const struct plan *plan, struct ios_owner *o) {
    if (!slice_list_has(plan->strings, TEXT("smooth")))
        return;
    EACH (action, plan->actions) {
        bool smooth = false;
        struct slice options[3] = {};
        EACH (step, bytecode_instructions_of(plan_code_at(plan, action->body))) {
            if (!step->ok)
                continue;
            struct bytecode_instruction ins = step->value;
            struct slice word = {};
            if (ins.op == OPCODE_STR) {
                word = plan_str(plan, (struct str_id){(uint32_t)ins.args.at[0]});
                smooth |= slice_is(word, "smooth");
            } else if (ins.op == OPCODE_STORE_SLOT) {
                smooth = false;
            } else if (ins.op == OPCODE_COMMAND) {
                struct slice name = plan_str(plan, (struct str_id){(uint32_t)ins.args.at[0]});
                if (slice_is(name, "scrollIntoView")) {
                    o->smooth_end |= ins.args.at[1] == 4 && slice_is(options[0], "end")
                                     && slice_is(options[2], "smooth");
                    o->smooth_row |= ins.args.at[1] == 7 && smooth;
                }
                smooth = false;
            }
            options[0] = options[1];
            options[1] = options[2];
            options[2] = word;
        }
    }
}

static bool has_fitted_route(const struct plan *plan) {
    EACH (route, plan->routes)
        if (slice_list_has(plan_sheet_stops(plan, route), TEXT("fit-content")))
            return true;
    return false;
}

struct ios_owner ios_owner_policy(const struct plan *plan) {
    struct inset_readers insets = inset_readers(plan);
    struct ios_owner o = {
        .insets = {insets.routed, insets.controller, insets.regions, insets.padding, insets.scroll_credit,
                   insets.dynamic_padding, insets.reserved, insets.keyboard},
        .document_regions = insets.regions,
        .inspector = plan->route_inspectors.count && plan->route_splits.count,
        .chain = geometry_hierarchy(plan),
        .element_scroll = select_list_reveals(plan),
        .scroll_completion = select_swipe_toggles(plan),
        .scroll_geometry = geometry_reads_resource(plan, TEXT("exactGeometry"), TEXTS(TEXT("scroll")))
                           || code_any_instruction(plan, measure, nullptr),
    };
    EACH (row, plan->resources) {
        o.view_geometry |= geometry_measurement_fields(plan, row, TEXT("observations")) != 0;
        o.bar_width |= geometry_wants(plan, row, TEXT("observations"), TEXT("bar"));
        o.vertical_bar |= geometry_wants(plan, row, TEXT("chrome"), TEXT("verticalBarEdge"));
        o.sidebar |= geometry_wants(plan, row, TEXT("chrome"), TEXT("sidebarAvailable"));
        o.keyboard_tracking |= geometry_wants(plan, row, TEXT("keyboard"), TEXT("near"))
                               || geometry_wants(plan, row, TEXT("keyboard"), TEXT("away"));
        o.keyboard_guide |= geometry_wants_guide(plan, row);
    }
    inset_readers_style_reads(plan, read_style, &o);
    bool widget_seen = false, safe_area = false;
    struct slice_option widget = {};
    EACH (b, plan->bindings) {
        if (b->kind == BINDING_KIND_STYLE) {
            safe_area |= b->id == GENERATED_STYLE_ID_SAFE_AREA;
            o.scroll_indicators |= b->id == GENERATED_STYLE_ID_SCROLLBAR_WIDTH;
            continue;
        }
        EACH (prop, SCROLL_PROPERTIES)
            o.scroll_policy |= b->id == *prop;
        EACH (prop, MARGIN_PROPERTIES)
            o.view_margins |= b->id == *prop;
        if (b->id == GENERATED_PROP_ID_INTERACTIVE_WIDGET && !widget_seen) {
            widget_seen = true;
            widget = native_tables_literal_string(plan, b->expr);
        }
        if (b->id == GENERATED_PROP_ID_HATCH || b->id == GENERATED_PROP_ID_TOOLBAR_PLACEMENT) {
            struct slice_option value = native_tables_literal_string(plan, b->expr);
            if (value.some && b->id == GENERATED_PROP_ID_HATCH) {
                o.arrangement |= insets.routed && slice_is(value.value, "arranged-panes");
                o.route_bar |= insets.routed && slice_is(value.value, "navigation-bar");
                o.edge_bar |= plan->router.some && slice_is(value.value, "scroll-edge-bar");
            } else if (value.some)
                o.search_controls |= slice_is(value.value, "search");
        }
    }
    EACH (handler, plan->handlers) {
        o.scroll_changes |= handler->event == EVENT_KIND_SCROLL;
        o.scroll_completion |= handler->event == EVENT_KIND_SCROLLEND;
        o.scroll_drag_start |= handler->event == EVENT_KIND_SCROLLDRAGSTART;
    }
    EACH (listener, native_tables_listeners(plan, EVENT_KIND_REORDERDROP))
        o.section_reorder |= lists_is_grouped(plan, &listener->second);
    o.scroll_content_inset = core_plan_binds_property(plan, GENERATED_PROP_ID_SCROLL_CONTENT_INSET);
    o.controller_margins |= core_plan_binds_property(plan, GENERATED_PROP_ID_RESPECTS_SYSTEM_MINIMUM_LAYOUT_MARGINS);
    o.reorder_credit = insets.scroll_credit && core_plan_binds_property(plan, GENERATED_PROP_ID_REORDER_FOR);
    bool keyboard = state_geometry_geometry_keyboard(plan);
    bool owner = o.inspector || (insets.routed && (safe_area || ios_uikit_search(plan)));
    o.search_detail = owner && core_plan_binds_property(plan, GENERATED_PROP_ID_SEARCH_RESULTS_PLACEMENT);
    o.owner_keyboard = owner || keyboard;
    o.keep_height = owner || (insets.routed && keyboard)
                    || (widget.some && slice_in(widget.value, "overlays-content", "resizes-visual"));
    o.enabled = o.chain || o.bar_width || o.vertical_bar || o.sidebar || o.arrangement || widget.some
                || insets.controller || o.owner_keyboard || plan_pane_slots(plan).count || has_fitted_route(plan);
    EACH (split, plan->route_splits)
        o.enabled |= split->max_pane > split->min_pane;
    smooth_reveals(plan, &o);
    return o;
}
