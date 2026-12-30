// engine/core-plan/src/state/actions.rs
#include "../core-plan.h"

static struct plan_value bool_value(bool value) {
    return (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = value};
}

static struct plan_value number_value(double number) {
    return (struct plan_value){.kind = PLAN_VALUE_NUMBER, .number = number};
}

static struct action_fault_u32_event_error_trap trap_fault(struct trap trap) {
    return (struct action_fault_u32_event_error_trap){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP,
                                                      .trap = trap};
}

static struct action_fault_u32_event_error_trap argument_fault(struct trap trap) {
    return (struct action_fault_u32_event_error_trap){
        .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_EVENT,
        .event = {.kind = EVENT_ERROR_ARGUMENT, .argument = trap},
    };
}

static struct action_fault_u32_event_error_trap unknown_action(uint32_t action) {
    return (struct action_fault_u32_event_error_trap){
        .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_UNKNOWN_ACTION,
        .unknown_action = action,
    };
}

static struct action_fault_u32_event_error_trap router_refused(void) {
    return (struct action_fault_u32_event_error_trap){.kind =
                                                          ACTION_FAULT_U32_EVENT_ERROR_TRAP_ROUTER_REFUSED};
}

// actions.rs:5-17
struct plan_value actions_mouse_record(uint8_t flags, double x, double y, double detail,
                                       struct f64_x2 offset) {
    return plan_value_record(
        LIST_OF(struct plan_value_list, bool_value((flags & 1) != 0), bool_value((flags & 2) != 0),
                bool_value((flags & 4) != 0), bool_value((flags & 8) != 0), number_value(x), number_value(y),
                number_value(detail), number_value(offset.at[0]), number_value(offset.at[1])));
}

