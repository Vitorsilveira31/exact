// engine/core-engine/src/development/viewport.rs
#include "development-viewport.h"
#if EXACT_ENGINE_DEVELOPMENT
#include "development-menus.h"
#include "development-scroll.h"
#include "development-views.h"

enum event_kind dev_pointer_kind(enum touch_phase phase) {
    switch (phase) {
    case TOUCH_PHASE_DOWN: return EVENT_KIND_POINTERDOWN;
    case TOUCH_PHASE_MOVE: return EVENT_KIND_POINTERMOVE;
    case TOUCH_PHASE_UP: return EVENT_KIND_POINTERUP;
    }
    UNREACHABLE("touch phase");
}

struct slice_option dev_unpresented_command(struct core_engine_core_engine *self) {
    if (!self->session.some || !core_engine_core_engine_authored_test(self))
        return (struct slice_option){};
    EACH (command, state_session_commands(&self->session.value)) {
        struct slice name = command->first;
        if (slice_is(name, "focus") && !command->second.count)
            return (struct slice_option){true, TEXT("focus()")};
        if (slice_is(name, "format") || core_plan_text_method(name).some)
            return (struct slice_option){true, name};
    }
    EACH (intent, self->window.intents)
        if (intent->kind == WINDOW_INTENT_OPEN)
            return (struct slice_option){true, TEXT("openWindow")};
    return (struct slice_option){};
}

struct slice_option dev_copied_text(struct core_engine_core_engine *self) {
    if (!self->session.some || !core_engine_core_engine_authored_test(self))
        return (struct slice_option){};
    struct slice_plan_value_list_pair_list commands = state_session_commands(&self->session.value);
    for (size_t i = commands.count; i > 0; --i) {
        struct slice_plan_value_list_pair command = commands.at[i - 1];
        if (code_clipboard_command(self->plan, command.first))
            return data_clipboard_text(self->plan, command.first, command.second);
    }
    return (struct slice_option){};
}

struct resize_change {
    struct slot_id_u32_pair target;
    uint32_t node;
    struct plan_value_list args;
};
LIST(resize_change_list, struct resize_change);

static struct plan_value number(double value) {
    return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = value};
}

static struct screen_shown shown_modals(struct state_session *session) {
    struct slice_list_option modals = state_session_open_modals(session);
    return screen_shown_new(modals.some ? modals.value : (struct slice_list){});
}

static enum verdict resize_listeners(struct core_engine_core_engine *self, struct viewport_sizes *sizes,
                                     struct api_write_list *writes, bool *changed) {
    struct state_session *session = &self->session.value;
    const struct core_session *core = state_session_core(session);
    *changed = false;
    if (sizes->epoch.some && sizes->epoch.value == core_session_scene_base(core).head)
        return VERDICT_ACCEPTED;
    struct reader_projection reader = state_session_reader(session);
    struct screen_shown shown = shown_modals(session);
    struct slot_id_u32_pair_f64_x2_map next = {};
    struct resize_change_list changes = {};
    struct text_node_slot_id_list_pair_core_fault_result_list rows =
        reader_projection_preorder(&reader, self->view.sites.roots);
    EACH (item, rows) {
        if (!item->ok)
            continue;
        const struct text_node *row = &item->value.first;
        struct slot_id id = row->id;
        struct handlers_row_option handler = state_session_handler_row(session, id, EVENT_KIND_RESIZE);
        if (!handler.some)
            continue;
        struct wake_judged_option judged = core_engine_core_engine_judge_wake(self, &reader, &shown, id);
        if (!judged.some || !judged.value.eligible)
            continue;
        struct f32_x4 frame = text_node_frame(row);
        struct layout_driver *driver = core_session_layout_driver(core);
        struct i32_x4 pad = driver ? driver->scroll_padding(driver->self, id).first : (struct i32_x4){};
        struct extended_option extended = reader_projection_extended(&reader, id);
        struct u32_x4 border = extended.some ? extended.value.border.widths : (struct u32_x4){};
        double top = pad.at[0] / 64., right = pad.at[1] / 64.;
        double bottom = pad.at[2] / 64., left = pad.at[3] / 64.;
        double w = fmax(0., frame.at[2] - left - right - bits_float(border.at[3]) - bits_float(border.at[1]));
        double h = fmax(0., frame.at[3] - top - bottom - bits_float(border.at[0]) - bits_float(border.at[2]));
        struct core_plan_paint_reader style = state_session_style_reader(session);
        struct slot_id_u32_pair target = dev_mount(row, &style);
        struct f64_x2 size = {{w, h}};
        slot_id_u32_pair_f64_x2_map_put(&next, target, size);
        const struct f64_x2 *old = slot_id_u32_pair_f64_x2_map_get(sizes->reported, target);
        if (old && f64_x2_equal(old, &size))
            continue;
        struct plan_value_list args = LIST_OF(struct plan_value_list, number(w), number(h));
        uint32_t params = plan_action(self->plan, handler.value.action)->params.len;
        if (params >= handler.value.args.len && params - handler.value.args.len == 3) {
            struct plan_value_list box = LIST_OF(struct plan_value_list, number(left), number(top),
                number(w), number(h), number(top), number(left + w), number(top + h), number(left));
            PUSH(&args, plan_value_record(box));
        }
        PUSH(&changes, ((struct resize_change){target, row->number, args}));
    }
    sizes->epoch = (struct u64_option){true, reader_projection_epoch(&reader)};
    sizes->reported = next;
    *changed = changes.count != 0;
    EACH (change, changes) {
        // An earlier listener can retire the next listener's mount.
        struct slot_id_option id = state_session_shown_target(&self->session.value, &self->view.numbers,
                                                               change->node, change->target.second);
        if (!id.some || !slot_id_equal(id.value, change->target.first))
            continue;
        enum verdict result = core_engine_core_engine_deliver_action_args(self, id.value, EVENT_KIND_RESIZE,
                                                                          change->args, writes);
        if (result != VERDICT_ACCEPTED)
            return result;
    }
    return VERDICT_ACCEPTED;
}

