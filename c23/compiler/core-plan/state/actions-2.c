// engine/core-plan/src/state/actions.rs
#include "../core-plan.h"

static struct action_fault_u32_event_error_trap resolve_unknown_action(uint32_t action) {
    return (struct action_fault_u32_event_error_trap){
        .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_UNKNOWN_ACTION,
        .unknown_action = action,
    };
}

static struct action_fault_u32_event_error_trap resolve_argument(struct trap trap) {
    return (struct action_fault_u32_event_error_trap){
        .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_EVENT,
        .event = {.kind = EVENT_ERROR_ARGUMENT, .argument = trap},
    };
}

// actions.rs:21-66
bool actions_resolve_action_prop_false_0(const struct plan *plan, struct image *scope, uint32_t action,
                                         struct plan_value_list args, struct u32_plan_value_list_pair *out,
                                         struct action_fault_u32_event_error_trap *error) {
    struct state_state *state = scope->state;
    size_t depth = 0;
    for (;;) {
        struct u32_u32_pair_option prop = plan_component_action_prop(plan, action);
        if (!prop.some)
            break;
        if (depth >= 16) {
            *error = resolve_argument((struct trap){.kind = TRAP_CALL_DEPTH, .call_depth = {.pc = 0}});
            return false;
        }
        depth++;
        struct u32_instances_context_plan_value_pair_option enclosing =
            instances_context_plan_value_enclosing_component_use(&scope->context);
        if (!enclosing.some) {
            *error = resolve_unknown_action(action);
            return false;
        }
        scope->context = enclosing.value.second;
        uint32_t site = enclosing.value.first;
        if (plan_component_use(plan, site)->def != prop.value.first)
            continue;
        const struct component_use_frames_row *frame = plan_use_frame(plan, site);
        if (!frame || prop.value.second >= frame->action_args.len) {
            *error = resolve_unknown_action(action);
            return false;
        }
        uint32_t binding = frame->action_args.start + prop.value.second;
        const struct component_use_actions_row *ua = plan_component_use_action(plan, binding);
        action = ua->target;
        if (!ua->curried.len)
            continue;
        struct plan_value_list combined = {};
        for (uint32_t i = 0; i < ua->curried.len; i++) {
            struct plan_code expr = plan_arg(plan, ua->curried.start + i)->expr;
            struct core_eval_step_list steps = {};
            struct slice resolve_error;
            if (!mounted_bodies_resolve(&state->bodies, plan, expr, &steps, &resolve_error)) {
                *error = resolve_argument((struct trap){.kind = TRAP_MALFORMED, .malformed = {.pc = 0}});
                return false;
            }
            struct core_eval_scope caller_scope = image_as_core_eval_scope(0, scope);
            struct plan_value value;
            struct trap trap;
            if (!state_eval(state->run, steps, plan, &caller_scope, &value, &trap)) {
                *error = resolve_argument(trap);
                return false;
            }
            PUSH(&combined, value);
        }
        EXTEND(&combined, args);
        args = combined;
    }
    out->first = action;
    out->second = args;
    return true;
}

#if EXACT_HOST_APPKIT
// The swipe that a history step dispatches: its root, the record it reports and the step.
struct dispatch_history_call {
    struct slot_id root;
    struct plan_value record;
    struct history_step *step;
};

// What the writes of a history swipe need: the router, the report and the context of the root.
// `has_next` says whether the step's handler is in `next`, with its context in `next.third`.
struct dispatch_history_writes {
    struct history_step *step;
    uint32_t router;
    struct actions_call report;
    struct instances_context_plan_value context;
    bool has_next;
    struct u32_plan_value_list_instances_context_plan_value_triple next;
};

static struct plan_value_option dispatch_history_no_mouse(void *context) {
    (void)context;
    return (struct plan_value_option){};
}

static bool dispatch_history_keep(void *context, struct core_turn *turn, struct state_state *state,
                                  struct core_fault *error) {
    (void)context;
    (void)turn;
    (void)state;
    (void)error;
    return true;
}

