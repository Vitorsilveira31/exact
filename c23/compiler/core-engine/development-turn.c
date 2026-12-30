// engine/core-engine/src/development/mod.rs
#include "development-turn.h"

#if EXACT_ENGINE_DEVELOPMENT
#include "../base/file.h"
#include "development-views.h"
#include "development-viewport.h"
#include "input/dispatch.h"

static const struct development_location *dev_location(struct dev_state *dev, uint8_t kind, uint64_t key) {
    if (!dev || !dev->locations)
        return nullptr;
    return u8_u64_pair_development_location_map_get(dev->locations->table.entries,
                                                    (struct u8_u64_pair){kind, key});
}

struct protocol_source dev_intern_location(struct dev_state *dev, struct slice path, struct u32_x2 range) {
    uint32_t file = 0;
    while (file < dev->files.count && !slice_equal(dev->files.at[file], path))
        file++;
    if (file == dev->files.count)
        PUSH(&dev->files, path);
    return (struct protocol_source){file, range.at[0], range.at[1]};
}

struct protocol_source_option dev_source(struct dev_state *dev, uint8_t kind, uint64_t key) {
    const struct development_location *site = dev_location(dev, kind, key);
    if (!site)
        return (struct protocol_source_option){};
    return (struct protocol_source_option){true, dev_intern_location(dev, site->path, site->range)};
}

void dev_locate_write(struct inspection_state *inspect, struct api_write *write, struct u64_option pc) {
    if (pc.some)
        write->source = dev_source(inspect->dev, 1, pc.value);
}

struct slice_list dev_sources(struct dev_state *dev) {
    struct slice_list sources = {};
    EACH (path, dev->files) {
        struct slice_option name = path_strip_prefix(*path, dev->directory);
        struct slice canonical = {};
        struct file_error error = {};
        if (!name.some && path_canonical(*path, &canonical, &error))
            name = path_strip_prefix(canonical, dev->directory);
        PUSH(&sources, name.some ? name.value : *path);
    }
    return sources;
}

enum event_kind dev_authored_kind(struct core_engine_core_engine *self, struct slot_id id, enum event_kind kind) {
    struct state_session *session = &self->session.value;
    if (state_session_handler(session, id, kind).some)
        return kind;
    bool authored = core_engine_core_engine_authored_test(self);
    if (kind == EVENT_KIND_INPUT && authored && self->view.sites.roots.count
        && slot_id_equal(self->view.sites.roots.at[0], id)
        && state_session_handler(session, id, EVENT_KIND_NAVIGATE).some)
        return EVENT_KIND_NAVIGATE;
    if (kind != EVENT_KIND_PRESS)
        return kind;
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), id);
    if (site.some && site.value.first == SCENE_KIND_FIELD && authored)
        return EVENT_KIND_FOCUS;
    if (site.some && (site.value.first == SCENE_KIND_CHECKBOX || site.value.first == SCENE_KIND_SWITCH
                      || site.value.first == SCENE_KIND_RADIO)
        && core_engine_core_engine_hostless_input(self)) {
        struct event_kind_option edit = core_engine_core_engine_edit_kind(self, id);
        if (edit.some)
            return edit.value;
    }
    return kind;
}

struct dev_turn dev_snapshot_slots(struct core_engine_core_engine *self) {
    if (!self->inspect.dev || !self->session.some)
        return (struct dev_turn){};
    struct dev_turn result = {.active = true};
    for (uint32_t i = 0; i < self->plan->slots.count; i++) {
        const struct plan_value *value = state_session_slot(&self->session.value, i);
        if (!value)
            continue;
        struct api_write write = journal_write(self->plan, i, value);
        if (self->log.passwords)
            dev_hide_previous(self->log.passwords, &write);
        PUSH(&result.old, {write.slot, write.value});
    }
    return result;
}

