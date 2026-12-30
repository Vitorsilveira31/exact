// engine/core-engine/src/development/menus.rs (LLP 1021)
#include "development-menus.h"
#include "development-turn.h"
#include "development-views.h"
#include "development-scene.h"
#include "input/dispatch.h"

#if EXACT_ENGINE_DEVELOPMENT
struct control_surface {
    struct slot_id_list visits;
    struct slot_id_bool_pair_option dialog;
    struct slot_id_u32_pair_option menu;
    struct bool_option hidden;
};

static struct slice control_text(struct set *set, uint16_t key) {
    const struct scene_delta_text *text = set ? carried_column_text(set, key) : nullptr;
    return text ? text->value : (struct slice){};
}

static bool auto_menu(const struct properties_properties *props) {
    struct scene_delta_text_option role = properties_properties_string(props, STRING_PROPERTY_ROLE_TOKENS);
    return role.some && slice_is(role.value.value, "menu")
           && slice_is(control_text(properties_properties_carried(props), GENERATED_PROP_ID_POPOVER), "auto");
}

static bool manual(const struct text_node *row) {
    return slice_is(control_text(properties_properties_carried(&row->properties), GENERATED_PROP_ID_POPOVER),
                    "manual");
}

// The nearest explicit visibility overrides its ancestors. Other words inherit.
static struct bool_option control_visibility(struct set *set) {
    const struct columns_value *column = set ? set->get(set->self, VISIBILITY_COLUMN) : nullptr;
    if (!column || column->kind != COLUMNS_VALUE_STR)
        return (struct bool_option){};
    struct slice word = slice_trim(column->str.value);
    if (slice_is(word, "hidden") || slice_is(word, "collapse"))
        return (struct bool_option){true, true};
    if (slice_is(word, "visible") || slice_is(word, "initial"))
        return (struct bool_option){true, false};
    return (struct bool_option){};
}

static struct control_surface control_surface_at(const struct reader_projection *reader, struct slot_id id,
                                                  struct slice_option top, bool visibility) {
    struct control_surface surface = {};
    struct slot_id_option at = {true, id};
    while (at.some) {
        struct text_node_option node = reader_projection_get(reader, at.value);
        if (!node.some)
            break;
        const struct text_node *row = &node.value;
        const struct properties_properties *props = &row->properties;
        if (properties_properties_string(props, STRING_PROPERTY_NAVIGATION_KEY).some)
            PUSH(&surface.visits, row->id);
        if (!surface.dialog.some)
            surface.dialog = screen_dialog(row, top);
        struct set *set = properties_properties_carried(props);
        if (visibility && !surface.hidden.some)
            surface.hidden = control_visibility(set);
        if (!surface.menu.some && auto_menu(props))
            surface.menu = (struct slot_id_u32_pair_option){true, {row->id, row->mount_generation}};
        at = row->layout.some ? row->layout.value.parent : (struct slot_id_option){};
    }
    return surface;
}

// A repeated id may name a different control in another visit or dialog.
static bool control_surface_holds(const struct control_surface *from, const struct control_surface *other) {
    if (!slot_id_bool_pair_option_equal(from->dialog, other->dialog)
        || from->visits.count > other->visits.count)
        return false;
    uint32_t offset = other->visits.count - from->visits.count;
    for (uint32_t i = 0; i < from->visits.count; i++)
        if (!slot_id_equal(from->visits.at[i], other->visits.at[offset + i]))
            return false;
    return true;
}

static bool control_opens_menu(struct set *set, const struct scene_delta_text *name, bool tracks_context) {
    if (!set || !name->value.length)
        return false;
    if (!tracks_context) {
        const struct scene_delta_text *context = carried_column_text(set, GENERATED_PROP_ID_CONTEXT_POPOVER);
        if (context && scene_delta_text_equal(context, name))
            return true;
    }
    const struct scene_delta_text *target = carried_column_text(set, GENERATED_PROP_ID_COMMANDFOR);
    if (!target || !scene_delta_text_equal(target, name))
        return false;
    const struct scene_delta_text *command = carried_column_text(set, GENERATED_PROP_ID_COMMAND);
    return command && (slice_is_ignore_case(command->value, "show-popover")
                       || slice_is_ignore_case(command->value, "toggle-popover"));
}

