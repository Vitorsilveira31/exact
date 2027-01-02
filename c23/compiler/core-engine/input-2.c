// engine/core-engine/src/input.rs
#include "core-engine.h"
#include "development-menus.h"
#include "development-turn.h"
#include "development-viewport.h"
#include "development-views.h"
#include "input/dispatch.h"
#if !EXACT_NATIVE
#include "publisher.h"
#endif

#if EXACT_NATIVE
static bool scene_kind_is_view(uint32_t kind) {
    struct scene_kind_option view = scene_kind_of(kind);
    return view.some && (view.value == SCENE_KIND_NATIVE_VIEW || view.value == SCENE_KIND_WEB_VIEW);
}

// input.rs:416-453
bool core_engine_core_engine_reachable(struct core_engine_core_engine *self,
                                       const struct snapshot_snapshot *scene, struct scene_target t,
                                       enum native_event kind) {
    (void)self;
    const struct scene_item *item = snapshot_snapshot_item(scene, t.node);
    if (!item)
        return false;
    const struct scene_node *node = &item->node;
    bool field_event = kind == NATIVE_EVENT_FOCUS || kind == NATIVE_EVENT_BLUR || kind == NATIVE_EVENT_KEY
                       || kind == NATIVE_EVENT_TOGGLE || kind == NATIVE_EVENT_REQUEST_CLOSE
                       || kind == NATIVE_EVENT_MARKED_INPUT || kind == NATIVE_EVENT_COMPOSITION_START
                       || kind == NATIVE_EVENT_COMPOSITION_END
#if CORE_ENGINE_SELECTION_EVENTS
                       || kind == NATIVE_EVENT_SELECTION_CHANGE || kind == NATIVE_EVENT_RANGE_REPLACEMENT
#endif
        ;
    bool has_href = u64_scene_href_slice_pair_map_get(scene->sides.hrefs, t.node) != nullptr;
    bool chrome = kind == NATIVE_EVENT_ACTIVATE || (kind == NATIVE_EVENT_NAVIGATE && has_href)
                  || (field_event && node->kind == SCENE_KIND_FIELD);
    // A view reports on its own, so another page over it does not stop the report.
    // A search can also close after its field was disabled.
    bool enabled = (node->flags & FLAG_DISABLED) == 0 || kind == NATIVE_EVENT_TOGGLE;
    bool report_kind =
        (kind == NATIVE_EVENT_LOAD || kind == NATIVE_EVENT_MESSAGE) && scene_kind_is_view(node->kind);
#if !EXACT_CORE_PRODUCT || EXACT_APPLE_WORLD
    bool canvas_kind =
        (kind == NATIVE_EVENT_IMAGE_ERROR || kind == NATIVE_EVENT_MESSAGE) && node->kind == SCENE_KIND_CANVAS;
#endif
    return enabled
           && (!snapshot_snapshot_inert(scene, t.node)
               || (chrome && snapshot_snapshot_accepts_target(scene, t))
               || (report_kind && !snapshot_snapshot_authored_inert(scene, t.node))
#if !EXACT_CORE_PRODUCT || EXACT_APPLE_WORLD
               || (canvas_kind && !snapshot_snapshot_authored_inert(scene, t.node))
#endif
           );
}
#endif

struct accepts_inert {
    struct core_engine_core_engine *self;
    const struct snapshot_snapshot *scene;
};

static bool accepts_shown_inert(void *context, uint32_t node) {
    struct accepts_inert *inert = context;
    return core_engine_core_engine_scene_inert(inert->self, inert->scene, node);
}

static bool accepts_shown_scene(void *context, const struct snapshot_snapshot *scene, struct scene_target t) {
    struct accepts_inert inert = {context, scene};
    return snapshot_snapshot_accepts_target_with(scene, t, accepts_shown_inert, &inert);
}

#if (CORE_ENGINE_FORM_CONTROLS || CORE_ENGINE_CONTEXT_INPUT) && EXACT_DYNAMIC_HOST && !EXACT_NATIVE
// The field arm of accepts_shown: the kind the event needs, and whether a press may end on a
// disabled or covered range.
struct field_accept {
    struct core_engine_core_engine *self;
    bool has_kind;
    enum scene_kind kind;
    bool ends;
};

