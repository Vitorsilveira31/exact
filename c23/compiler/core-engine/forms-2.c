// engine/core-engine/src/forms.rs
#include "controls.h"

#if CORE_ENGINE_FORM_CONTROLS
static const enum event_kind committed_events[] = {EVENT_KIND_INPUT, EVENT_KIND_CHANGE};
const struct event_kind_list COMMITTED = LIST_AT(struct event_kind_list, committed_events);

static struct form_state_option core_engine_core_engine_form_state(struct core_engine_core_engine *self,
                                                                   uint32_t node);
bool core_engine_core_engine_change_control(struct core_engine_core_engine *self, struct scene_target target,
                                            struct slice value, struct event_kind_list events, bool *out,
                                            struct slice *error);
bool core_engine_core_engine_dispatch_control(struct core_engine_core_engine *self, struct slot_id id,
                                              enum event_kind kind, struct plan_value_list args,
                                              struct slice *error);

// The side of the scene's text table.
static const struct side *forms_text_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_TEXT)
            return side;
    }
    UNREACHABLE("scene table without a side");
}

// The side of the scene's label table.
static const struct side *forms_label_side(void) {
    EACH_SIDE(side) {
        if (side->table == SCENE_TABLE_LABEL)
            return side;
    }
    UNREACHABLE("scene table without a side");
}

// The snapshot that the view shows (`Publisher::snapshot`, as in image-sizes.c).
static const struct snapshot_snapshot *forms_snapshot(struct core_engine_core_engine *self) {
#if EXACT_NATIVE
    return producer_snapshot(&self->view.scene);
#else
    struct slice error = {};
    struct publisher *scene = &self->view.scene;
    if (!scene->settle(&scene->shown.second, &scene->shown.first, &error))
        UNREACHABLE("a published revision applies to the shown snapshot");
    return &scene->shown.first;
#endif
}

// Kind::of(kind) == Some(wanted)
static bool forms_is_kind(uint32_t kind, enum scene_kind wanted) {
    struct scene_kind_option found = scene_kind_of(kind);
    return found.some && found.value == wanted;
}
#endif

#if CORE_ENGINE_FORM_CONTROLS
// forms.rs:126-129
struct slice desktop_text(const struct snapshot_snapshot *scene, uint32_t node) {
    const struct scene_text_slice_pair *row = snapshot_snapshot_row(forms_text_side(), scene, node);
    return row ? row->second : (struct slice){};
}
#endif

#if CORE_ENGINE_FORM_CONTROLS
// forms.rs:132-148
struct field_choice_option desktop_option(const struct snapshot_snapshot *scene, uint32_t node,
                                          uint32_t group_flags) {
    const struct scene_item *item = snapshot_snapshot_item(scene, node);
    if (!item)
        return (struct field_choice_option){};
    struct slice title = desktop_text(scene, node);
    const struct scene_label_slice_pair *label_row = snapshot_snapshot_row(forms_label_side(), scene, node);
    struct slice label = label_row ? label_row->second : title;
    struct slice value = label;
    struct slice before = {};
    if (slice_split_once(label, TEXT("\0"), &before, nullptr))
        value = before;
    // The host judges the select, so an option answers only for itself.
    bool enabled = ((item->node.flags | group_flags) & (FLAG_DISABLED | AUTHOREDINERT)) == 0;
    return (struct field_choice_option){true, {node, item->node.generation, title, value, enabled}};
}
#endif

#if CORE_ENGINE_FORM_CONTROLS && (!EXACT_CORE_PRODUCT || EXACT_OPTION_GROUPS)
// forms.rs:181-198
struct menu_row_list desktop_choices_rows(const struct desktop_choices *self) {
    struct menu_row_list rows = {};
    size_t next_group = 0;
    bool open = false;
    size_t end = 0;
    for (size_t i = 0; i < self->options.count; i++) {
        bool ended = open && end == i;
        if (ended)
            open = false;
        const struct option_group *group =
            next_group < self->groups.count ? &self->groups.at[next_group] : nullptr;
        if (group && group->options.start == i) {
            next_group++;
            open = true;
            end = group->options.end;
            PUSH(&rows, ((struct menu_row){.kind = MENU_ROW_HEADING, .heading = group->label}));
        } else if (ended) {
            PUSH(&rows, ((struct menu_row){.kind = MENU_ROW_GROUP_END}));
        }
        PUSH(&rows, ((struct menu_row){.kind = MENU_ROW_OPTION, .option = {i, &self->options.at[i]}}));
    }
    return rows;
}
#endif

