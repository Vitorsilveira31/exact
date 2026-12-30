// engine/core-engine/src/input/controls.rs
#include "../core-engine.h"
#include "../development-menus.h"
#include "dispatch.h"

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)                                             \
    && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || EXACT_COLOR_INPUT)
#if EXACT_ENGINE_DEVELOPMENT
static enum verdict core_engine_core_engine_deliver_input_then_change(
    struct core_engine_core_engine *self, struct slot_id id, struct bool_bool_pair events,
    bool (*still_valid)(void *context, struct core_engine_core_engine *,
                        const struct properties_properties *),
    void *context, struct plan_value payload, struct plan_value record, struct api_write_list *writes,
    struct slice_option *change_handler);
#else
static enum verdict core_engine_core_engine_deliver_input_then_change(
    struct core_engine_core_engine *self, struct slot_id id, struct bool_bool_pair events,
    bool (*still_valid)(void *context, struct core_engine_core_engine *,
                        const struct properties_properties *),
    void *context, struct plan_value payload, struct plan_value record, struct api_write_list *writes);
#endif
#endif
#if CORE_ENGINE_FORM_CONTROLS && EXACT_DYNAMIC_HOST && !EXACT_NATIVE
// The topmost open modal, or none.
static struct slice_option top_open_modal(struct state_session *session) {
    struct slice_list_option open = state_session_open_modals(session);
    if (!open.some || !open.value.count)
        return (struct slice_option){};
    return (struct slice_option){true, *LAST(open.value)};
}
#endif
#if !EXACT_CORE_PRODUCT
static struct slot_id_u32_pair_option core_engine_core_engine_enabled_option(
    struct core_engine_core_engine *self, struct slot_id id, struct slice text,
    struct slot_id_option original);
static struct plan_value_option core_engine_core_engine_toggled_options(struct core_engine_core_engine *self,
                                                                        struct slot_id id, struct slice text);
#endif
#if EXACT_ENGINE_DEVELOPMENT
// Marks a turn that ran no action: its handler is dropped and the skip is recorded.
static void development_detail_skip_action(struct development_detail *detail) {
    detail->handler = (struct slice_option){};
    detail->skipped_action = true;
}
#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)                                             \
    && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || EXACT_COLOR_INPUT)