static bool field_accepts(void *context, const struct snapshot_snapshot *scene, struct scene_target t) {
    const struct field_accept *accept = context;
    if (t.revision > scene->header.revision)
        return false;
    const struct scene_item *item = snapshot_snapshot_item(scene, t.node);
    if (!item)
        return false;
    const struct scene_node *node = &item->node;
    if (node->generation != t.generation)
        return false;
    if (accept->has_kind) {
        struct scene_kind_option kind = scene_kind_of(node->kind);
        if (!kind.some || kind.value != accept->kind)
            return false;
    }
    return accept->ends
           || ((node->flags & FLAG_DISABLED) == 0
               && !core_engine_core_engine_scene_inert(accept->self, scene, t.node));
}
#endif

// input.rs:455-501
bool core_engine_core_engine_accepts_shown(struct core_engine_core_engine *self, struct scene_target target,
                                           const struct api_event *input) {
#if (CORE_ENGINE_FORM_CONTROLS || CORE_ENGINE_CONTEXT_INPUT) && EXACT_DYNAMIC_HOST && !EXACT_NATIVE
    if (input->kind == API_EVENT_FIELD) {
        // Receiving a crossing, a secondary click or a control action need not grant a press.
        const struct field_action *action = &input->field.action;
        struct field_accept accept = {self, false, SCENE_KIND_BOX, false};
#if CORE_ENGINE_CONTACT_INPUT
        // A press also ends on a range that the app disabled or covered since.
        accept.ends = action->kind == FIELD_ACTION_CONTACT && action->contact->edge != CONTACT_EDGE_DOWN;
#endif
        switch (action->kind) {
#if CORE_ENGINE_CONTEXT_INPUT
        case FIELD_ACTION_CONTEXT_MENU:
#endif
        case FIELD_ACTION_HOVER:
            break;
        case FIELD_ACTION_CONTROL:
            if (action->control.kind != CONTROL_EDIT_ADJUST && action->control.kind != CONTROL_EDIT_COMMIT)
                return core_engine_core_engine_displayed(self, target, accepts_shown_scene, self).some;
            accept.has_kind = true;
            accept.kind = SCENE_KIND_RANGE;
            break;
#if CORE_ENGINE_CONTACT_INPUT
        case FIELD_ACTION_CONTACT:
            accept.has_kind = true;
            accept.kind = SCENE_KIND_RANGE;
            break;
#endif
        case FIELD_ACTION_DIALOG:
            if (action->dialog->command.some)
                return core_engine_core_engine_displayed(self, target, accepts_shown_scene, self).some;
            accept.has_kind = true;
            accept.kind = SCENE_KIND_BOX;
            break;
        default:
            return core_engine_core_engine_displayed(self, target, accepts_shown_scene, self).some;
        }
        return core_engine_core_engine_displayed(self, target, field_accepts, &accept).some;
    }
#endif
    (void)input;
    return core_engine_core_engine_displayed(self, target, accepts_shown_scene, self).some;
}

struct displayed_accepts {
    bool (*accepts)(void *context, const struct snapshot_snapshot *, struct scene_target);
    void *context;
};

static bool displayed_published(void *context, struct core_engine_core_engine *engine,
                                struct scene_target t) {
    const struct displayed_accepts *a = context;
#if EXACT_NATIVE
    return a->accepts(a->context, producer_snapshot(&engine->view.scene), t);
#else
    return a->accepts(a->context, publisher_snapshot(&engine->view.scene), t);
#endif
}

// input.rs:503-513
struct slot_id_option core_engine_core_engine_displayed(
    struct core_engine_core_engine *self, struct scene_target target,
    bool (*accepts)(void *context, const struct snapshot_snapshot *, struct scene_target), void *context) {
    struct displayed_accepts published = {accepts, context};
    return core_engine_core_engine_displayed_by(self, target, displayed_published, &published, accepts,
                                                context);
}

#if EXACT_NATIVE
struct displayed_read {
    struct scene_target *target;
    bool (*accepts)(void *context, const struct snapshot_snapshot *, struct scene_target);
    void *context;
    struct slot_id id;
};

static struct slot_id_option displayed_read_scene(void *context, const struct snapshot_snapshot *scene) {
    struct displayed_read *read = context;
    read->target->revision = scene->header.revision;
    if (read->accepts(read->context, scene, *read->target))
        return (struct slot_id_option){true, read->id};
    return (struct slot_id_option){};
}
#endif

