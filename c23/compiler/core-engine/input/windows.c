// engine/core-engine/src/input/windows.rs
#include "../core-engine.h"

static void core_engine_core_engine_collect_surface_messages(struct core_engine_core_engine *self);

struct window_command_filter {
    bool closes;
};

static bool window_command_wanted(void *context, struct slice name, size_t n) {
    const struct window_command_filter *filter = context;
    return slice_is(name, "openWindow") || (filter->closes && slice_is(name, "close") && n == 0);
}

static bool surface_message_command(void *context, struct slice name, size_t arity) {
    (void)context;
    return slice_is(name, "postMessage") && arity == 2;
}

#if !CORE_ENGINE_CORE_ENGINE_HOST_REVEALS
static bool scroll_into_view_command(void *context, struct slice name, size_t arity) {
    (void)context;
    return slice_is(name, "scrollIntoView") && arity == 7;
}
#endif

static bool slots_contain(struct u32_list slots, uint32_t id) {
    EACH (slot, slots)
        if (*slot == id)
            return true;
    return false;
}

// windows.rs:20-24
void window_commit_append(struct window_commit *self, struct window_commit next) {
    self->routed |= next.routed;
    self->reset |= next.reset;
    EXTEND(&self->asked, next.asked);
}

// windows.rs:30-32
struct window_commit core_engine_core_engine_project_changes(struct core_engine_core_engine *self,
                                                             struct u32_list slots, bool offset_only) {
    return core_engine_core_engine_project_window(self, core_engine_core_engine_router_changed(self, slots),
                                                  offset_only);
}

// windows.rs:34-38
bool core_engine_core_engine_router_changed(struct core_engine_core_engine *self, struct u32_list slots) {
    if (self->plan->router.some && slots_contain(slots, self->plan->router.value))
        return true;
#if EXACT_PANE_CHOICE || !EXACT_CORE_PRODUCT
    struct size_u32_pair_list panes = plan_pane_slots(self->plan);
    EACH (pane, panes)
        if (slots_contain(slots, pane->second))
            return true;
#endif
    return false;
}

// windows.rs:41-47
void core_engine_core_engine_publish_turn(struct core_engine_core_engine *self, bool routed) {
    routed = routed || core_engine_core_engine_requests_changed(self);
    if (routed)
        core_engine_core_engine_reproject(self, window_state_split_geometry(&self->window));
    host_publication_changed(&self->view.status, routed);
}

// windows.rs:49-99
struct window_commit core_engine_core_engine_project_window(struct core_engine_core_engine *self, bool routed,
                                                            bool offset_only) {
    routed = routed || core_engine_core_engine_requests_changed(self);
    if (routed)
        core_engine_core_engine_reproject(self, window_state_split_geometry(&self->window));
    if (!self->session.some)
        UNREACHABLE("committed session");
    struct state_session *session = &self->session.value;
#if !CORE_ENGINE_CORE_ENGINE_HOST_REVEALS
#if CORE_ENGINE_DISPLAY_LIST_SEEK
    bool display = self->window.display_list_seek;
#else
    bool display = false;
#endif
    if (!display && !state_session_hostless_lists(session)) {
        struct slice_plan_value_list_pair_list scrolls =
            state_session_drain_command_overloads(session, scroll_into_view_command, nullptr);
        EACH (command, scrolls) {
            struct plan_value_list args = command->second;
            if (args.count != 7)
                continue;
            struct slice_option list_id = plan_value_as_str(&args.at[0]);
            if (!list_id.some)
                continue;
            publication_state_forget_frames(&self->view);
            bool found = false;
            struct action_fault_u32_event_error_trap refusal = {};
            state_session_seek_window_by_id(session, list_id.value, &args.at[1], &found, &refusal);
        }
    }
#endif
    struct window_command_filter filter = {
        core_plan_links_closes_by_intent(*boot_admitted_links(&self->admitted))};
    struct slice_plan_value_list_pair_list commands =
        state_session_drain_command_overloads(session, window_command_wanted, &filter);
    struct windows_asked_list asked = {};
    EACH (command, commands) {
        struct plan_value_list args = command->second;
        if (args.count == 0) {
            PUSH(&asked, ((struct windows_asked){WINDOWS_ASKED_CLOSE}));
            continue;
        }
        struct slice_option url = plan_value_as_str(&args.at[0]);
        if (!url.some)
            continue;
        struct bool_option reuse_override =
            args.count > 1 ? plan_value_as_bool(&args.at[1]) : (struct bool_option){};
        struct slice_option_bool_pair_option target =
            core_engine_core_engine_window_target(session, &self->window, url.value, reuse_override);
        struct slice_option target_id = {};
        bool reuse = reuse_override.some && reuse_override.value;
        if (target.some) {
            target_id = target.value.first;
            reuse = target.value.second;
        }
        PUSH(&asked, ((struct windows_asked){WINDOWS_ASKED_OPEN, .open = {url.value, target_id, reuse}}));
    }
    if (offset_only)
        host_publication_scrolled(&self->view.status, state_session_core(session));
    else
        host_publication_changed(&self->view.status, routed);
    struct window_commit commit = {};
    commit.routed = routed;
    commit.reset = state_session_take_did_reset(session) && core_engine_core_engine_record_reset(self);
    commit.asked = asked;
    return commit;
}

// windows.rs:101-119
static void core_engine_core_engine_collect_surface_messages(struct core_engine_core_engine *self) {
    if (!self->session.some || !state_session_commands(&self->session.value).count)
        return;
    struct state_session *session = &self->session.value;
    struct slice_plan_value_list_pair_list commands =
        state_session_drain_command_overloads(session, surface_message_command, nullptr);
    EACH (command, commands) {
        struct slice_option text = plan_value_as_str(&command->second.at[0]);
        struct slice_option target = plan_value_as_str(&command->second.at[1]);
        if (text.some && target.some)
            PUSH(&self->window.surface_messages,
                 ((struct surface_message){.target = target.value, .text = text.value}));
    }
}

// windows.rs:121-134
void core_engine_core_engine_apply_changes(struct core_engine_core_engine *self,
                                           struct window_commit windows) {
    core_engine_core_engine_collect_surface_messages(self);
    if (windows.routed)
        core_engine_core_engine_sync_window_target(self);
    if (windows.reset)
        core_engine_core_engine_broadcast_auth_fence_if_attached(self);
    EACH (asked, windows.asked)
        core_engine_core_engine_push_window_intent(self, *asked);
#if EXACT_NATIVE
    core_engine_core_engine_collect_dialog_commands(self);
#endif
}
