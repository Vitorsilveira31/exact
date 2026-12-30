// engine/core-engine/src/input/{controls,contact}.rs
#include "dispatch.h"

#if EXACT_ENGINE_DEVELOPMENT || (EXACT_DYNAMIC_HOST && !EXACT_NATIVE)
enum event_kind input_field_kind(const struct field_action *action) {
    switch (action->kind) {
    case FIELD_ACTION_FOCUS:
        return EVENT_KIND_FOCUS;
    case FIELD_ACTION_HOVER:
        return EVENT_KIND_HOVER;
#if ENGINE_API_CONTACT_INPUT
    case FIELD_ACTION_CONTACT:
        switch (action->contact->edge) {
        case CONTACT_EDGE_DOWN:
            return EVENT_KIND_POINTERDOWN;
        case CONTACT_EDGE_UP:
            return EVENT_KIND_POINTERUP;
        case CONTACT_EDGE_CANCEL:
            return EVENT_KIND_POINTERCANCEL;
        }
        UNREACHABLE("contact edge");
#endif
#if ENGINE_API_CONTEXT_INPUT
    case FIELD_ACTION_CONTEXT_MENU:
        return EVENT_KIND_CONTEXTMENU;
#endif
    case FIELD_ACTION_DIALOG:
        return action->dialog->command.some ? EVENT_KIND_PRESS : EVENT_KIND_CANCEL;
    case FIELD_ACTION_CONTROL:
        return action->control.kind == CONTROL_EDIT_ADJUST && !action->control.adjust.commit
                   ? EVENT_KIND_INPUT : EVENT_KIND_CHANGE;
    case FIELD_ACTION_FILES:
        return action->files.length ? EVENT_KIND_CHANGE : EVENT_KIND_ERROR;
    case FIELD_ACTION_CHANGE:
    case FIELD_ACTION_CHOOSE:
        return EVENT_KIND_CHANGE;
    case FIELD_ACTION_BLUR:
        return EVENT_KIND_BLUR;
    case FIELD_ACTION_SUBMIT:
        return EVENT_KIND_SUBMIT;
    }
    UNREACHABLE("field action");
}
#endif

#if EXACT_ENGINE_DEVELOPMENT || (CORE_ENGINE_FORM_CONTROLS && EXACT_DYNAMIC_HOST && !EXACT_NATIVE)
static bool dialog_command(void *context, struct slice name) {
    (void)context;
    return slice_is(name, "showModal") || slice_is(name, "close");
}

bool input_take_terminal_dialog_change(struct core_engine_core_engine *self) {
    return self->session.some
           && state_session_drain_matching_commands(&self->session.value, dialog_command, nullptr).count;
}

bool input_close_terminal_modal_silently(struct core_engine_core_engine *self, struct slice modal_id) {
    if (!self->session.some || !state_session_close_modal(&self->session.value, modal_id))
        return false;
    host_publication_changed(&self->view.status, false);
    return true;
}

bool input_dialog_target(struct core_engine_core_engine *self, const struct properties_properties *props,
                         bool dismissal) {
    struct slice_option tag = {};
    struct core_fault error = {};
    bool dialog = properties_properties_owned(props, STRING_PROPERTY_SEMANTIC_TAG, &tag, &error)
                  && tag.some && slice_is(tag.value, "dialog");
    return dialog || (dismissal && core_engine_core_engine_authored_test(self) && controls_is_dialog(props));
}

struct dialog_delivery {
    struct slot_id invoker;
    const struct dialog_input *input;
    bool (*stale)(void *, struct core_engine_core_engine *);
    void *context;
};

static struct slot_id_option current_dialog(struct core_engine_core_engine *self,
                                             const struct dialog_delivery *delivery) {
    struct slot_id_option none = {};
    if (!self->session.some)
        return none;
    const struct dialog_input *input = delivery->input;
    struct state_session *session = &self->session.value;
    struct slot_id_option dialog =
        state_session_shown_target(session, &self->view.numbers, input->dialog, input->generation);
    if (!dialog.some)
        return none;
    struct reader_projection reader = state_session_reader(session);
    struct text_node_option row = reader_projection_get(&reader, dialog.value);
    if (!row.some || delivery->stale(delivery->context, self))
        return none;
    struct slice_list_option modals = state_session_open_modals(session);
    if (!modals.some || !!modals.value.count != input->top.some
        || (input->top.some && !slice_equal(*LAST(modals.value), input->top.value)))
        return none;
    struct slice_plan_value_list_pair_list pending = state_session_commands(session);
    EACH (command, pending)
        if (dialog_command(nullptr, command->first))
            return none;
    struct core_fault error = {};
    struct slice_option name = {};
    if (!input_dialog_target(self, &row.value.properties, !input->command.some)
        || !properties_properties_owned(&row.value.properties, STRING_PROPERTY_ID, &name, &error)
        || !name.some || !slice_equal(name.value, input->name)
        || core_engine_core_engine_slot_inert(self, &reader, delivery->invoker))
        return none;
    if (input->command.some) {
        if (publication_state_slot_disabled(&self->view, &reader, delivery->invoker))
            return none;
        struct slice_slice_pair_option command = carried_dialog_command_of(session, delivery->invoker);
        if (!command.some || !slice_equal(command.value.first, input->command.value)
            || !slice_equal(command.value.second, input->name))
            return none;
    } else if (!slot_id_equal(delivery->invoker, dialog.value)) {
        return none;
    }
    return dialog;
}

