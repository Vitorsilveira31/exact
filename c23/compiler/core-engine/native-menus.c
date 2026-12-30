// engine/core-engine/src/native_menus.rs
#include "core-engine.h"

static bool menus_points_to(const struct properties_properties *props, const struct scene_delta_text *name);
static bool menus_opens_dialog(const struct properties_properties *props);
static bool menus_names_section(const struct reader_projection *reader, uint32_t section, uint32_t text);

// The column of `props` under `key`, or null when the node has no columns or none under that key.
static const struct columns_value *menus_column(const struct properties_properties *props, uint16_t key) {
    struct set *columns = properties_properties_carried(props);
    return columns ? columns->get(columns->self, key) : nullptr;
}

static bool menus_is_str(const struct columns_value *value) {
    return value && value->kind == COLUMNS_VALUE_STR;
}

// The row of the node `node`, or none when it is not mounted.
static struct text_node_option menus_row(const struct reader_projection *reader, uint32_t node) {
    struct slot_id_option id = reader_projection_resolve(reader, node);
    return id.some ? reader_projection_get(reader, id.value) : (struct text_node_option){};
}

static bool menus_refuse(struct slice *error) {
    *error = POPOVER_ERR;
    return false;
}

// The role of the node `id` in the scene's side table, or 0 when it has none.
static uint32_t menus_role(const struct scene_sides *sides, uint32_t id) {
    const struct scene_authored_slice_pair *row = u64_scene_authored_slice_pair_map_get(sides->roles, id);
    return row ? row->first.role : 0;
}

// Whether the root `id` is a popover that `props` opens.
static bool menus_points_at(const struct dialogs *self, uint32_t id,
                            const struct properties_properties *props) {
    const struct dialog_root *root = u32_dialog_root_map_get(self->roots, id);
    return root && root->id.some && menus_points_to(props, &root->id.value);
}

static void menus_add(struct u32_option_slice_u32_option_map_map *menus, struct u32_option at,
                      const struct scene_delta_text *name, uint32_t node) {
    struct slice_u32_option_map *inner = u32_option_slice_u32_option_map_map_entry(menus, at, nullptr);
    bool fresh = false;
    struct u32_option *menu = slice_u32_option_map_entry(inner, name->value, &fresh);
    // A name that two menus of one node share leads to no menu.
    *menu = fresh ? (struct u32_option){true, node} : (struct u32_option){};
}

#if EXACT_NATIVE
// native_menus.rs:24-27
struct u32_option_option menus_find(struct u32_option_slice_u32_option_map_map menus, struct u32_option at,
                                    const struct scene_delta_text *name) {
    const struct slice_u32_option_map *inner = u32_option_slice_u32_option_map_map_get(menus, at);
    if (!inner)
        return (struct u32_option_option){};
    const struct u32_option *menu = slice_u32_option_map_get(*inner, name->value);
    return menu ? (struct u32_option_option){true, *menu} : (struct u32_option_option){};
}

// native_menus.rs:29-42
struct u32_option menus_route(const struct reader_projection *reader, uint32_t node) {
    struct slot_id_option id = reader_projection_resolve(reader, node);
    if (!id.some)
        return (struct u32_option){};
    for (;;) {
        struct text_node_option row = reader_projection_get(reader, id.value);
        if (!row.some)
            return (struct u32_option){};
        if (properties_properties_string(&row.value.properties, STRING_PROPERTY_NAVIGATION_KEY).some)
            return (struct u32_option){true, row.value.number};
        if (!row.value.layout.some || !row.value.layout.value.parent.some)
            return (struct u32_option){};
        id = row.value.layout.value.parent;
    }
}

// native_menus.rs:44-47
struct u32_option menus_parent(const struct reader_projection *reader, uint32_t node) {
    struct slot_id_option id = reader_projection_resolve(reader, node);
    if (!id.some)
        return (struct u32_option){};
    struct text_node_option row = reader_projection_get(reader, id.value);
    if (!row.some || !row.value.layout.some || !row.value.layout.value.parent.some)
        return (struct u32_option){};
    struct text_node_option around = reader_projection_get(reader, row.value.layout.value.parent.value);
    return around.some ? (struct u32_option){true, around.value.number} : (struct u32_option){};
}

// native_menus.rs:49-55
struct scene_delta_text_option menus_context_id(const struct properties_properties *props) {
    const struct columns_value *name = menus_column(props, GENERATED_PROP_ID_CONTEXT_POPOVER);
    if (!menus_is_str(name) || name->str.value.length == 0)
        return (struct scene_delta_text_option){};
    return (struct scene_delta_text_option){true, name->str};
}