#if CORE_ENGINE_FORM_CONTROLS
// forms.rs:200-241
struct desktop_choices_option desktop_choices_read(const struct snapshot_snapshot *scene, uint32_t node) {
    const struct scene_item *control = snapshot_snapshot_item(scene, node);
    if (!control || !forms_is_kind(control->node.kind, SCENE_KIND_SELECT))
        return (struct desktop_choices_option){};
    struct desktop_choices choices = {};
    EACH (child, control->children) {
#if !EXACT_CORE_PRODUCT || EXACT_OPTION_GROUPS
        const struct scene_item *group = snapshot_snapshot_item(scene, *child);
        if (group && !forms_is_kind(group->node.kind, SCENE_KIND_TEXT)) {
            size_t start = choices.options.count;
            EACH (held, group->children) {
                struct field_choice_option option = desktop_option(scene, *held, group->node.flags);
                if (!option.some)
                    return (struct desktop_choices_option){};
                PUSH(&choices.options, option.value);
            }
            if (choices.options.count > start) {
                const struct scene_label_slice_pair *label =
                    snapshot_snapshot_row(forms_label_side(), scene, *child);
                PUSH(&choices.groups, ((struct option_group){label ? label->second : (struct slice){},
                                                             {start, choices.options.count}}));
            }
            continue;
        }
#endif
        struct field_choice_option option = desktop_option(scene, *child, 0);
        if (!option.some)
            return (struct desktop_choices_option){};
        PUSH(&choices.options, option.value);
    }
    struct slice value = desktop_text(scene, node);
    struct size_option selected = {};
    for (size_t i = 0; i < choices.options.count && !selected.some; i++) {
        if (slice_equal(choices.options.at[i].value, value))
            selected = (struct size_option){true, i};
    }
    for (size_t i = 0; i < choices.options.count && !selected.some; i++) {
        if (choices.options.at[i].enabled)
            selected = (struct size_option){true, i};
    }
    if (!selected.some && choices.options.count)
        selected = (struct size_option){true, 0};
    choices.selected = selected;
    return (struct desktop_choices_option){true, choices};
}
#endif

#if CORE_ENGINE_FORM_CONTROLS
// The group that holds an option, when that group is enabled in the live scene.
static struct u32_option forms_grouped_parent(struct core_engine_core_engine *self,
                                              const struct snapshot_snapshot *scene, uint32_t group) {
    const struct scene_item *item = snapshot_snapshot_item(scene, group);
    if (!item)
        return (struct u32_option){};
    struct scene_target target = {scene->header.revision, group, item->node.generation};
    if (!core_engine_core_engine_live_native_slot(self, target, true).some)
        return (struct u32_option){};
    return snapshot_snapshot_parent(scene, group);
}