// The writes of the swipe: the report first; when the router is not written, the step's handler
// runs on the writes so far, or the step itself writes the router or opens the modal.
static bool dispatch_history_writes(void *context, const struct plan *plan, struct state_state *state,
                                    struct action_intents *out,
                                    struct action_fault_u32_event_error_trap *error) {
    struct dispatch_history_writes *w = context;
    struct image scope = image_new(UINT32_MAX, state, (struct size_plan_value_map){});
    scope.context = instances_context_plan_value_clone(&w->context);
    TRY(image_evaluate(&scope, plan, w->report, error));
    bool routed = false;
    EACH (write, scope.turn.writes) {
        if (write->first == w->router)
            routed = true;
    }
    if (!routed) {
        if (w->has_next) {
            struct size_plan_value_map staged = {};
            EACH (write, scope.turn.writes) {
                size_plan_value_map_put(&staged, (size_t)write->first, plan_value_clone(&write->second));
            }
            scope.changes = staged;
            scope.shared = (struct cache_shared){};
            scope.context = instances_context_plan_value_clone(&w->next.third);
            struct actions_call call;
            TRY(actions_call_new(plan, w->next.first, w->next.second, &call, error));
            TRY(image_evaluate(&scope, plan, call, error));
            return image_intents(scope, out, error);
        }
        switch (w->step->kind) {
        case HISTORY_STEP_ROUTE: {
            struct u32_plan_value_pair write = {w->router, plan_value_clone(&w->step->route)};
            PUSH(&scope.turn.writes, write);
            break;
        }
        case HISTORY_STEP_MODAL:
            *w->step->modal = true;
            break;
        default:
            break;
        }
    }
    return image_intents(scope, out, error);
}

// The turn of a history swipe: the report, then the step's handler, then the settlement.
static bool dispatch_history_turn(void *arg, struct state_session *s, struct u32_list *out,
                                  struct action_fault_u32_event_error_trap *error) {
    struct dispatch_history_call *call = arg;
    if (!s->plan->router.some) {
        *error = (struct action_fault_u32_event_error_trap){
            .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER,
        };
        return false;
    }
    uint32_t router = s->plan->router.value;
    struct u32_plan_value_list_instances_context_plan_value_triple invoked;
    TRY(state_session_invocation(s, call->root, EVENT_KIND_HISTORYSWIPE, (struct plan_value_option){},
                                 &invoked, error));
    uint32_t report = invoked.first;
    struct plan_value_list args = invoked.second;
    struct instances_context_plan_value context = invoked.third;
    if (args.count < plan_action(s->plan, report)->params.len)
        PUSH(&args, call->record);
    struct actions_call report_call;
    TRY(actions_call_new(s->plan, report, args, &report_call, error));
    struct u32_plan_value_list_instances_context_plan_value_triple next = {};
    bool has_next = false;
    switch (call->step->kind) {
    case HISTORY_STEP_NAVIGATE: {
        struct plan_value_option url = {true, plan_value_clone(&call->step->navigate)};
        TRY(state_session_invocation(s, call->root, EVENT_KIND_NAVIGATE, url, &next, error));
        has_next = true;
        break;
    }
    case HISTORY_STEP_GUARD:
        TRY(state_session_press_invocation(s, call->step->guard, dispatch_history_no_mouse, nullptr, &next,
                                           error));
        has_next = true;
        break;
    default:
        break;
    }
    const struct instances_context_plan_value *owner = has_next ? &next.third : &context;
    struct dispatch_history_writes writes = {
        .step = call->step,
        .router = router,
        .report = report_call,
        .context = context,
        .has_next = has_next,
        .next = next,
    };
    return state_session_settle(s, owner, dispatch_history_writes, &writes, dispatch_history_keep, nullptr,
                                out, error);
}

// actions.rs:323-377
bool state_session_dispatch_history(struct state_session *self, struct slot_id root, struct plan_value record,
                                    struct history_step step, struct f64_option now, struct u32_list *out,
                                    struct action_fault_u32_event_error_trap *error) {
    struct dispatch_history_call call = {root, record, &step};
    struct action_fault_u32_event_error_trap missing = {
        .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER,
    };
    return state_session_sampled_u32_list(self, now, missing, dispatch_history_turn, &call, out, error);
}
#endif
