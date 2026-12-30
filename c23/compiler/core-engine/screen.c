// engine/core-engine/src/screen.rs
#include "core-engine.h"

#if !EXACT_CORE_PRODUCT || EXACT_ORIENTATIONLOCK || EXACT_WAKELOCK || CORE_ENGINE_DEVELOPMENT
// screen.rs:12-17
struct screen_shown screen_shown_new(struct slice_list open) {
    return (struct screen_shown){.open = open};
}
#endif

#if !EXACT_CORE_PRODUCT
// screen.rs:22-37
// A dialog and whether it owns input. An alert popover acts as a dialog only while on top.
struct slot_id_bool_pair_option screen_dialog(const struct text_node *row, struct slice_option top) {
    const struct properties_properties *props = &row->properties;
    struct scene_delta_text_option id = properties_properties_string(props, STRING_PROPERTY_ID);
    bool active = top.some && id.some && slice_equal(id.value.value, top.value);
    struct scene_delta_text_option tag = properties_properties_string(props, STRING_PROPERTY_SEMANTIC_TAG);
    bool dialog = tag.some && slice_is(tag.value.value, "dialog");
    struct scene_delta_text_option role = properties_properties_string(props, STRING_PROPERTY_ROLE_TOKENS);
    bool alert = active && role.some && native_tables_is_alertdialog_role(role.value.value);
    if (!dialog && !alert)
        return (struct slot_id_bool_pair_option){};
    return (struct slot_id_bool_pair_option){true, {row->id, active}};
}
#endif

#if !EXACT_CORE_PRODUCT || EXACT_ORIENTATIONLOCK || EXACT_WAKELOCK || CORE_ENGINE_DEVELOPMENT
// screen.rs:44-78
// Whether a node hides itself and its subtree: `display: none`, a `dialog` that is not
// open, or the content of a hidden route entry.
bool core_engine_core_engine_hidden(struct core_engine_core_engine *self, const struct text_node *row,
                                    struct screen_shown *shown) {
    if (row->layout.some && row->layout.value.display == VALUE_DISPLAY_NONE)
        return true;
    const struct properties_properties *props = &row->properties;
    struct scene_delta_text_option tag = properties_properties_string(props, STRING_PROPERTY_SEMANTIC_TAG);
    if (tag.some && slice_is(tag.value.value, "dialog")) {
        struct slice_option id = {};
        struct core_fault error = {};
        bool read = properties_properties_owned(props, STRING_PROPERTY_ID, &id, &error);
        if (!read || !id.some || !slice_list_has(shown->open, id.value))
            return true;
    }
    if (!self->plan->router.some)
        return false;
    struct slice_option key = {};
    struct core_fault error = {};
    if (!properties_properties_owned(props, STRING_PROPERTY_NAVIGATION_KEY, &key, &error) || !key.some)
        return false;
    uint64_t visit = 0;
    if (!slice_u64(key.value, &visit))
        return false;
    if (!shown->routes.some)
        shown->routes = (struct u64_set_option){true, core_engine_core_engine_hidden_entries(self)};
    return u64_set_has(shown->routes.value, visit);
}

// screen.rs:85-134
// The visits whose content is hidden: each off the selected tab, where a tab is
// declared; each under a later full-screen entry; and each under a later entry pushed
// onto its own stack (its modal group) in its outlet and column. A sheet, and a page
// pushed inside it, leave the entries under the sheet shown. The order is the router's,
// tab by tab: an entry's own order is local to its stack on a native host.
struct u64_set core_engine_core_engine_hidden_entries(struct core_engine_core_engine *self) {
    struct u64_set hidden = {};
    if (!self->session.some)
        return hidden;
    struct state_session *session = &self->session.value;
    struct core_route_routes_ref_plan_value_ref_pair_option read = state_session_route(session);
    if (!read.some)
        return hidden;
    struct router_option found = core_route_routes_router(read.value.first, read.value.second);
    if (!found.some)
        return hidden;
    struct router router = found.value;
    // The router supplies the visits. Only the scene projection assigns outlets.
    // A synchronous question can arrive before the changed scene is taken.
    struct helpers_projection_node_numbers_pair live = {};
    const struct helpers_projection *projection = nullptr;
    if (self->view.last.some && !host_publication_dirty(&self->view.status)) {
        projection = &self->view.last.value;
    } else {
        struct core_plan_paint_reader style = state_session_style_reader(session);
        struct slice error = {};
        if (!publication_state_project(&self->view, &style, &live, &error))
            return hidden;
        projection = &live.first;
    }
    const struct route_table *table = checked_table_deref(&read.value.first->tables->table);
    bool tabbed = false;
    EACH (r, table->routes) {
        if (r->tab && slice_equal(r->name, router.tab)) {
            tabbed = true;
            break;
        }
    }
    struct u32_u32_u32_triple_set pushed = {};
    bool fullscreen = false;
    EACH_BACK (tab, router.tabs) {
        if (tabbed && !slice_equal(tab->name, router.tab)) {
            EACH (visit, tab->stack)
                u64_set_add(&hidden, visit->id);
            continue;
        }
        EACH_BACK (visit, tab->stack) {
            struct scene_entry_slice_pair *found_entry =
                u64_scene_entry_slice_pair_map_get(projection->tables.sides.entries, visit->id);
            if (!found_entry)
                continue;
            const struct scene_entry *entry = &found_entry->first;
            struct u32_u32_u32_triple stack = {entry->outlet, entry->column, entry->modal_group};
            if (fullscreen || u32_u32_u32_triple_set_has(pushed, stack))
                u64_set_add(&hidden, visit->id);
            if (entry->presentation == SCENE_PRESENTATION_FULL_SCREEN)
                fullscreen = true;
            else if (entry->presentation == SCENE_PRESENTATION_PUSH)
                u32_u32_u32_triple_set_add(&pushed, stack);
        }
    }
    return hidden;
}
#endif