enum verdict input_dispatch_dialog(struct core_engine_core_engine *self, struct slot_id invoker,
                                   const struct dialog_input *input, struct api_write_list *writes,
                                   bool (*stale)(void *, struct core_engine_core_engine *), void *stale_ctx) {
    struct slice command = input->command.some ? input->command.value : TEXT("request-close");
    bool show = slice_is(command, "show-modal"), request = slice_is(command, "request-close");
    if (!show && (!input->top.some || !slice_equal(input->top.value, input->name)
                  || !(request || slice_is(command, "close"))))
        return VERDICT_DROPPED;
    struct dialog_delivery delivery = {invoker, input, stale, stale_ctx};
    struct slot_id_option dialog = current_dialog(self, &delivery);
    if (!dialog.some)
        return VERDICT_DROPPED;
    bool committed = false;
    const struct {
        bool enabled;
        struct slot_id target;
        enum event_kind kind;
    } events[] = {{input->command.some, invoker, EVENT_KIND_PRESS},
                  {request, dialog.value, EVENT_KIND_CANCEL},
                  {!show, dialog.value, EVENT_KIND_CLOSE}};
    for (size_t i = 0; i < sizeof events / sizeof *events; i++) {
        if (!events[i].enabled)
            continue;
        struct slot_id target = events[i].target;
        enum event_kind kind = events[i].kind;
        if (kind == EVENT_KIND_CLOSE) {
            input_close_terminal_modal_silently(self, input->name);
            committed = true;
        }
        struct state_session *session = &self->session.value;
        if (!state_session_handler(session, target, kind).some)
            continue;
        state_session_drain_named_commands(session, TEXT("preventDefault"));
        uint32_t before = self->log.refused.count;
        enum verdict verdict;
        if (kind == EVENT_KIND_PRESS && input->release.some) {
            verdict = VERDICT_APP_REFUSED;
#if !(EXACT_IOS || EXACT_ANDROID)
            if (mouse_release_valid(input->release.value))
                verdict = core_engine_core_engine_deliver_mouse(self, target, input->release.value, writes);
#endif
        } else {
            verdict = core_engine_core_engine_deliver_action(self, target, kind,
                                                             (struct plan_value_option){}, writes);
        }
        if (verdict != VERDICT_ACCEPTED) {
            if (!committed)
                return verdict;
            // A later refusal cannot undo a prior write or restore the dismissed dialog.
            if (self->log.refused.count > before)
                self->log.refused.count = before;
            return VERDICT_ACCEPTED;
        }
        committed = true;
        if (state_session_drain_named_commands(session, TEXT("preventDefault")).count
            || kind == EVENT_KIND_CLOSE || !slot_id_option_equal(current_dialog(self, &delivery), dialog))
            return VERDICT_ACCEPTED;
    }
    if (show) {
        struct reader_projection reader = state_session_reader(&self->session.value);
        struct text_node_option row = reader_projection_get(&reader, dialog.value);
        if (row.some) {
            struct bool_option inert = properties_properties_flag(&row.value.properties, GENERATED_PROP_ID_INERT);
            if (inert.some && inert.value)
                return committed ? VERDICT_ACCEPTED : VERDICT_DROPPED;
        }
        state_session_open_modal(&self->session.value, input->name);
        host_publication_changed(&self->view.status, false);
    }
    return VERDICT_ACCEPTED;
}
#endif

#if EXACT_DYNAMIC_HOST && !EXACT_NATIVE
#if CORE_ENGINE_FORM_CONTROLS
static bool dialog_routed(void *context, struct core_engine_core_engine *self) {
    (void)context;
    return host_publication_routed(&self->view.status);
}
#endif