// native_menus.rs:57-62
static bool menus_points_to(const struct properties_properties *props, const struct scene_delta_text *name) {
    const struct columns_value *target = menus_column(props, GENERATED_PROP_ID_POPOVERTARGET);
    return !menus_column(props, GENERATED_PROP_ID_COMMANDFOR) && menus_is_str(target)
           && scene_delta_text_equal(&target->str, name);
}

// native_menus.rs:64-72
static bool menus_opens_dialog(const struct properties_properties *props) {
    const struct columns_value *command = menus_column(props, GENERATED_PROP_ID_COMMAND);
    return menus_column(props, GENERATED_PROP_ID_COMMANDFOR)
           && !menus_column(props, GENERATED_PROP_ID_POPOVERTARGET)
           && !menus_column(props, GENERATED_PROP_ID_POPOVERTARGETACTION) && menus_is_str(command)
           && native_tables_is_show_modal_command(command->str.value);
}

// native_menus.rs:75-85
// A section holds no text but the one its `aria-labelledby` names.
static bool menus_names_section(const struct reader_projection *reader, uint32_t section, uint32_t text) {
    struct text_node_option section_row = menus_row(reader, section);
    struct text_node_option text_row = menus_row(reader, text);
    if (!section_row.some || !text_row.some)
        return false;
    struct slice_option name =
        carried_owned_text(&section_row.value.properties, GENERATED_PROP_ID_ACCESSIBILITY_LABELLED_BY);
    if (!name.some)
        return false;
    struct scene_delta_text_option id =
        properties_properties_string(&text_row.value.properties, STRING_PROPERTY_ID);
    return id.some && slice_equal(id.value.value, name.value);
}

// native_menus.rs:88-98
// UIKit's order for the rows of the menu this trigger opens.
uint32_t menus_menu_order(const struct properties_properties *props) {
    const struct columns_value *order = menus_column(props, GENERATED_PROP_ID_MENU_ORDER);
    if (!menus_is_str(order))
        return 0;
    if (slice_is(order->str.value, "fixed"))
        return 1;
    if (slice_is(order->str.value, "priority"))
        return 2;
    return 0;
}
#endif

// A pressed row that closes its menu: the menu, the row and the row's properties.
struct menus_closing {
    uint32_t node;
    uint32_t child;
    const struct properties_properties *props;
};
LIST(menus_closing_list, struct menus_closing);