// controls.rs:375-430
// Deliver `input` then `change` in one turn, preserving an accepted `input` commit if a trailing
// `change` refuses (so checkpoint reopen stays aligned with committed writes).
#if EXACT_ENGINE_DEVELOPMENT
static enum verdict core_engine_core_engine_deliver_input_then_change(
    struct core_engine_core_engine *self, struct slot_id id, struct bool_bool_pair events,
    bool (*still_valid)(void *context, struct core_engine_core_engine *,
                        const struct properties_properties *),
    void *context, struct plan_value payload, struct plan_value record, struct api_write_list *writes,
    struct slice_option *change_handler) {
#else
static enum verdict core_engine_core_engine_deliver_input_then_change(
    struct core_engine_core_engine *self, struct slot_id id, struct bool_bool_pair events,
    bool (*still_valid)(void *context, struct core_engine_core_engine *,
                        const struct properties_properties *),
    void *context, struct plan_value payload, struct plan_value record, struct api_write_list *writes) {
#endif
    struct plan_value_list args = LIST_OF(struct plan_value_list, payload, record);
    if (!events.first && events.second)
        return core_engine_core_engine_deliver_action_args(self, id, EVENT_KIND_CHANGE, args, writes);
#if CORE_ENGINE_FORM_CONTROLS && EXACT_DYNAMIC_HOST && !EXACT_NATIVE
    struct slice_option modal = {};
    if (self->session.some)
        modal = top_open_modal(&self->session.value);
#endif
    enum verdict verdict =
        core_engine_core_engine_deliver_action_args(self, id, EVENT_KIND_INPUT, args, writes);
    if (verdict != VERDICT_ACCEPTED || !events.second)
        return verdict;
    struct u32_option change = {};
    if (self->session.some) {
        struct state_session *session = &self->session.value;
        struct reader_projection reader = state_session_reader(session);
        struct text_node_option row = reader_projection_get(&reader, id);
#if CORE_ENGINE_FORM_CONTROLS && EXACT_DYNAMIC_HOST && !EXACT_NATIVE
        bool stale = host_publication_routed(&self->view.status)
                     || !slice_option_equal(modal, top_open_modal(session));
        if (row.some && !stale && !core_engine_core_engine_slot_inert(self, &reader, id)
#else
        if (row.some && !core_engine_core_engine_slot_inert(self, &reader, id)
#endif
            && !publication_state_slot_disabled(&self->view, &reader, id)
            && still_valid(context, self, &row.value.properties))
            change = state_session_handler(session, id, EVENT_KIND_CHANGE);
    }
    if (change.some) {
        uint32_t refused_before = self->log.refused.count;
        enum verdict changed =
            core_engine_core_engine_deliver_action_args(self, id, EVENT_KIND_CHANGE, args, writes);
        if (changed != VERDICT_ACCEPTED && self->log.refused.count > refused_before)
            self->log.refused.count = refused_before;
#if EXACT_ENGINE_DEVELOPMENT
        else if (changed == VERDICT_ACCEPTED && change_handler) {
            struct slice name = plan_str(self->plan, plan_action(self->plan, change.value)->name);
            *change_handler = (struct slice_option){true, name};
        }
#endif
    }
    return VERDICT_ACCEPTED;
}
#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)                                             \
    && (EXACT_ENGINE_DEVELOPMENT || (EXACT_NATIVE && (!EXACT_CORE_PRODUCT || EXACT_FILE_CANCEL)))
// controls.rs:642-649
enum verdict core_engine_core_engine_cancel_file_pick(struct core_engine_core_engine *self, struct slot_id id,
                                                      struct api_write_list *writes) {
    struct state_session *session = &self->session.value;
    if (state_session_handler(session, id, EVENT_KIND_CANCEL).some)
        return core_engine_core_engine_deliver_action(self, id, EVENT_KIND_CANCEL,
                                                      (struct plan_value_option){}, writes);
    return VERDICT_ACCEPTED;
}
#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)                                             \
    && (!EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || EXACT_COLOR_INPUT)
#if EXACT_ENGINE_DEVELOPMENT
struct authored_file_pick {
    struct slot_id id;
    uint32_t mount;
};

static bool file_editable(const struct properties_properties *props) {
    struct bool_option editable = properties_properties_flag(props, GENERATED_PROP_ID_EDITABLE);
    return !editable.some || editable.value;
}

static bool file_still_valid(void *context, struct core_engine_core_engine *self,
                            const struct properties_properties *props) {
    const struct authored_file_pick *pick = context;
    struct u32_option current = dev_focusable_mount(self, pick->id);
    return current.some && current.value == pick->mount && file_editable(props);
}

enum verdict input_authored_pick(struct core_engine_core_engine *self, uint32_t node, struct slice_option wire,
                                 struct api_write_list *writes) {
    if (!core_engine_core_engine_authored_test(self))
        return VERDICT_APP_REFUSED;
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    struct slot_id_option resolved = reader_projection_resolve(&reader, node);
    if (!resolved.some)
        return VERDICT_DROPPED;
    struct slot_id id = resolved.value;
    struct scene_kind_sites_site_pair_option site = publication_sites_site(
        &self->view.sites, state_session_core(session), id);
    struct u32_option mount = dev_focusable_mount(self, id);
    if (!site.some || site.value.first != SCENE_KIND_FILE || !mount.some)
        return VERDICT_DROPPED;
    struct text_node_option row = reader_projection_get(&reader, id);
    if (!row.some || !file_editable(&row.value.properties))
        return VERDICT_DROPPED;
    if (!wire.some)
        return core_engine_core_engine_cancel_file_pick(self, id, writes);
    struct bool_option multiple = properties_properties_flag(&row.value.properties, GENERATED_PROP_ID_MULTIPLE);
    struct plan_value_option files = controls_picked_files(wire.value, multiple.some && multiple.value);
    if (!files.some)
        return VERDICT_APP_REFUSED;
    struct bool_bool_pair events = core_engine_core_engine_control_events(self, id, true);
    if (!events.first && !events.second)
        return VERDICT_ACCEPTED;
    struct authored_file_pick pick = {id, mount.value};
    struct plan_value empty = plan_value_str(TEXT(""));
    return core_engine_core_engine_deliver_input_then_change(
        self, id, events, file_still_valid, &pick, files.value, controls_control_event(&empty, false),
        writes, nullptr);
}
#endif

#if CORE_ENGINE_FORM_CONTROLS && EXACT_DYNAMIC_HOST && !EXACT_NATIVE
// A handler can keep a file control mounted while changing its row or its value.
struct shown_file {
    struct slice value;
    uint32_t site;
    const struct keyed_scalar *row;
};

static bool shown_file(struct core_engine_core_engine *self, uint32_t node, struct shown_file *out) {
    struct scene_target_option target = core_engine_core_engine_form_target(self, node);
    if (!target.some || !self->session.some)
        return false;
    struct state_session *session = &self->session.value;
    struct slot_id_option slot =
        state_session_shown_target(session, &self->view.numbers, node, target.value.generation);
    if (!slot.some)
        return false;
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), slot.value);
    if (!site.some || site.value.first != SCENE_KIND_FILE)
        return false;
    struct reader_projection reader = state_session_reader(session);
    struct text_node_option row = reader_projection_get(&reader, slot.value);
    if (!row.some)
        return false;
    struct bool_option editable = properties_properties_flag(&row.value.properties, GENERATED_PROP_ID_EDITABLE);
    struct slice_option value = {};
    struct core_fault error = {};
    struct u32_option source = state_session_node_site(session, slot.value);
    if ((editable.some && !editable.value) || !source.some
        || !properties_properties_owned(&row.value.properties, STRING_PROPERTY_VALUE, &value, &error))
        return false;
    const struct keyed_row *repeated = core_session_repeated_row(state_session_core(session), slot.value);
    const struct keyed_scalar *key = repeated ? keyed_row_key(repeated, 0) : nullptr;
    *out = (struct shown_file){value.some ? value.value : (struct slice){}, source.value, key};
    return true;
}