static bool is_reveal(void *, struct slice name, size_t count) {
    return (slice_is(name, "scrollIntoView") && count == 4) || slice_starts(name, REVEAL_THEN);
}

enum verdict dev_present_authored(struct core_engine_core_engine *self, enum verdict verdict,
                                  struct api_write_list *writes) {
    if (verdict != VERDICT_ACCEPTED || !self->session.some || !core_engine_core_engine_authored_test(self))
        return verdict;
    size_t image_rounds = 0;
    struct dev_followed_list followed = {};
    // Allow a listener at every level to mount the next one while bounding cyclic size bindings.
    for (size_t i = 0; i <= MAX_LAYOUT_DEPTH; ++i) {
        if (core_engine_core_engine_run_close_actions(self, writes))
            continue;
        enum verdict result = dev_settle_offline_images(self, writes, &image_rounds);
        if (result != VERDICT_ACCEPTED)
            return result;
        dev_reveal_rows(self, &followed);
        struct viewport_sizes *sizes = self->inspect.dev->sizes;
        if (sizes) {
            bool resized;
            self->inspect.dev->sizes = nullptr;
            result = resize_listeners(self, sizes, writes, &resized);
            self->inspect.dev->sizes = sizes;
            if (result != VERDICT_ACCEPTED)
                return result;
            if (resized)
                continue;
        }
        struct slice_plan_value_list_pair_list commands =
            state_session_drain_command_overloads(&self->session.value, is_reveal, nullptr);
        if (!commands.count && !followed.count) {
            bool work;
            if (!dev_settle_popovers(self, writes, &work, &result))
                return result;
            if (!work && !dev_settle_focus(self, writes, &work, &result))
                return result;
            if (!work)
                return VERDICT_ACCEPTED;
        }
        if (!dev_reveal_elements(self, commands, &followed, writes, &result))
            return result;
    }
    struct refusal_reason reason = {
        .kind = REFUSAL_REASON_NAMED,
        .named = TEXT("resize, scroll, focus and close handlers did not settle"),
    };
    PUSH(&self->log.refused,
         ((struct u64_refusal_reason_pair){core_engine_core_engine_recorded(self), reason}));
    return VERDICT_APP_REFUSED;
}

static double aligned(double current, float span, double low, double high, double before,
                      double after, uint8_t align) {
    // Reduce both clearances proportionally when the clip cannot fit them.
    double spare = fmax(0., span - (high - low));
    double scale = before + after > spare ? spare / (before + after) : 1.;
    double start = low - before * scale;
    double end = high + after * scale - span;
    switch (align) {
    case 0: return start;
    case 1: return (start + end) / 2.;
    case 2: return end;
    default: return fmin(fmax(start, end), fmax(fmin(start, end), current));
    }
}

