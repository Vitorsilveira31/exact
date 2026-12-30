// apple/tool/src/build/hook_selection.rs and apple/tool/src/selection/{keys,bars}.rs
#include "ios-features.h"

static bool stop_propagation(void *, struct slice name, uint64_t) {
    return slice_is(name, "stopPropagation");
}

static bool gamepad(struct slice key) {
    return slice_in(key, "GamepadA", "GamepadB", "GamepadX", "GamepadY", "GamepadLeftShoulder",
                    "GamepadRightShoulder", "GamepadLeftTrigger", "GamepadRightTrigger", "GamepadView",
                    "GamepadMenu", "GamepadLeftThumbstick", "GamepadRightThumbstick", "GamepadDPadUp",
                    "GamepadDPadDown", "GamepadDPadLeft", "GamepadDPadRight");
}

static bool undo(struct slice key) {
    struct slice_list parts = slice_split(slice_ascii_lower(key), TEXT("+"));
    if (!parts.count || !slice_is(parts.at[--parts.count], "z"))
        return false;
    bool command = false;
    EACH (part, parts) {
        if (slice_in(*part, "meta", "cmd", "command"))
            command = true;
        else if (!slice_is(*part, "shift"))
            return false;
    }
    return command;
}

static void shortcuts(struct ios_links *h, struct bindings_row b) {
    h->shortcuts = true;
    struct slice_option keys = native_tables_literal_string(h->plan, b.expr);
    if (!keys.some) {
        h->undo_button = true;
        h->pad_buttons = true;
        return;
    }
    EACH (chord, slice_split_whitespace(keys.value)) {
        h->undo_button |= undo(*chord);
        h->pad_buttons |= gamepad(*chord);
    }
}

static void menu_placement(struct ios_links *h, struct bindings_row b) {
    const struct plan *p = h->plan;
    h->icon_rows |= native_tables_binding_uses_menu_placement(p, b, TEXT("dock"));
    h->accessibility |= native_tables_binding_uses_menu_placement(p, b, TEXT("only"));
    h->selection_actions |= h->field && native_tables_binding_uses_menu_placement(p, b, TEXT("selection"));
    struct slice_option value = native_tables_literal_string(p, b.expr);
    if (!value.some) {
        h->menu_commands = true;
        return;
    }
    EACH (word, slice_split_whitespace(value.value))
        h->menu_commands |= !slice_in(*word, "none", "dock", "status", "selection", "only", "search", "separator");
}

static bool all_tabs(void *, uint32_t) {
    return true;
}

static bool reads_scroll(void *, struct bytecode_instruction op) {
    return op.op == OPCODE_CALL && op.args.at[0] == STDLIB_SCROLL_METRICS;
}

static bool long_pages(const struct plan *p) {
    if (!p->routes.count)
        return false;
    EACH (row, p->regions) {
        if (row->kind != REGION_KIND_EACH)
            continue;
        struct u32_option parent = sites_enclosing_site(p, row->parent, row->arm);
        while (parent.some) {
            struct nodes_row node = plan_node(p, parent.value);
            if ((node.node_type == GENERATED_NODE_TYPE_LIST && !lists_enabled(p, parent.value))
                || node.node_type == GENERATED_NODE_TYPE_SCROLL_VIEW || sites_authored_scroller(p, &node))
                return true;
            parent = sites_enclosing(p, parent.value);
        }
    }
    return false;
}