#if EXACT_NATIVE
// native_menus.rs:101-298
bool dialogs_menus(const struct dialogs *self, const struct reader_projection *reader,
                   const struct scene_sides *sides,
                   bool (*item_at)(void *context, uint32_t, const struct scene_item **out,
                                   struct slice *error),
                   void *context, struct menus_menus *out, struct slice *error) {
    struct menus_menus result = {};
    struct u32_set menus = {};
    // Each submenu, with a menu that opens it.
    struct u32_u32_pair_list submenus = {};
    struct menus_closing_list closing = {};
    EACH (e, self->roots) {
        uint32_t node = e->key;
        const struct dialog_root *root = &e->value;
        if (!native_tables_uikit_refuses_popover_root(root->popover, root->kind != 3))
            continue;
        if (!root->id.some)
            return menus_refuse(error);
        const struct scene_delta_text *name = &root->id.value;
        const struct properties_properties_bool_pair *root_part =
            u32_properties_properties_bool_pair_map_get(self->parts, node);
        if (!root_part)
            return menus_refuse(error);
        const struct properties_properties *props = &root_part->first;
        struct scene_delta_text_option role =
            properties_properties_string(props, STRING_PROPERTY_ROLE_TOKENS);
        const struct columns_value *mode = menus_column(props, GENERATED_PROP_ID_POPOVER);
        if (name->value.length != 0 && (!role.some || native_tables_uikit_panel_role(role.value.value))
            && menus_is_str(mode) && native_tables_uikit_panel_mode(mode->str.value)) {
            u32_set_add(&result.panels, node);
            continue;
        }
        if (!UIKIT_BAR_MENUS || name->value.length == 0 || !(role.some && slice_is(role.value.value, "menu"))
            || !(menus_is_str(mode) && slice_is(mode->str.value, "auto")))
            return menus_refuse(error);
        u32_set_add(&menus, node);
        const struct scene_item *item = nullptr;
        if (!item_at(context, node, &item, error))
            return false;
        struct u32_list children = item->children;
        // A section adds its rows to the menu. Its text is the title.
        struct u32_list rows = {};
        EACH (c, children) {
            uint32_t child = *c;
            if (menus_role(sides, child) != SCENE_ROLE_GROUP) {
                PUSH(&rows, child);
                continue;
            }
            const struct scene_item *section = nullptr;
            if (!item_at(context, child, &section, error))
                return false;
            struct u32_list section_rows = section->children;
            EACH (r, section_rows) {
                uint32_t row = *r;
                const struct scene_item *row_item = nullptr;
                if (!item_at(context, row, &row_item, error))
                    return false;
                if (row_item->node.kind != SCENE_KIND_TEXT)
                    PUSH(&rows, row);
                else if (!menus_names_section(reader, child, row))
                    return menus_refuse(error);
            }
        }
        EACH (r, rows) {
            uint32_t child = *r;
            if (u32_dialog_root_map_has(self->roots, child)
                || menus_role(sides, child) == SCENE_ROLE_SEPARATOR)
                continue;
            const struct properties_properties_bool_pair *child_part =
                u32_properties_properties_bool_pair_map_get(self->parts, child);
            if (!child_part)
                return menus_refuse(error);
            const struct properties_properties *child_props = &child_part->first;
            bool pressed = child_part->second;
            const struct scene_item *child_item = nullptr;
            if (!item_at(context, child, &child_item, error))
                return false;
            uint32_t kind = child_item->node.kind;
            if (!properties_properties_carried(child_props))
                return menus_refuse(error);
            const struct columns_value *action =
                menus_column(child_props, GENERATED_PROP_ID_POPOVERTARGETACTION);
            if (kind != SCENE_KIND_BUTTON && kind != SCENE_KIND_PRESSABLE)
                return menus_refuse(error);
            if (menus_opens_dialog(child_props)) {
                u32_set_add(&result.dialogs, child);
                continue;
            }
            if (pressed) {
                if (!(menus_is_str(action) && native_tables_is_popover_hide_action(action->str.value)))
                    return menus_refuse(error);
                PUSH(&closing, ((struct menus_closing){node, child, child_props}));
                continue;
            }
            if (action)
                return menus_refuse(error);
            // A submenu is inside its menu or beside it, so each visit and row has its own.
            struct u32_option around = menus_parent(reader, node);
            if (!around.some)
                return menus_refuse(error);
            const struct scene_item *around_item = nullptr;
            if (!item_at(context, around.value, &around_item, error))
                return false;
            uint32_t target = 0;
            uint32_t targets = 0;
            EACH (t, rows)
                if (menus_points_at(self, *t, child_props)) {
                    target = *t;
                    targets++;
                }
            EACH (t, around_item->children)
                if (menus_points_at(self, *t, child_props)) {
                    target = *t;
                    targets++;
                }
            if (targets != 1)
                return menus_refuse(error);
            PUSH(&submenus, ((struct u32_u32_pair){target, node}));
            u32_u32_map_put(&result.openers, child, target);
        }
    }
    struct u32_set opened = {};
    EACH (s, submenus)
        u32_set_add(&opened, s->first);
    EACH (x, opened)
        if (!u32_set_has(menus, *x))
            return menus_refuse(error);
    EACH (s, submenus)
        if (u32_set_has(opened, s->second))
            return menus_refuse(error);
    // UIKit closes the whole menu after a choice, whether the row hides its own menu or the
    // one that opened it. The row that opens a submenu can be away.
    EACH (c, closing) {
        bool has_opener = false;
        bool opener_hides = false;
        EACH (s, submenus)
            if (s->first == c->node) {
                has_opener = true;
                opener_hides |= menus_points_at(self, s->second, c->props);
            }
        if (!menus_points_at(self, c->node, c->props) && has_opener && !opener_hides)
            return menus_refuse(error);
        u32_set_add(&result.actions, c->child);
    }
    if (!UIKIT_BAR_MENUS) {
        *out = result;
        return true;
    }
    struct u32_option_slice_u32_option_map_map beside = {};
    EACH (m, menus) {
        uint32_t menu = *m;
        const struct dialog_root *menu_root = u32_dialog_root_map_get(self->roots, menu);
        if (!menu_root || !menu_root->id.some)
            return menus_refuse(error);
        menus_add(&beside, menus_parent(reader, menu), &menu_root->id.value, menu);
        menus_add(&result.entries, menus_route(reader, menu), &menu_root->id.value, menu);
    }
    EACH (entry, self->parts) {
        uint32_t id = entry->key;
        const struct properties_properties *props = &entry->value.first;
        bool press = entry->value.second;
        // A button with an action keeps its menu for a hold.
        uint16_t key = press ? GENERATED_PROP_ID_CONTEXT_POPOVER : GENERATED_PROP_ID_POPOVERTARGET;
        if (!properties_properties_carried(props))
            continue;
        if (menus_column(props, GENERATED_PROP_ID_COMMANDFOR)
            || menus_column(props, GENERATED_PROP_ID_POPOVERTARGETACTION)
            || (press
                && (menus_column(props, GENERATED_PROP_ID_POPOVERTARGET)
                    || properties_properties_string(props, STRING_PROPERTY_HREF).some)))
            continue;
        const struct columns_value *named = menus_column(props, key);
        if (!menus_is_str(named))
            continue;
        const struct scene_delta_text *name = &named->str;
        if (u32_u32_map_has(result.openers, id))
            continue;
        // Two boxes of a page can each have a button and a menu of one name. The menu of a bar
        // button can also be a child of the entry.
        struct u32_option_option own = menus_find(beside, menus_parent(reader, id), name);
        const struct chrome_item_slice_pair *chrome =
            u64_chrome_item_slice_pair_map_get(sides->chrome_items, id);
        struct u32_option_option bar = {};
        if (chrome && !own.some)
            bar = menus_find(beside, (struct u32_option){true, chrome->first.route}, name);
        struct u32_option_option chosen = own.some ? own : bar;
        uint32_t menu = 0;
        if (chosen.some) {
            if (!chosen.value.some)
                return menus_refuse(error);
            menu = chosen.value.value;
        } else {
            struct u32_option near = {};
            if (!menus_menus_nearest(&result, reader, id, name, &near, error))
                return false;
            if (!near.some)
                continue;
            menu = near.value;
        }
        const struct scene_item *item = nullptr;
        if (!item_at(context, id, &item, error))
            return false;
        uint32_t kind = item->node.kind;
        struct scene_delta_text_option tokens =
            properties_properties_string(props, STRING_PROPERTY_ROLE_TOKENS);
        bool button =
            kind == SCENE_KIND_BUTTON
            || (kind == SCENE_KIND_PRESSABLE && tokens.some && slice_is(tokens.value.value, "button"));
        if (!bar.some && !button)
            return menus_refuse(error);
        if (press)
            u32_u32_map_put(&result.holds, id, menu);
        else
            u32_u32_map_put(&result.openers, id, menu);
    }
    *out = result;
    return true;
}