struct shown_control {
    struct slot_id id;
    struct scene_target target;
    const struct field_action *action;
    struct shown_file picker;
};

static bool same_choice(struct core_engine_core_engine *self, const struct shown_control *control) {
    struct scene_target_option choice = {};
    struct slice error = {};
    return core_engine_core_engine_choice_target(self, control->target.node, control->action->choose,
                                                 &choice, &error)
           && choice.some && scene_target_equal(choice.value, control->target);
}

static bool shown_control_valid(void *context, struct core_engine_core_engine *self,
                                 const struct properties_properties *props) {
    (void)props;
    const struct shown_control *control = context;
    struct slot_id_option live = core_engine_core_engine_live_native_slot(self, control->target, true);
    if (!live.some || !slot_id_equal(live.value, control->id))
        return false;
    if (control->action->kind == FIELD_ACTION_CHOOSE)
        return same_choice(self, control);
    if (control->action->kind != FIELD_ACTION_FILES)
        return true;
    struct shown_file now = {};
    const struct shown_file *old = &control->picker;
    return shown_file(self, control->target.node, &now) && old->site == now.site
           && slice_equal(old->value, now.value)
           && ((!old->row && !now.row) || (old->row && now.row && keyed_scalar_equal(old->row, now.row)));
}

enum verdict input_dispatch_shown_control(struct core_engine_core_engine *self, uint32_t node,
                                          struct slot_id id, const struct field_action *action,
                                          struct api_write_list *writes) {
    struct scene_target_option target = core_engine_core_engine_form_target(self, node);
    if (!target.some)
        return VERDICT_DROPPED;
    struct shown_control control = {.id = id, .target = target.value, .action = action};
    struct event_kind_list kinds = COMMITTED;
    struct slice value = {};
    switch (action->kind) {
    case FIELD_ACTION_CONTROL: {
        struct slice_event_kind_list_pair_option edit =
            core_engine_core_engine_control_edit(self, node, action->control);
        if (!edit.some)
            return VERDICT_DROPPED;
        value = edit.value.first;
        kinds = edit.value.second;
        break;
    }
    case FIELD_ACTION_CHOOSE:
        if (!same_choice(self, &control))
            return VERDICT_DROPPED;
        value = action->choose->value;
        break;
    case FIELD_ACTION_FILES:
        if (!shown_file(self, node, &control.picker))
            return VERDICT_DROPPED;
        if (control.picker.row)
            control.picker.row = BOX(keyed_scalar_clone(control.picker.row));
        if (!action->files.length) {
            if (!state_session_handler(&self->session.value, id, EVENT_KIND_ERROR).some)
                return VERDICT_DROPPED;
            struct plan_value_option reason = {true, plan_value_str(TEXT("copy-failed"))};
            return core_engine_core_engine_deliver_action(self, id, EVENT_KIND_ERROR, reason, writes);
        }
        value = action->files;
        break;
    default:
        return VERDICT_DROPPED;
    }
    bool input = false, change = false;
    EACH (kind, kinds) {
        input |= *kind == EVENT_KIND_INPUT;
        change |= *kind == EVENT_KIND_CHANGE;
    }
    struct bool_bool_pair events = core_engine_core_engine_control_events(self, id, change);
    events.first &= input;
    struct plan_value_plan_value_pair_option payload = core_engine_core_engine_control_value(self, id, value);
    if (!payload.some)
        return VERDICT_DROPPED;
    if (!events.first && !events.second)
        return action->kind == FIELD_ACTION_FILES ? VERDICT_ACCEPTED : VERDICT_DROPPED;
    return core_engine_core_engine_deliver_input_then_change(
        self, id, events, shown_control_valid, &control, payload.value.first, payload.value.second, writes
#if EXACT_ENGINE_DEVELOPMENT
        , nullptr
#endif
    );
}
#endif