// input.rs:517-565
struct slot_id_option core_engine_core_engine_displayed_by(
    struct core_engine_core_engine *self, struct scene_target target,
    bool (*published)(void *context, struct core_engine_core_engine *, struct scene_target),
    void *published_context,
    bool (*accepts)(void *context, const struct snapshot_snapshot *, struct scene_target),
    void *accepts_context) {
    struct state_session_ref_slot_id_pair_option shown =
        core_engine_core_engine_shown_node(self, target.node, target.generation);
    if (!shown.some)
        return (struct slot_id_option){};
    struct state_session *s = shown.value.first;
    struct slot_id id = shown.value.second;
    if (host_publication_recovering(&self->view.status) || !published(published_context, self, target))
        return (struct slot_id_option){};
    if (self->view.last.some && host_publication_offset_only(&self->view.status, state_session_core(s)))
        return (struct slot_id_option){true, id};
    if (host_publication_dirty(&self->view.status) && self->plan->router.some) {
        // A design replacement discards the base and requires a fresh walk.
        if (self->view.last.some) {
            struct scene_base base = core_session_scene_base(state_session_core(s));
            uint64_t frozen = base.frozen.some ? base.frozen.value : base.acknowledged;
            if (!host_publication_routed(&self->view.status)
                && (base.head == frozen
                    || core_engine_core_engine_pending_preserves_published_input(self, s, base.head)))
                return (struct slot_id_option){true, id};
#if EXACT_NATIVE
            struct displayed_read read = {&target, accepts, accepts_context, id};
            struct slot_id_option_option shown_now =
                core_engine_core_engine_with_input_scene_slot_id_option(self, displayed_read_scene, &read);
            if (!shown_now.some)
                return (struct slot_id_option){};
            return shown_now.value;
#endif
        }
        struct core_plan_paint_reader style = state_session_style_reader(s);
        struct helpers_projection_node_numbers_pair projection = {};
        struct slice error = {};
        if (!publication_state_project(&self->view, &style, &projection, &error))
            return (struct slot_id_option){};
#if EXACT_NATIVE
        struct producer producer = {};
        if (!producer_new(producer_session(&self->view.scene), self->view.generation, &producer, &error))
            return (struct slot_id_option){};
        struct scene_revision_option walked = {};
        if (!producer_walked(&producer, projection.first.tables, &walked, &error))
            return (struct slot_id_option){};
        target.revision = producer_snapshot(&producer)->header.revision;
        if (accepts(accepts_context, producer_snapshot(&producer), target))
            return (struct slot_id_option){true, id};
        return (struct slot_id_option){};
#else
        struct publisher fresh = {};
        struct scene_revision_option revision = {};
        if (!publisher_new(self->view.scene.session, self->view.generation, &fresh, &error)
            || !publisher_make(&fresh, nullptr, &projection.first.tables, &revision, &error))
            return (struct slot_id_option){};
        const struct snapshot_snapshot *shown_now = publisher_snapshot(&fresh);
        target.revision = shown_now->header.revision;
        if (accepts(accepts_context, shown_now, target))
            return (struct slot_id_option){true, id};
        return (struct slot_id_option){};
#endif
    }
    return (struct slot_id_option){true, id};
}

// input.rs:567-575
struct u32_option core_engine_core_engine_slot_generation(struct core_engine_core_engine *self,
                                                          struct slot_id id) {
    if (!self->session.some)
        return (struct u32_option){};
    struct state_session *session = &self->session.value;
    struct core_plan_paint_reader style = state_session_style_reader(session);
    struct reader_projection reader = core_session_reader(core_plan_paint_reader_deref(&style));
    struct text_node_option row = reader_projection_get(&reader, id);
    if (!row.some)
        return (struct u32_option){};
    uint32_t mount = row.value.mount_generation;
    struct u32_option list = core_plan_paint_reader_list_generation(&style, id);
    return (struct u32_option){true, list.some ? list.value : mount};
}

