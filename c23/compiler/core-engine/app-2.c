// engine/core-engine/src/app.rs
#include "app-shared.h"

static struct verdict_option core_engine_core_engine_hide_pane(struct core_engine_core_engine *self,
                                                               uint32_t route, bool hidden);
static struct size_u32_pair_option core_engine_core_engine_drag_width(struct core_engine_core_engine *self,
                                                                      uint32_t route, uint32_t width);
static struct active_split_layout_projected_visit_list_pair_option core_engine_core_engine_split_projection(
    struct core_engine_core_engine *self);
static void core_engine_core_engine_hear_reset(struct core_engine_core_engine *self);
static bool core_engine_core_engine_apply_sibling_fence(struct core_engine_core_engine *self);
static uint64_t core_engine_core_engine_snapshot_epoch(struct core_engine_core_engine *self);

// What `set_split_width` passes to the layout report.
struct split_width_report {
    size_t index;
    uint32_t width;
};

static bool set_split_width_report(void *context, struct state_session *session, bool *out,
                                   struct core_verdict *error) {
    const struct split_width_report *report = context;
    return state_session_set_split_width(session, report->index, report->width, out, error);
}

// The presentation that the session asks for a visit, for the projection.
static struct stack_presentation_option split_presentation_request(void *context, uint64_t visit) {
    return state_session_presentation_request(context, visit);
}

static bool keep_command(const struct host_command *command) {
    return command->kind != HOST_COMMAND_OPEN_URL && !(NATIVE_SHARE && command->kind == HOST_COMMAND_SHARE);
}

static bool keep_reveal_command(const struct host_command_slice_reveal_target *command) {
    return command->kind != HOST_COMMAND_SLICE_REVEAL_TARGET_OPEN_URL
           && !(NATIVE_SHARE && command->kind == HOST_COMMAND_SLICE_REVEAL_TARGET_SHARE);
}

// The Debug text of a verdict, which the nav snapshot error names.
static struct slice verdict_debug_text(enum verdict verdict) {
    switch (verdict) {
    case VERDICT_ACCEPTED:
        return TEXT("Accepted");
    case VERDICT_QUEUED:
        return TEXT("Queued");
    case VERDICT_IDLE:
        return TEXT("Idle");
    case VERDICT_DELAYED:
        return TEXT("Delayed");
    case VERDICT_DROPPED:
        return TEXT("Dropped");
    case VERDICT_WRONG_SESSION:
        return TEXT("WrongSession");
    case VERDICT_STALE_GENERATION:
        return TEXT("StaleGeneration");
    case VERDICT_SUSPENDED:
        return TEXT("Suspended");
    case VERDICT_OWNER_GONE:
        return TEXT("OwnerGone");
    case VERDICT_OWNER_PAUSED:
        return TEXT("OwnerPaused");
    case VERDICT_OWNER_INACTIVE:
        return TEXT("OwnerInactive");
    case VERDICT_UNKNOWN_CAPABILITY:
        return TEXT("UnknownCapability");
    case VERDICT_CONSUMED:
        return TEXT("Consumed");
    case VERDICT_OUT_OF_ORDER:
        return TEXT("OutOfOrder");
    case VERDICT_CANCELLED:
        return TEXT("Cancelled");
    case VERDICT_COMMIT_REFUSED:
        return TEXT("CommitRefused");
    case VERDICT_APP_REFUSED:
        return TEXT("AppRefused");
    case VERDICT_ENDED:
        return TEXT("Ended");
    case VERDICT_NOT_ENDED:
        return TEXT("NotEnded");
    case VERDICT_INVALID_OWNER:
        return TEXT("InvalidOwner");
    case VERDICT_QUEUE_FULL:
        return TEXT("QueueFull");
    case VERDICT_REPLY_REFUSED:
        return TEXT("ReplyRefused");
    }
    UNREACHABLE("verdict");
}