static bool control_menu_closed(const struct control_surface *from, const struct reader_projection *reader,
                                struct slice_option top, const struct dev_state *dev) {
    if (!from->menu.some || slot_id_u32_pair_option_equal(from->menu, dev->open_menu))
        return false;
    if (dev->open_menu.some)
        return true;
    struct text_node_option menu = reader_projection_get(reader, from->menu.value.first);
    if (!menu.some)
        return true;
    struct scene_delta_text_option name = properties_properties_string(&menu.value.properties, STRING_PROPERTY_ID);
    if (!name.some)
        return true;
    uint32_t count = reader_projection_len(reader);
    for (uint32_t i = 0; i < count; i++) {
        struct text_node_option row = reader_projection_node_at(reader, i);
        if (!row.some || !control_opens_menu(properties_properties_carried(&row.value.properties),
                                             &name.value, dev->tracks_context))
            continue;
        struct control_surface other = control_surface_at(reader, row.value.id, top, false);
        if (control_surface_holds(from, &other))
            return false;
    }
    return true;
}

static struct slice_option top_modal(struct core_engine_core_engine *self) {
    if (self->session.some) {
        struct slice_list_option open = state_session_open_modals(&self->session.value);
        if (open.some && open.value.count)
            return (struct slice_option){true, *LAST(open.value)};
    }
    return (struct slice_option){};
}

static bool tracks_visibility(struct core_engine_core_engine *self) {
    return core_plan_links_authored(boot_admitted_links(&self->admitted))
           && slice_size_map_has(boot_admitted_used(&self->admitted), TEXT("style.visibility"));
}

bool dev_unseen(struct core_engine_core_engine *self, const struct reader_projection *reader, struct slot_id id) {
    if (!tracks_visibility(self))
        return false;
    struct slot_id_option at = {true, id};
    while (at.some) {
        struct text_node_option row = reader_projection_get(reader, at.value);
        if (!row.some)
            break;
        struct bool_option own = control_visibility(properties_properties_carried(&row.value.properties));
        if (own.some)
            return own.value;
        at = row.value.layout.some ? row.value.layout.value.parent : (struct slot_id_option){};
    }
    return false;
}

struct u32_option dev_shown_mount(struct core_engine_core_engine *self, const struct reader_projection *reader,
                                  struct screen_shown *shown, struct slot_id id) {
    struct wake_judged_option row = core_engine_core_engine_judge_wake(self, reader, shown, id);
    if (!row.some || !row.value.eligible)
        return (struct u32_option){};
    struct slice_option top = top_modal(self);
    struct control_surface from = control_surface_at(reader, id, top, tracks_visibility(self));
    bool active = from.dialog.some ? from.dialog.value.second : !top.some;
    const struct dev_state *dev = self->inspect.dev;
    if (!active || (from.hidden.some && from.hidden.value)
        || (dev && dev->authored && control_menu_closed(&from, reader, top, dev)))
        return (struct u32_option){};
    return (struct u32_option){true, row.value.mount};
}

struct u32_option core_engine_core_engine_visible_mount(struct core_engine_core_engine *self,
                                                        struct slot_id id) {
    if (!self->session.some)
        return (struct u32_option){};
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    struct slice_list_option modals = state_session_open_modals(session);
    struct screen_shown shown = screen_shown_new(modals.some ? modals.value : (struct slice_list){});
    struct u32_option mount = dev_shown_mount(self, &reader, &shown, id);
    if (!mount.some)
        return mount;
    struct text_node_option node = reader_projection_get(&reader, id);
    if (!node.some || core_engine_core_engine_covers(self, id, node.value.number))
        return (struct u32_option){};
    return mount;
}

struct u32_option dev_focusable_mount(struct core_engine_core_engine *self, struct slot_id id) {
    if (!self->session.some)
        return (struct u32_option){};
    struct reader_projection reader = state_session_reader(&self->session.value);
    if (core_engine_core_engine_slot_inert(self, &reader, id)
        || publication_state_slot_disabled(&self->view, &reader, id))
        return (struct u32_option){};
    return dev_visible_mount(self, id);
}

static bool row_named(const struct text_node *row, struct slice name) {
    struct scene_delta_text_option id = properties_properties_string(&row->properties, STRING_PROPERTY_ID);
    return id.some && slice_equal(id.value.value, name);
}

static bool listens(struct core_engine_core_engine *self, struct slot_id id) {
    return self->session.some && state_session_handler(&self->session.value, id, EVENT_KIND_TOGGLE).some;
}

static bool opens(struct core_engine_core_engine *self, const struct text_node *row) {
    return auto_menu(&row->properties)
           || (control_text(properties_properties_carried(&row->properties), GENERATED_PROP_ID_POPOVER).length
               && listens(self, row->id));
}