// input.rs:577-582
struct event_kind_option core_engine_core_engine_edit_kind(struct core_engine_core_engine *self,
                                                           struct slot_id id) {
    if (!self->session.some)
        return (struct event_kind_option){};
    struct state_session *session = &self->session.value;
    static const enum event_kind KINDS[] = {EVENT_KIND_INPUT, EVENT_KIND_CHANGE};
    for (size_t i = 0; i < sizeof KINDS / sizeof *KINDS; i++) {
        if (state_session_handler(session, id, KINDS[i]).some)
            return (struct event_kind_option){true, KINDS[i]};
    }
    return (struct event_kind_option){};
}

#if !EXACT_NATIVE || !EXACT_CORE_PRODUCT
// input.rs:585-587
bool core_engine_core_engine_hostless_input(struct core_engine_core_engine *self) {
#if EXACT_NATIVE
    const struct native_tables *tables = self->admitted.links.native;
    if (tables && tables->preview)
        return true;
    return core_engine_core_engine_authored_test(self);
#else
    (void)self;
    return true;
#endif
}
#endif

// input.rs:589-595
bool core_engine_core_engine_authored_test(struct core_engine_core_engine *self) {
    (void)self;
#if EXACT_ENGINE_DEVELOPMENT
    if (self->inspect.dev)
        return self->inspect.dev->authored;
#endif
    return false;
}

// input.rs:597-604
enum verdict core_engine_core_engine_dispatch(struct core_engine_core_engine *self, struct api_event *event,
                                              struct api_write_list *writes) {
    return core_engine_core_engine_dispatch_event(self, event, writes
#if EXACT_ENGINE_DEVELOPMENT
                                                  ,
                                                  nullptr
#endif
    );
}

static uint32_t press_node(const struct api_event *event) {
    switch (event->kind) {
    case API_EVENT_PRESS:
        return event->press.node;
    case API_EVENT_MOUSE_PRESS:
        return event->mouse_press.node;
    case API_EVENT_TEXT:
        return event->text.node;
    case API_EVENT_ENTER:
        return event->enter.node;
    case API_EVENT_PASTE:
        return event->paste.node;
    case API_EVENT_CONTEXT_MENU:
        return event->context_menu.node;
    default:
        UNREACHABLE("press_node: not a pressable event");
    }
}

#if EXACT_ENGINE_DEVELOPMENT
static enum verdict authored_text(struct core_engine_core_engine *self, struct slot_id id,
                                  enum event_kind kind, const struct properties_properties *props,
                                  struct slice data, bool paste, struct api_write_list *writes) {
    struct bool_option editable = properties_properties_flag(props, GENERATED_PROP_ID_EDITABLE);
    if ((editable.some && !editable.value) || !dev_focusable_mount(self, id).some)
        return VERDICT_DROPPED;
    bool pasted = paste && state_session_handler(&self->session.value, id, EVENT_KIND_PASTE).some;
    if (pasted) {
        struct plan_value_list fields = LIST_OF(struct plan_value_list, plan_value_str(data),
                                                 plan_value_list((struct plan_value_list){}));
        if (queries_paste_html_required(self->plan))
            PUSH(&fields, PLAN_VALUE_NONE);
        struct plan_value_option event = {true, plan_value_record(fields)};
        enum verdict verdict =
            core_engine_core_engine_deliver_action(self, id, EVENT_KIND_PASTE, event, writes);
        if (verdict != VERDICT_ACCEPTED)
            return verdict;
        if (!core_engine_core_engine_edit_kind(self, id).some || !dev_focusable_mount(self, id).some
            || core_engine_core_engine_locked_field(self, id))
            return VERDICT_ACCEPTED;
    }
    struct slice text = data;
    if (paste) {
        // The paste handler can replace the value before the default edit.
        struct reader_projection reader = state_session_reader(&self->session.value);
        struct text_node_option row = reader_projection_get(&reader, id);
        struct slice_option current = {};
        struct core_fault error = {};
        if (!properties_properties_owned(row.some ? &row.value.properties : props, STRING_PROPERTY_VALUE,
                                         &current, &error))
            return VERDICT_COMMIT_REFUSED;
        if (current.some)
            text = format("{}{}", current.value, data);
    }
    size_t caret = 0;
    for (uint32_t i = 0; i < text.length;)
        caret += next_code_point(text, &i) > 0xffff ? 2 : 1;
    struct plan_value value = plan_value_str(text);
    struct plan_value record = core_plan_input_record(
        &value, false, (struct size_x2){{caret, caret}}, TEXT("none"),
        paste ? TEXT("insertFromPaste") : TEXT("insertText"), (struct slice_option){true, data}, false);
    uint32_t refused = self->log.refused.count;
    enum verdict verdict = core_engine_core_engine_deliver_action_args(
        self, id, kind, LIST_OF(struct plan_value_list, value, record), writes);
    if (pasted && verdict != VERDICT_ACCEPTED) {
        if (self->log.refused.count > refused)
            self->log.refused.count = refused;
        return VERDICT_ACCEPTED;
    }
    return verdict;
}
#endif

