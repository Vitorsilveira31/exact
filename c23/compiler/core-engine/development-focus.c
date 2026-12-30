// engine/core-engine/src/development/focus.rs (LLP 1172.025.000)
#include "development-menus.h"

#if EXACT_ENGINE_DEVELOPMENT
struct slot_id_u32_pair_option dev_focus_mount(struct core_engine_core_engine *self, struct slot_id id) {
    if (!self->session.some)
        return (struct slot_id_u32_pair_option){};
    struct state_session *session = &self->session.value;
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), id);
    if (!site.some || !dev_focusable_mount(self, id).some)
        return (struct slot_id_u32_pair_option){};
    struct reader_projection reader = state_session_reader(session);
    struct text_node_option row = reader_projection_get(&reader, id);
    if (!row.some)
        return (struct slot_id_u32_pair_option){};
    const struct properties_properties *props = &row.value.properties;
    uint32_t flags = scene_kind_flags(site.value.first);
    struct scene_delta_text_option href = properties_properties_string(props, STRING_PROPERTY_HREF);
    if (href.some && href.value.value.length)
        flags |= FOCUSABLE;
    const struct column_link *columns = boot_admitted_links(&self->admitted)->columns;
    if (columns)
        flags = columns->flags(props, flags, (struct u32_x2){{FOCUSABLE, FLAG_DISABLED}});
    if (!(flags & FOCUSABLE))
        return (struct slot_id_u32_pair_option){};
    struct core_plan_paint_reader style = state_session_style_reader(session);
    return (struct slot_id_u32_pair_option){true, dev_mount(&row.value, &style)};
}

static bool current(struct core_engine_core_engine *self, struct slot_id_u32_pair target) {
    struct slot_id_u32_pair_option mount = dev_focus_mount(self, target.first);
    return mount.some && slot_id_u32_pair_equal(target, mount.value);
}

static struct slot_id_option live_focus(struct core_engine_core_engine *self) {
    struct dev_state *dev = self->inspect.dev;
    if (!dev || !dev->focused.some || !current(self, dev->focused.value))
        return (struct slot_id_option){};
    return (struct slot_id_option){true, dev->focused.value.first};
}

static struct u32_option focused_node(struct core_engine_core_engine *self, struct slot_id_option id) {
    if (!id.some)
        return (struct u32_option){};
    struct u32_option node = node_numbers_held(&self->view.numbers, id.value);
    if (node.some)
        return node;
    struct reader_projection reader = state_session_reader(&self->session.value);
    return reader_projection_number(&reader, id.value);
}

struct u32_option dev_authored_focus(struct core_engine_core_engine *self) {
    return focused_node(self, live_focus(self));
}

static struct slot_id_u32_pair_option key_target(struct core_engine_core_engine *self, struct slot_id id) {
    if (!self->session.some)
        return (struct slot_id_u32_pair_option){};
    struct reader_projection reader = state_session_reader(&self->session.value);
    if (publication_state_slot_disabled(&self->view, &reader, id)
        || core_engine_core_engine_slot_inert(self, &reader, id))
        return (struct slot_id_u32_pair_option){};
    struct u32_option generation = core_engine_core_engine_slot_generation(self, id);
    return (struct slot_id_u32_pair_option){generation.some, {id, generation.value}};
}

struct key_route {
    struct core_engine_core_engine *self;
    struct reader_projection reader;
    struct u32_set continues;
    struct slot_id_list capture, bubble;
    bool listen;
};

static bool listen_key(void *context, struct slot_id slot) {
    struct key_route *route = context;
    struct state_session *session = &route->self->session.value;
    if (!publication_state_slot_disabled(&route->self->view, &route->reader, slot)) {
        if (state_session_handler(session, slot, EVENT_KIND_KEYCAPTURE).some)
            PUSH(&route->capture, slot);
        if (route->listen) {
            struct u32_option action = state_session_handler(session, slot, EVENT_KIND_KEY);
            if (action.some) {
                PUSH(&route->bubble, slot);
                route->listen = u32_set_has(route->continues, action.value);
            }
        }
    }
    return publication_state_is_active_modal_slot(&route->self->view, &route->reader, slot);
}

enum verdict dev_authored_key(struct core_engine_core_engine *self, uint32_t node, struct slice key,
                              struct api_write_list *writes) {
    if (!core_engine_core_engine_authored_test(self) || !key.length || key.length > MAX_NATIVE_KEY_BYTES)
        return VERDICT_APP_REFUSED;
    struct slot_id_option id = live_focus(self);
    struct u32_option focus = focused_node(self, id);
    if (!focus.some || focus.value != node)
        return VERDICT_DROPPED;
    struct slice_plan_value_pair event = payloads_keyboard_event(key, (struct slice_bool_bool_triple_option){});
    struct key_route route = {.self = self, .reader = state_session_reader(&self->session.value),
                              .continues = code_bubbling_keys(self->plan), .listen = true};
    reader_projection_ancestor(&route.reader, id.value, listen_key, &route);
    uint32_t capture = route.capture.count;
    if (!capture && !route.bubble.count)
        return core_engine_core_engine_deliver_key(self, id.value, EVENT_KIND_KEY, event, writes);
    struct slot_id_u32_pair_option target = key_target(self, id.value);
    for (uint32_t i = 0; i < capture + route.bubble.count; i++) {
        enum event_kind kind = i < capture ? EVENT_KIND_KEYCAPTURE : EVENT_KIND_KEY;
        struct slot_id slot = i < capture ? route.capture.at[capture - i - 1] : route.bubble.at[i - capture];
        struct slice_plan_value_pair copy = {event.first, plan_value_clone(&event.second)};
        enum verdict verdict = core_engine_core_engine_deliver_key(self, slot, kind, copy, writes);
        if (verdict != VERDICT_ACCEPTED || !slot_id_u32_pair_option_equal(key_target(self, id.value), target)
            || (self->session.some && state_session_stopped_key(&self->session.value)))
            return verdict;
    }
    return VERDICT_ACCEPTED;
}