// app.rs:537-547
enum verdict core_engine_core_engine_set_split_width(struct core_engine_core_engine *self, uint32_t route,
                                                     uint32_t width) {
    core_engine_core_engine_drain(self);
    if (PANES && (width == 0 || width == UINT32_MAX)) {
        struct verdict_option hidden = core_engine_core_engine_hide_pane(self, route, width == 0);
        return hidden.some ? hidden.value : VERDICT_IDLE;
    }
    struct size_u32_pair_option dragged = core_engine_core_engine_drag_width(self, route, width);
    if (!dragged.some)
        return VERDICT_APP_REFUSED;
    struct split_width_report report = {dragged.value.first, dragged.value.second};
    return core_engine_core_engine_layout_report(self, set_split_width_report, &report);
}

// app.rs:550-571
// Take the choice that the person made with the system's own control.
static struct verdict_option core_engine_core_engine_hide_pane(struct core_engine_core_engine *self,
                                                               uint32_t route, bool hidden) {
    struct route_splits_row_list *splits = &self->plan->route_splits;
    size_t row = 0;
    while (row < splits->count && splits->at[row].route + 1 != route)
        row++;
    if (row == splits->count)
        return (struct verdict_option){};
    struct f64_option now = core_engine_core_engine_sample_turn_clock(self);
    if (!self->session.some)
        return (struct verdict_option){};
    struct u32_action_fault_u32_event_error_trap_result_option changed =
        state_session_hide_pane(&self->session.value, row, hidden, now);
    if (!changed.some)
        return (struct verdict_option){};
    struct api_write_list writes = {};
    enum verdict verdict = VERDICT_COMMIT_REFUSED;
    if (changed.value.ok) {
        uint32_t slot = changed.value.value;
        core_engine_core_engine_append_writes(self, (struct u32_list){.at = &slot, .count = 1}, &writes);
        struct window_commit changes = core_engine_core_engine_project_window(self, true, false);
        core_engine_core_engine_apply_changes(self, changes);
        verdict = VERDICT_ACCEPTED;
    }
    core_engine_core_engine_record(self, (struct api_cause){.kind = API_CAUSE_OPEN, .open = self->url},
                                   verdict, writes);
    return (struct verdict_option){true, verdict};
}

// app.rs:573-594
static struct size_u32_pair_option core_engine_core_engine_drag_width(struct core_engine_core_engine *self,
                                                                      uint32_t route, uint32_t width) {
    struct viewport_geometry geom = window_state_split_geometry(&self->window);
    if (geom.dual_screen)
        return (struct size_u32_pair_option){};
    if (!self->session.some)
        return (struct size_u32_pair_option){};
    struct core_route_routes_ref_plan_value_ref_pair_option read = state_session_route(&self->session.value);
    if (!read.some)
        return (struct size_u32_pair_option){};
    struct core_route_routes *routes = read.value.first;
    struct split_spec_list splits = core_route_routes_splits(routes);
    size_t index = 0;
    while (index < splits.count
           && !(splits.at[index].route + 1 == route && splits.at[index].max_pane > 0
                && split_spec_is_open(splits.at[index], geom)))
        index++;
    if (index == splits.count)
        return (struct size_u32_pair_option){};
    struct split_spec spec = splits.at[index];
    struct active_split_layout_projected_visit_list_pair_option projection =
        core_engine_core_engine_split_projection(self);
    if (!projection.some)
        return (struct size_u32_pair_option){};
    // The app holds a width that its pane asks for. Another visit to the route can have none.
    struct split_panes panes = state_session_split_panes(&self->session.value, routes);
    struct projected_visit *visit = nullptr;
    EACH (p, projection.value.second) {
        if (!p->inert && p->route == route && !p->modal_group.some
            && !split_panes_asked(panes, p->visit_id).some) {
            visit = p;
            break;
        }
    }
    if (!visit || visit->column >= 2)
        return (struct size_u32_pair_option){};
    uint32_t room = projection.value.first.pane_room.at[visit->column];
    if (room == 0)
        return (struct size_u32_pair_option){};
    return (struct size_u32_pair_option){true, {index, split_spec_fitted(spec, width, room)}};
}

