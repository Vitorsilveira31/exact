// engine/core-engine/src/input/host_commands.rs
#include "../core-engine.h"

static bool window_intents_contain(struct window_intent_list intents, const struct window_intent *intent) {
    EACH (item, intents)
        if (window_intent_equal(item, intent))
            return true;
    return false;
}

// host_commands.rs:8-38
struct verdict_option core_engine_core_engine_open_link_target(struct core_engine_core_engine *self,
                                                               struct slice url, struct slice link_target) {
    bool named = false;
#if EXACT_HOST_APPKIT
    named = native_tables_appkit_window_name(link_target) && slice_starts(url, TEXT("/"))
            && !slice_starts(url, TEXT("//"));
#endif
    if (!named && !native_tables_new_window_target(link_target))
        return (struct verdict_option){};
    if (!self->session.some)
        return (struct verdict_option){};
    struct state_session *session = &self->session.value;
    struct slice_option target_id = {};
    bool reuse = false;
    if (named) {
        target_id = (struct slice_option){true, format("exact:window:{}", link_target)};
        reuse = true;
    } else if (slice_starts(link_target, TEXT("_exact_"))) {
        struct bool_option reuse_asked = {};
        if (slice_is(link_target, "_exact_reuse"))
            reuse_asked = (struct bool_option){true, true};
        else if (!slice_is(link_target, "_exact_auto"))
            reuse_asked = (struct bool_option){true, false};
        struct slice_option_bool_pair_option target =
            core_engine_core_engine_window_target(session, &self->window, url, reuse_asked);
        if (!target.some)
            return (struct verdict_option){true, VERDICT_APP_REFUSED};
        target_id = target.value.first;
        reuse = target.value.second;
    }
    struct windows_asked asked = {WINDOWS_ASKED_OPEN, .open = {url, target_id, reuse}};
    core_engine_core_engine_push_window_intent(self, asked);
    return (struct verdict_option){true, VERDICT_ACCEPTED};
}

// host_commands.rs:40-53
struct slice_option_bool_pair_option core_engine_core_engine_window_target(struct state_session *session,
                                                                           const struct window_state *window,
                                                                           struct slice url,
                                                                           struct bool_option reuse) {
    struct core_route_routes_ref_plan_value_ref_pair_option route = state_session_route(session);
    if (!route.some)
        return (struct slice_option_bool_pair_option){};
    struct slice_option key = {};
    struct slice error = {};
    if (!core_route_routes_entity_key(route.value.first, url, reuse, window->webpage_origin, &key, &error))
        return (struct slice_option_bool_pair_option){};
    bool reuse_value = reuse.some ? reuse.value : key.some;
    return (struct slice_option_bool_pair_option){true, {key, reuse_value}};
}

// host_commands.rs:55-76
void core_engine_core_engine_push_window_intent(struct core_engine_core_engine *self,
                                                struct windows_asked asked) {
    uint64_t issued_epoch = self->window.seen_auth_epoch;
    struct window_intent intent;
    if (asked.kind == WINDOWS_ASKED_OPEN)
        intent = (struct window_intent){WINDOW_INTENT_OPEN, .open = {asked.open.first, asked.open.second,
                                                                     asked.open.third, issued_epoch}};
    else
        intent = (struct window_intent){WINDOW_INTENT_CLOSE, .close = {false, issued_epoch}};
    // A window closes once, however often it asks before the host hears it.
    if (intent.kind == WINDOW_INTENT_OPEN || !window_intents_contain(self->window.intents, &intent))
        PUSH(&self->window.intents, intent);
}

// host_commands.rs:97-104
struct host_command_list core_engine_core_engine_take_host_commands(struct core_engine_core_engine *self) {
    // A blocked take also returns None. Keep later commands for the next projection.
    if (host_publication_in_flight(&self->view.status))
        return (struct host_command_list){};
    core_engine_core_engine_resolve_host_commands(self);
    return TAKE(&self->window.resolved_host_commands);
}

// host_commands.rs:135-145
struct host_command_list core_engine_core_engine_take_acknowledged_host_commands(
    struct core_engine_core_engine *self, struct acknowledgement shown) {
    struct host_command_list out =
        state_take_commands_host_command(&self->window.in_flight_host_commands, shown);
    struct host_command_list resolved = TAKE(&self->window.resolved_host_commands);
    EXTEND(&out, resolved);
    return out;
}