// input.rs:654-788
static enum verdict dispatch_press(struct core_engine_core_engine *self, struct api_event *event,
                                   struct api_write_list *writes
#if EXACT_ENGINE_DEVELOPMENT
                                   ,
                                   struct development_detail *detail
#endif
) {
    uint32_t node = press_node(event);
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct slot_id_option resolved = node_numbers_resolve(&self->view.numbers, &reader, node);
    if (!resolved.some)
        return VERDICT_COMMIT_REFUSED;
    struct slot_id id = resolved.value;
    if (core_engine_core_engine_slot_inert(self, &reader, id)
        || publication_state_slot_disabled(&self->view, &reader, id))
        return VERDICT_DROPPED;
    bool paste = event->kind == API_EVENT_PASTE;
    enum event_kind kind = EVENT_KIND_PRESS;
    struct plan_value_option payload = {};
    if (event->kind == API_EVENT_TEXT || event->kind == API_EVENT_PASTE) {
        struct slice text = event->kind == API_EVENT_TEXT ? event->text.text : event->paste.text;
        struct text_node_option row = reader_projection_get(&reader, id);
        if (!row.some)
            return VERDICT_DROPPED;
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(&self->view.sites, state_session_core(&self->session.value), id);
        struct event_kind_option edit = core_engine_core_engine_edit_kind(self, id);
        kind = edit.some ? edit.value : EVENT_KIND_INPUT;
#if EXACT_ENGINE_DEVELOPMENT
        if (site.some && site.value.first == SCENE_KIND_FIELD && core_engine_core_engine_authored_test(self))
            return authored_text(self, id, kind, &row.value.properties, text, paste, writes);
        kind = dev_authored_kind(self, id, kind);
#endif
        // In HTML, `readonly` does not apply to a colour.
        if (!(site.some && site.value.first == SCENE_KIND_COLOR)
            && core_engine_core_engine_locked_field(self, id))
            return VERDICT_DROPPED;
        if (paste)
            return VERDICT_APP_REFUSED;
#if !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || EXACT_COLOR_INPUT
        if (site.some && controls_settles_text(site.value.first))
            return core_engine_core_engine_dispatch_settled_text(self, id, site.value.first, text, writes
#if EXACT_ENGINE_DEVELOPMENT
                                                                 ,
                                                                 detail
#endif
            );
#endif
#if !EXACT_CORE_PRODUCT
        if (site.some && site.value.first != SCENE_KIND_FIELD) {
            struct scene_kind_slice_pair_option control_text = {true, {site.value.first, text}};
            struct verdict_option verdict =
                core_engine_core_engine_dispatch_hostless_control(self, id, control_text, writes
#if EXACT_ENGINE_DEVELOPMENT
                                                                  ,
                                                                  detail
#endif
                );
            if (verdict.some)
                return verdict.value;
        }
#endif
        struct slice_option control = {};
        if (site.some)
            control = publication_sites_control(&self->view.sites, site.value.second);
        if (carried_control_is(&row.value.properties, control, TEXT("range"))) {
            struct slice trimmed = slice_trim(text);
            double number;
            if (!slice_f64(trimmed, &number) || !isfinite(number))
                return VERDICT_COMMIT_REFUSED;
            payload = (struct plan_value_option){true, {.kind = PLAN_VALUE_NUMBER, .number = number}};
        } else {
            payload = (struct plan_value_option){true, plan_value_str(text)};
        }
    } else {
#if EXACT_ENGINE_DEVELOPMENT
        struct verdict_option activated = dev_authored_activation(self, id, event, writes);
        if (activated.some)
            return activated.value;
#endif
        if (event->kind != API_EVENT_PRESS && event->kind != API_EVENT_MOUSE_PRESS)
            return VERDICT_APP_REFUSED;
        if (!state_session_handler(&self->session.value, id, EVENT_KIND_PRESS).some) {
            struct slice_slice_pair_option href_and_target = {};
            struct text_node_option row = reader_projection_get(&reader, id);
            if (row.some) {
                struct slice_option target = carried_target_prop(&row.value.properties);
                struct slice link_target = target.some ? target.value : (struct slice){};
                struct slice_option href = {};
                struct core_fault error = {};
                if (properties_properties_owned(&row.value.properties, STRING_PROPERTY_HREF, &href, &error)
                    && href.some)
                    href_and_target = (struct slice_slice_pair_option){true, {href.value, link_target}};
            }
            bool empty_link = href_and_target.some && href_and_target.value.first.length == 0;
            if (href_and_target.some && !empty_link) {
                struct slice href = href_and_target.value.first;
                struct verdict_option opened =
                    core_engine_core_engine_open_link_target(self, href, href_and_target.value.second);
                if (opened.some)
                    return opened.value;
                // A target that opens no window here navigates in place.
                if (slice_starts(href, TEXT("/")) && !slice_starts(href, TEXT("//")))
                    return core_engine_core_engine_navigate_link(self, id, href, (struct slice_option){},
                                                                 writes);
            }
#if EXACT_NATIVE && EXACT_INVOKERS
            if (!core_engine_core_engine_authored_test(self)
                && core_engine_core_engine_idle_invoker(self, id).some)
                return VERDICT_ACCEPTED;
#endif
            struct slice_slice_pair_option dialog = carried_dialog_command_of(&self->session.value, id);
            if (dialog.some)
                return carried_run_dialog_command_button(&self->session.value, dialog.value.first,
                                                         dialog.value.second);
#if !EXACT_CORE_PRODUCT
            struct verdict_option hostless = core_engine_core_engine_dispatch_hostless_control(
                self, id, (struct scene_kind_slice_pair_option){}, writes
#if EXACT_ENGINE_DEVELOPMENT
                ,
                detail
#endif
            );
            if (hostless.some)
                return hostless.value;
#endif
            // Hosts report a refused turn as an error and ignore a dropped press.
            bool doubles = EXACT_HOST_APPKIT
                           && state_session_handler(&self->session.value, id, EVENT_KIND_DBLCLICK).some;
            if (empty_link || doubles)
                return VERDICT_DROPPED;
        }
#if !(EXACT_ANDROID || EXACT_IOS)
        if (event->kind == API_EVENT_MOUSE_PRESS)
            return core_engine_core_engine_deliver_mouse(self, id, event->mouse_press.release, writes);
#endif
    }
    return core_engine_core_engine_deliver_action(self, id, kind, payload, writes);
}