// app.rs:596-608
// Compute the settled outlet-local split column rectangles for the current committed
// router and viewport/fold geometry (`LLP 1212.003` D1, D3).
struct column_rect_list core_engine_core_engine_column_rects(struct core_engine_core_engine *self) {
    struct active_split_layout_projected_visit_list_pair_option projection =
        core_engine_core_engine_split_projection(self);
    if (projection.some)
        return projection.value.first.columns;
    struct column_rect_list columns = {};
    struct column_rect column = {
        .column = 0,
        .x_px = 0,
        .width_px = window_state_split_geometry(&self->window).width_px,
        .visible = true,
    };
    PUSH(&columns, column);
    return columns;
}

// app.rs:610-644
static struct active_split_layout_projected_visit_list_pair_option core_engine_core_engine_split_projection(
    struct core_engine_core_engine *self) {
    if (self->plan->route_splits.count == 0 || !self->session.some)
        return (struct active_split_layout_projected_visit_list_pair_option){};
    struct state_session *session = &self->session.value;
    struct core_route_routes_ref_plan_value_ref_pair_option read = state_session_route(session);
    if (!read.some)
        return (struct active_split_layout_projected_visit_list_pair_option){};
    struct core_route_routes *routes = read.value.first;
    struct router_option router = core_route_routes_router(routes, read.value.second);
    if (!router.some)
        return (struct active_split_layout_projected_visit_list_pair_option){};
    struct viewport_geometry geom =
        state_session_hide_panes(session, window_state_split_geometry(&self->window));
    struct split_panes splits = state_session_split_panes(session, routes);
    struct projected_visit_list projected = project_stacks_with_presentation_requests(
        checked_table_deref(&routes->tables->table), &router.value, core_route_routes_presentations(routes),
        splits, geom, split_presentation_request, session);
    struct u32_u32_bool_bool_tuple outlet = routing_outlet_geometry(session, geom.width_px);
    struct active_split_layout active = project_active_split_layout(
        &router.value, projected, splits, geom, outlet.first, outlet.second, outlet.third, outlet.fourth);
    struct active_split_layout_projected_visit_list_pair pair = {active, projected};
    return (struct active_split_layout_projected_visit_list_pair_option){true, pair};
}

// app.rs:648-651
// Configure the optional origin prefix used when deriving `targetContentIdentifier`
// (`ExactWebpageOrigin`, `LLP 1212.000` D3).
void core_engine_core_engine_set_webpage_origin(struct core_engine_core_engine *self,
                                                struct slice_option origin) {
    self->window.webpage_origin = origin;
    core_engine_core_engine_sync_window_target(self);
}

// app.rs:692-696
// Pop the next commit-scoped outbound [`exact_engine_api::WindowIntent`] in FIFO order.
struct window_intent_option core_engine_core_engine_pop_window_intent(struct core_engine_core_engine *self) {
    core_engine_core_engine_sync_auth_fence(self);
    struct window_intent_list *intents = &self->window.intents;
    if (intents->count == 0)
        return (struct window_intent_option){};
    struct window_intent intent = intents->at[0];
    REMOVE(intents, 0, 1);
    return (struct window_intent_option){true, intent};
}

// app.rs:700-709
// Compute canonical `targetContentIdentifier` for the currently committed URL
// (`LLP 1212.000` D3).
struct slice_option core_engine_core_engine_target_content_identifier(struct core_engine_core_engine *self) {
    if (self->url.length == 0 || !self->session.some)
        return (struct slice_option){};
    struct core_route_routes_ref_plan_value_ref_pair_option read = state_session_route(&self->session.value);
    if (!read.some)
        return (struct slice_option){};
    struct slice_option key = {};
    struct slice error = {};
    if (!core_route_routes_entity_key(read.value.first, self->url, (struct bool_option){},
                                      self->window.webpage_origin, &key, &error))
        return (struct slice_option){};
    return key;
}

// app.rs:711-715
void core_engine_core_engine_sync_window_target(struct core_engine_core_engine *self) {
    if (self->window.app)
        exact_app_update_window_target(self->window.app,
                                       app_window_session(self),
                                       core_engine_core_engine_target_content_identifier(self));
}