enum target_kind { MENU_TARGET, COMMAND_TARGET, POPOVER_TARGET };

static struct text_node_option popover_target(struct core_engine_core_engine *self,
                                               const struct reader_projection *reader,
                                               const struct control_surface *from, struct slice name,
                                               enum target_kind kind) {
    struct slice_option top = top_modal(self);
    struct text_node_option best = {};
    uint32_t depth = 0;
    bool tied = false;
    // Resolve the closest id first, even if that id names the wrong kind of control.
    uint32_t count = reader_projection_len(reader);
    for (uint32_t i = 0; i < count; ++i) {
        struct text_node_option row = reader_projection_node_at(reader, i);
        if (!row.some || !row_named(&row.value, name))
            continue;
        struct control_surface at = control_surface_at(reader, row.value.id, top, false);
        if (at.visits.count < depth || !control_surface_holds(&at, from))
            continue;
        tied = best.some && at.visits.count == depth;
        best = row;
        depth = at.visits.count;
    }
    if (!best.some || tied)
        return (struct text_node_option){};
    if (kind == MENU_TARGET ? !auto_menu(&best.value.properties)
                            : !opens(self, &best.value) || (kind == COMMAND_TARGET && !listens(self, best.value.id)))
        return (struct text_node_option){};
    return best;
}

static bool still_mounted(struct core_engine_core_engine *self, struct slot_id_u32_pair mount) {
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct text_node_option row = reader_projection_get(&reader, mount.first);
    return row.some && row.value.mount_generation == mount.second;
}

static bool popover_open(const struct dev_state *dev, const struct text_node *root) {
    struct slot_id_u32_pair mount = {root->id, root->mount_generation};
    if (dev->open_menu.some && slot_id_u32_pair_equal(dev->open_menu.value, mount))
        return true;
    EACH(panel, dev->open_panels)
        if (slot_id_u32_pair_equal(*panel, mount))
            return true;
    return false;
}

struct toggle_change {
    struct slot_id_u32_pair mount;
    bool open;
};
LIST(toggle_changes, struct toggle_change);

static bool matches_slot(void *context, struct slot_id id) {
    return slot_id_equal(*(const struct slot_id *)context, id);
}

static bool contains_mount(const struct reader_projection *reader, struct slot_id_u32_pair mount,
                           struct slot_id_u32_pair keep, struct slot_id inside, struct slot_id_option invoker) {
    return slot_id_u32_pair_equal(mount, keep)
           || reader_projection_ancestor(reader, inside, matches_slot, &mount.first).some
           || (invoker.some && reader_projection_ancestor(reader, invoker.value, matches_slot, &mount.first).some);
}

static struct toggle_changes close_popovers(struct core_engine_core_engine *self, struct slot_id inside,
                                            struct slot_id_option invoker, struct slot_id_u32_pair keep) {
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct dev_state *dev = self->inspect.dev;
    struct toggle_changes changes = {};
    uint32_t count = 0;
    EACH(panel, dev->open_panels) {
        struct text_node_option row = reader_projection_get(&reader, panel->first);
        if ((row.some && manual(&row.value)) || contains_mount(&reader, *panel, keep, inside, invoker))
            dev->open_panels.at[count++] = *panel;
        else
            PUSH(&changes, ((struct toggle_change){*panel, false}));
    }
    dev->open_panels.count = count;
    if (dev->open_menu.some && !contains_mount(&reader, dev->open_menu.value, keep, inside, invoker)) {
        PUSH(&changes, ((struct toggle_change){dev->open_menu.value, false}));
        dev->open_menu = (struct slot_id_u32_pair_option){};
    }
    return changes;
}

static enum verdict send_toggles(struct core_engine_core_engine *self, struct toggle_changes changes,
                                  struct api_write_list *writes) {
    EACH(change, changes) {
        struct slot_id id = change->mount.first;
        if (!still_mounted(self, change->mount) || !listens(self, id))
            continue;
        struct plan_value_list states = {};
        PUSH(&states, plan_value_str(change->open ? TEXT("closed") : TEXT("open")));
        PUSH(&states, plan_value_str(change->open ? TEXT("open") : TEXT("closed")));
        struct plan_value_option event = {true, plan_value_record(states)};
        enum verdict result = core_engine_core_engine_deliver_action(self, id, EVENT_KIND_TOGGLE, event, writes);
        if (result != VERDICT_ACCEPTED)
            return result;
    }
    return VERDICT_ACCEPTED;
}

