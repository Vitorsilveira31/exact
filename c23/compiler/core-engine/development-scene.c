// engine/core-engine/src/development/{mod,named}.rs and scene/src/producer.rs
#include "development-scene.h"
#include "development-menus.h"
#include "publisher.h"

#if EXACT_ENGINE_DEVELOPMENT
bool dev_walked(struct state_session *session, struct publication_state *view, const struct dev_state *dev,
                struct scene_tables *out, struct slice *error) {
    if (dev && dev->list_error.some) {
        *error = dev->list_error.value;
        return false;
    }
    struct core_plan_paint_reader style = state_session_style_reader(session);
    struct helpers_projection_node_numbers_pair projected = {};
    TRY(publication_state_project(view, &style, &projected, error));
#if !EXACT_NATIVE
    publisher_mark_input_stamp(&view->scene);
#endif
    *out = projected.first.tables;
    return true;
}

bool dev_walk(struct core_engine_core_engine *self, struct scene_tables_option *out, struct slice *error) {
    *out = (struct scene_tables_option){};
    if (!self->session.some)
        return true;
    struct scene_tables tables = {};
    TRY(dev_walked(&self->session.value, &self->view, self->inspect.dev, &tables, error));
    // Inspection hides secure text while the editing host still receives the original.
    if (slice_size_map_has(boot_admitted_used(&self->admitted), TEXT("prop.type"))) {
        EACH(item, tables.items) {
            if (item->node.kind != SCENE_KIND_FIELD)
                continue;
            uint32_t node = item->node.node;
            struct scene_text_slice_pair *text = u64_scene_text_slice_pair_map_get(tables.sides.texts, node);
            if (text && text->second.length && core_engine_core_engine_secure_node(self, node))
                text->second = MASKED;
        }
    }
    *out = (struct scene_tables_option){true, tables};
    return true;
}

void dev_hide_names(struct core_engine_core_engine *self, struct scene_tables *tables) {
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct u32_set visible = {};
    // Children follow parents. Walking backwards lets a visible child name a hidden parent.
    EACH_BACK(item, tables->items) {
        uint32_t node = item->node.node;
        struct slot_id_option id = reader_projection_resolve(&reader, node);
        bool hidden = id.some && dev_unseen(self, &reader, id.value);
        bool shows = !hidden;
        if (hidden) {
            EACH(child, item->children) {
                if (u32_set_has(visible, *child)) {
                    shows = true;
                    break;
                }
            }
        }
        if (shows) {
            u32_set_add(&visible, node);
            if (hidden) {
                u64_scene_label_slice_pair_map_remove(&tables->sides.labels, node, nullptr);
                u64_scene_text_slice_pair_map_remove(&tables->sides.texts, node, nullptr);
            }
        } else {
            bool fresh;
            struct scene_authored_slice_pair *role =
                u64_scene_authored_slice_pair_map_entry(&tables->sides.roles, node, &fresh);
            if (fresh)
                role->first.node = node;
            role->first.state |= STATE_HIDDEN;
        }
    }
}

#if !EXACT_NATIVE
// Portable visit numbers span every stack. Only the selected stack owns outlets.
static void filter_entries(struct state_session *session, struct scene_tables *tables, struct u32_list *inactive) {
    struct core_route_routes_ref_plan_value_ref_pair_option route = state_session_route(session);
    if (!route.some)
        return;
    struct core_route_routes *routes = route.value.first;
    struct router_option found = core_route_routes_router(routes, route.value.second);
    if (!found.some)
        return;
    struct router router = found.value;
    bool declared = false;
    EACH(row, routes->tables->table.table.routes) {
        if (row->tab && slice_equal(row->name, router.tab)) {
            declared = true;
            break;
        }
    }
    if (!declared)
        return;
    uint32_t begin = 0, end = 0;
    EACH(tab, router.tabs) {
        end += tab->stack.count;
        if (slice_equal(tab->name, router.tab))
            break;
        begin = end;
    }
    if (begin == end)
        return;
    struct u64_scene_entry_slice_pair_map *entries = &tables->sides.entries;
    uint32_t count = 0;
    EACH(row, *entries) {
        const struct scene_entry *entry = &row->value.first;
        uint32_t order = scene_entry_stack_order(entry);
        if (order >= begin && order < end)
            entries->at[count++] = *row;
        else if (entry->node)
            PUSH(inactive, entry->node);
    }
    entries->count = count;
}
#endif

bool dev_read_scene(struct core_engine_core_engine *self, struct snapshot_snapshot *out, struct slice *error) {
    struct scene_tables_option tables = {};
    TRY(dev_walk(self, &tables, error));
    if (!tables.some) {
        *error = TEXT("open the app before reading the screen");
        return false;
    }
    dev_hide_names(self, &tables.value);
    struct u32_list inactive = {};
#if !EXACT_NATIVE
    filter_entries(&self->session.value, &tables.value, &inactive);
#endif
    struct producer reader = {};
    struct scene_revision_option revision = {};
    TRY(producer_new(1, 1, &reader, error));
    TRY(producer_walked(&reader, tables.value, &revision, error));
    *out = *producer_snapshot(&reader);
    EACH(node, inactive)
        u32_set_add(&out->covered, *node);
    return true;
}

bool dev_read_scene_raw(struct core_engine_core_engine *self, struct snapshot_snapshot *out, struct slice *error) {
    struct scene_tables_option tables = {};
    TRY(dev_walk(self, &tables, error));
    if (!tables.some) {
        *error = TEXT("open the app before reading the screen");
        return false;
    }
    struct producer reader = {};
    struct scene_revision_option revision = {};
    TRY(producer_new(1, 1, &reader, error));
    TRY(producer_walked(&reader, tables.value, &revision, error));
    *out = *producer_snapshot(&reader);
    return true;
}
#endif