struct dev_turn dev_aim_input(struct core_engine_core_engine *self, const struct api_event *event) {
    if (!self->inspect.dev || !self->session.some)
        return (struct dev_turn){};
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    uint32_t node = 0;
    enum event_kind kind = EVENT_KIND_PRESS;
    switch (event->kind) {
#if EXACT_NATIVE
    case API_EVENT_NATIVE: {
        struct event_kind_option native = kinds_native_kind(event->native.kind);
        if (!native.some)
            return (struct dev_turn){};
        node = event->native.target.node;
        kind = native.value;
        break;
    }
    case API_EVENT_SUBMIT:
        node = event->submit.target.node;
        kind = EVENT_KIND_SUBMIT;
        break;
#endif
    case API_EVENT_KEYBOARD_HEIGHT: {
        float previous = self->window.env ? self->window.env->announced_keyboard : 0;
        float points = event->keyboard_height.points.some ? event->keyboard_height.points.value : 0;
        if (previous == points)
            break;
        if (!self->view.sites.roots.count)
            return (struct dev_turn){};
        struct text_node_option root = reader_projection_get(&reader, self->view.sites.roots.at[0]);
        if (!root.some)
            return (struct dev_turn){};
        node = root.value.number;
        kind = EVENT_KIND_KEYBOARDGEOMETRYCHANGE;
        break;
    }
    case API_EVENT_FIELD:
        node = event->field.node;
        kind = input_field_kind(&event->field.action);
        break;
    case API_EVENT_KEY:
        node = event->key.node;
        kind = EVENT_KIND_KEY;
        break;
    case API_EVENT_ENTER:
        node = event->enter.node;
        kind = EVENT_KIND_SUBMIT;
        break;
    case API_EVENT_CONTEXT_MENU:
        node = event->context_menu.node;
        kind = EVENT_KIND_CONTEXTMENU;
        break;
    case API_EVENT_PRESS:
        node = event->press.node;
        break;
    case API_EVENT_MOUSE_PRESS:
        node = event->mouse_press.node;
        break;
    case API_EVENT_PICK:
        node = event->pick.node;
        kind = event->pick.wire.some ? EVENT_KIND_INPUT : EVENT_KIND_CANCEL;
        break;
    case API_EVENT_PASTE:
        node = event->paste.node;
        kind = EVENT_KIND_INPUT;
        break;
    case API_EVENT_TEXT:
        node = event->text.node;
        kind = EVENT_KIND_INPUT;
        break;
    case API_EVENT_REVEAL:
        node = event->reveal.node;
        kind = EVENT_KIND_SCROLL;
        break;
    case API_EVENT_TOUCH:
        node = event->touch.node;
        kind = dev_pointer_kind(event->touch.phase);
        break;
    case API_EVENT_VIEW:
        node = event->view.node;
        kind = EVENT_KIND_MESSAGE;
        break;
    case API_EVENT_SCROLL:
        node = event->scroll.node;
        kind = EVENT_KIND_REACHEND;
        break;
    default:
        break;
    }
    struct dev_turn turn = dev_snapshot_slots(self);
    struct slot_id_option resolved = reader_projection_resolve(&reader, node);
    if (!resolved.some)
        return turn;
    struct slot_id id = resolved.value;
    struct text_node_option row = reader_projection_get(&reader, id);
    struct core_fault fault = {};
    if (row.some)
        properties_properties_owned(&row.value.properties, STRING_PROPERTY_TEST_ID, &turn.input.target, &fault);
    if (event->kind == API_EVENT_PASTE && state_session_handler(session, id, EVENT_KIND_PASTE).some) {
        kind = EVENT_KIND_PASTE;
    } else if (event->kind == API_EVENT_TEXT || event->kind == API_EVENT_PASTE
               || (event->kind == API_EVENT_PICK && event->pick.wire.some)) {
        struct event_kind_option edit = core_engine_core_engine_edit_kind(self, id);
        if (edit.some)
            kind = edit.value;
    }
    if (event->kind == API_EVENT_TEXT || event->kind == API_EVENT_PRESS || event->kind == API_EVENT_MOUSE_PRESS)
        kind = dev_authored_kind(self, id, kind);
    struct slice_option sent = {};
    if (event->kind == API_EVENT_PRESS || event->kind == API_EVENT_TOUCH) {
        const struct binding *binding = dev_view_binding(self, id, kind);
        if (binding)
            sent = (struct slice_option){true, binding->event};
    } else if (event->kind == API_EVENT_VIEW) {
        sent = (struct slice_option){true, event->view.event};
    }
    struct u32_option action = sent.some ? dev_view_handler(self, id, sent.value)
                                         : state_session_handler(session, id, kind);
    if (action.some)
        turn.input.handler = (struct slice_option){true, plan_str(self->plan, plan_action(self->plan, action.value)->name)};
    return turn;
}