static enum verdict show_popover(struct core_engine_core_engine *self, const struct text_node *root,
                                  struct slot_id_option invoker, bool show, struct api_write_list *writes) {
    struct slot_id_u32_pair mount = {root->id, root->mount_generation};
    if (!still_mounted(self, mount))
        return VERDICT_ACCEPTED;
    struct toggle_changes changes = {};
    if (show && !manual(root))
        changes = close_popovers(self, root->id, invoker, mount);
    struct dev_state *dev = self->inspect.dev;
    if (show != popover_open(dev, root)) {
        if (auto_menu(&root->properties)) {
            dev->open_menu = (struct slot_id_u32_pair_option){show, mount};
        } else if (show) {
            PUSH(&dev->open_panels, mount);
        } else {
            uint32_t count = 0;
            EACH(panel, dev->open_panels)
                if (!slot_id_u32_pair_equal(*panel, mount))
                    dev->open_panels.at[count++] = *panel;
            dev->open_panels.count = count;
        }
        PUSH(&changes, ((struct toggle_change){mount, show}));
    }
    return send_toggles(self, changes, writes);
}

static bool popover_command(void *context, struct slice name, size_t arity) {
    (void)context;
    (void)arity;
    return slice_is(name, "showPopover") || slice_is(name, "hidePopover") || slice_is(name, "togglePopover");
}

static struct slot_id_option command_slot(struct slice_command_target_map targets, struct plan_value_list args,
                                          uint32_t index) {
    if (index < args.count) {
        struct slice_option name = plan_value_as_str(&args.at[index]);
        const struct command_target *target = name.some ? slice_command_target_map_get(targets, name.value) : nullptr;
        if (target)
            return (struct slot_id_option){true, target->slot};
    }
    return (struct slot_id_option){};
}

bool dev_settle_popovers(struct core_engine_core_engine *self, struct api_write_list *writes,
                         bool *work, enum verdict *error) {
    *work = false;
    if (!slice_size_map_has(boot_admitted_used(&self->admitted), TEXT("handlers.event.toggle")))
        return true;
    struct state_session *session = &self->session.value;
    struct slice_plan_value_list_pair_list commands =
        state_session_drain_command_overloads(session, popover_command, nullptr);
    *work = commands.count != 0;
    EACH(command, commands) {
        struct slice_command_target_map targets = core_engine_core_engine_command_targets(self);
        struct slot_id_option id = command_slot(targets, command->second, 0);
        if (!id.some)
            continue;
        struct reader_projection reader = state_session_reader(session);
        struct text_node_option root = reader_projection_get(&reader, id.value);
        if (!root.some || !opens(self, &root.value))
            continue;
        bool show = slice_is(command->first, "showPopover")
                    || (slice_is(command->first, "togglePopover") && !popover_open(self->inspect.dev, &root.value));
        struct slot_id_option invoker = command_slot(targets, command->second, 1);
        enum verdict result = show_popover(self, &root.value, invoker, show, writes);
        if (result != VERDICT_ACCEPTED) {
            *error = result;
            return false;
        }
    }
    return true;
}

static bool invoker_covered(void *context, struct core_engine_core_engine *self) {
    const struct text_node *invoker = context;
    return core_engine_core_engine_covers(self, invoker->id, invoker->number);
}

static struct verdict_option authored_dialog(struct core_engine_core_engine *self, struct text_node *invoker,
                                             const struct text_node *dialog, struct slice name,
                                             struct slice_option command, struct api_write_list *writes) {
    struct u32_option generation = core_engine_core_engine_slot_generation(self, dialog->id);
    if (!generation.some)
        return (struct verdict_option){};
    struct dialog_input input = {.command = command, .name = name, .dialog = dialog->number,
                                 .generation = generation.value, .top = top_modal(self)};
    input_take_terminal_dialog_change(self);
    enum verdict result = input_dispatch_dialog(self, invoker->id, &input, writes, invoker_covered, invoker);
    return (struct verdict_option){true, result};
}