// input.rs:606-839
enum verdict core_engine_core_engine_dispatch_event(struct core_engine_core_engine *self,
                                                    struct api_event *event, struct api_write_list *writes
#if EXACT_ENGINE_DEVELOPMENT
                                                    ,
                                                    struct development_detail *detail
#endif
) {
    if (!self->session.some)
        return event->kind == API_EVENT_OBSERVED ? VERDICT_DROPPED : VERDICT_ENDED;
    switch (event->kind) {
    case API_EVENT_FIELD:
#if EXACT_DYNAMIC_HOST && !EXACT_NATIVE
        return input_dispatch_field(self, event->field.node, &event->field.action, writes);
#else
        return VERDICT_APP_REFUSED;
#endif
    case API_EVENT_KEYBOARD_HEIGHT:
        return core_engine_core_engine_posted_keyboard(self, event->keyboard_height.points, writes);
    case API_EVENT_PICK:
#if EXACT_ENGINE_DEVELOPMENT
        return input_authored_pick(self, event->pick.node, event->pick.wire, writes);
    case API_EVENT_KEY:
        return dev_authored_key(self, event->key.node, event->key.key, writes);
    case API_EVENT_REVEAL:
        return dev_authored_reveal(self, event->reveal.node, writes);
    case API_EVENT_TOUCH:
        return dev_authored_touch(self, event->touch, writes);
    case API_EVENT_VIEW:
        return dev_authored_view_event(self, &event->view, writes);
#else
#if !EXACT_CORE_PRODUCT
    case API_EVENT_KEY:
    case API_EVENT_REVEAL:
    case API_EVENT_TOUCH:
    case API_EVENT_VIEW:
#endif
        return VERDICT_APP_REFUSED;
#endif
    case API_EVENT_CLOCK: {
        if (!event->clock.by_ms.some && self->timing.clock)
            return VERDICT_APP_REFUSED;
        double delta = event->clock.by_ms.some ? event->clock.by_ms.value : 0.;
        struct state_session *session = &self->session.value;
        double before = state_session_now(session);
        struct action_fault_u32_event_error_trap error = {};
        if (!isfinite(delta) || delta < 0. || !state_session_advance(session, delta, &error))
            return VERDICT_APP_REFUSED;
        // The record names the advance the clock settled, after rounding.
        event->clock.by_ms = (struct f64_option){true, state_session_now(session) - before};
        return VERDICT_ACCEPTED;
    }
    case API_EVENT_PRESS:
    case API_EVENT_MOUSE_PRESS:
    case API_EVENT_TEXT:
    case API_EVENT_ENTER:
    case API_EVENT_PASTE:
    case API_EVENT_CONTEXT_MENU:
        return dispatch_press(self, event, writes
#if EXACT_ENGINE_DEVELOPMENT
                              ,
                              detail
#endif
        );
    case API_EVENT_BACK:
#if EXACT_ENGINE_DEVELOPMENT
        {
            struct verdict_option back = dev_authored_back(self, writes);
            if (back.some)
                return back.value;
        }
#endif
        if (!self->plan->router.some)
            return VERDICT_ACCEPTED;
#if EXACT_NATIVE && EXACT_HOST_APPKIT
        // macOS: a withheld back history drops the event (input.rs:792-795).
        if (self->view.sites.history_policy && core_engine_core_engine_back_withheld(self))
            return VERDICT_DROPPED;
#endif
#if EXACT_NATIVE || !EXACT_CORE_PRODUCT
        if (back_guard_enabled(self->view.sites.back_guards, self->plan))
            return core_engine_core_engine_dispatch_back_guard(self, writes);
#endif
        return core_engine_core_engine_back(self, writes);
#if EXACT_NATIVE || EXACT_IOS
    case API_EVENT_TRAVERSE:
        return core_engine_core_engine_traverse(self, event->traverse.shown, event->traverse.outlet,
                                                event->traverse.source, event->traverse.destination, writes);
#endif
    case API_EVENT_DISMISS_MODAL:
        if (!self->plan->router.some)
            return VERDICT_ACCEPTED;
        return core_engine_core_engine_dismiss_modal_writes(self, event->dismiss_modal.modal_root_visit,
                                                            writes);
    case API_EVENT_SCROLL: {
        struct api_scroll_position_option position = {};
        enum verdict error = VERDICT_ACCEPTED;
        bool ok = core_engine_core_engine_scroll_event(self, event->scroll.node, event->scroll.motion, writes,
                                                       &position, &error);
        event->scroll.position = ok ? position : (struct api_scroll_position_option){};
        return ok ? VERDICT_ACCEPTED : error;
    }
    case API_EVENT_SHOWN:
        return VERDICT_DROPPED;
    case API_EVENT_OBSERVED:
#if EXACT_NATIVE
        if (event->observed.record.session != producer_session(&self->view.scene))
            return VERDICT_WRONG_SESSION;
#else
        if (event->observed.record.session != self->view.scene.session)
            return VERDICT_WRONG_SESSION;
#endif
        if (event->observed.record.generation != self->view.generation)
            return VERDICT_STALE_GENERATION;
        return core_engine_core_engine_observed(self, event->observed.record, event->observed.value, writes);
#if EXACT_NATIVE
    case API_EVENT_NATIVE: {
        struct builder value = {};
        put(&value, event->native.value);
        return core_engine_core_engine_dispatch_native(self, event->native.target, event->native.kind,
                                                       event->native.request, &value, writes);
    }
    case API_EVENT_SUBMIT:
        return core_engine_core_engine_submit_field(self, event->submit.target, writes);
#endif
    }
    UNREACHABLE("dispatch_event: unknown event");
}