// A text control that the page has made read-only refuses the edit. A colour is never read-only.
static bool settled_read_only(enum scene_kind kind, const struct properties_properties *props) {
    struct bool_option editable = properties_properties_flag(props, GENERATED_PROP_ID_EDITABLE);
    return kind != SCENE_KIND_COLOR && editable.some && !editable.value;
}

#if CORE_ENGINE_FORM_CONTROLS || EXACT_ENGINE_DEVELOPMENT
// The kind and the text of a settled edit, which the control must still accept.
struct settled_check {
    enum scene_kind kind;
    struct slice text;
};
#endif

static bool settled_still_valid(void *context, struct core_engine_core_engine *self,
                                const struct properties_properties *props) {
    (void)self;
#if CORE_ENGINE_FORM_CONTROLS
    const struct settled_check *check = context;
    return !settled_read_only(check->kind, props)
           && controls_valid_settled_text(check->kind, check->text, props);
#else
    return !settled_read_only(*(const enum scene_kind *)context, props);
#endif
}

// controls.rs:715-772
// Deliver `Event::Text` to a date, time or colour control, matching UIKit's `input` then
// `change` order while enforcing canonical syntax, `min`/`max` bounds, and `readonly`.
#if EXACT_ENGINE_DEVELOPMENT
enum verdict core_engine_core_engine_dispatch_settled_text(struct core_engine_core_engine *self,
                                                           struct slot_id id, enum scene_kind kind,
                                                           struct slice text, struct api_write_list *writes,
                                                           struct development_detail *detail) {
#else
enum verdict core_engine_core_engine_dispatch_settled_text(struct core_engine_core_engine *self,
                                                           struct slot_id id, enum scene_kind kind,
                                                           struct slice text, struct api_write_list *writes) {
#endif
    if (!self->session.some)
        panic(TEXT("mounted target"));
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    struct text_node_option row = reader_projection_get(&reader, id);
    const struct properties_properties *props = row.some ? &row.value.properties : nullptr;
    if (props && settled_read_only(kind, props))
        return VERDICT_DROPPED;
    if (!controls_valid_settled_text(kind, text, props)) {
        // Earlier work can narrow the bounds after AppKit checks the displayed picker.
        // Drop the stale edit before calling a handler. A handler refusal stays fatal.
#if EXACT_HOST_APPKIT
        if (self->receiver.captured)
            return VERDICT_DROPPED;
#endif
#if EXACT_ENGINE_DEVELOPMENT
        struct slice named;
        if (kind == SCENE_KIND_DATE)
            named = TEXT("a date takes `YYYY-MM-DD` within its `min` and `max`, or nothing");
        else if (kind == SCENE_KIND_COLOR)
            named = TEXT("a colour takes `#rrggbb` in lower case");
        else
            named = TEXT("a time takes `HH:MM` within its `min` and `max`, or nothing");
        struct refusal_reason reason = {.kind = REFUSAL_REASON_NAMED, .named = named};
        PUSH(&self->log.refused, {core_engine_core_engine_recorded(self), reason});
        if (detail && detail->handler.some)
            development_detail_skip_action(detail);
#endif
        return VERDICT_COMMIT_REFUSED;
    }
    struct plan_value value = plan_value_str(text);
    struct plan_value record = controls_control_event(&value, false);
    struct bool_bool_pair events = core_engine_core_engine_control_events(self, id, true);
#if CORE_ENGINE_FORM_CONTROLS || EXACT_ENGINE_DEVELOPMENT
    struct settled_check check = {kind, text};
#if EXACT_ENGINE_DEVELOPMENT
    return core_engine_core_engine_deliver_input_then_change(self, id, events, settled_still_valid, &check,
                                                             value, record, writes,
                                                             detail ? &detail->change_handler : nullptr);
#else
    return core_engine_core_engine_deliver_input_then_change(self, id, events, settled_still_valid, &check,
                                                             value, record, writes);
#endif
#else
    return core_engine_core_engine_deliver_input_then_change(self, id, events, settled_still_valid, &kind,
                                                             value, record, writes);
#endif
}
#endif

#if !EXACT_CORE_PRODUCT
// The first enabled option among those that `text` matches, in a select or its enabled groups.
struct enabled_scan {
    struct core_engine_core_engine *self;
    const struct reader_projection *reader;
    struct slot_id id;
    struct slice text;
};

// An option without a `value` matches its label, whose ASCII whitespace is collapsed.
static bool enabled_label_matches(void *context, struct slice label) {
    struct enabled_scan *scan = context;
    if (!scan->text.length)
        return !slice_split_ascii_whitespace(label).count;
    return slice_list_equal(slice_split_ascii_whitespace(label), slice_split(scan->text, TEXT(" ")));
}

static struct slot_id_u32_pair_option enabled_matching(struct enabled_scan *scan, struct slot_id child) {
    struct core_engine_core_engine *self = scan->self;
    struct text_node_option node = reader_projection_get(scan->reader, child);
    if (!node.some || !node.value.layout.some || !node.value.layout.value.parent.some)
        return (struct slot_id_u32_pair_option){};
    const struct text_node *row = &node.value;
    struct slot_id parent = row->layout.value.parent.value;
    // An option stands in the select or in one of its groups, which can disable it.
    bool held = slot_id_equal(parent, scan->id);
    if (!held) {
        struct text_node_option group = reader_projection_get(scan->reader, parent);
        held = group.some
               && properties_properties_string_eq(&group.value.properties, STRING_PROPERTY_SEMANTIC_TAG,
                                                  TEXT("optgroup"))
               && group.value.layout.some && group.value.layout.value.parent.some
               && slot_id_equal(group.value.layout.value.parent.value, scan->id)
               && !publication_state_slot_disabled(&self->view, scan->reader, parent);
    }
    if (!held
        || !properties_properties_string_eq(&row->properties, STRING_PROPERTY_SEMANTIC_TAG, TEXT("option")))
        return (struct slot_id_u32_pair_option){};
    bool matches;
    if (properties_properties_string(&row->properties, STRING_PROPERTY_VALUE).some)
        matches = properties_properties_string_eq(&row->properties, STRING_PROPERTY_VALUE, scan->text);
    else
        // HTML collapses ASCII whitespace only for an omitted value.
        matches = scene_delta_text_with_str_bool(&row->text, enabled_label_matches, scan);
    if (!matches || publication_state_slot_disabled(&self->view, scan->reader, child)
        || core_engine_core_engine_slot_inert(self, scan->reader, child))
        return (struct slot_id_u32_pair_option){};
    return (struct slot_id_u32_pair_option){true, {child, row->mount_generation}};
}

// The first matching option among the children of `parent`, and when `deep` among theirs too.
static struct slot_id_u32_pair_option enabled_within(struct enabled_scan *scan, struct slot_id parent,
                                                     bool deep) {
    struct child_order children = reader_projection_child_order(scan->reader, parent);
    for (uint32_t i = 0; i < child_order_len(&children); i++) {
        struct slot_id_option child = child_order_get(&children, i);
        if (!child.some)
            continue;
        struct slot_id_u32_pair_option found = enabled_matching(scan, child.value);
        if (!found.some && deep)
            found = enabled_within(scan, child.value, false);
        if (found.some)
            return found;
    }
    return (struct slot_id_u32_pair_option){};
}

#endif

#if !EXACT_CORE_PRODUCT
// controls.rs:849-901
// Choose the first enabled match. After input only that option can finish the edit, even if a
// different option with the same value has become available.
static struct slot_id_u32_pair_option core_engine_core_engine_enabled_option(
    struct core_engine_core_engine *self, struct slot_id id, struct slice text,
    struct slot_id_option original) {
    if (!self->session.some)
        return (struct slot_id_u32_pair_option){};
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct enabled_scan scan = {self, &reader, id, text};
    if (original.some)
        return enabled_matching(&scan, original.value);
    return enabled_within(&scan, id, true);
}
#endif

#if !EXACT_CORE_PRODUCT
// The value that a `select multiple` reports for an option: its `value`, or else its label with
// the ASCII whitespace collapsed.
static struct plan_value toggled_text_value(void *context, struct slice text) {
    (void)context;
    return plan_value_str(text);
}

static struct plan_value toggled_label_value(void *context, struct slice label) {
    (void)context;
    return plan_value_str(slice_join(slice_split_ascii_whitespace(label), TEXT(" ")));
}

// Adds the value of an option that differs from the toggled one in its `checked` state.
static void toggled_visit(const struct reader_projection *reader, struct slot_id child,
                          struct slot_id toggled, struct plan_value_list *chosen) {
    struct text_node_option row = reader_projection_get(reader, child);
    if (!row.some
        || !properties_properties_string_eq(&row.value.properties, STRING_PROPERTY_SEMANTIC_TAG,
                                            TEXT("option")))
        return;
    struct bool_option checked = properties_properties_flag(&row.value.properties, GENERATED_PROP_ID_CHECKED);
    bool selected = checked.some && checked.value;
    if (selected == slot_id_equal(child, toggled))
        return;
    struct scene_delta_text_option value =
        properties_properties_string(&row.value.properties, STRING_PROPERTY_VALUE);
    struct plan_value picked =
        value.some ? scene_delta_text_with_str_plan_value(&value.value, toggled_text_value, nullptr)
                   : scene_delta_text_with_str_plan_value(&row.value.text, toggled_label_value, nullptr);
    PUSH(chosen, picked);
}

#endif

#if !EXACT_CORE_PRODUCT
// controls.rs:906-935
// What a `select multiple` reports once a person has added or removed the first enabled option
// with this value: the values of its chosen options, in their order.
static struct plan_value_option core_engine_core_engine_toggled_options(struct core_engine_core_engine *self,
                                                                        struct slot_id id,
                                                                        struct slice text) {
    struct slot_id_u32_pair_option toggled =
        core_engine_core_engine_enabled_option(self, id, text, (struct slot_id_option){});
    if (!toggled.some || !self->session.some)
        return (struct plan_value_option){};
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct plan_value_list chosen = {};
    // An option has no child, so what a child holds is a group's options.
    struct child_order children = reader_projection_child_order(&reader, id);
    for (uint32_t i = 0; i < child_order_len(&children); i++) {
        struct slot_id_option child = child_order_get(&children, i);
        if (!child.some)
            continue;
        toggled_visit(&reader, child.value, toggled.value.first, &chosen);
        struct child_order grandchildren = reader_projection_child_order(&reader, child.value);
        for (uint32_t j = 0; j < child_order_len(&grandchildren); j++) {
            struct slot_id_option grandchild = child_order_get(&grandchildren, j);
            if (grandchild.some)
                toggled_visit(&reader, grandchild.value, toggled.value.first, &chosen);
        }
    }
    return (struct plan_value_option){true, plan_value_list(chosen)};
}
#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)                                             \
    && !(EXACT_CORE_PRODUCT || EXACT_ENGINE_DEVELOPMENT)
struct visible_mount_scan {
    struct core_engine_core_engine *self;
    const struct reader_projection *reader;
    struct screen_shown *shown;
    struct slice_option top;
    struct slot_id_bool_pair_option dialog;
};

static bool visible_mount_hides(void *context, struct slot_id slot) {
    struct visible_mount_scan *scan = context;
    struct text_node_option row = reader_projection_get(scan->reader, slot);
    if (!row.some)
        return true;
    if (!scan->dialog.some)
        scan->dialog = screen_dialog(&row.value, scan->top);
    return core_engine_core_engine_hidden(scan->self, &row.value, scan->shown);
}
#endif

#if (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT || CORE_ENGINE_FORM_CONTROLS)                   \
    && (EXACT_NATIVE || !EXACT_CORE_PRODUCT || EXACT_DATE_INPUT)                                             \
    && !(EXACT_CORE_PRODUCT || EXACT_ENGINE_DEVELOPMENT)
// controls.rs:938-955
struct u32_option core_engine_core_engine_visible_mount(struct core_engine_core_engine *self,
                                                        struct slot_id id) {
    if (!self->session.some)
        return (struct u32_option){};
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    struct slice_list_option modals = state_session_open_modals(session);
    struct slice_list open = modals.some ? modals.value : (struct slice_list){};
    struct screen_shown shown = screen_shown_new(open);
    struct text_node_option node = reader_projection_get(&reader, id);
    if (!node.some || !node.value.layout.some)
        return (struct u32_option){};
    struct slice_option top = {};
    if (open.count)
        top = (struct slice_option){true, *LAST(open)};
    struct visible_mount_scan scan = {self, &reader, &shown, top, {}};
    struct slot_id_option hidden = reader_projection_ancestor(&reader, id, visible_mount_hides, &scan);
    bool active = scan.dialog.some ? scan.dialog.value.second : !top.some;
    if (!active || hidden.some || core_engine_core_engine_covers(self, id, node.value.number))
        return (struct u32_option){};
    return (struct u32_option){true, node.value.mount_generation};
}
#endif

#if !EXACT_CORE_PRODUCT
static struct properties_properties_option hostless_properties(void *context) {
    return (struct properties_properties_option){true, properties_properties_clone(context)};
}

// The payload and the record of a control of `kind` that reads `text`.
static struct plan_value_plan_value_pair_option hostless_parse(enum scene_kind kind, struct slice text,
                                                               struct properties_properties *props) {
    return controls_control_args((struct scene_kind_option){true, kind}, text, hostless_properties, props);
}

static const struct slice CHECKBOX_WORDS[] = {TEXT("true"), TEXT("false"), TEXT("on"),
                                              TEXT("off"),  TEXT("1"),     TEXT("0")};

static bool hostless_checkbox_word(struct slice text) {
    struct slice word = slice_trim(text);
    for (size_t i = 0; i < sizeof CHECKBOX_WORDS / sizeof CHECKBOX_WORDS[0]; i++)
        if (slice_equal_ignore_case(word, CHECKBOX_WORDS[i]))
            return true;
    return false;
}

// The option that a `select` chose, with the text that it matched.
struct hostless_pick {
    bool some;
    struct slot_id_u32_pair chosen;
    struct slice text;
};

struct hostless_check {
    struct slot_id id;
    uint32_t mount;
    struct hostless_pick pick;
};

static bool hostless_still_valid(void *context, struct core_engine_core_engine *engine,
                                 const struct properties_properties *props) {
    (void)props;
    struct hostless_check *check = context;
    struct u32_option mount = core_engine_core_engine_visible_mount(engine, check->id);
    if (!mount.some || mount.value != check->mount)
        return false;
    if (!check->pick.some)
        return true;
    struct slot_id_u32_pair_option found = core_engine_core_engine_enabled_option(
        engine, check->id, check->pick.text, (struct slot_id_option){true, check->pick.chosen.first});
    return found.some && slot_id_equal(found.value.first, check->pick.chosen.first)
           && found.value.second == check->pick.chosen.second;
}

// A press without a press handler toggles a checkbox or selects a radio.
// A typed edit specifies the new value directly.
// controls.rs:960-1065
#if EXACT_ENGINE_DEVELOPMENT
struct verdict_option core_engine_core_engine_dispatch_hostless_control(
    struct core_engine_core_engine *self, struct slot_id id, struct scene_kind_slice_pair_option edit,
    struct api_write_list *writes, struct development_detail *detail) {
#else
struct verdict_option core_engine_core_engine_dispatch_hostless_control(
    struct core_engine_core_engine *self, struct slot_id id, struct scene_kind_slice_pair_option edit,
    struct api_write_list *writes) {
#endif
    if (!core_engine_core_engine_hostless_input(self) || !self->session.some)
        return (struct verdict_option){};
    struct state_session *session = &self->session.value;
    enum scene_kind kind;
    struct slice_option text = {};
    if (edit.some) {
        kind = edit.value.first;
        text = (struct slice_option){true, edit.value.second};
    } else {
        struct scene_kind_sites_site_pair_option site =
            publication_sites_site(&self->view.sites, state_session_core(session), id);
        if (!site.some)
            return (struct verdict_option){};
        kind = site.value.first;
    }
    bool allowed = kind == SCENE_KIND_CHECKBOX || kind == SCENE_KIND_SWITCH || kind == SCENE_KIND_RADIO
                   || ((kind == SCENE_KIND_SELECT || kind == SCENE_KIND_RANGE || kind == SCENE_KIND_STEPPER)
                       && text.some);
    if (!allowed)
        return (struct verdict_option){};
    struct bool_bool_pair events = core_engine_core_engine_control_events(self, id, true);
    if (!events.first && !events.second)
        return (struct verdict_option){};
    struct u32_option mount = core_engine_core_engine_visible_mount(self, id);
    if (!mount.some)
        return (struct verdict_option){true, VERDICT_DROPPED};
    struct reader_projection reader = state_session_reader(session);
    struct text_node_option node = reader_projection_get(&reader, id);
    if (!node.some)
        return (struct verdict_option){};
    struct properties_properties props = properties_properties_clone(&node.value.properties);
    struct hostless_pick pick = {};
    struct plan_value_plan_value_pair_option args = {};
    struct slice takes;
    switch (kind) {
    case SCENE_KIND_CHECKBOX:
    case SCENE_KIND_SWITCH:
        takes = TEXT("a checkbox or switch takes `true` or `false`");
        if (text.some) {
            if (hostless_checkbox_word(text.value))
                args = hostless_parse(kind, text.value, &props);
        } else {
            struct bool_option checked = properties_properties_flag(&props, GENERATED_PROP_ID_CHECKED);
            bool next = !(checked.some && checked.value);
            struct plan_value payload = {.kind = PLAN_VALUE_BOOL, .bool_ = next};
            args = (struct plan_value_plan_value_pair_option){true,
                                                              {payload, controls_toggle_event(&props, next)}};
        }
        break;
    case SCENE_KIND_RADIO: {
        takes = TEXT("a radio takes its own `value`, or `on` without one");
        struct plan_value value = controls_own_value(&props);
        struct slice_option own = plan_value_as_str(&value);
        if (!text.some || (own.some && slice_equal(own.value, text.value)))
            args = (struct plan_value_plan_value_pair_option){
                true, {plan_value_clone(&value), controls_control_event(&value, true)}};
        break;
    }
    case SCENE_KIND_SELECT: {
        struct bool_option multiple = properties_properties_flag(&props, GENERATED_PROP_ID_MULTIPLE);
        if (multiple.some && multiple.value) {
            takes =
                TEXT("a `select multiple` takes the value of an enabled `option`, which it adds or removes");
            struct plan_value_option values = core_engine_core_engine_toggled_options(self, id, text.value);
            if (values.some) {
                struct plan_value empty = plan_value_str(TEXT(""));
                args = (struct plan_value_plan_value_pair_option){
                    true, {values.value, controls_control_event(&empty, false)}};
            }
        } else {
            takes = TEXT("a `select` takes the value of an enabled `option`");
            struct slot_id_u32_pair_option chosen =
                core_engine_core_engine_enabled_option(self, id, text.value, (struct slot_id_option){});
            if (chosen.some) {
                pick = (struct hostless_pick){true, chosen.value, text.value};
                args = hostless_parse(kind, text.value, &props);
            }
        }
        break;
    }
    case SCENE_KIND_RANGE:
    case SCENE_KIND_STEPPER:
        takes = TEXT("a range takes a finite number");
        args = hostless_parse(kind, text.value, &props);
        break;
    default:
        return (struct verdict_option){};
    }
    if (!args.some) {
        struct refusal_reason reason = {.kind = REFUSAL_REASON_NAMED, .named = takes};
        PUSH(&self->log.refused, {core_engine_core_engine_recorded(self), reason});
#if EXACT_ENGINE_DEVELOPMENT
        if (detail)
            development_detail_skip_action(detail);
#endif
        return (struct verdict_option){true, VERDICT_COMMIT_REFUSED};
    }
    if (controls_shows(kind, &props, &args.value.first))
#if EXACT_ENGINE_DEVELOPMENT
    {
        if (detail)
            development_detail_skip_action(detail);
        return (struct verdict_option){true, VERDICT_ACCEPTED};
    }
#else
        return (struct verdict_option){true, VERDICT_ACCEPTED};
#endif
    struct hostless_check check = {id, mount.value, pick};
#if EXACT_ENGINE_DEVELOPMENT
    return (struct verdict_option){true, core_engine_core_engine_deliver_input_then_change(
                                             self, id, events, hostless_still_valid, &check, args.value.first,
                                             args.value.second, writes,
                                             detail ? &detail->change_handler : nullptr)};
#else
    return (struct verdict_option){true, core_engine_core_engine_deliver_input_then_change(
                                             self, id, events, hostless_still_valid, &check, args.value.first,
                                             args.value.second, writes)};
#endif
}
#endif
