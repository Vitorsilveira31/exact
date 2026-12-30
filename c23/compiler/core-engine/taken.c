// engine/core-engine/src/taken.rs
#include "core-engine.h"
#include "delta.h"

#if EXACT_NATIVE
static bool core_engine_core_engine_place_and_read_lists(struct core_engine_core_engine *self, bool offer_end,
                                                         bool *out, struct slice *error);
#endif

#if EXACT_NATIVE && EXACT_HOST_APPKIT
// An element reveal can cancel a measured end without changing the scene.
bool window_state_reveals_element(const struct window_state *self) {
    EACH (command, self->pending_host_commands) {
        if (command->kind == HOST_COMMAND_SLICE_REVEAL_TARGET_REVEAL
            && command->reveal.first.kind == REVEAL_TARGET_ELEMENT)
            return true;
    }
    return false;
}
#endif

// taken.rs:7-83
bool core_engine_core_engine_take_revision_observing_edits(
    struct core_engine_core_engine *self, void (*observe)(void *context, struct core_engine_core_engine *),
    void *context, struct scene_revision_option *out, struct slice *error) {
    // A timer or a data reply can request a distant row without changing
    // any visible state. Mount it before testing whether a scene is due.
    if (CORE_ENGINE_CORE_ENGINE_HOST_REVEALS && !host_publication_in_flight(&self->view.status))
        core_engine_core_engine_prepare_host_commands(true, true, true, UINT32_MAX, self);
#if EXACT_NATIVE
    bool dialog_ready = core_engine_core_engine_has_pending_dialog_commands(self)
                        && !host_publication_in_flight(&self->view.status);
#else
    bool dialog_ready = false;
#endif
    if (!self->session.some) {
        *out = (struct scene_revision_option){};
        return true;
    }
    struct state_session *session = &self->session.value;
    if (!core_engine_core_engine_settle_geometry(session, &self->view, &self->window, error))
        return false;
#if EXACT_NATIVE
#if EXACT_HOST_APPKIT
    bool offer_end = window_state_reveals_element(&self->window);
#else
    bool offer_end = false;
#endif
    // An answer or reveal can retire placement without changing the core.
    // Leave the withdrawal pending until the next frame can carry it.
    bool placing = self->view.places_lists.some && !host_publication_in_flight(&self->view.status)
                   && state_session_placements_moved(session, offer_end);
#else
    bool placing = false;
#endif
    if (!host_publication_ready(&self->view.status, state_session_core(session)) && !dialog_ready
        && !placing) {
#if EXACT_ORIENTATIONLOCK || CORE_ENGINE_DEVELOPMENT
        core_engine_core_engine_refresh_orientation(self);
#endif
        // A turn can change the wake result and nothing the scene shows.
#if EXACT_WAKELOCK || CORE_ENGINE_DEVELOPMENT
        struct wake_change wake = core_engine_core_engine_wake_change(self);
        core_engine_core_engine_refresh_wake(self, wake);
#endif
#if EXACT_LATER_ROWS
        return core_engine_core_engine_later_rows(self, out, error);
#else
        *out = (struct scene_revision_option){};
        return true;
#endif
    }
    core_engine_core_engine_expire_placements(self);
#if EXACT_NATIVE
    bool moved = false;
    if (!core_engine_core_engine_place_and_read_lists(self, offer_end, &moved, error))
        return false;
#endif
#if EXACT_ORIENTATIONLOCK || CORE_ENGINE_DEVELOPMENT
    core_engine_core_engine_refresh_orientation(self);
#endif
    // Include rows prepared by list placement before the walk consumes them.
    observe(context, self);
#if EXACT_WAKELOCK || CORE_ENGINE_DEVELOPMENT
    struct wake_change wake = core_engine_core_engine_wake_change(self);
#endif
    struct scene_revision_option next = {};
#if EXACT_NATIVE
    if (!core_engine_core_engine_walk_native(self, !moved, &next, error))
        return false;
#else
    if (!core_engine_core_engine_delta(self, true, &next, error))
        return false;
    if (!core_engine_core_engine_freeze_revision(self, next.some ? &next.value : nullptr, error))
        return false;
#endif
#if EXACT_NATIVE && EXACT_LATER_ROWS
    if (next.some)
        next.value = core_engine_core_engine_without_later_rows(self, next.value);
#endif
#if EXACT_WAKELOCK || CORE_ENGINE_DEVELOPMENT
    core_engine_core_engine_refresh_wake(self, wake);
#endif
#if EXACT_ORIENTATIONLOCK || CORE_ENGINE_DEVELOPMENT
    if (next.some)
        self->orientation.seen.count = 0;
#endif
    *out = next;
    return true;
}