#if CORE_ENGINE_CONTACT_INPUT
static enum verdict field_contact(struct core_engine_core_engine *self, uint32_t node,
                                   const struct field_action *action, struct api_write_list *writes) {
    const struct contact *contact = action->contact;
    struct state_session_ref_slot_id_pair_option mounted = core_engine_core_engine_mounted_node(self, node);
    if (!mounted.some)
        return VERDICT_DROPPED;
    struct state_session *session = mounted.value.first;
    struct slot_id id = mounted.value.second;
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), id);
    if (!site.some || site.value.first != SCENE_KIND_RANGE)
        return VERDICT_DROPPED;
    struct reader_projection reader = state_session_reader(session);
    bool down = contact->edge == CONTACT_EDGE_DOWN;
    if (down && (publication_state_slot_disabled(&self->view, &reader, id)
                 || core_engine_core_engine_slot_inert(self, &reader, id)))
        return VERDICT_DROPPED;
    enum event_kind kind = input_field_kind(action);
    if (kind == EVENT_KIND_POINTERCANCEL && !state_session_handler(session, id, kind).some)
        kind = EVENT_KIND_POINTERUP;
    if (!state_session_handler(session, id, kind).some)
        return VERDICT_DROPPED;
    struct slice pointer = contact->pointer == POINTER_TYPE_MOUSE ? TEXT("mouse")
                           : contact->pointer == POINTER_TYPE_TOUCH ? TEXT("touch") : TEXT("pen");
    struct plan_value_option_x2 extra = {};
    if (plan_names_primary(self->plan))
        extra.at[0] = (struct plan_value_option){true, {.kind = PLAN_VALUE_BOOL, .bool_ = true}};
    if (plan_names_character(self->plan))
        extra.at[1] = (struct plan_value_option){true, PLAN_VALUE_NONE};
    struct f64_x2 client = {{contact->at.client.at[0], contact->at.client.at[1]}};
    struct f64_x2 offset = core_engine_core_engine_release_offset(&self->view, session, node, contact->at);
    struct plan_value record = input_pointer_record(pointer, offset, client, 0, down ? 1 : 0,
                                                     contact->pressure, contact->at.modifiers, extra);
    return core_engine_core_engine_deliver_action_args(self, id, kind, LIST_OF(struct plan_value_list, record),
                                                       writes);
}
#endif

enum verdict input_dispatch_field(struct core_engine_core_engine *self, uint32_t node,
                                  const struct field_action *action, struct api_write_list *writes) {
#if CORE_ENGINE_CONTACT_INPUT
    if (action->kind == FIELD_ACTION_CONTACT)
        return field_contact(self, node, action, writes);
#endif
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    struct slot_id_option resolved = reader_projection_resolve(&reader, node);
    if (!resolved.some)
        return VERDICT_DROPPED;
    struct slot_id id = resolved.value;
    if (core_engine_core_engine_slot_inert(self, &reader, id)
        || publication_state_slot_disabled(&self->view, &reader, id))
        return VERDICT_DROPPED;
    enum event_kind kind = input_field_kind(action);
    switch (action->kind) {
    case FIELD_ACTION_FOCUS:
    case FIELD_ACTION_CHANGE:
    case FIELD_ACTION_BLUR:
    case FIELD_ACTION_SUBMIT:
        break;
#if CORE_ENGINE_FORM_CONTROLS
    case FIELD_ACTION_HOVER: {
        const struct computed_style *style = core_session_computed_style(state_session_core(session), id);
        if (!style || !state_session_handler(session, id, kind).some)
            return VERDICT_DROPPED;
        struct bool_option interactive = computed_style_interactive(style);
        if (interactive.some && !interactive.value)
            return VERDICT_DROPPED;
        struct plan_value_option value = {true, {.kind = PLAN_VALUE_BOOL, .bool_ = action->hover}};
        return core_engine_core_engine_deliver_action(self, id, kind, value, writes);
    }
    case FIELD_ACTION_DIALOG:
        return input_dispatch_dialog(self, id, action->dialog, writes, dialog_routed, nullptr);
#endif
#if CORE_ENGINE_CONTEXT_INPUT
    case FIELD_ACTION_CONTEXT_MENU:
        if (!state_session_handler(session, id, kind).some)
            return VERDICT_DROPPED;
        return core_engine_core_engine_deliver_action(self, id, kind, (struct plan_value_option){}, writes);
#endif
    default:
#if CORE_ENGINE_FORM_CONTROLS
        return input_dispatch_shown_control(self, node, id, action, writes);
#else
        return VERDICT_APP_REFUSED;
#endif
    }
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), id);
    if (!site.some || site.value.first != SCENE_KIND_FIELD)
        return VERDICT_DROPPED;
    if (action->kind == FIELD_ACTION_FOCUS || action->kind == FIELD_ACTION_BLUR) {
        bool entering = action->kind == FIELD_ACTION_FOCUS;
        struct slot_id_option other =
            core_engine_core_engine_focus_other(self, entering ? action->focus : action->blur, entering);
        return core_engine_core_engine_dispatch_focus(self, id, entering, other, writes, VERDICT_DROPPED);
    }
    bool changed = action->kind == FIELD_ACTION_CHANGE;
    if (!state_session_handler(session, id, kind).some || (changed && core_engine_core_engine_locked_field(self, id)))
        return VERDICT_DROPPED;
    struct plan_value_option value = {};
    if (changed)
        value = (struct plan_value_option){true, plan_value_str(action->change)};
    return core_engine_core_engine_deliver_action(self, id, kind, value, writes);
}
#endif