// app.rs:724-741
void core_engine_core_engine_discard_window_launches(struct core_engine_core_engine *self) {
    if ((UINT32_MAX & LINKS_HOST_COMMANDS) == 0 || !(ANDROID_URL_BRIDGE || NATIVE_SHARE))
        return;
    struct window_state *window = &self->window;
    RETAIN(command, &window->pending_host_commands, keep_reveal_command(command));
    RETAIN(command, &window->resolved_host_commands, keep_command(command));
    if (window->in_flight_host_commands.some)
        RETAIN(command, &window->in_flight_host_commands.value.second, keep_command(command));
#if EXACT_ANDROID_OPEN_URL
    window->android_launches.count = 0;
#endif
}

// app.rs:743-748
void core_engine_core_engine_broadcast_auth_fence_if_attached(struct core_engine_core_engine *self) {
    if (self->window.app) {
        uint64_t next = exact_app_broadcast_fence(self->window.app,
                                                  app_window_session(self),
                                                  self->url);
        self->window.seen_auth_epoch = next;
    }
}

// app.rs:750-759
// Synchronize this window with `ExactApp.auth_epoch` before dequeuing any pre-fence
// input or landing any async reply (`LLP 1212.000` D4, P14). Returns `true` if a
// sibling auth-fence was applied.
bool core_engine_core_engine_sync_auth_fence(struct core_engine_core_engine *self) {
    core_engine_core_engine_hear_reset(self);
    bool fenced = core_engine_core_engine_apply_sibling_fence(self);
#if !EXACT_CORE_PRODUCT || EXACT_SHARED_SETTINGS
    core_engine_core_engine_adopt_saved_settings(self);
#endif
    return fenced;
}

// app.rs:774-785
// Another window called `reset`. This window's kept answers are from before it.
static void core_engine_core_engine_hear_reset(struct core_engine_core_engine *self) {
    struct exact_app *app = self->window.app;
    uint64_t resets = app ? session_app_resets(app) : 0;
    if (resets != self->window.seen_resets) {
        self->window.seen_resets = resets;
        core_engine_core_engine_drop_kept(self);
        if (self->session.some)
            state_session_end_kept(&self->session.value);
    }
}

// app.rs:787-841
static bool core_engine_core_engine_apply_sibling_fence(struct core_engine_core_engine *self) {
    struct exact_app *app = self->window.app;
    if (!app)
        return false;
    if (exact_app_own_auth_epoch(app) == self->window.seen_auth_epoch)
        return false;
    struct u64_slice_pair snapshot = exact_app_fence_snapshot(app);
    uint64_t epoch = snapshot.first;
    struct slice fence_url = snapshot.second;
    if (epoch == self->window.seen_auth_epoch)
        return false;
    self->window.seen_auth_epoch = epoch;
    core_engine_core_engine_discard_window_launches(self);
    if (self->session.some)
        state_session_discard_launches(&self->session.value);
    // Drop all pre-fence queued inputs and rotate async reply authority (`P14`).
    // `self.view.generation` stays bound to `self.view.scene`'s immutable consumer generation;
    // `apply_local_fence_reset` mints disjoint VisitIds and fresh mounted node ids.
    self->queue.count = 0;
#if EXACT_NATIVE && EXACT_ACCESS_FOCUS
    self->receiver.access_focus = (struct slot_id_list){};
#endif
#if EXACT_NATIVE && EXACT_CANVAS_PANS
    self->receiver.pan = (struct scene_target_slot_id_pair_option){};
#endif
#if EXACT_BACK_FENCE_ACTIVE
    self->back_fences.second.count = 0;
#endif
#if EXACT_DISPATCH_RECEIPT
    self->receiver.dispatched = VERDICT_IDLE;
#endif
    if (self->reply_epoch.some)
        reply_epoch_rotate(&self->reply_epoch.value);
    // Reject any stale pre-fence queued WindowIntents.
    RETAIN(intent, &self->window.intents,
           (intent->kind == WINDOW_INTENT_OPEN ? intent->open.issued_epoch : intent->close.issued_epoch)
               >= epoch);
    if (self->session.some)
        core_engine_core_engine_apply_local_fence_reset(self, fence_url);
    if (!self->window.is_primary && self->plan->route_guards.count != 0)
        PUSH(&self->window.intents, ((struct window_intent){
                                        .kind = WINDOW_INTENT_CLOSE,
                                        .close = {.force = true, .issued_epoch = epoch},
                                    }));
    return true;
}