struct verdict_option dev_authored_back(struct core_engine_core_engine *self, struct api_write_list *writes) {
    if (!core_engine_core_engine_authored_test(self) || !self->session.some)
        return (struct verdict_option){};
    struct reader_projection reader = state_session_reader(&self->session.value);
    for (struct slice_option top = top_modal(self); top.some; top = top_modal(self)) {
        struct slot_id_list slots = core_engine_core_engine_mounted_slots(self, &reader);
        EACH(slot, slots) {
            struct text_node_option row = reader_projection_get(&reader, *slot);
            if (!row.some || !row_named(&row.value, top.value)
                || !input_dialog_target(self, &row.value.properties, true)
                || core_engine_core_engine_slot_inert(self, &reader, row.value.id)
                || !dev_visible_mount(self, row.value.id).some)
                continue;
            struct set *set = properties_properties_carried(&row.value.properties);
            if (slice_is(control_text(set, GENERATED_PROP_ID_CLOSEDBY), "none"))
                return (struct verdict_option){true, VERDICT_ACCEPTED};
            return authored_dialog(self, &row.value, &row.value, top.value, (struct slice_option){}, writes);
        }
        // An action may have removed the open dialog without closing it.
        if (!input_close_terminal_modal_silently(self, top.value))
            break;
    }
    return (struct verdict_option){};
}

static struct verdict_option invoke_popover(struct core_engine_core_engine *self, const struct text_node *button,
                                            const struct text_node *root, struct bool_option show,
                                            struct api_write_list *writes) {
    struct state_session *session = &self->session.value;
    struct slot_id id = button->id;
    bool press = state_session_handler(session, id, EVENT_KIND_PRESS).some;
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), id);
    struct reader_projection reader = state_session_reader(session);
    if (!site.some || (site.value.first != SCENE_KIND_BUTTON && site.value.first != SCENE_KIND_PRESSABLE)
        || core_engine_core_engine_slot_inert(self, &reader, root->id))
        return (struct verdict_option){!press, VERDICT_COMMIT_REFUSED};
    bool open = show.some ? show.value : !popover_open(self->inspect.dev, root);
    if (press) {
        enum verdict result = core_engine_core_engine_deliver_action(self, id, EVENT_KIND_PRESS,
                                                                    (struct plan_value_option){}, writes);
        if (result != VERDICT_ACCEPTED || !still_mounted(self, (struct slot_id_u32_pair){id, button->mount_generation}))
            return (struct verdict_option){true, result};
    }
    enum verdict result = show_popover(self, root, (struct slot_id_option){true, id}, open, writes);
    return (struct verdict_option){true, result};
}

static struct verdict_option context_menu(struct core_engine_core_engine *self, const struct reader_projection *reader,
                                          struct slot_id id, struct slice target, struct api_write_list *writes) {
    struct text_node_option menu = {};
    if (target.length) {
        struct control_surface from = control_surface_at(reader, id, top_modal(self), false);
        menu = popover_target(self, reader, &from, target, MENU_TARGET);
        if (!menu.some)
            return (struct verdict_option){};
        if (core_engine_core_engine_slot_inert(self, reader, menu.value.id))
            return (struct verdict_option){true, VERDICT_DROPPED};
    }
    if (state_session_handler(&self->session.value, id, EVENT_KIND_CONTEXTMENU).some) {
        enum verdict result = core_engine_core_engine_deliver_action(self, id, EVENT_KIND_CONTEXTMENU,
                                                                    (struct plan_value_option){}, writes);
        if (result != VERDICT_ACCEPTED)
            return (struct verdict_option){true, result};
    } else if (!menu.some) {
        return (struct verdict_option){true, VERDICT_COMMIT_REFUSED};
    }
    self->inspect.dev->tracks_context = true;
    if (menu.some) {
        enum verdict result = show_popover(self, &menu.value, (struct slot_id_option){true, id}, true, writes);
        return (struct verdict_option){true, result};
    }
    struct toggle_changes closed = close_popovers(self, id, (struct slot_id_option){},
                                                 (struct slot_id_u32_pair){id, UINT32_MAX});
    return (struct verdict_option){true, send_toggles(self, closed, writes)};
}

static struct text_node_option named_dialog(struct core_engine_core_engine *self,
                                            const struct reader_projection *reader,
                                            const struct control_surface *from, struct slice name) {
    if (from->dialog.some) {
        struct text_node_option row = reader_projection_get(reader, from->dialog.value.first);
        if (row.some && row_named(&row.value, name))
            return row;
    }
    struct snapshot_snapshot scene = {};
    struct slice error = {};
    if (!dev_read_scene(self, &scene, &error))
        return (struct text_node_option){};
    uint32_t count = reader_projection_len(reader);
    for (uint32_t i = 0; i < count; ++i) {
        struct text_node_option row = reader_projection_node_at(reader, i);
        if (row.some && row_named(&row.value, name) && !snapshot_snapshot_navigation_covered(&scene, row.value.number))
            return row;
    }
    return (struct text_node_option){};
}