enum verdict dev_transfer_focus(struct core_engine_core_engine *self, struct slot_id_u32_pair_option target,
                                struct api_write_list *writes) {
    if (slot_id_u32_pair_option_equal(self->inspect.dev->focused, target))
        return VERDICT_ACCEPTED;
    struct slot_id_option from = live_focus(self);
    if (from.some) {
        struct slot_id_option next = {target.some, target.value.first};
        enum verdict verdict = core_engine_core_engine_dispatch_focus(self, from.value, false, next, writes,
                                                                      VERDICT_ACCEPTED);
        if (verdict != VERDICT_ACCEPTED)
            return verdict;
        // Blur can replace the destination before its focus handler runs.
        if (target.some && !current(self, target.value)) {
            self->inspect.dev->focused = (struct slot_id_u32_pair_option){};
            return VERDICT_ACCEPTED;
        }
    }
    self->inspect.dev->focused = (struct slot_id_u32_pair_option){};
    if (target.some) {
        enum verdict verdict = core_engine_core_engine_dispatch_focus(self, target.value.first, true, from,
                                                                      writes, VERDICT_ACCEPTED);
        if (verdict != VERDICT_ACCEPTED)
            return verdict;
    }
    self->inspect.dev->focused = target;
    return VERDICT_ACCEPTED;
}

static struct slot_id_u32_pair_list autofocus_candidates(struct core_engine_core_engine *self) {
    struct slot_id_u32_pair_list candidates = {};
    struct autofocus *seen = self->inspect.dev->autofocus;
    struct state_session *session = &self->session.value;
    if (!seen || (seen->epoch.some && seen->epoch.value == core_session_scene_base(state_session_core(session)).head))
        return candidates;
    struct reader_projection reader = state_session_reader(session);
    struct core_plan_paint_reader style = state_session_style_reader(session);
    seen->epoch = (struct u64_option){true, reader_projection_epoch(&reader)};
    struct slot_id_u32_pair_set previous = TAKE(&seen->mounted);
    EACH (item, reader_projection_preorder(&reader, self->view.sites.roots)) {
        if (!item->ok)
            continue;
        const struct text_node *row = &item->value.first;
        struct bool_option wants = properties_properties_flag(&row->properties, GENERATED_PROP_ID_AUTOFOCUS);
        if (!wants.some || !wants.value) {
            struct scene_kind_sites_site_pair_option site =
                publication_sites_site(&self->view.sites, state_session_core(session), row->id);
            if (!site.some || site.value.first != SCENE_KIND_FIELD)
                continue;
        }
        struct slot_id_u32_pair target = dev_mount(row, &style);
        slot_id_u32_pair_set_add(&seen->mounted, target);
        if (wants.some && wants.value && !slot_id_u32_pair_set_has(previous, target))
            PUSH(&candidates, target);
    }
    return candidates;
}

LIST(focus_requests, struct slot_id_u32_pair_option);

bool dev_settle_focus(struct core_engine_core_engine *self, struct api_write_list *writes,
                      bool *work, enum verdict *error) {
    core_engine_core_engine_resolve_host_commands(self);
    struct focus_requests requests = {};
    bool named = false;
    struct host_command_list *commands = &self->window.resolved_host_commands;
    if (commands->count) {
        // Bind the entire batch before dispatch can replace a later target.
        struct reader_projection reader = state_session_reader(&self->session.value);
        struct core_plan_paint_reader style = state_session_style_reader(&self->session.value);
        uint32_t kept = 0;
        EACH (command, *commands) {
            if (command->kind == HOST_COMMAND_FOCUS) {
                struct slot_id_option slot = reader_projection_resolve(&reader, command->focus);
                if (!slot.some)
                    continue;
                struct text_node_option row = reader_projection_get(&reader, slot.value);
                if (row.some) {
                    PUSH(&requests, {true, dev_mount(&row.value, &style)});
                    named = true;
                }
            } else if (command->kind == HOST_COMMAND_BLUR) {
                PUSH(&requests, {});
            } else {
                commands->at[kept++] = *command;
            }
        }
        commands->count = kept;
    }
    struct slot_id_u32_pair_list candidates = autofocus_candidates(self);
    *work = requests.count != 0;
    EACH (target, requests) {
        if (target->some && !current(self, target->value))
            continue;
        enum verdict verdict = dev_transfer_focus(self, *target, writes);
        if (verdict != VERDICT_ACCEPTED) {
            *error = verdict;
            return false;
        }
    }
    if (candidates.count && !named && !live_focus(self).some) {
        EACH (target, candidates) {
            if (!current(self, *target))
                continue;
            *work = true;
            struct slot_id_u32_pair_option next = {true, *target};
            enum verdict verdict = dev_transfer_focus(self, next, writes);
            if (verdict != VERDICT_ACCEPTED)
                *error = verdict;
            return verdict == VERDICT_ACCEPTED;
        }
    }
    return true;
}
#endif