static void chrome(struct ios_links *h, const struct nodes_row *node) {
    const struct plan *p = h->plan;
    bool key = ios_has_prop(p, node, GENERATED_PROP_ID_NAVIGATION_KEY);
    h->route_grabber |= h->modal_sheets && key && ios_has_prop(p, node, GENERATED_PROP_ID_NAVIGATION_GRABBER);
    h->page_grounds |= h->navigation && key && ios_node_style(p, node, GENERATED_STYLE_ID_BACKGROUND_COLOR);
    struct slice_option role = ios_literal(p, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
    if (ios_has_prop(p, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE))
        h->chrome_readouts |= !role.some || slice_in(role.value, "status");
    if (h->navigation && node->node_type != GENERATED_NODE_TYPE_WEB_VIEW)
        h->nav_chrome |= sites_handles(p, node, EVENT_KIND_NAVIGATE);
    struct slice_option presses = ios_literal(p, node, GENERATED_PROP_ID_RETURN_PRESSES);
    bool primary = presses.some && slice_is(presses.value, "default");
    if (primary || ios_has_prop(p, node, GENERATED_PROP_ID_BUTTON_ROLE)) {
        struct nodes_row current = *node;
        for (;;) {
            struct slice_option tag = ios_literal(p, &current, GENERATED_PROP_ID_SEMANTIC_TAG);
            struct slice_option group = ios_literal(p, &current, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
            h->alert_default |= primary && ((tag.some && slice_is(tag.value, "dialog"))
                                  || (group.some && slice_is(group.value, "alertdialog")));
            h->header_default |= tag.some && slice_is(tag.value, "header");
            if (!current.parent.some)
                break;
            current = plan_node(p, current.parent.value);
        }
    }
}

static void keyboard(struct ios_links *h, struct ios_scan *scan, const struct nodes_row *node) {
    const struct plan *p = h->plan;
    bool key = sites_handles(p, node, EVENT_KIND_KEY);
    if (key) {
        struct slice_option role = ios_literal(p, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE);
        h->field_keys |= !role.some || !slice_is(role.value, "separator");
        h->separator_keys |= (role.some && slice_in(role.value, "separator", "spinbutton"))
            || (!role.some && ios_has_prop(p, node, GENERATED_PROP_ID_ACCESSIBILITY_ROLE));
    }
    if ((key || sites_handles(p, node, EVENT_KIND_KEYUP)) && ios_has_prop(p, node, GENERATED_PROP_ID_TAB_INDEX)) {
        scan->key_box |= node->node_type == GENERATED_NODE_TYPE_VIEW;
        scan->key_canvas |= node->node_type == GENERATED_NODE_TYPE_CANVAS;
    }
}

void ios_feature_routes(struct ios_links *h, struct ios_scan *scan) {
    const struct plan *p = h->plan;
    h->back_history = h->navigation && ios_prop(p, GENERATED_PROP_ID_NAVIGATION_KEY);
    h->route_zoom = h->navigation && ios_prop(p, GENERATED_PROP_ID_NAVIGATION_SOURCE);
    h->shared_elements = h->navigation && select_shared_elements(p);
    h->selected_stop = h->navigation && ios_prop(p, GENERATED_PROP_ID_NAVIGATION_SELECTED_DETENT);
    h->window_split_acceptance = h->navigation && h->development && h->route_split;
    h->native_tab_bar = !h->canvas && predicates_any_native_tab_bar(p, all_tabs, nullptr);
    h->header_search = ios_header_search(p);
    h->key_releases = ios_listens(p, EVENT_KIND_KEYUP);
    h->field_keys = h->key_releases || ios_listens(p, EVENT_KIND_KEYCAPTURE)
        || (ios_listens(p, EVENT_KIND_KEY) && queries_any_command(p, stop_propagation, nullptr));
    h->keyboard_geometry = ios_listens(p, EVENT_KIND_KEYBOARDGEOMETRYCHANGE);
    h->hover = ios_listens(p, EVENT_KIND_HOVER);
    h->access_focus = ios_listens(p, EVENT_KIND_ACCESSIBILITYFOCUSCHANGE);
    h->contexts = h->hrefs && ios_prop(p, GENERATED_PROP_ID_CONTEXT_POPOVER);
    h->bar_menus = ios_prop(p, GENERATED_PROP_ID_POPOVERTARGET) || ios_prop(p, GENERATED_PROP_ID_CONTEXT_POPOVER);
    h->menu_interactions = h->contexts && h->alerts && h->bar_menus;
    h->nav_chrome = (h->navigation && (h->bar_menus || ios_prop(p, GENERATED_PROP_ID_NAVIGATION_BAR)
        || ios_prop(p, GENERATED_PROP_ID_NAVIGATION_SCROLL) || ios_prop(p, GENERATED_PROP_ID_VIEWPORT_FIT)))
        || h->owner.route_bar || ios_uikit_search(p) || h->native_tab_bar || (h->owner.enabled && h->owner.insets.routed);
    bool scroller = false;
    EACH (node, p->nodes) {
        scan->has_lists |= node->node_type == GENERATED_NODE_TYPE_LIST;
        scroller |= node->node_type == GENERATED_NODE_TYPE_SCROLL_VIEW;
        chrome(h, node);
        keyboard(h, scan, node);
        if (node->node_type == GENERATED_NODE_TYPE_SCROLL_VIEW) {
            struct slice_option start = ios_literal(p, node, GENERATED_PROP_ID_SCROLL_START);
            scan->native_props |= start.some && slice_is(start.value, "end");
        }
        if (sites_handles(p, node, EVENT_KIND_CONTEXTMENU))
            h->context_events |= !ios_has_prop(p, node, GENERATED_PROP_ID_CONTEXT_POPOVER);
    }
    EACH (b, p->bindings) {
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_ACCESSIBILITY_KEY_SHORTCUTS))
            shortcuts(h, *b);
        if (bindings_row_is_prop(*b, GENERATED_PROP_ID_MENU_PLACEMENT))
            menu_placement(h, *b);
        if (bindings_row_is_style(*b, GENERATED_STYLE_ID_DIRECTION)
            || bindings_row_is_style(*b, GENERATED_STYLE_ID_FLEX_WRAP)) {
            struct slice_option word = native_tables_literal_string(p, b->expr);
            h->scrolls_left |= !word.some || (bindings_row_is_style(*b, GENERATED_STYLE_ID_DIRECTION)
                                              ? !slice_is(word.value, "ltr") : slice_is(word.value, "wrap-reverse"));
        }
        h->swipe_actions |= swipes_authored_swipe_group(p, *b);
    }
    EACH (locale, p->locales)
        h->scrolls_left |= locale->rtl;
    h->nav_chrome |= h->navigation && h->header_default;
    h->header_default &= h->nav_chrome;
    h->chrome_readouts &= h->nav_chrome;
    h->key_surface = h->field_keys && (scan->key_box || (h->canvas && scan->key_canvas));
    h->shortcuts |= h->menu_commands;
    h->accessibility |= h->hrefs || h->access_focus || scan->role_accessibility || h->swipe_actions
        || core_plan_access_actions(p) || core_plan_access_details(p) || core_plan_speak_as(p)
        || select_text_language(p) || h->separator_keys || h->list_selection || h->alerts || h->atom_press;
    scan->scroll_metrics = code_any_instruction(p, reads_scroll, nullptr);
    h->reports = scan->has_lists || scan->scroll_metrics || select_swipe_toggles(p)
        || ios_listens(p, EVENT_KIND_SCROLL) || ios_listens(p, EVENT_KIND_SCROLLEND)
        || ios_listens(p, EVENT_KIND_SCROLLDRAGSTART) || ios_listens(p, EVENT_KIND_INTERSECT);
    h->row_recycle = h->reports;
    h->later_rows = !h->development && long_pages(p);
    bool material = h->material && scan->material_container;
    h->moving_mounts = h->navigation || h->alerts || h->sdui || (scroller && h->reports)
        || ((scroller || scan->has_lists) && (ios_prop(p, GENERATED_PROP_ID_REORDER_GROUP) || h->moving_mounts))
        || (material && h->row_recycle);
    h->ordered_materials = material && h->moving_mounts;
    h->recycled_glass_groups = h->ordered_materials && h->row_recycle && ios_prop(p, GENERATED_PROP_ID_GLASS_GROUP);
}