static bool reveal_mount(struct core_engine_core_engine *self, struct slot_id target, uint8_t block,
                         uint8_t inline_align, struct api_write_list *writes, struct slot_id_list *moved,
                         enum verdict *error) {
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct text_node_option row = reader_projection_get(&reader, target);
    if (!row.some) {
        *error = VERDICT_DROPPED;
        return false;
    }
    struct f32_x4 frame = text_node_frame(&row.value);
    double x = frame.at[0], y = frame.at[1], w = frame.at[2], h = frame.at[3];
    struct i32_x4 margin = native_tables_scroll_edges(state_session_core(&self->session.value), target, true);
    struct slot_id_option parent = row.value.layout.some ? row.value.layout.value.parent : (struct slot_id_option){};
    while (parent.some) {
        struct slot_id id = parent.value;
        struct state_session *session = &self->session.value;
        const struct core_session *core = state_session_core(session);
        struct layout_output_option layout = core_session_layout_output(core, id);
        if (!layout.some)
            break;
        parent = layout.value.parent;
        struct scene_kind_sites_site_pair_option site = publication_sites_site(&self->view.sites, core, id);
        if (site.some && site.value.first == SCENE_KIND_SCROLL) {
            struct scroll_port port = layout_output_scroll_port(layout.value, core_session_layout_extended(core, id));
            struct i32_x4 padding = native_tables_scroll_edges(core, id, false);
            const struct computed_style *style = core_session_computed_style(core, id);
            bool horizontal = style && computed_style_horizontal_scroll(style);
            struct f64_x2 travel = core_engine_core_engine_travel(session, &self->view.numbers, id);
            double current = travel.at[horizontal ? 0 : 1];
            double low = horizontal ? x - port.left : y - port.top;
            double offset = horizontal
                ? aligned(current, port.width, low - margin.at[3] / 64., low + w + margin.at[1] / 64.,
                          padding.at[3] / 64., padding.at[1] / 64., inline_align)
                : aligned(current, port.height, low - margin.at[0] / 64., low + h + margin.at[2] / 64.,
                          padding.at[0] / 64., padding.at[2] / 64., block);
            struct u32_option node = reader_projection_number(&reader, id);
            if (!node.some)
                break;
            struct scroll_motion motion = {.kind = SCROLL_MOTION_OFFSET, .offset = offset};
            struct api_scroll_position_option pos;
            if (!core_engine_core_engine_scroll_event(self, node.value, motion, writes, &pos, error))
                return false;
            if (!pos.some)
                break;
            if (pos.value.offset != current)
                PUSH(moved, id);
            // Each parent reveals the rectangle left by the child's clamped movement.
            if (horizontal)
                x -= pos.value.offset;
            else
                y -= pos.value.offset;
        }
        x += layout.value.rect.x / 64.;
        y += layout.value.rect.y / 64.;
    }
    return true;
}

bool dev_reveal_element(struct core_engine_core_engine *self, struct plan_value_list args,
                        struct api_write_list *writes, struct slot_id_list_option *out, enum verdict *error) {
    struct slice_option name = args.count == 4 ? plan_value_as_str(&args.at[0]) : (struct slice_option){};
    if (!name.some) {
        *error = VERDICT_APP_REFUSED;
        return false;
    }
    struct u8_x2 align = host_commands_alignment(&args.at[1], &args.at[2]);
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    struct screen_shown shown = shown_modals(session);
    struct text_node_slot_id_list_pair_core_fault_result_list rows =
        reader_projection_preorder(&reader, self->view.sites.roots);
    *out = (struct slot_id_list_option){};
    EACH (item, rows) {
        if (!item->ok)
            continue;
        const struct text_node *row = &item->value.first;
        struct scene_delta_text_option id = properties_properties_string(&row->properties, STRING_PROPERTY_ID);
        if (id.some && scene_delta_text_equal_slice(&id.value, name.value)
            && dev_shown_mount(self, &reader, &shown, row->id).some) {
            out->some = true;
            return reveal_mount(self, row->id, align.at[0], align.at[1], writes, &out->value, error);
        }
    }
    return true;
}