// native_menus.rs:304-320
// The menu of that name in the navigation entry of `node`, else in the closest entry around it.
// The menus of other entries are out of reach.
bool menus_menus_nearest(const struct menus_menus *self, const struct reader_projection *reader,
                         uint32_t node, const struct scene_delta_text *name, struct u32_option *out,
                         struct slice *error) {
    struct u32_option entry = menus_route(reader, node);
    for (;;) {
        struct u32_option_option found = menus_find(self->entries, entry, name);
        if (found.some) {
            if (!found.value.some)
                return menus_refuse(error);
            *out = found.value;
            return true;
        }
        if (!entry.some) {
            *out = (struct u32_option){};
            return true;
        }
        struct u32_option around = menus_parent(reader, entry.value);
        entry = around.some ? menus_route(reader, around.value) : (struct u32_option){};
    }
}

// native_menus.rs:322-344
bool menus_menus_resolve(const struct menus_menus *self, const struct reader_projection *reader,
                         uint32_t node, const struct properties_properties *props,
                         struct context_menu_option *out, struct slice *error) {
    struct scene_delta_text_option id = menus_context_id(props);
    if (!id.some) {
        *out = (struct context_menu_option){};
        return true;
    }
    const uint32_t *held = u32_u32_map_get(self->holds, node);
    if (!held && !properties_properties_string(props, STRING_PROPERTY_HREF).some)
        return menus_refuse(error);
    uint32_t root = 0;
    if (held) {
        root = *held;
    } else {
        struct u32_option near = {};
        if (!menus_menus_nearest(self, reader, node, &id.value, &near, error))
            return false;
        if (!near.some)
            return menus_refuse(error);
        root = near.value;
    }
    *out = (struct context_menu_option){true, context_menu_new(node, root, menus_menu_order(props))};
    return true;
}
#endif