// app.rs:854-857
static uint64_t core_engine_core_engine_snapshot_epoch(struct core_engine_core_engine *self) {
    return self->window.app ? exact_app_own_auth_epoch(self->window.app) : self->window.seen_auth_epoch;
}

// app.rs:859-870
// Export a fenced per-window [`NavSnapshot`] for OS window state restoration (`LLP 1212.000` D4).
struct u8_list_option core_engine_core_engine_export_nav_snapshot(struct core_engine_core_engine *self) {
    if (!self->session.some)
        return (struct u8_list_option){};
    struct core_route_routes_ref_plan_value_ref_pair_option read = state_session_route(&self->session.value);
    if (!read.some)
        return (struct u8_list_option){};
    struct router_option router = core_route_routes_router(read.value.first, read.value.second);
    if (!router.some)
        return (struct u8_list_option){};
    struct nav_snapshot snap = {
        .schema_version = NAV_SNAPSHOT_SCHEMA,
        .plan_route_digest = nav_snapshot_route_table_digest(self->plan),
        .auth_epoch = core_engine_core_engine_snapshot_epoch(self),
        .router = router.value,
    };
    struct u8_list out = {};
    struct slice error = {};
    if (!nav_snapshot_encode(&snap, &out, &error))
        return (struct u8_list_option){};
    return (struct u8_list_option){true, out};
}

// app.rs:872-909
// Restore a fenced [`NavSnapshot`], validating `(schema_version, plan_route_digest,
// auth_epoch)`, full `exact_route::validate_restored` invariants, and synchronous
// `route_guards` across ALL retained tabs (`LLP 1212.000` D4). Refuses corrupt or
// stale snapshots without mutating live session state.
bool core_engine_core_engine_restore_nav_snapshot(struct core_engine_core_engine *self, struct u8_list bytes,
                                                  struct slice *error) {
    core_engine_core_engine_sync_auth_fence(self);
    struct nav_snapshot snap = {};
    if (!nav_snapshot_decode(bytes, &snap, error))
        return false;
    if (snap.schema_version != NAV_SNAPSHOT_SCHEMA) {
        *error = format("unsupported nav snapshot schema {}", snap.schema_version);
        return false;
    }
    if (snap.plan_route_digest != nav_snapshot_route_table_digest(self->plan)) {
        *error = TEXT("nav snapshot route table digest mismatch");
        return false;
    }
    if (snap.auth_epoch != core_engine_core_engine_snapshot_epoch(self)) {
        *error = TEXT("nav snapshot auth_epoch mismatch");
        return false;
    }
    if (!self->session.some) {
        *error = TEXT("session is not open");
        return false;
    }
    struct core_route_routes_ref_plan_value_ref_pair_option read = state_session_route(&self->session.value);
    if (!read.some) {
        *error = TEXT("missing session route table");
        return false;
    }
    struct route_refusal refusal = {};
    if (!router_validate_restored(checked_table_deref(&read.value.first->tables->table), &snap.router,
                                  &refusal)) {
        *error = route_refusal_text(&refusal);
        return false;
    }
    enum tab_guard_verdict guard = state_session_check_guards_all_tabs(&self->session.value, &snap.router);
    if (guard == TAB_GUARD_VERDICT_REDIRECT) {
        *error = TEXT("nav snapshot rejected by route_guards");
        return false;
    }
    bool hold = guard == TAB_GUARD_VERDICT_HOLD;
    enum verdict verdict = core_engine_core_engine_apply_restored_router(self, snap.router, hold);
    if (verdict != VERDICT_ACCEPTED) {
        *error = format("failed to apply restored router: {}", verdict_debug_text(verdict));
        return false;
    }
    return true;
}