struct verdict_option dev_authored_activation(struct core_engine_core_engine *self, struct slot_id id,
                                              const struct api_event *event, struct api_write_list *writes) {
    if (!self->inspect.dev || !self->inspect.dev->authored || !self->session.some)
        return (struct verdict_option){};
    struct state_session *session = &self->session.value;
    if (event->kind == API_EVENT_ENTER) {
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(&self->view.sites, state_session_core(session), id);
        if (!site.some || site.value.first != SCENE_KIND_FIELD
            || !state_session_handler(session, id, EVENT_KIND_SUBMIT).some
            || state_session_handler(session, id, EVENT_KIND_KEY).some || !dev_focusable_mount(self, id).some)
            return (struct verdict_option){true, VERDICT_DROPPED};
        enum verdict result = core_engine_core_engine_deliver_action(self, id, EVENT_KIND_SUBMIT,
                                                                    (struct plan_value_option){}, writes);
        return (struct verdict_option){true, result};
    }
    bool context = event->kind == API_EVENT_CONTEXT_MENU;
    if (!context && dev_authored_kind(self, id, EVENT_KIND_PRESS) == EVENT_KIND_FOCUS) {
        struct slot_id_u32_pair_option focus = dev_focus_mount(self, id);
        return (struct verdict_option){true, focus.some ? dev_transfer_focus(self, focus, writes) : VERDICT_DROPPED};
    }
    struct reader_projection reader = state_session_reader(session);
    struct text_node_option row = reader_projection_get(&reader, id);
    if (!row.some)
        return (struct verdict_option){};
    struct set *set = properties_properties_carried(&row.value.properties);
    struct slot_id_option place = {true, id};
    struct slice rest;
    if (slice_strip_suffix(control_text(set, GENERATED_PROP_ID_MENU_PLACEMENT), TEXT(" only"), &rest))
        place = row.value.layout.some ? row.value.layout.value.parent : (struct slot_id_option){};
    if (place.some && !dev_visible_mount(self, place.value).some)
        return (struct verdict_option){true, VERDICT_DROPPED};
    if (event->kind == API_EVENT_PRESS) {
        struct verdict_option result =
            dev_deliver_view_message(self, id, EVENT_KIND_PRESS, (struct f64_x2_option){}, writes);
        if (result.some || !self->session.some)
            return result;
    }
    reader = state_session_reader(session);
    struct text_node_option button = reader_projection_get(&reader, id);
    if (!button.some)
        return (struct verdict_option){};
    set = properties_properties_carried(&button.value.properties);
    if (context)
        return context_menu(self, &reader, id, control_text(set, GENERATED_PROP_ID_CONTEXT_POPOVER), writes);
    if (!set)
        return (struct verdict_option){};
    struct control_surface from = control_surface_at(&reader, id, top_modal(self), false);
    struct slice name = control_text(set, GENERATED_PROP_ID_COMMANDFOR);
    struct bool_option show = {};
    enum target_kind kind = POPOVER_TARGET;
    if (name.length) {
        struct slice command = control_text(set, GENERATED_PROP_ID_COMMAND);
        if (slice_is_ignore_case(command, "show-popover"))
            show = (struct bool_option){true, true};
        else if (slice_is_ignore_case(command, "hide-popover"))
            show = (struct bool_option){true, false};
        else if (!slice_is_ignore_case(command, "toggle-popover")) {
            if (!slice_is(command, "show-modal") && !slice_is(command, "close") && !slice_is(command, "request-close"))
                return (struct verdict_option){};
            struct text_node_option dialog = named_dialog(self, &reader, &from, name);
            if (!dialog.some)
                return (struct verdict_option){};
            return authored_dialog(self, &button.value, &dialog.value, name, (struct slice_option){true, command}, writes);
        }
        kind = COMMAND_TARGET;
    } else {
        name = control_text(set, GENERATED_PROP_ID_POPOVERTARGET);
        if (!name.length)
            return (struct verdict_option){};
        struct slice action = control_text(set, GENERATED_PROP_ID_POPOVERTARGETACTION);
        if (slice_is_ignore_case(action, "show"))
            show = (struct bool_option){true, true};
        else if (native_tables_is_popover_hide_action(action))
            show = (struct bool_option){true, false};
    }
    struct text_node_option root = popover_target(self, &reader, &from, name, kind);
    if (!root.some)
        return (struct verdict_option){};
    return invoke_popover(self, &button.value, &root.value, show, writes);
}
#endif