static struct env_layout_env_native_snapshot_option_bool_triple core_engine_core_engine_settle_environment(
    void *context) {
    return window_state_geometry(context);
}

static struct f64_x2 core_engine_core_engine_settle_travel(void *context, struct state_session *session,
                                                           struct slot_id id) {
    return core_engine_core_engine_travel(session, context, id);
}

// taken.rs:85-103
[[maybe_unused]]
bool core_engine_core_engine_settle_geometry(struct state_session *session, struct publication_state *view,
                                             const struct window_state *window, struct slice *error) {
    const struct node_numbers *numbers = &view->numbers;
    return state_session_prepare_geometry(session, &view->status, core_engine_core_engine_settle_environment,
                                          (void *)window, core_engine_core_engine_settle_travel,
                                          (void *)numbers, error);
}

#if EXACT_NATIVE
// The Debug text of a verdict: the name of its variant.
static struct slice verdict_debug_text(enum verdict v) {
    switch (v) {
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
#endif

#if EXACT_NATIVE
// taken.rs:108-124
// Place the lists. The rows that show are known once the placed rows are measured, and an answer
// about them can change the rows again.
static bool core_engine_core_engine_place_and_read_lists(struct core_engine_core_engine *self, bool offer_end,
                                                         bool *out, struct slice *error) {
    bool moved = false;
    for (int pass = 0; pass < 3; pass++) {
        bool placed = false;
        enum verdict refused = VERDICT_ACCEPTED;
        if (!core_engine_core_engine_place_lists(self, offer_end, &placed, &refused)) {
            *error = format("list viewport measurement refused: {}", verdict_debug_text(refused));
            return false;
        }
        moved |= placed;
        if (!self->session.some || !state_session_reads_visible_rows(&self->session.value))
            break;
        struct state_session *session = &self->session.value;
        struct reader_projection reader = state_session_reader(session);
        uint64_t before = reader_projection_epoch(&reader);
        if (!core_engine_core_engine_settle_geometry(session, &self->view, &self->window, error))
            return false;
        reader = state_session_reader(session);
        if (reader_projection_epoch(&reader) == before)
            break;
    }
    *out = moved;
    return true;
}
#endif

// taken.rs:126-157
struct api_call_data_capability_bool_content_owner_id_option_triple_list core_engine_core_engine_map_calls(
    struct core_engine_core_engine *self,
    struct api_call_data_capability_bool_content_owner_id_option_triple (*project)(
        void *context, struct core_engine_core_engine *, struct api_call_data_capability, bool),
    void *context) {
#if !EXACT_CORE_PRODUCT || EXACT_TEXT_RANGES
    core_engine_core_engine_collect_range_commits(self);
#endif
    struct issued_list issued_calls =
        self->session.some ? state_session_take_calls(&self->session.value) : (struct issued_list){};
    struct api_call_data_capability_bool_content_owner_id_option_triple_list projected = {};
    EACH (issued, issued_calls) {
        struct api_call_data_capability call = {};
        call.capability = core_engine_core_engine_capability(self, issued->capability);
        call.target = issued->call.target;
        call.source = issued->call.source;
        call.args = issued->call.args;
        PUSH(&projected, project(context, self, call, issued->call.forced));
    }
#if CORE_ENGINE_APP_MODULES
    self->calls.activated = (struct u64_content_owner_id_map){};
#endif
    return projected;
}

// taken.rs:171-184
enum verdict core_engine_core_engine_live_clock(struct core_engine_core_engine *self,
                                                double (*clock)(void *context), void *context) {
    if (self->retired)
        return VERDICT_ENDED;
    return core_engine_core_engine_lend_clock(self, clock, context);
}

// taken.rs:198-200
struct deadline_option core_engine_core_engine_deadline(struct core_engine_core_engine *self) {
    return core_engine_core_engine_issued_deadline(self);
}