static struct slice action_message(struct core_engine_core_engine *self, const struct action_refusal *action) {
    struct slice message = action_refusal_message(action, self->plan);
    if (action->error.kind != ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP || action->error.trap.kind != TRAP_READER)
        return message;
    struct read_site site = action->error.trap.reader.site;
    struct dev_state *dev = self->inspect.dev;
    if (site.kind == READ_SITE_DERIVE && dev->declarations) {
        struct slice name = plan_str(self->plan, plan_derive(self->plan, site.derive)->name);
        const struct development_place *place = map_declaration_slice_pair_development_place_map_get(
            *dev->declarations, (struct map_declaration_slice_pair){MAP_DECLARATION_DERIVE, name});
        if (place)
            return format("{} ({}:{}:{})", message, place->file, place->line, place->col);
    } else if (site.kind == READ_SITE_REGION) {
        const struct development_location *region = dev_location(dev, 2, site.region);
        if (region)
            return format("{} ({}:{}:{})", message, region->path, region->position.at[0], region->position.at[1]);
    }
    return message;
}

void dev_record_detail(struct core_engine_core_engine *self) {
    if (!self->inspect.dev)
        return;
    const struct api_turn *turn = LAST(self->log.turns);
    struct development_detail detail = {};
    const struct refusal_reason *why = turn_log_reason(&self->log, turn->index);
    if (why) {
        detail.refusal.some = true;
        switch (why->kind) {
        case REFUSAL_REASON_NAMED:
            detail.refusal.value = why->named;
            break;
        case REFUSAL_REASON_MESSAGE:
            detail.refusal.value = why->message;
            break;
        case REFUSAL_REASON_ACTION:
            detail.refusal.value = action_message(self, &why->action);
            break;
        }
    }
    for (uint32_t i = 0; i < turn->writes.count; i++)
        PUSH(&detail.old, (struct slice_option){});
    u64_development_detail_map_put(&self->inspect.dev->details, turn->index, detail);
}

void dev_describe_last_turn(struct core_engine_core_engine *self, struct dev_turn turn, bool secure) {
    if (!turn.active || !self->inspect.dev || !self->log.turns.count)
        return;
    const struct api_turn *last = LAST(self->log.turns);
    struct development_detail *detail =
        u64_development_detail_map_get(self->inspect.dev->details, last->index);
    if (!detail)
        return;
    detail->target = turn.input.target;
    detail->handler = last->verdict == VERDICT_DROPPED ? (struct slice_option){} : turn.input.handler;
    detail->change_handler = turn.input.change_handler;
    detail->skipped_action = turn.input.skipped_action;
    detail->secure_input = secure;
    for (uint32_t i = 0; i < last->writes.count && i < detail->old.count; i++) {
        EACH (entry, turn.old) {
            if (!slice_equal(entry->first, last->writes.at[i].slot))
                continue;
            struct slice value = entry->second;
            if (self->log.passwords)
                value = dev_hide_sampled(self->log.passwords, value);
            detail->old.at[i] = (struct slice_option){true, value};
            break;
        }
    }
    if (secure && detail->refusal.some)
        detail->refusal.value = TEXT("secure input was refused");
}
#endif