// forms.rs:246-297
bool core_engine_core_engine_choice_target(struct core_engine_core_engine *self, uint32_t node,
                                           const struct field_choice *choice, struct scene_target_option *out,
                                           struct slice *error) {
    const struct snapshot_snapshot *scene = forms_snapshot(self);
    struct u32_option holder = snapshot_snapshot_parent(scene, choice->node);
    bool groups = !EXACT_CORE_PRODUCT || EXACT_OPTION_GROUPS;
    // A group that has been disabled since the menu opened disables its options.
    bool held_by_node = holder.some && holder.value == node;
    bool grouped_by_node = false;
    if (!choice->enabled) {
        *out = (struct scene_target_option){};
        return true;
    }
    if (!held_by_node && groups && holder.some) {
        struct u32_option grouped = forms_grouped_parent(self, scene, holder.value);
        grouped_by_node = grouped.some && grouped.value == node;
    }
    if (!held_by_node && !grouped_by_node) {
        *out = (struct scene_target_option){};
        return true;
    }
    const struct scene_item *select = snapshot_snapshot_item(scene, node);
    if (!select || !forms_is_kind(select->node.kind, SCENE_KIND_SELECT)) {
        *out = (struct scene_target_option){};
        return true;
    }
    struct scene_target option = {scene->header.revision, choice->node, choice->generation};
    struct slot_id_option slot = core_engine_core_engine_live_native_slot(self, option, true);
    if (!slot.some) {
        *out = (struct scene_target_option){};
        return true;
    }
    // The engine retains topology. The displayed text lives in
    // the presenter's scene, so compare it to the live option.
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct text_node_option row = reader_projection_get(&reader, slot.value);
    if (!row.some) {
        *out = (struct scene_target_option){};
        return true;
    }
    struct slice_option value = {};
    struct core_fault fault = {};
    if (!properties_properties_owned(&row.value.properties, STRING_PROPERTY_VALUE, &value, &fault)) {
        struct builder b = {};
        put(&b, TEXT("option value: "));
        core_fault_debug(&b, fault);
        *error = built(&b);
        return false;
    }
    const struct computed_style *style =
        core_session_computed_style(state_session_core(&self->session.value), slot.value);
    uint8_t transform = style ? computed_style_text_transform(style) : 0;
    bool shown = slice_equal(typography_apply_text_transform(row.value.text.value, transform), choice->title);
    if (!shown || !slice_equal(value.some ? value.value : choice->title, choice->value)) {
        *out = (struct scene_target_option){};
        return true;
    }
    *out = (struct scene_target_option){true, {scene->header.revision, node, select->node.generation}};
    return true;
}

// forms.rs:336-341
bool core_engine_core_engine_choose(struct core_engine_core_engine *self, uint32_t node,
                                    const struct field_choice *choice, bool *out, struct slice *error) {
    struct scene_target_option target = {};
    if (!core_engine_core_engine_choice_target(self, node, choice, &target, error))
        return false;
    if (!target.some) {
        *out = false;
        return true;
    }
    return core_engine_core_engine_change_control(self, target.value, choice->value, COMMITTED, out, error);
}
#endif

#if CORE_ENGINE_FORM_CONTROLS
// forms.rs:343-369
bool core_engine_core_engine_change_control(struct core_engine_core_engine *self, struct scene_target target,
                                            struct slice value, struct event_kind_list events, bool *out,
                                            struct slice *error) {
    bool delivered = false;
    EACH (kind, events) {
        struct slot_id_option id = core_engine_core_engine_live_native_slot(self, target, true);
        if (!id.some)
            break;
        if (!self->session.some || !state_session_handler(&self->session.value, id.value, *kind).some)
            continue;
        struct plan_value_plan_value_pair_option control =
            core_engine_core_engine_control_value(self, id.value, value);
        if (!control.some)
            break;
        struct plan_value_list args =
            LIST_OF(struct plan_value_list, control.value.first, control.value.second);
        if (!core_engine_core_engine_dispatch_control(self, id.value, *kind, args, error))
            return false;
        delivered = true;
    }
    *out = delivered;
    return true;
}

// forms.rs:371-393
bool core_engine_core_engine_dispatch_control(struct core_engine_core_engine *self, struct slot_id id,
                                              enum event_kind kind, struct plan_value_list args,
                                              struct slice *error) {
    struct f64_option sample = core_engine_core_engine_sample_turn_clock(self);
    struct u32_list changed = {};
    struct action_fault_u32_event_error_trap fault = {};
    if (!state_session_dispatch_at_args(&self->session.value, id, kind, args, sample, &changed, &fault)) {
        struct builder b = {};
        put(&b, TEXT("control dispatch failed: "));
        action_fault_u32_event_error_trap_debug(&b, &fault);
        *error = built(&b);
        return false;
    }
    // Nothing on Android commits window requests and resets after this.
#if EXACT_NATIVE
    struct window_commit windows = core_engine_core_engine_project_changes(self, changed, false);
    core_engine_core_engine_apply_changes(self, windows);
#else
    // terminal_companion.rs:806 after_companion_event(&changed), written in place: the header has no
    // declaration for it, but its calls do.
    if (self->session.some) {
        core_engine_core_engine_publish_turn(self, core_engine_core_engine_router_changed(self, changed));
#if EXACT_DYNAMIC_HOST
        struct api_write_list writes = {};
        core_engine_core_engine_settle_closed_dialogs(self, &writes);
#endif
    }
#endif
    return true;
}
#endif

