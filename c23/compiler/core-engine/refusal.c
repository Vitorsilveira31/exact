// engine/core-engine/src/refusal.rs
#include "core-engine.h"
#include "router-refusal.h"

#if EXACT_LAYOUT_DIAGNOSTICS
static const struct slice INSET_EDGES[] = {TEXT("top"), TEXT("right"), TEXT("bottom"), TEXT("left"),
                                           TEXT("keyboard")};

static void refusal_describe_insets(struct builder *error, struct state_session *session);
#endif
#if CORE_ENGINE_APP_MODULES
static struct slice_option core_engine_core_engine_view_event_refusal(struct core_engine_core_engine *self);
#endif

// The Debug text of a verdict, which the refusals name.
static struct slice refusal_verdict_debug(enum verdict verdict) {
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

#if EXACT_LAYOUT_DIAGNOSTICS
// refusal.rs:16-31
static void refusal_describe_insets(struct builder *error, struct state_session *session) {
    struct layout_driver *driver = core_session_layout_driver(&session->core);
    if (!driver)
        return;
    struct slot_id_size_i32_i32_tuple_list changes = driver->inset_changes(driver->self);
    EACH (change, changes) {
        struct slice edge = INSET_EDGES[change->second];
        struct u32_option_slice_option_pair site = state_session_display_site(session, change->first);
        if (site.second.some)
            put_format(error, " Reader `{}`", site.second.value);
        else
            put_format(error, " Reader {}.{}", change->first.slot, change->first.generation);
        double from = (double)change->third / 64.0;
        double to = (double)change->fourth / 64.0;
        put_format(error, " {} {} → {} pt.", edge, from, to);
    }
}
#endif

// refusal.rs:53-59
void core_engine_core_engine_explain_measure(struct core_engine_core_engine *self,
                                             struct action_fault_u32_event_error_trap _error) {
#if CORE_ENGINE_NAMES_ISSUERS
    // The refusal is kept only in a development build that names issuers.
    struct action_refusal refusal = action_refusal_new((struct u32_option){}, _error, false);
    self->log.measure_error = (struct slice_option){true, action_refusal_message(&refusal, self->plan)};
#else
    (void)self;
    (void)_error;
#endif
}

// refusal.rs:62-64
struct slice_option core_engine_core_engine_refusal(struct core_engine_core_engine *self, uint64_t turn) {
    return turn_log_refusal(&self->log, turn);
}

// refusal.rs:67-69
const struct action_refusal *core_engine_core_engine_action_refusal(struct core_engine_core_engine *self,
                                                                    uint64_t turn) {
    return turn_log_action_refusal(&self->log, turn);
}

// refusal.rs:72-87
struct slice_option core_engine_core_engine_layout_error(struct core_engine_core_engine *self) {
    uint64_t recorded = core_engine_core_engine_recorded(self);
    if (!recorded)
        return (struct slice_option){};
    uint64_t turn = recorded - 1;
    struct slice_option refusal = core_engine_core_engine_refusal(self, turn);
    if (!refusal.some)
        return (struct slice_option){};
    struct layout_refusal_key_option key = layout_refusal_key_named(refusal.value);
    if (!key.some || !self->session.some)
        return (struct slice_option){};
    struct state_session *session = &self->session.value;
    struct slice why = state_session_layout_refusal(session, key.value);
    const struct action_refusal *refused = core_engine_core_engine_action_refusal(self, turn);
    if (refused && refused->action.some) {
        struct slice name = plan_str(self->plan, plan_action(self->plan, refused->action.value)->name);
        why = format("Action `{}` refused because of {}", name, why);
    }
    struct slice error = format("turn CommitRefused. {}", why);
#if EXACT_LAYOUT_DIAGNOSTICS
    struct builder diagnostics = {};
    put(&diagnostics, error);
    refusal_describe_insets(&diagnostics, session);
    error = built(&diagnostics);
#endif
    return (struct slice_option){true, error};
}

#if CORE_ENGINE_APP_MODULES
// refusal.rs:90-95
// Why the last turn refused the payload of a module's view event.
static struct slice_option core_engine_core_engine_view_event_refusal(struct core_engine_core_engine *self) {
    uint64_t recorded = core_engine_core_engine_recorded(self);
    if (!recorded)
        return (struct slice_option){};
    const struct action_refusal *refused = core_engine_core_engine_action_refusal(self, recorded - 1);
    if (!refused)
        return (struct slice_option){};
    const struct action_fault_u32_event_error_trap *error = &refused->error;
    if (error->kind != ACTION_FAULT_U32_EVENT_ERROR_TRAP_EVENT
        || error->event.kind != EVENT_ERROR_VIEW_PAYLOAD)
        return (struct slice_option){};
    return (struct slice_option){true, error->event.view_payload};
}
#endif

// refusal.rs:98-130
struct slice core_engine_core_engine_turn_error(struct core_engine_core_engine *self, enum verdict verdict) {
#if CORE_ENGINE_APP_MODULES
    struct slice_option view_refusal = core_engine_core_engine_view_event_refusal(self);
    if (view_refusal.some)
        return view_refusal.value;
#endif
    // `SELECT` is `u32::MAX` in this program, so the style bits decide alone.
    bool styles = (MOUNTED_STYLE | BOUND_STYLE) != 0;
    if (verdict == VERDICT_COMMIT_REFUSED) {
        struct slice_option layout = core_engine_core_engine_layout_error(self);
        if (layout.some)
            return layout.value;
        uint64_t recorded = core_engine_core_engine_recorded(self);
        const struct action_refusal *last =
            core_engine_core_engine_action_refusal(self, recorded ? recorded - 1 : 0);
        if (last && last->error.kind == ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE
            && last->error.core.kind == CORE_VERDICT_REFUSED
            && last->error.core.refused.kind == REFUSAL_CAUSE_FAULT
            && last->error.core.refused.fault.kind == CORE_FAULT_SENDS_WAITING)
            return TEXT("The action did not run. 64 of its calls or requests still wait for an answer.");
        if (last && styles && last->error.kind == ACTION_FAULT_U32_EVENT_ERROR_TRAP_MALFORMED_STYLE) {
            struct slice detail = field_style_refusal(self->plan, last->error.malformed_style.binding);
            return format("turn {}. {}", refusal_verdict_debug(verdict), detail);
        }
        if (last && last->error.kind == ACTION_FAULT_U32_EVENT_ERROR_TRAP_TASK_INTERVAL)
            return TEXT(
                "TaskInterval: use a finite delay of at most 4294967295 ms, and at least 1 ms for `every`");
    }
#if CORE_ENGINE_NAMES_ISSUERS
    uint64_t latest = core_engine_core_engine_recorded(self);
    const struct action_refusal *refused =
        core_engine_core_engine_action_refusal(self, latest ? latest - 1 : 0);
    if (refused)
        return format("turn {}. {}", refusal_verdict_debug(verdict),
                      action_refusal_message(refused, self->plan));
#endif
    return format("turn {}; inspect the engine record", refusal_verdict_debug(verdict));
}

// refusal.rs:134-146
struct action_refusal action_refusal_new(struct u32_option action,
                                         struct action_fault_u32_event_error_trap error, bool retry) {
#if CORE_ENGINE_DEVELOPMENT
    struct slice_option detail = {};
    if (error.kind == ACTION_FAULT_U32_EVENT_ERROR_TRAP_ROUTER_REFUSED)
        detail = routing_take_router_refusal();
    return (struct action_refusal){action, error, retry, detail};
#else
    return (struct action_refusal){action, error, retry};
#endif
}

// refusal.rs:199-212
struct refusal_reason_verdict_pair refusal_reason_delivery(struct u32_option action,
                                                           struct action_fault_u32_event_error_trap error) {
    bool retry =
        error.kind == ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE
        && (error.core.kind == CORE_VERDICT_RESOURCE_EXHAUSTED || error.core.kind == CORE_VERDICT_DOOR);
    struct refusal_reason reason = {
        .kind = REFUSAL_REASON_ACTION,
        .action = action_refusal_new(action, error, retry),
    };
    return (struct refusal_reason_verdict_pair){reason, retry ? VERDICT_DELAYED : VERDICT_COMMIT_REFUSED};
}

// refusal.rs:214-253
struct slice refusal_reason_key(const struct refusal_reason *self) {
    // `WINDOWS` is set in this program, so a trap's constraint names the refusal.
    if (LINKS_WINDOWS != 0 && self->kind == REFUSAL_REASON_ACTION
        && self->action.error.kind == ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP) {
        struct slice_option constraint = trap_constraint(&self->action.error.trap);
        if (constraint.some)
            return constraint.value;
    }
    switch (self->kind) {
    case REFUSAL_REASON_NAMED:
        return self->named;
    case REFUSAL_REASON_MESSAGE:
        return TEXT("reply.refused");
    case REFUSAL_REASON_ACTION:
        break;
    }
    const struct action_fault_u32_event_error_trap *error = &self->action.error;
    if (self->action.retry)
        return TEXT("action.retry");
    switch (error->kind) {
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP:
        if (error->trap.kind == TRAP_NON_FINITE_SOURCE_ARGUMENT)
            return TEXT("action.source-argument");
        if (error->trap.kind != TRAP_READER)
            return TEXT("action.trap");
        switch (error->trap.reader.site.kind) {
        case READ_SITE_DERIVE:
            return TEXT("derive.trap");
        case READ_SITE_RESOURCE:
            return TEXT("resource.trap");
        case READ_SITE_REGION:
            return TEXT("region.trap");
        case READ_SITE_BINDING:
            return TEXT("binding.trap");
        }
        UNREACHABLE("read site");
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_MALFORMED_STYLE:
        return TEXT("binding.style");
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_SLOT_TYPE:
        return TEXT("action.slot-type");
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_VALUE:
        return TEXT("action.non-finite-value");
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_DERIVE:
        return TEXT("action.non-finite-derive");
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_STRING_TOO_LONG:
        return TEXT("action.string-too-long");
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_ARITY:
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_ARGUMENT_TYPE:
        return TEXT("action.arguments");
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_EVENT:
        return TEXT("action.event");
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE:
        // A solver's refusal crosses the seam under its name (LLP 1190).
        if (error->core.kind == CORE_VERDICT_REFUSED && error->core.refused.kind == REFUSAL_CAUSE_FAULT
            && error->core.refused.fault.kind == CORE_FAULT_LAYOUT_REFUSED)
            return layout_refusal_key_key(error->core.refused.fault.layout_refused);
        return TEXT("action.refused");
    default:
        return TEXT("action.refused");
    }
}