enum verdict dev_authored_reveal(struct core_engine_core_engine *self, uint32_t node,
                                 struct api_write_list *writes) {
    if (!core_engine_core_engine_authored_test(self))
        return VERDICT_APP_REFUSED;
    struct reader_projection reader = state_session_reader(&self->session.value);
    struct slot_id_option id = reader_projection_resolve(&reader, node);
    if (!id.some || !dev_visible_mount(self, id.value).some)
        return VERDICT_DROPPED;
    struct slot_id_list moved = {};
    enum verdict error;
    return reveal_mount(self, id.value, 3, 3, writes, &moved, &error) ? VERDICT_ACCEPTED : error;
}

bool dev_pointer_mount(struct core_engine_core_engine *self, uint32_t node, struct u32_option *out,
                       enum verdict *error) {
    if (!self->session.some || !core_engine_core_engine_authored_test(self)) {
        *error = VERDICT_APP_REFUSED;
        return false;
    }
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    struct slot_id_option id = reader_projection_resolve(&reader, node);
    struct u32_option mount = id.some ? dev_focusable_mount(self, id.value) : (struct u32_option){};
    if (!mount.some) {
        *error = VERDICT_DROPPED;
        return false;
    }
    bool bound = state_session_handler(session, id.value, EVENT_KIND_POINTERDOWN).some
        || state_session_handler(session, id.value, EVENT_KIND_POINTERMOVE).some
        || state_session_handler(session, id.value, EVENT_KIND_POINTERUP).some;
    bool mapped = dev_view_binding(self, id.value, EVENT_KIND_POINTERDOWN) != nullptr;
    *out = (bound || mapped) ? mount : (struct u32_option){};
    return true;
}

struct bool_option dev_test_scroll_horizontal(struct core_engine_core_engine *self, uint32_t node) {
    struct state_session_ref_slot_id_pair_option mounted = core_engine_core_engine_mounted_node(self, node);
    if (!mounted.some || !core_engine_core_engine_authored_test(self))
        return (struct bool_option){};
    struct state_session *session = mounted.value.first;
    struct slot_id id = mounted.value.second;
    const struct core_session *core = state_session_core(session);
    struct scene_kind_sites_site_pair_option site = publication_sites_site(&self->view.sites, core, id);
    if (!site.some || site.value.first != SCENE_KIND_SCROLL)
        return (struct bool_option){};
    const struct computed_style *style = core_session_computed_style(core, id);
    if (!style)
        return (struct bool_option){};
    bool windowed = state_session_observed_window_position(session, id).some;
    bool horizontal = !windowed && computed_style_horizontal_scroll(style);
    uint8_t x = style->overflow.at[0];
    uint8_t y = computed_style_written(style, STYLE_PROP_ID_OVERFLOW_Y) ? style->overflow.at[1] : 3;
    uint8_t along = horizontal ? x : y;
    uint8_t across = horizontal ? y : x;
    bool open = along == 2 || along == 3 || (along == 0 && across >= 1 && across <= 3);
    return open ? (struct bool_option){true, horizontal} : (struct bool_option){};
}

struct finger_check {
    const struct core_session *core;
    bool passes;
};

static bool interactive(void *context, struct slot_id slot) {
    struct finger_check *check = context;
    const struct computed_style *style = core_session_computed_style(check->core, slot);
    struct bool_option own = style ? computed_style_interactive(style) : (struct bool_option){};
    check->passes = own.some && !own.value;
    return own.some;
}

bool dev_test_takes_finger(struct core_engine_core_engine *self, uint32_t node) {
    struct state_session_ref_slot_id_pair_option mounted = core_engine_core_engine_mounted_node(self, node);
    if (!mounted.some)
        return false;
    struct slot_id id = mounted.value.second;
    struct reader_projection reader = state_session_reader(mounted.value.first);
    struct finger_check check = {.core = state_session_core(mounted.value.first)};
    reader_projection_ancestor(&reader, id, interactive, &check);
    return !check.passes && dev_visible_mount(self, id).some
        && !core_engine_core_engine_slot_inert(self, &reader, id);
}