#if CORE_ENGINE_FORM_CONTROLS
// forms.rs:432-439
struct scene_target_option core_engine_core_engine_form_target(struct core_engine_core_engine *self,
                                                               uint32_t node) {
    const struct snapshot_snapshot *scene = forms_snapshot(self);
    const struct scene_item *item = snapshot_snapshot_item(scene, node);
    if (!item)
        return (struct scene_target_option){};
    return (struct scene_target_option){true, {scene->header.revision, node, item->node.generation}};
}
#endif

#if CORE_ENGINE_FORM_CONTROLS
// forms.rs:441-452
struct form_state_option core_engine_core_engine_form_row(
    struct core_engine_core_engine *self, uint32_t node,
    struct form_state_option (*read)(void *context, enum scene_kind, const struct properties_properties *),
    void *context) {
    struct scene_target_option target = core_engine_core_engine_form_target(self, node);
    if (!target.some || !self->session.some)
        return (struct form_state_option){};
    struct state_session *session = &self->session.value;
    struct slot_id_option slot =
        state_session_shown_target(session, &self->view.numbers, node, target.value.generation);
    if (!slot.some)
        return (struct form_state_option){};
    struct scene_kind_sites_site_pair_option site =
        publication_sites_site(&self->view.sites, state_session_core(session), slot.value);
    if (!site.some)
        return (struct form_state_option){};
    struct reader_projection reader = state_session_reader(session);
    struct text_node_option row = reader_projection_get(&reader, slot.value);
    if (!row.some)
        return (struct form_state_option){};
    return read(context, site.value.first, &row.value.properties);
}
#endif

#if CORE_ENGINE_FORM_CONTROLS
// The form state of a control, read as the FormState of forms.rs.
static struct form_state_option forms_read_form_state(void *context, enum scene_kind kind,
                                                      const struct properties_properties *properties) {
    (void)context;
    return form_state_read(kind, properties);
}

// forms.rs:454-456
static struct form_state_option core_engine_core_engine_form_state(struct core_engine_core_engine *self,
                                                                   uint32_t node) {
    return core_engine_core_engine_form_row(self, node, forms_read_form_state, nullptr);
}
#endif

#if CORE_ENGINE_FORM_CONTROLS
// forms.rs:468-485
struct slice_event_kind_list_pair_option core_engine_core_engine_control_edit(
    struct core_engine_core_engine *self, uint32_t node, struct control_edit edit) {
    struct form_state_option state = core_engine_core_engine_form_state(self, node);
    if (!state.some)
        return (struct slice_event_kind_list_pair_option){};
    if (state.value.kind == FORM_STATE_TOGGLE) {
        if (edit.kind != CONTROL_EDIT_TOGGLE)
            return (struct slice_event_kind_list_pair_option){};
        return (struct slice_event_kind_list_pair_option){
            true, {format("{}", !state.value.toggle.checked), COMMITTED}};
    }
    double value = 0;
    struct event_kind_list events = {};
    if (edit.kind == CONTROL_EDIT_ADJUST) {
        value = edit.adjust.value;
        events = COMMITTED;
        events.count = 1 + (edit.adjust.commit ? 1 : 0);
    } else if (edit.kind == CONTROL_EDIT_COMMIT) {
        value = edit.commit;
        events = LIST_OF(struct event_kind_list, EVENT_KIND_CHANGE);
    } else {
        return (struct slice_event_kind_list_pair_option){};
    }
    if (!isfinite(value))
        return (struct slice_event_kind_list_pair_option){};
    return (struct slice_event_kind_list_pair_option){true, {format("{}", value), events}};
}

// forms.rs:487-495
bool core_engine_core_engine_edit_control(struct core_engine_core_engine *self, uint32_t node,
                                          struct control_edit edit, bool *out, struct slice *error) {
    struct scene_target_option target = core_engine_core_engine_form_target(self, node);
    if (!target.some) {
        *out = false;
        return true;
    }
    struct slice_event_kind_list_pair_option control = core_engine_core_engine_control_edit(self, node, edit);
    if (!control.some) {
        *out = false;
        return true;
    }
    return core_engine_core_engine_change_control(self, target.value, control.value.first,
                                                  control.value.second, out, error);
}
#endif