// actions.rs:21-66
bool actions_resolve_action_prop(uint32_t select, const struct plan *plan, struct image *scope,
                                 uint32_t action, struct plan_value_list args,
                                 struct u32_plan_value_list_pair *out,
                                 struct action_fault_u32_event_error_trap *error) {
    struct state_state *state = scope->state;
    size_t depth = 0;
    for (;;) {
        struct u32_u32_pair_option prop = plan_component_action_prop(plan, action);
        if (!prop.some)
            break;
        if (depth >= 16) {
            *error = argument_fault((struct trap){.kind = TRAP_CALL_DEPTH, .call_depth = {.pc = 0}});
            return false;
        }
        depth++;
        struct u32_instances_context_plan_value_pair_option enclosing =
            instances_context_plan_value_enclosing_component_use(&scope->context);
        if (!enclosing.some) {
            *error = unknown_action(action);
            return false;
        }
        scope->context = enclosing.value.second;
        uint32_t site = enclosing.value.first;
        if (plan_component_use(plan, site)->def != prop.value.first)
            continue;
        const struct component_use_frames_row *frame = plan_use_frame(plan, site);
        if (!frame || prop.value.second >= frame->action_args.len) {
            *error = unknown_action(action);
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
                *error = argument_fault((struct trap){.kind = TRAP_MALFORMED, .malformed = {.pc = 0}});
                return false;
            }
            struct core_eval_scope caller_scope = image_as_core_eval_scope(select, scope);
            struct plan_value value;
            struct trap trap;
            if (!state_eval(state->run, steps, plan, &caller_scope, &value, &trap)) {
                *error = argument_fault(trap);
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

// actions.rs:69-98
bool state_session_press_invocation(struct state_session *self, struct slot_id target,
                                    struct plan_value_option (*mouse)(void *context), void *context,
                                    struct u32_plan_value_list_instances_context_plan_value_triple *out,
                                    struct action_fault_u32_event_error_trap *error) {
#if CORE_PLAN_LIST_SELECTION
    struct row_selection_option row = state_session_row_selection(self, target);
    if (row.some && row_selection_editing(&row.value)) {
        struct plan_value_option pressed = mouse(context);
        *out = state_session_press_row(self, &row.value, pressed);
        return true;
    }
#endif
    struct u32_plan_value_list_instances_context_plan_value_triple invocation;
    TRY(state_session_invocation(self, target, EVENT_KIND_PRESS, (struct plan_value_option){}, &invocation,
                                 error));
    uint32_t action = invocation.first;
    struct plan_value_list args = invocation.second;
    struct instances_context_plan_value frame = invocation.third;
    struct params_range params = plan_action(self->plan, action)->params;
    if (args.count < params.len) {
        bool ranges = false;
        if (TEXT_RANGES && params.len) {
            uint32_t last = params.start + params.len - 1;
            ranges = plan_is_text_range(self->plan, plan_param(self->plan, last)->ty);
        }
        struct plan_value value;
        if (ranges) {
            // Only the host of an editor has a range to give.
            struct plan_value_option given = mouse(context);
            if (given.some && given.value.kind == PLAN_VALUE_RECORD && given.value.record.count == 3)
                value = given.value;
            else
                value = plan_value_record(LIST_OF(struct plan_value_list, number_value(0.), number_value(0.),
                                                  plan_value_str(TEXT(""))));
        } else {
            struct plan_value_option given = mouse(context);
            value = given.some ? given.value : actions_mouse_record(0, 0., 0., 0., (struct f64_x2){{0., 0.}});
        }
        PUSH(&args, value);
    }
    *out = (struct u32_plan_value_list_instances_context_plan_value_triple){action, args, frame};
    return true;
}

// actions.rs:101-108
bool state_session_dispatch_press_at(struct state_session *self, struct slot_id target, struct f64_option now,
                                     struct plan_value (*record)(void *context, struct state_session *),
                                     void *context, struct u32_list *out,
                                     struct action_fault_u32_event_error_trap *error) {
    return state_session_dispatch_input(self, target, EVENT_KIND_PRESS, (struct plan_value_option){}, now,
                                        record, context, false, out, error);
}

struct dispatch_at_args_call {
    struct slot_id target;
    enum event_kind kind;
    struct plan_value_list extra_args;
};

static bool keep_settling(void *context, struct core_turn *turn, struct state_state *state,
                          struct core_fault *error) {
    (void)context;
    (void)turn;
    (void)state;
    (void)error;
    return true;
}

static bool dispatch_at_args_turn(void *context, struct state_session *s, struct u32_list *out,
                                  struct action_fault_u32_event_error_trap *error) {
    struct dispatch_at_args_call *call = context;
    struct u32_plan_value_list_instances_context_plan_value_triple invocation;
    TRY(state_session_invocation(s, call->target, call->kind, (struct plan_value_option){}, &invocation,
                                 error));
    uint32_t action = invocation.first;
    struct plan_value_list args = invocation.second;
    struct instances_context_plan_value frame = invocation.third;
    size_t params_len = plan_action(s->plan, action)->params.len;
    size_t remaining = params_len > args.count ? params_len - args.count : 0;
    EXTEND(&args, selection_event_args(call->kind, call->extra_args, remaining));
#if EXACT_HOST_APPKIT
    uint32_t before = state_session_commands(s).count;
#endif
    struct u32_list changed = {};
    TRY(state_session_invoke(s, action, args, frame, keep_settling, nullptr, &changed, error));
#if EXACT_HOST_APPKIT
    if (call->kind == EVENT_KIND_WHEEL || (PARAGRAPH_MENUS && call->kind == EVENT_KIND_CONTEXTMENU)) {
        // AppKit already applied the veto. Only this turn's veto is spent.
        struct state_state *st = mounted_state_as_mut(&s->state);
        struct slice_plan_value_list_pair_list *commands = &st->commands;
        uint32_t kept = before;
        for (uint32_t i = before; i < commands->count; i++) {
            if (!slice_is(commands->at[i].first, "preventDefault"))
                commands->at[kept++] = commands->at[i];
        }
        commands->count = kept;
    }
#endif
    *out = changed;
    return true;
}

// actions.rs:146-175
bool state_session_dispatch_at_args(struct state_session *self, struct slot_id target, enum event_kind kind,
                                    struct plan_value_list extra_args, struct f64_option now,
                                    struct u32_list *out, struct action_fault_u32_event_error_trap *error) {
    struct action_fault_u32_event_error_trap missing = {
        .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_EVENT,
        .event = {.kind = EVENT_ERROR_UNKNOWN_TARGET, .unknown_target = target},
    };
    struct dispatch_at_args_call call = {target, kind, extra_args};
    return state_session_sampled_u32_list(self, now, missing, dispatch_at_args_turn, &call, out, error);
}

struct invoke_capture {
    struct actions_call input;
    struct instances_context_plan_value context;
};

static bool invoke_writes(void *context, const struct plan *plan, struct state_state *state,
                          struct action_intents *out, struct action_fault_u32_event_error_trap *error) {
    struct invoke_capture *writes = context;
    struct image scope = image_new(UINT32_MAX, state, (struct size_plan_value_map){});
    scope.context = instances_context_plan_value_clone(&writes->context);
    TRY(image_evaluate(&scope, plan, writes->input, error));
    return image_intents(scope, out, error);
}

// actions.rs:176-192
bool state_session_invoke(struct state_session *self, uint32_t id, struct plan_value_list params,
                          struct instances_context_plan_value context,
                          bool (*before_settlement)(void *context, struct core_turn *, struct state_state *,
                                                    struct core_fault *error),
                          void *before_settlement_context, struct u32_list *out,
                          struct action_fault_u32_event_error_trap *error) {
    struct actions_call input;
    TRY(actions_call_new(self->plan, id, params, &input, error));
    struct invoke_capture writes = {input, context};
    return state_session_settle(self, &context, invoke_writes, &writes, before_settlement,
                                before_settlement_context, out, error);
}

// actions.rs:199-217
bool actions_call_new(const struct plan *plan, uint32_t id, struct plan_value_list args,
                      struct actions_call *out, struct action_fault_u32_event_error_trap *error) {
    if (id >= plan->actions.count) {
        *error = unknown_action(id);
        return false;
    }
    const struct actions_row *row = &plan->actions.at[id];
    if (args.count != row->params.len) {
        *error = (struct action_fault_u32_event_error_trap){
            .kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_ARITY,
            .arity = {.action = plan_str(plan, row->name), .expected = row->params.len, .actual = args.count},
        };
        return false;
    }
    for (uint32_t i = 0; i < row->params.len; i++) {
        const struct params_row *param = plan_param(plan, row->params.start + i);
        struct slice name = plan_str(plan, param->name);
        enum value_error err;
        if (!core_eval_check_value(plan, param->ty, &args.at[i], slice_starts(name, TEXT("@")), &err)) {
            *error = action_fault_u32_event_error_trap_argument(err, plan_str(plan, row->name), name);
            return false;
        }
    }
    *out = (struct actions_call){id, args};
    return true;
}

// The route results are sorted by action. This is the search of Rust's `binary_search_by_key`.
static bool route_result_find(const struct plan *plan, uint32_t action, uint32_t *index) {
    uint32_t count = plan->route_results.count;
    if (!count)
        return false;
    uint32_t base = 0, size = count;
    while (size > 1) {
        uint32_t half = size / 2, mid = base + half;
        if (plan->route_results.at[mid].action <= action)
            base = mid;
        size -= half;
    }
    if (plan->route_results.at[base].action != action)
        return false;
    *index = base;
    return true;
}

// actions.rs:221-299
bool image_evaluate(struct image *self, const struct plan *plan, struct actions_call input,
                    struct action_fault_u32_event_error_trap *error) {
    uint32_t id = input.name;
    struct state_state *state = self->state;
    const struct actions_row *row = plan_action(plan, id);
    struct core_eval_step_list body = {};
    struct slice resolve_error;
    if (!mounted_bodies_resolve(&state->bodies, plan, row->body, &body, &resolve_error)) {
        *error = trap_fault((struct trap){.kind = TRAP_MALFORMED, .malformed = {.pc = 0}});
        return false;
    }
    self->params = input.span;
    self->allowed = (struct plan_ref_writes_range_pair_option){true, {plan, row->writes}};

    struct u32_option caller = REPLACE(&state->running_action, ((struct u32_option){true, id}));
    if (!caller.some && !self->turn.writes.count)
        state->last_write_pcs.count = 0;
    struct action_hook *hook = state->action_hook;
    bool hooked = hook && hook->markers(hook->self, id).some;
    struct trap trap = {};
    bool ok;
    if (hooked) {
        struct plan_value_list slots = {};
        for (uint32_t i = 0; i < state->graph.slots.count && i < plan->slots.count; i++)
            PUSH(&slots, plan_value_clone(&state->graph.slots.at[i].value));
        for (uint32_t i = 0; i < state->pending_direct_slots.count; i++) {
            const struct u32_plan_value_pair *write = &state->pending_direct_slots.at[i];
            if (write->first < slots.count)
                slots.at[write->first] = plan_value_clone(&write->second);
        }
        for (uint32_t i = 0; i < self->turn.writes.count; i++) {
            const struct u32_plan_value_pair *write = &self->turn.writes.at[i];
            if (write->first < slots.count)
                slots.at[write->first] = plan_value_clone(&write->second);
        }
        struct u32_plan_value_pair_list writes = {};
        struct slice_list journal = {};
        struct core_eval_scope scope = image_as_core_eval_scope(UINT32_MAX, self);
        ok = hook->eval_marked(hook->self, plan, id, body, &scope, slots, &writes, &journal, &trap);
        if (ok) {
            EXTEND(&self->turn.writes, writes);
            EXTEND(&self->turn.journal, journal);
        }
    } else {
        struct core_eval_scope scope = image_as_core_eval_scope(UINT32_MAX, self);
        struct plan_value unused;
        ok = state_eval(state->run, body, plan, &scope, &unused, &trap);
    }
    state->running_action = caller;
    if (!ok) {
        *error = trap_fault(trap);
        return false;
    }

    uint32_t index;
    if (route_result_find(plan, id, &index)) {
        const struct route_results_row *route = &plan->route_results.at[index];
        struct results_intent intent;
        if (route->receiver.some) {
            intent = (struct results_intent){.kind = RESULTS_INTENT_PUSH, .push = route->receiver.value};
        } else {
            if (!route->args.len) {
                *error = router_refused();
                return false;
            }
            struct core_eval_step_list code = {};
            struct slice code_error;
            if (!mounted_bodies_resolve(&state->bodies, plan, plan_arg(plan, route->args.start)->expr, &code,
                                        &code_error)) {
                *error = router_refused();
                return false;
            }
            struct core_eval_scope scope = image_as_core_eval_scope(UINT32_MAX, self);
            struct plan_value back;
            struct trap back_trap;
            if (!state_eval(state->run, code, plan, &scope, &back, &back_trap)) {
                *error = trap_fault(back_trap);
                return false;
            }
            intent = (struct results_intent){.kind = RESULTS_INTENT_BACK, .back = back};
        }
        self->turn.result = (struct results_intent_option){true, intent};
    }
    return true;
}

// actions.rs:301-308
bool image_intents(struct image self, struct action_intents *out,
                   struct action_fault_u32_event_error_trap *error) {
    EACH (send, self.turn.sends) {
        struct trap trap;
        if (!send_check_arguments(send, &trap)) {
            *error = trap_fault(trap);
            return false;
        }
    }
    *out = self.turn;
    return true;
}