bool dev_test_answers_drag(struct core_engine_core_engine *self, uint32_t node, bool horizontal, int depth) {
    struct state_session_ref_slot_id_pair_option mounted = core_engine_core_engine_mounted_node(self, node);
    if (!mounted.some)
        return true;
    struct slot_id id = mounted.value.second;
    struct state_session *session = mounted.value.first;
    static const enum event_kind events[] = {
        EVENT_KIND_POINTERDOWN, EVENT_KIND_POINTERMOVE, EVENT_KIND_POINTERUP, EVENT_KIND_POINTERCANCEL,
        EVENT_KIND_PAN, EVENT_KIND_PANRELEASE, EVENT_KIND_PANCANCEL, EVENT_KIND_REFRESH,
        EVENT_KIND_SCROLLDRAGSTART, EVENT_KIND_SCROLLDRAGEND, EVENT_KIND_SCROLLSNAPCHANGE,
    };
    for (size_t i = 0; i < sizeof events / sizeof *events; ++i)
        if (state_session_handler(session, id, events[i]).some)
            return true;
    if (horizontal && (state_session_handler(session, id, EVENT_KIND_SWIPELEFT).some
        || state_session_handler(session, id, EVENT_KIND_SWIPERIGHT).some
        || state_session_handler(session, id, EVENT_KIND_HISTORYSWIPE).some))
        return true;
    if (depth < 0)
        return false;
    struct u32_option index = state_session_node_site(session, id);
    if (!index.some || index.value >= self->plan->nodes.count)
        return false;
    const struct nodes_row *site = &self->plan->nodes.at[index.value];
    EACH (binding, sites_node_bindings(self->plan, site)) {
        if (bindings_row_is_style(*binding, GENERATED_STYLE_ID_TOUCH_ACTION)
            || bindings_row_is_prop(*binding, GENERATED_PROP_ID_KEYBOARD_DISMISS_MODE)
            || bindings_row_is_prop(*binding, GENERATED_PROP_ID_REORDER_FOR)
            || bindings_row_is_prop(*binding, GENERATED_PROP_ID_HEIGHT_DRAG_FOR)
            || bindings_row_is_prop(*binding, GENERATED_PROP_ID_TRANSFORM_DRAG_FOR))
            return true;
    }
    if (site->node_type == GENERATED_NODE_TYPE_NATIVE_VIEW || site->node_type == GENERATED_NODE_TYPE_CANVAS
        || site->node_type == GENERATED_NODE_TYPE_WEB_VIEW || (horizontal && sites_range_input(self->plan, site)))
        return true;
    if (depth == 0) {
        const struct computed_style *style = core_session_computed_style(state_session_core(session), id);
        struct bool_bool_bool_triple axes = literal_scroll_snap_type_axes(style ? computed_style_snap(style) : 0);
        if (axes.first || axes.second)
            return true;
    } else {
        struct bool_option axis = dev_test_scroll_horizontal(self, node);
        if (axis.some && axis.value == horizontal)
            return true;
    }
    return presentation_may_drag_along(self->plan, site, horizontal);
}

enum verdict dev_authored_touch(struct core_engine_core_engine *self, struct touch touch,
                                struct api_write_list *writes) {
    enum verdict error;
    struct u32_option mount;
    if (!dev_pointer_mount(self, touch.node, &mount, &error) || !mount.some || mount.value != touch.mount)
        return VERDICT_DROPPED;
    for (size_t i = 0; i < 2; ++i)
        if (!isfinite((float)touch.offset.at[i]) || !isfinite((float)touch.client.at[i]))
            return VERDICT_DROPPED;
    struct state_session *session = &self->session.value;
    struct reader_projection reader = state_session_reader(session);
    struct slot_id id = reader_projection_resolve(&reader, touch.node).value;
    enum event_kind kind = dev_pointer_kind(touch.phase);
    bool bound = state_session_handler(session, id, kind).some;
    struct f64_x2_option local = {true, touch.offset};
    struct verdict_option result = dev_deliver_view_message(self, id, kind, local, writes);
    if (result.some)
        return result.value;
    if (!bound)
        return VERDICT_ACCEPTED;
    double button = touch.phase == TOUCH_PHASE_MOVE ? -1. : 0.;
    double buttons = touch.phase == TOUCH_PHASE_UP ? 0. : 1.;
    struct plan_value_option_x2 extra = {};
    if (plan_names_primary(self->plan))
        extra.at[0] = (struct plan_value_option){true, {.kind = PLAN_VALUE_BOOL, .bool_ = true}};
    if (plan_names_character(self->plan))
        extra.at[1] = (struct plan_value_option){true, PLAN_VALUE_NONE};
    struct plan_value record = input_pointer_record(TEXT("touch"), touch.offset, touch.client, button,
                                                   buttons, buttons / 2., 0, extra);
    return core_engine_core_engine_deliver_action_args(self, id, kind, LIST_OF(struct plan_value_list, record),
                                                       writes);
}
#endif
