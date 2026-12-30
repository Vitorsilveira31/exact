// engine/core-plan/src/state/settlement.rs
#include "../core-plan.h"

typedef bool settle_writes(void *context, const struct plan *, struct state_state *,
                           struct action_intents *out, struct action_fault_u32_event_error_trap *error);
typedef bool settle_before(void *context, struct core_turn *, struct state_state *, struct core_fault *error);
typedef struct core_data_capability_plan_value_core_data_failure_result_pair_option settle_reply;
typedef struct action_fault_u32_event_error_trap settle_error;

enum { SETTLE_SELECTION_PASSES = 16 };

// What one turn holds from its first step to its commit or refusal.
struct settling {
    struct state_session *session;
    const struct plan *plan;
    struct state_state *state;
    struct root_font *font; // null without a root font
    const struct instances_context_plan_value *context;
    settle_writes *writes;
    void *writes_context;
    settle_before *before;
    void *before_context;
    settle_reply reply;
    struct core_data_target_option target;
    struct size_plan_value_pair_list overlays;
    struct size_core_plan_data_sample_pair_list *samples;
    struct paint_rows *paint;
    bool other_login;
    // What a refusal or the commit reads after the turn.
    struct u32_option refused_style;
    bool refused;
    settle_error refusal;
    struct slice_option previous_locale;
    struct choice_option locale_choice;
    struct root_font_size_option next_size;
    struct u64_u64_pair_results_receiver_pair_option opening;
    bool did_reset;
    size_t runs; // binding bodies evaluated so far
    struct size_list asked;
    struct pane_style_state_option pane_styles_before;
    struct guards_settled settled_view;
#if !EXACT_CORE_PRODUCT
    struct send_list staged_sends;
#endif
    struct size_slice_pair_list observing;
    struct size_list retired;
    // What the parts of the turn give each other.
    struct u32_plan_value_pair_list pending; // the writes, until they are staged
    struct slice_u32_plan_value_map_map locals;
    struct slice_list journal;
    struct size_demand_map demands;
    struct slice_plan_value_list_pair_list commands;
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    struct slice_list_list around;
#endif
    struct mutation_effects_option mutations;
    bool clock_changed;
    struct staging staging;
    struct scene_names_names names;
    struct region_change_option region_reads;
};

static struct plan_value settle_bool(bool value) {
    return (struct plan_value){.kind = PLAN_VALUE_BOOL, .bool_ = value};
}

static bool settle_fault(enum core_fault_kind kind, struct core_fault *error) {
    *error = (struct core_fault){.kind = kind};
    return false;
}

// Keeps why the turn is refused; the fault only ends it.
static bool settle_refuse(struct settling *s, settle_error cause, enum core_fault_kind kind,
                          struct core_fault *error) {
    s->refused = true;
    s->refusal = cause;
    return settle_fault(kind, error);
}

static struct core_fault settle_refuse_region(void *context, settle_error cause, struct core_fault fault) {
    struct settling *s = context;
    s->refused = true;
    s->refusal = cause;
    return fault;
}

static bool settle_region_fault(struct settling *s, struct rows_failure failure, struct core_fault *error) {
    *error = settlement_region_fault(s->plan, failure, settle_refuse_region, s);
    return false;
}

static bool settle_trap(struct settling *s, struct trap trap, struct read_site site,
                        struct core_fault *error) {
    settle_error cause = {.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP, .trap = trap_at(trap, site)};
    return settle_refuse(s, cause, CORE_FAULT_INVALID_PLAN, error);
}

static struct read_site settle_resource_site(size_t resource) {
    return (struct read_site){.kind = READ_SITE_RESOURCE, .resource = resource};
}

static bool settle_equivalent(void *context, const struct plan_value *a, const struct plan_value *b) {
    (void)context;
    return core_eval_equivalent(a, b);
}

static const struct column_link *settle_columns(struct settling *s) {
    return state_state_columns(s->state);
}

// The mutation rows' owners, in a plan with conditional mutations.
static const struct owner_links *settle_owners(const struct state_state *state) {
    return state->data ? state->data->resources(state->data->self).owners : nullptr;
}

static bool settle_is_account(const struct settling *s) {
    if (!s->target.some || s->target.value.kind != CORE_DATA_TARGET_RESOURCE || !s->reply.some
        || !s->reply.value.second.ok)
        return false;
    const struct resources_row *row = &s->plan->resources.at[s->target.value.resource];
    return slice_is(plan_str(s->plan, row->source), "exactAccount");
}

static bool settle_door(enum door_verdict verdict, settle_error *error) {
    *error = (settle_error){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE,
                            .core = {.kind = CORE_VERDICT_DOOR, .door = verdict}};
    return false;
}

// The target comes from the live issuing record, and the value is checked against it, before anything is
// reserved or staged. settlement.rs:228-256
static bool settle_target(struct settling *s, settle_error *error) {
    if (!s->reply.some)
        return true;
    struct book *data = s->state->data;
    if (!data) {
        *error = (settle_error){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
        return false;
    }
    s->target = data->target(data->self, s->reply.value.first);
    if (!s->target.some)
        return settle_door(DOOR_VERDICT_INVALID_IDENTITY, error);
    uint32_t type = data->reply_type(data->self, s->plan, s->target.value);
    const struct plan_value_core_data_failure_result *answer = &s->reply.value.second;
    if (answer->ok && !plan_value_conforms(&answer->value, s->plan, type))
        return settle_door(DOOR_VERDICT_WRONG_CLASS, error);
    struct core_fault fault = {};
    if (!data->reserve_failure(data->self, &fault)) {
        *error = (settle_error){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE,
                                .core = {.kind = CORE_VERDICT_RESOURCE_EXHAUSTED}};
        return false;
    }
    return true;
}

// The answers that wait for a member of a family, or the reply itself.
static bool settle_member_answer(struct settling *s, struct core_turn *turn, size_t family, size_t id,
                                 struct plan_value_core_data_failure_result answer,
                                 struct core_fault *error) {
    struct book *data = s->state->data;
    struct core_data_question_option prior = {};
    prior.some = size_core_data_question_map_remove(&s->staging.questions, family, &prior.value);
    struct core_data_question question = data->member_answer(data->self, family, id, answer, prior);
    return staging_question(&s->staging, turn, family, question, error);
}

// Runs the mutations' sends and replies, and checks every write. settlement.rs:331-420
static bool settle_mutations(struct settling *s, struct send_list sends, struct size_option head,
                             struct core_fault *error) {
    struct state_state *state = s->state;
    // Transport consumes the typed arguments here. Publish them only after commit.
#if !EXACT_CORE_PRODUCT
    if (state->sent)
        s->staged_sends = send_list_clone(sends);
#endif
    settle_reply reply = {};
    if (s->target.some && s->target.value.kind == CORE_DATA_TARGET_MUTATION)
        reply = s->reply;
    if (state->data)
        TRY(state->data->mutations(state->data->self, s->plan, s->context, &s->observing, sends, &s->pending,
                                   head, reply, &s->mutations, error));
    if (s->mutations.some) {
        const struct mutation_effects *effects = &s->mutations.value;
        if (effects->value.some)
            PUSH(&s->pending, ((struct u32_plan_value_pair){effects->value.value.first,
                                                            plan_value_clone(&effects->value.value.second)}));
        EACH (resource, effects->refresh)
            size_demand_map_put(&s->demands, *resource, DEMAND_REFRESH);
    }
    EACH (write, s->pending) {
        const struct slots_row *row = plan_slot(s->plan, write->first);
        enum value_error invalid = {};
        if (!core_eval_check_value(s->plan, row->ty, &write->second, false, &invalid))
            return settle_refuse(
                s, action_fault_u32_event_error_trap_write(invalid, plan_str(s->plan, row->name)),
                CORE_FAULT_TYPE_MISMATCH, error);
    }
    return true;
}

// Only the last assignment to the router reaches admission. settlement.rs:421-460
static bool settle_router(struct settling *s, struct results_intent_option result, bool action_did_reset,
                          struct core_fault *error) {
    if (!s->plan->router.some)
        return true;
    uint32_t slot = s->plan->router.value;
    const struct plan_value *value = nullptr;
    EACH (write, s->pending)
        if (write->first == slot)
            value = &write->second;
    if (!value)
        return true;
    struct core_route_routes_ref_route_links_pair_option routing = state_state_routing(s->state);
    if (!routing.some || !route_links_admits(&routing.value.second, s->plan, routing.value.first, value))
        return settle_refuse(s, (settle_error){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_ROUTER_REFUSED},
                             CORE_FAULT_INVALID_PLAN, error);
    settle_error cause = {};
    if (result.some
        && !results_intent_stage(result.value, s->plan, s->state, s->context, value, &s->locals, &s->journal,
                                 &s->opening, &cause))
        return settle_refuse(s, cause, CORE_FAULT_INVALID_PLAN, error);
    s->did_reset = action_did_reset
                   && routing.value.second.operations->reset(routing.value.first,
                                                             &s->state->graph.slots.at[slot].value, value);
    return true;
}

// What the turn's action or reply asks for, and the staging that settles it. settlement.rs:296-504
static bool settle_intents(struct settling *s, struct core_turn *turn, struct core_fault *error) {
    const struct plan *plan = s->plan;
    struct state_state *state = s->state;
    struct action_intents intents = {};
    settle_error cause = {};
    if (!s->writes(s->writes_context, plan, state, &intents, &cause))
        return settle_refuse(s, cause, CORE_FAULT_INVALID_PLAN, error);
#if CORE_PLAN_LIST_SELECTION
    s->locals = intents.locals;
#endif
    s->pending = intents.writes;
    s->journal = intents.journal;
    s->demands = intents.demands;
    s->commands = intents.commands;
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    s->around = intents.around;
#endif
    if (state->pending_direct_slots.count) {
        s->pending = u32_plan_value_pair_list_clone(state->pending_direct_slots);
        EXTEND(&s->pending, intents.writes);
    }
    TRY(settle_mutations(s, intents.sends, intents.head, error));
    TRY(settle_router(s, intents.result, intents.did_reset, error));
    if (s->font)
        TRY(root_font_stage(s->font, turn, &s->commands, &s->journal, &s->next_size, error));
    TRY(modes_stage(plan, turn, &s->commands, &s->journal, error));
    struct core_route_routes_ref_route_links_pair_option routing = state_state_routing(state);
    if (routing.some && !routing.value.second.operations->windows(routing.value.first, &s->commands, &cause))
        return settle_refuse(s, cause, CORE_FAULT_INVALID_PLAN, error);
    if (intents.locale_choice.some) {
        s->locale_choice = intents.locale_choice;
#if CORE_PLAN_LOCALIZED
        s->previous_locale = locale_project(plan, state, s->pending, &s->demands);
#endif
    }
    s->clock_changed = state->now_ms != state->settled_ms;
    s->staging = (struct staging){
        .plan = plan,
        .state = state,
        .candidate = bindings_candidate_plan_value_default(),
        .affected =
            bindings_bindings_plan_value_unit_destination_clock_readers(&state->graph, s->clock_changed),
#if CORE_PLAN_LIST_SELECTION
        .questions = intents.boot_questions,
        .opened = intents.opened,
#endif
    };
    return true;
}

// settlement.rs:505-529
static bool settle_samples(struct settling *s, struct core_turn *turn, struct core_fault *error) {
#if CORE_PLAN_APP_MODULES
    struct staging *staging = &s->staging;
#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
    struct book *data = s->state->data;
#endif
    struct size_core_plan_data_sample_pair_list samples = TAKE(s->samples);
    EACH (entry, samples) {
        size_t resource = entry->first;
        const struct core_plan_data_sample *sample = &entry->second;
        switch (sample->kind) {
        case CORE_PLAN_DATA_SAMPLE_VALUE: {
            struct plan_value_core_data_failure_result answer = {.ok = true, .value = sample->value};
            TRY(staging_reply(staging, turn, resource, answer, error));
            break;
        }
#if !EXACT_CORE_PRODUCT || EXACT_EVENT_STREAMS
        case CORE_PLAN_DATA_SAMPLE_CLEAR:
            if (data) {
                const struct resource *row = &data->resources(data->self).rows.at[resource];
                TRY(staging_value(staging, turn, resource, plan_value_clone(&row->placeholder), error));
            }
            break;
        case CORE_PLAN_DATA_SAMPLE_LOST: {
            bool current = data && data->is_current(data->self, resource);
            TRY(staging_flags(staging, turn, resource, true, false, current, error));
            break;
        }
        case CORE_PLAN_DATA_SAMPLE_END:
            TRY(staging_end(staging, turn, resource, sample->end.failure, sample->end.current, error));
            break;
#endif
        }
    }
#else
    (void)s;
    (void)turn;
    (void)error;
#endif
    return true;
}

// Adds the answer to the pages that `resource` holds. settlement.rs:558-588
static bool settle_page_answer(struct settling *s, struct core_turn *turn, size_t resource,
                               struct plan_value_core_data_failure_result answer, struct core_fault *error) {
    struct state_state *state = s->state;
    struct book *data = state->data;
    struct image scope = image_new(UINT32_MAX, state, s->staging.candidate.changes);
    scope.questions = (struct size_core_data_question_map_option){true, s->staging.questions};
    if (!state->run)
        return settle_fault(CORE_FAULT_INVALID_PLAN, error);
    struct resource_list rows = data->resources(data->self).rows;
    struct core_data_pages_pages *pages =
        resource < rows.count ? resource_pages(&rows.at[resource]) : nullptr;
    struct trap trap = {.kind = TRAP_MALFORMED};
    struct core_data_question question = {};
    struct core_eval_scope as_scope = image_as_core_eval_scope(UINT32_MAX, &scope);
    if (!pages
        || !core_data_pages_pages_answer(pages, s->plan, state->run, &as_scope, answer, &question, &trap))
        return settle_trap(s, trap, settle_resource_site(resource), error);
    // An answered resource waits only for a page asked for during its refresh.
    struct plan_value_x5_option flags = core_data_question_page_flags(&question);
    bool more = flags.some && flags.value.at[2].kind == PLAN_VALUE_BOOL && flags.value.at[2].bool_;
    TRY(staging_question(&s->staging, turn, resource, question, error));
    if (more)
        size_set_add(&s->staging.affected, data->binding(data->self, resource));
    return true;
}

static bool settle_answer(struct settling *s, struct core_turn *turn, size_t resource,
                          struct plan_value_core_data_failure_result answer, bool live,
                          struct core_fault *error) {
    struct state_state *state = s->state;
    if (state->route_guards.count && !state->guards_ask)
        size_set_add(&s->settled_view.resources, resource);
    if (plan_pagination(s->plan, (uint32_t)resource))
        return settle_page_answer(s, turn, resource, answer, error);
    // Only the live reply can own the list retained by the decoder.
    return live ? delivered_stage_reply(&s->staging, turn, resource, answer, error)
                : staging_reply(&s->staging, turn, resource, answer, error);
}

// The failures that no turn has shown yet, then the reply. settlement.rs:536-621
static bool settle_answers(struct settling *s, struct core_turn *turn, struct core_fault *error) {
    struct book *data = s->state->data;
    if (!data)
        return true;
    EACH (demand, s->demands)
        size_set_add(&s->staging.affected, data->binding(data->self, demand->key));
    struct core_data_target_u64_core_data_failure_triple_list owed = data->pending_failures(data->self);
    const struct core_data_target *target = s->target.some ? &s->target.value : nullptr;
    EACH (failure, owed)
        if (failure->first.kind == CORE_DATA_TARGET_RESOURCE) {
            struct plan_value_core_data_failure_result answer = {
                .error = core_data_failure_clone(&failure->third)};
            TRY(settle_answer(s, turn, failure->first.resource, answer, false, error));
        }
    if (target && target->kind == CORE_DATA_TARGET_RESOURCE)
        TRY(settle_answer(s, turn, target->resource, s->reply.value.second, true, error));
    EACH (failure, owed)
        if (failure->first.kind == CORE_DATA_TARGET_MEMBER) {
            struct plan_value_core_data_failure_result answer = {
                .error = core_data_failure_clone(&failure->third)};
            TRY(settle_member_answer(s, turn, failure->first.member.family, failure->first.member.id, answer,
                                     error));
        }
    if (target && target->kind == CORE_DATA_TARGET_MEMBER)
        TRY(settle_member_answer(s, turn, target->member.family, target->member.id, s->reply.value.second,
                                 error));
    return true;
}

static bool settle_edited(void *context, uint32_t slot) {
    struct settling *s = context;
    EACH (writes, s->locals)
        if (u32_plan_value_map_has(writes->value, slot))
            return true;
    return false;
}

// settlement.rs:622-648
static bool settle_writes_staged(struct settling *s, struct core_turn *turn, bool *edited_visit,
                                 struct core_fault *error) {
    // An optimistic value changes readers without settling the outstanding load.
    EACH (overlay, s->overlays) {
        if (overlay->first >= s->plan->resources.count)
            return settle_fault(CORE_FAULT_INVALID_PLAN, error);
        if (!plan_value_conforms(&overlay->second, s->plan, s->plan->resources.at[overlay->first].ty))
            return settle_fault(CORE_FAULT_TYPE_MISMATCH, error);
        TRY(staging_value(&s->staging, turn, overlay->first, overlay->second, error));
    }
    settlement_last_writes(&s->pending);
    EACH (write, s->pending) {
        if (!plan_slot(s->plan, write->first)->owner.some)
            TRY(staging_stage(&s->staging, turn, write->first, write->second, error));
        else
            TRY(instances_context_plan_value_stage(s->context, &s->locals, write->first, write->second,
                                                   settle_equivalent, nullptr, error));
    }
    *edited_visit = s->state->visit_inputs && s->locals.count;
    if (*edited_visit)
        TRY(staging_ask_visits(&s->staging, settle_edited, s, error));
    return true;
}

// What the bindings of one settlement share.
struct settle_loop {
    bool local_only;
    struct core_eval_scratch scratch;
    struct size_set pool; // an empty set whose memory the next reads use
    struct cache_shared shared;
};

static void settle_finish(struct settling *s, struct settle_loop *l, size_t index, struct size_set reads) {
    struct bindings_candidate_plan_value *candidate = &s->staging.candidate;
    const struct bindings_bindings_plan_value_unit_destination *graph = &s->state->graph;
    if (!size_set_equal(reads, bindings_candidate_plan_value_reads(candidate, graph, index))) {
        bindings_candidate_plan_value_subscribe(candidate, graph, index, reads);
    } else if (reads.count <= 11) {
        reads.count = 0;
        l->pool = reads;
    }
}

// settlement.rs:712-762
static bool settle_resource(struct settling *s, struct core_turn *turn, struct settle_loop *l, size_t index,
                            size_t resource, struct image *scope, struct core_fault *error) {
    struct state_state *state = s->state;
    struct staging *staging = &s->staging;
    const struct size_set *reads = &state->graph.bindings.at[index].reads;
    // Earlier requests can change a shared input during settlement.
    bool local_only = l->local_only;
#if CORE_PLAN_LIST_SELECTION
    local_only = local_only && !staging->opened.count;
#endif
    EACH (id, *reads)
        local_only = local_only && !size_plan_value_map_has(staging->candidate.changes, *id);
    const enum demand *demand = size_demand_map_get(s->demands, resource);
    struct visits_edits_option edits = {true,
                                        {.state = state,
                                         .writes = s->locals,
#if CORE_PLAN_LIST_SELECTION
                                         .opened = staging->opened,
#endif
                                         .only = local_only ? s->context : nullptr}};
    struct core_eval_scope as_scope = image_as_core_eval_scope(UINT32_MAX, scope);
    struct core_data_question_option question = {};
    struct trap trap = {};
    if (!state_data_ask(s->plan, state, resource, &as_scope, demand ? *demand : DEMAND_OBSERVE,
                        size_core_data_question_map_get(staging->questions, resource), edits, &question,
                        &trap))
        return settle_trap(s, trap, settle_resource_site(resource), error);
    if (local_only) // A skipped sibling still owns its root subscriptions.
        EACH (id, *reads)
            size_set_add(&scope->reads, *id);
    settle_finish(s, l, index, scope->reads);
    if (!question.some)
        return true;
    if (!s->did_reset && !s->other_login)
        data_take_answers(s->plan, state, resource, &question.value);
    return staging_question(staging, turn, resource, question.value, error);
}

// Publishes what a property, a style or a derive evaluated to. settlement.rs:812-862
static bool settle_value(struct settling *s, struct core_turn *turn, const struct destination *target,
                         struct plan_value_option value, size_t pc, struct core_fault *error) {
    switch (target->kind) {
    case DESTINATION_RESOURCE:
        UNREACHABLE("settled resource question");
    case DESTINATION_PROPERTY: {
        struct properties_field field = target->property.second;
        if (value.some && s->state->theme.some)
            value.value = session_theme_themed(&s->state->theme.value, s->plan, field, value.value);
        return field_publish(s->plan, settle_columns(s), field, turn, &s->names, target->property.first,
                             value.some ? &value.value : nullptr, &s->journal, error)
               || error->kind == CORE_FAULT_MALFORMED_STYLE;
    }
    case DESTINATION_STYLE:
        return style_target_publish(target->style, s->plan, s->paint, turn,
                                    value.some ? &value.value : nullptr, &s->journal, &s->refused_style,
                                    error);
    case DESTINATION_DERIVE: {
        if (!value.some)
            return settle_fault(CORE_FAULT_TYPE_MISMATCH, error);
        settle_error cause = {};
        if (!settlement_check_derive(s->plan, target->derive.second, target->derive.third, &value.value, pc,
                                     &cause))
            return settle_refuse(s, cause, CORE_FAULT_TYPE_MISMATCH, error);
        return staging_stage(&s->staging, turn, target->derive.first, value.value, error);
    }
    }
    return true;
}

static struct read_site settle_site(const struct destination *target) {
    switch (target->kind) {
    case DESTINATION_PROPERTY:
        return (struct read_site){.kind = READ_SITE_BINDING, .binding = target->property.third};
    case DESTINATION_STYLE:
        return (struct read_site){.kind = READ_SITE_BINDING, .binding = target->style->fifth};
    case DESTINATION_DERIVE:
        return (struct read_site){.kind = READ_SITE_DERIVE, .derive = target->derive.third};
    case DESTINATION_RESOURCE:
        break;
    }
    return settle_resource_site(target->resource);
}

// Evaluates one binding that something in the turn changed. settlement.rs:690-862
static bool settle_binding(struct settling *s, struct core_turn *turn, struct settle_loop *l, size_t index,
                           struct core_fault *error) {
    struct state_state *state = s->state;
    const struct destination *target = &state->graph.bindings.at[index].target;
    struct image scope = image_new(UINT32_MAX, state, s->staging.candidate.changes);
    scope.reads = TAKE(&l->pool);
    // A derive starts without values, since it notes the aliases it waits for. Its cell can change what a
    // value read, so no value passes it.
    bool derive = target->kind == DESTINATION_DERIVE;
    if (!derive)
        scope.shared = l->shared;
    l->shared = (struct cache_shared){};
    scope.questions = (struct size_core_data_question_map_option){true, s->staging.questions};
    if (target->kind == DESTINATION_RESOURCE)
        return settle_resource(s, turn, l, index, target->resource, &scope, error);
    if (state->order_members && derive)
        scope.deriving = target->derive.third;
    struct plan_value_size_pair evaluated = {};
    struct trap trap = {};
    bool some =
        state_state_eval_binding(state, s->plan, index, target, &scope, &l->scratch, &evaluated, &trap);
    if (!some) {
        bool unset = trap_refused(&trap) && target->kind == DESTINATION_PROPERTY
                     && properties_field_unsets_on_refusal(target->property.second);
        if (!unset)
            return settle_trap(s, trap, settle_site(target), error);
    }
    EXTEND(&s->journal, scope.turn.journal);
    if (!derive)
        l->shared = scope.shared;
    settle_finish(s, l, index, scope.reads);
    struct plan_value_option value = {some, evaluated.first};
    return settle_value(s, turn, target, value, some ? evaluated.second : 0, error);
}

// The writes of the route guards, once what they read has settled. settlement.rs:890-912
static bool settle_guards(struct settling *s, struct core_turn *turn, struct core_fault *error) {
    struct core_route_routes_ref_route_links_pair_option routing = state_state_routing(s->state);
    if (!routing.some)
        return settle_fault(CORE_FAULT_INVALID_PLAN, error);
    struct guard_writes_option writes = routing.value.second.operations->guards(
        s->plan, s->state, s->staging.candidate.changes, &s->settled_view, false);
    if (!writes.some)
        return settle_refuse(s, (settle_error){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_ROUTER_REFUSED},
                             CORE_FAULT_INVALID_PLAN, error);
    for (uint32_t i = 0; i < 2; i++) {
        struct size_plan_value_pair_option slot = writes.value.slots.at[i];
        if (slot.some)
            TRY(staging_stage(&s->staging, turn, slot.value.first, slot.value.second, error));
    }
    if (writes.value.reset) {
        s->did_reset = true;
        guards_settled_end_answers(&s->settled_view, s->plan);
    }
    return true;
}

// Whether a derive waits for the guards: another binding always does. LLP 1212.001 D1
static bool settle_waits(const struct settling *s, size_t index) {
    const struct bindings_binding_unit_destination *binding = &s->state->graph.bindings.at[index];
    if (binding->target.kind != DESTINATION_DERIVE)
        return true;
    struct u32_option router = s->plan->router, hold = plan_route_hold_slot(s->plan);
    EACH (read, binding->reads)
        if ((router.some && *read == router.value) || (hold.some && *read == hold.value))
            return true;
    return false;
}

// Settles independent derives before the route guards, then the rest against the admitted route.
// settlement.rs:672-913
static bool settle_bindings(struct settling *s, struct core_turn *turn, bool local_only,
                            struct core_fault *error) {
    struct settle_loop loop = {.local_only = local_only};
    struct size_set *affected = &s->staging.affected;
    bool guarding = s->plan->route_guards.count != 0;
    struct size_list deferred = {};
#if CORE_PLAN_LIST_SELECTION
    uint32_t selection_passes = 0;
#endif
    for (;;) {
        loop.shared = (struct cache_shared){};
        while (affected->count) {
            size_t index = affected->at[0];
            REMOVE(affected, 0, 1);
            if (guarding && settle_waits(s, index)) {
                PUSH(&deferred, index);
                continue;
            }
            s->runs++;
            TRY(settle_binding(s, turn, &loop, index, error));
        }
        if (!guarding) {
#if CORE_PLAN_LIST_SELECTION
            // A collection can itself read the keys being ordered.
            bool reordered = false;
            struct rows_failure failure = {};
            if (!staging_reconcile_selection(&s->staging, turn, &s->locals, s->session->styles,
                                             &s->refused_style, &reordered, &failure))
                return settle_region_fault(s, failure, error);
            if (reordered || affected->count) {
                if (++selection_passes == SETTLE_SELECTION_PASSES)
                    return settle_fault(CORE_FAULT_CYCLE_DETECTED, error);
                continue;
            }
#endif
            return true;
        }
        guarding = false;
        EACH (index, deferred)
            size_set_add(affected, *index);
        TRY(settle_guards(s, turn, error));
    }
}

// The publisher of a repeated row's field.
static bool settle_publish_row(void *context, struct properties_field field, struct core_turn *turn,
                               struct slot_id id, const struct plan_value *value, struct core_fault *error) {
    struct settling *s = context;
    struct state_state *state = s->state;
    return field_repeated(s->plan, settle_columns(s), s->session->styles,
                          state->theme.some ? &state->theme.value : nullptr, state->region.value.descriptions,
                          &s->refused_style, field, turn, id, value, error);
}

// What the region's turn reads.
struct settle_region {
    struct mounted_region *region;
    struct size_set changed;
    bool reads_changed;
    struct image image;
    struct rows_program *base; // null when the region keeps no rows
};

// settlement.rs:1000-1063
static bool settle_render(struct settling *s, struct core_turn *turn, struct settle_region *r,
                          struct forest_sites *sites, struct slice_u32_plan_value_map_map outer, bool *whole,
                          struct core_fault *error) {
    struct mounted_region *region = r->region;
    if (!r->reads_changed && !outer.count) {
        *whole = false;
        return true;
    }
    struct rows_program *program = nullptr;
    if (r->base) {
        program = BOX(*r->base);
        program->hook = forest_row_hook(sites);
    }
    if (mounted_region_has_sites(region))
        r->image.siblings =
            siblings_subscriptions_plan_value_candidate(&region->reads, r->changed, s->locals);
    struct rows_failure failure = {};
    struct any patch = {};
    if (region->rows.some && program) {
        const struct fns *fns = region->rows.value.first.fns;
        struct core_eval_scope scope = image_as_core_eval_scope(UINT32_MAX, &r->image);
        if (!fns->turn(region->rows.value.second, program, s->plan, turn, region->position.parent, &scope,
                       r->changed, &region->live, outer, &patch, &failure))
            return settle_region_fault(s, failure, error);
    }
    *whole = !patch.at;
    if (patch.at) {
        s->region_reads = (struct region_change_option){true, {.kind = REGION_CHANGE_ROWS, .rows = patch}};
        return true;
    }
    if (sites)
        forest_sites_begin(sites);
    struct region_change_size_pair change = {};
    if (!mounted_region_render_whole(region, s->plan, program, &r->image, outer, turn, sites,
                                     settle_publish_row, s, &change, &failure))
        return settle_region_fault(s, failure, error);
    s->region_reads = (struct region_change_option){true, change.first};
    return true;
}

// The lists' windows beside the rest of the region. settlement.rs:1064-1101
static bool settle_windows(struct settling *s, struct core_turn *turn, struct settle_region *r,
                           const struct windows *windows, struct core_fault *error) {
    struct mounted_region *region = r->region;
    if (!r->base)
        UNREACHABLE("window link");
    struct any kept = region->rows.some ? region->rows.value.second : (struct any){};
    struct forest_sites sites = windows_sites(windows, *r->base, r->changed, s->locals, kept);
    struct slice_u32_plan_value_map_map outer = forest_sites_prepare_turn(&sites, core_turn_table_work(turn));
    bool whole = false;
    TRY(settle_render(s, turn, r, &sites, outer, &whole, error));
    struct forest_changes_size_pair change = {};
    struct rows_failure failure = {};
    if (!mounted_region_finish_windows(region, s->plan, *r->base, &r->image, outer, turn, sites,
                                       &s->region_reads, whole, &change, &failure))
        return settle_region_fault(s, failure, error);
    if (!forest_changes_is_empty(&change.first)) {
        struct region_change_option_forest_changes_pair pair = {s->region_reads, change.first};
        s->region_reads = (struct region_change_option){
            true,
            {.kind = REGION_CHANGE_WITH_WINDOWS,
             .with_windows = {BOX(pair), ANY_REGION_CHANGE_OPTION_FOREST_CHANGES_PAIR}}};
    }
    return true;
}

static bool settle_only_root_slots(const struct plan *plan, struct size_set changed) {
    EACH (id, changed)
        if (*id >= plan->slots.count || plan->slots.at[*id].owner.some)
            return false;
    return true;
}

// The mounted region: its rows, or all of it when they cannot be patched. settlement.rs:930-1106
static bool settle_region(struct settling *s, struct core_turn *turn, struct core_fault *error) {
    struct state_state *state = s->state;
    if (!state->region.some)
        return true;
    struct settle_region r = {.region = &state->region.value};
    struct size_core_data_question_map questions = s->staging.questions;
    EACH (change, s->staging.candidate.changes)
        size_set_add(&r.changed, change->key);
    if (s->clock_changed)
        size_set_add(&r.changed, bindings_bindings_plan_value_unit_destination_clock_source(&state->graph));
    const struct windows *windows = mounted_region_windows(r.region);
    r.reads_changed = mounted_region_reads_any(r.region, r.changed);
    bool inputs_changed = r.reads_changed || (windows && windows_reads_changed(windows, r.changed));
    if (!inputs_changed && !s->locals.count)
        return true;
    if (!inputs_changed && instances_instances_plan_value_unread(&r.region->live, s->locals)) {
        s->region_reads =
            (struct region_change_option){true, {.kind = REGION_CHANGE_UNREAD, .unread = s->locals}};
        return true;
    }
    r.image = image_new(UINT32_MAX, state, s->staging.candidate.changes);
    r.image.selecting = !s->locals.count && !questions.count && settle_only_root_slots(s->plan, r.changed);
    r.image.questions = (struct size_core_data_question_map_option){true, questions};
    // A family aggregate and each page projection read the value cell of the resource whose draft they
    // consult.
    if (mounted_region_has_sites(r.region))
        EACH (question, questions)
            size_set_add(&r.changed, core_data_cell(s->plan, question->key, RESOURCE_PART_VALUE));
    if (r.region->kept_links.some) {
        r.base = BOX(rows_program_new(state, r.region->kept_links.value, mounted_region_program(r.region),
                                      r.region->positions, settle_publish_row, s));
        if (questions.count) {
            if (state->data)
                r.base->member_questions =
                    (struct book_mut_size_core_data_question_map_pair_option){true, {state->data, questions}};
            if (s->plan->resource_pages.count)
                r.base->page_append = append_appended;
        }
    }
    bool whole = false;
    if (windows)
        TRY(settle_windows(s, turn, &r, windows, error));
    else
        TRY(settle_render(s, turn, &r, nullptr, s->locals, &whole, error));
    EXTEND(&s->journal, r.image.turn.journal);
    return true;
}

// The mutations whose instances the turn's rows leave out. settlement.rs:1107-1146
static bool settle_observers(struct settling *s, struct core_turn *turn, struct core_fault *error) {
    struct state_state *state = s->state;
    const struct owner_links *owners = settle_owners(state);
    if (!s->region_reads.some || !owners)
        return true;
    struct size_slice_pair_list watched = size_slice_pair_list_clone(owners->entries(state->data));
    EXTEND(&watched, s->observing);
    if (!watched.count)
        return true;
    struct instances_instances_plan_value_ref_list lives =
        timers_instance_lives(state, &s->region_reads.value);
    EACH (observer, watched) {
        size_t index = observer->first;
        bool mounted = false;
        EACH (live, lives)
            mounted = mounted || instances_instances_plan_value_mounted_context(*live, observer->second).some;
        if (mounted)
            continue;
        PUSH(&s->retired, index);
        if (index >= s->plan->mutations.count || plan_mutation_status(s->plan, index).some)
            continue;
        // The arm and its readers are gone. Reset the two shared status cells before another mount can read
        // them.
        size_t base = data_mutation_cell(state->mutation_start, index, false);
        struct size_set ignored = {};
        TRY(bindings_candidate_plan_value_stage(&s->staging.candidate, &state->graph, turn, base,
                                                settle_bool(false), &ignored, core_eval_equivalent, error));
        TRY(bindings_candidate_plan_value_stage(&s->staging.candidate, &state->graph, turn, base + 1,
                                                (struct plan_value){.kind = PLAN_VALUE_OPTION}, &ignored,
                                                core_eval_equivalent, error));
    }
    return true;
}

static struct f64_option settle_dial_value(void *context, uint32_t id) {
    struct settling *s = context;
    struct derived_option derived = s->state->derives.at[id];
    if (!derived.some)
        return (struct f64_option){};
    const struct plan_value *value =
        size_plan_value_map_get(s->staging.candidate.changes, derived.value.slot);
    return plan_value_as_number(value ? value : &s->state->graph.slots.at[derived.value.slot].value);
}

static struct root_reads_option settle_root_reads(void *context, size_t index) {
    struct settling *s = context;
    return data_root_reads(&s->state->graph, &s->staging.candidate, index);
}

// Each instance's gate, key and delay read the turn's candidate state, so a refusal refuses the turn as a
// root timer's does. settlement.rs:1181-1229
static bool settle_timers(struct settling *s, struct prepared_effects *effects, struct core_fault *error) {
    const struct plan *plan = s->plan;
    struct state_state *state = s->state;
    struct size_core_data_question_map_option questions = {true, s->staging.questions};
    settle_error cause = {};
    if (plan->component_def_timers.count) {
        bool unread = s->region_reads.some && s->region_reads.value.kind == REGION_CHANGE_UNREAD;
        bool reconciles = s->region_reads.some && !unread;
        for (uint32_t i = state->timers.count; i < plan->timers.count; i++)
            reconciles = reconciles || plan->timers.at[i].gated || plan->timers.at[i].keyed;
        if (reconciles) {
            struct instances_instances_plan_value_ref_list lives =
                timers_instance_lives(state, s->region_reads.some ? &s->region_reads.value : nullptr);
            // Unread local writes reach the standing frames only at the commit.
            struct slice_u32_plan_value_map_map locals = {};
            if (unread)
                locals = s->region_reads.value.unread;
            effects->instance_timers.some = true;
            if (!timers_reconcile(plan, state, lives, s->staging.candidate.changes, locals, questions,
                                  state->now_ms, &effects->instance_timers.value, &cause))
                return settle_refuse(s, cause, CORE_FAULT_INVALID_PLAN, error);
        }
    }
    if (state->timers.count
        && !timers_gate_step(plan, state, s->staging.candidate.changes, questions, state->now_ms,
                             &effects->timer_updates, &cause))
        return settle_refuse(s, cause, CORE_FAULT_INVALID_PLAN, error);
    return true;
}

static bool settle_has_dialog(const struct core_turn *turn, const struct plan_value *value,
                              enum dialog_target kind) {
    struct slice_option id = plan_value_as_str(value);
    return id.some && core_turn_has_dialog_target(turn, id.value, GENERATED_PROP_ID_POPOVER, kind);
}

// Whether the dialog that a command names is there. settlement.rs:1249-1289
static bool settle_dialog_command(struct settling *s, const struct core_turn *turn,
                                  const struct slice_plan_value_list_pair *command) {
    struct slice name = command->first;
    struct plan_value_list args = command->second;
    bool close = slice_is(name, "close"), show_modal = slice_is(name, "showModal"),
         show_popover = slice_is(name, "showPopover"), hide_popover = slice_is(name, "hidePopover");
    if (!close && !show_modal && !show_popover && !hide_popover)
        return true;
    if (!args.count)
        return close;
    struct slice_option id = plan_value_as_str(&args.at[0]);
    if (close && s->state->names_search && id.some && s->state->names_search(s->plan, id.value))
        return true;
    // A dialog that goes away in this turn has closed.
    if ((close || hide_popover) && id.some && core_turn_unmounts(turn, id.value))
        return true;
    if (show_modal || close)
        return settle_has_dialog(turn, &args.at[0], DIALOG_TARGET_MODAL);
    if (hide_popover)
        return args.count == 1 && settle_has_dialog(turn, &args.at[0], DIALOG_TARGET_POPOVER);
    if (args.count != 2)
        return false;
    const struct plan_value *source = &args.at[1];
    if (source->kind == PLAN_VALUE_OPTION && !source->option)
        return settle_has_dialog(turn, &args.at[0], DIALOG_TARGET_POPOVER);
    return !plan_value_equal(&args.at[0], source)
           && settle_has_dialog(turn, &args.at[0], DIALOG_TARGET_POPOVER)
           && settle_has_dialog(turn, source, DIALOG_TARGET_ANCHOR);
}

static bool settle_dialogs(struct settling *s, const struct core_turn *turn, struct core_fault *error) {
    struct admission_host_option host = s->state->dialog_host;
    if (!host.some)
        return true;
    EACH (command, s->commands)
        if (!settle_dialog_command(s, turn, command))
            return settle_fault(CORE_FAULT_INVALID_PLAN, error);
#if EXACT_MODAL_BLUR || !EXACT_CORE_PRODUCT
    if (host.value == ADMISSION_HOST_UI_KIT)
        settlement_pair_modal_blurs(&s->commands);
#endif
    return true;
}

// The root slots whose value the turn changed. A sign change across zero still reaches demand readers, but
// the host journal does not record it.
static struct u32_list settle_written(const struct settling *s) {
    struct size_plan_value_map changes = s->staging.candidate.changes;
    struct u32_list written =
        bindings_candidate_plan_value_written(&s->staging.candidate, s->plan->slots.count);
    RETAIN(
        slot, &written,
        !plan_value_equal(&s->state->graph.slots.at[*slot].value, size_plan_value_map_get(changes, *slot)));
    return written;
}

// Everything between the settled bindings and the commit. settlement.rs:1147-1337
static bool settle_prepare(struct settling *s, struct core_turn *turn,
                           struct state_prepared_u32_list_pair *out, struct core_fault *error) {
    const struct plan *plan = s->plan;
    struct state_state *state = s->state;
    if (state->dials)
        TRY(dials_stage(plan, turn, state->dials, s->paint, settle_dial_value, s, error));
    const struct column_link *columns = settle_columns(s);
    if (columns)
        columns->store->lines(turn, &s->journal);
    struct prepared_effects effects = {};
    if (state->live_times) {
        struct live_times_bool_pair next = {};
        TRY(live_times_stage(state->live_times, turn, &s->names, state->now_ms, state->live_times->context,
                             &next, error));
        effects.live_times = BOX(next.first);
    }
    struct slice_list lines = s->journal.count <= 1 ? s->journal : state_once(s->journal);
    struct u32_list written = settle_written(s);
    TRY(settle_timers(s, &effects, error));
    struct any work = {};
    if (s->staging.questions.count || s->mutations.some) {
        if (!state->data)
            return settle_fault(CORE_FAULT_INVALID_PLAN, error);
        TRY(state->data->prepare(state->data->self, plan, turn, s->staging.questions, s->mutations,
                                 settle_root_reads, s, &work, error));
    }
    // Every write, reader, ticket, cancellation and writer count is staged here.
    TRY(s->before(s->before_context, turn, state, error));
    TRY(settle_dialogs(s, turn, error));
    struct core_route_routes_ref_route_links_pair_option routing = state_state_routing(state);
    if (routing.some)
        TRY(routing.value.second.operations->stage_columns(plan, state, s->staging.candidate.changes,
                                                           s->demands.count != 0, turn,
                                                           &s->pane_styles_before, error));
    effects.commands = s->commands;
#if !EXACT_CORE_PRODUCT || EXACT_REVEAL_RESULTS
    effects.around = s->around;
#endif
    bool any_effect = effects.commands.count || effects.timer_updates.count || effects.instance_timers.some
                      || effects.live_times;
    out->first = (struct state_prepared){
        .candidate = s->staging.candidate,
        .region_reads = s->region_reads,
        .names = s->names,
        .runs = s->runs,
        .lines = lines,
        .work = work,
        .effects = any_effect ? BOX(effects) : nullptr,
    };
    out->second = written;
    return true;
}

// The binding runs of the turn, counted into its table work.
static void settle_count_bindings(void *context, struct table_counters *counters) {
    const struct settling *s = context;
    counters->bindings_run += (uint64_t)s->runs;
}

// The whole turn, inside the core's transaction. settlement.rs:290-1337
static bool settle_operation(void *context, struct core_turn *turn, struct state_prepared_u32_list_pair *out,
                             struct core_fault *error) {
    struct settling *s = context;
    const struct plan *plan = s->plan;
    TRY(settle_intents(s, turn, error));
    TRY(settle_samples(s, turn, error));
    bool guarded = plan->route_guards.count != 0;
    if (s->did_reset && guarded) {
        s->settled_view.clean = (struct slice_set_option){};
        guards_settled_end_answers(&s->settled_view, plan);
    }
    if (s->mutations.some)
        TRY(staging_mutations(&s->staging, turn, &s->mutations.value, s->observing, s->context, &s->locals,
                              error));
    TRY(settle_answers(s, turn, error));
    bool edited_visit = false;
    TRY(settle_writes_staged(s, turn, &edited_visit, error));
    // A demand can wake other requests through a root resource's flags.
    bool local_only =
        edited_visit && !s->demands.count && !s->staging.candidate.changes.count && !s->clock_changed;
    s->names = scene_names_names_clone(&s->session->mounted.names);
    TRY(settle_bindings(s, turn, local_only, error));
    if (s->did_reset) {
        if (guarded)
            RETAIN(command, &s->commands, !slice_is(command->first, "openWindow"));
        EACH (question, s->staging.questions)
            PUSH(&s->asked, question->key);
    }
    table_work_table_work_count(core_turn_table_work(turn), settle_count_bindings, s);
    TRY(settle_region(s, turn, error));
    TRY(settle_observers(s, turn, error));
    return settle_prepare(s, turn, out, error);
}

static bool settle_publish(void *context, struct core_turn *turn, struct state_prepared_u32_list_pair *out,
                           struct core_fault *error) {
    struct settling *s = context;
    struct operands *styles = s->session->styles;
    return core_turn_with_baked_styles_state_prepared_u32_list_pair(
        turn, styles ? styles->values(styles->self) : nullptr, settle_operation, s, out, error);
}

static struct slice settle_refusal_message(struct settling *s, struct core_verdict verdict) {
    struct builder text = {};
    if (!s->refused) {
        if (verdict.kind == CORE_VERDICT_REFUSED && verdict.refused.kind == REFUSAL_CAUSE_FAULT
            && verdict.refused.fault.kind == CORE_FAULT_LAYOUT_REFUSED)
            return host_reads_layout_refusal(&s->session->core, &s->session->mounted.names,
                                             verdict.refused.fault.layout_refused);
        core_verdict_debug(&text, verdict);
        return built(&text);
    }
    settle_error cause = s->refusal;
    switch (cause.kind) {
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_DERIVE:
        // It reads as the refusal of a slot's write.
        cause = (settle_error){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_NON_FINITE_VALUE,
                               .non_finite_value = {cause.non_finite_derive.name}};
        break;
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_TRAP:
        return trap_request_message(&cause.trap, s->plan);
    case ACTION_FAULT_U32_EVENT_ERROR_TRAP_MALFORMED_STYLE:
        return field_style_refusal(s->plan, cause.malformed_style.binding);
    default:
        break;
    }
    action_fault_u32_event_error_trap_debug(&text, &cause);
    return built(&text);
}

// The capability's request has ended, with the outcome that its readers see. settlement.rs:1355-1395
static void settle_spent(struct settling *s, bool ok, struct core_verdict verdict, bool landed) {
    struct book *data = s->state->data;
    if (!s->reply.some || !data || (!ok && verdict.kind != CORE_VERDICT_REFUSED))
        return;
    struct core_data_failure_option cause = {};
    if (!ok)
        cause = (struct core_data_failure_option){
            true, core_data_failure_new(TEXT("error"), settle_refusal_message(s, verdict), TEXT(""))};
    const struct plan_value_core_data_failure_result *answer = &s->reply.value.second;
    struct unit_slice_option_result outcome = {.ok = ok && (answer->ok || landed)};
    if (ok && !outcome.ok)
        outcome.error = core_data_failure_message(&answer->error);
    data->spent(data->self, s->reply.value.first, cause, outcome);
}

// What the refused turn already changed. settlement.rs:1396-1408
static void settle_roll_back(struct settling *s, struct size_option mutation_rows) {
    struct state_state *state = s->state;
    struct book *data = state->data;
    if (mutation_rows.some && data)
        settle_owners(state)->truncate(data, mutation_rows.value);
#if CORE_PLAN_LOCALIZED
    if (s->previous_locale.some && data)
        data->replace_resolved_locale(data->self, s->previous_locale.value);
#endif
    if (s->pane_styles_before.some)
        state->split_saved_styles = s->pane_styles_before.value;
}

// settlement.rs:1450-1475
static void settle_commit(struct settling *s, struct state_prepared prepared, struct u32_list written) {
    struct state_state *state = s->state;
    struct u32_option router = s->plan->router;
    bool results = prepared.region_reads.some;
    EACH (slot, written)
        results = results || (router.some && *slot == router.value);
    state_install(state, &s->session->mounted, &s->session->journal, prepared);
    if (results)
        state_state_commit_results(state, s->plan, s->opening);
    const struct owner_links *owners = settle_owners(state);
    if (owners) {
        EACH (observer, s->observing)
            owners->update(state->data, observer->first, (struct slice_option){true, observer->second}, 0);
        EACH (index, s->retired)
            owners->update(state->data, *index, (struct slice_option){}, state->now_ms);
    }
#if !EXACT_CORE_PRODUCT
    if (state->sent)
        EACH (send, s->staged_sends) {
            struct u64_plan_value_list_pair *sent =
                u32_u64_plan_value_list_pair_map_entry(state->sent, send->source.value, nullptr);
            sent->first++;
            sent->second = send->args;
        }
#endif
}

// settlement.rs:1486-1502
static void settle_save(struct settling *s, struct u32_list written) {
    struct state_state *state = s->state;
    struct root_settings *store = state->settings;
    if (!store)
        return;
    if (s->plan->locale.some && s->locale_choice.some) {
        uint32_t slot = s->plan->locale.value;
        const struct plan_value *tag = &s->locale_choice.value.tag;
        struct plan_value_option saved = store->load(store->self, s->plan, slot);
        if (!saved.some || !plan_value_equal(&saved.value, tag))
            store->save(store->self, s->plan, slot, tag);
    }
    EACH (id, written) {
        const struct slots_row *row = plan_slot(s->plan, *id);
        if (row->persist && !row->owner.some)
            store->save(store->self, s->plan, *id, &state->graph.slots.at[*id].value);
    }
}

// settlement.rs:193-1314
bool state_session_settle_turn(struct state_session *self, const struct instances_context_plan_value *context,
                               settle_writes *writes, void *writes_context, settle_before *before_settlement,
                               void *before_settlement_context, settle_reply reply, bool landed,
                               struct size_plan_value_pair_list overlays,
                               struct size_core_plan_data_sample_pair_list *samples, struct u32_list *out,
                               settle_error *error) {
    struct state_state_mut_root_font_mut_pair_option parts = mounted_state_parts_mut(&self->state);
    if (!parts.some) {
        *error = (settle_error){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MISSING_ROUTER};
        return false;
    }
    struct state_state *state = parts.value.first;
    struct settling s = {
        .session = self,
        .plan = self->plan,
        .state = state,
        .font = parts.value.second,
        .context = context,
        .writes = writes,
        .writes_context = writes_context,
        .before = before_settlement,
        .before_context = before_settlement_context,
        .reply = reply,
        .overlays = overlays,
        .samples = samples,
        .paint = self->styles ? self->styles->paint(self->styles->self) : nullptr,
        .settled_view = guards_settled_clone(&state->settled),
    };
    TRY(settle_target(&s, error));
    struct instances_context_plan_value_option receiver = {};
    if (s.target.some && s.target.value.kind == CORE_DATA_TARGET_MUTATION)
        receiver = state_state_mutation_context(state, s.target.value.mutation.index);
    if (receiver.some)
        s.context = &receiver.value;
    // An account answer can name another login than the replies before it. Without any, it names the login of
    // every request so far.
    bool account = settle_is_account(&s);
    s.other_login = account && state->data->heard(state->data->self);
    const struct owner_links *owners = settle_owners(state);
    struct size_option mutation_rows = {};
    if (owners)
        mutation_rows = (struct size_option){true, owners->rows(state->data)};

    struct state_prepared_u32_list_pair prepared = {};
    struct core_verdict verdict = {};
    bool ok = reply.some ? core_session_deliver_state_prepared_u32_list_pair(
                               &self->core, reply.value.first.record,
                               (struct door_completion){.class = CAPABILITY_CLASS_RESOURCE}, settle_publish,
                               &s, &prepared, &verdict)
                         : core_session_turn_state_prepared_u32_list_pair(&self->core, settle_publish, &s,
                                                                          &prepared, &verdict);
    if (s.refused_style.some) {
        s.refused = true;
        s.refusal = (settle_error){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_MALFORMED_STYLE,
                                   .malformed_style = {s.refused_style.value}};
    }
    settle_spent(&s, ok, verdict, landed);
    if (!ok)
        settle_roll_back(&s, mutation_rows);
    if (state->action_hook)
        state->action_hook->commit_concluded(state->action_hook->self, !ok);
    if (!ok) {
        *error = s.refused ? s.refusal
                           : (settle_error){.kind = ACTION_FAULT_U32_EVENT_ERROR_TRAP_CORE, .core = verdict};
        return false;
    }
    if (s.font && s.next_size.some)
        s.font->size = s.next_size.value;
    // The turn's own requests take their tickets later, so their answers are kept.
    if (s.did_reset)
        state_state_end_kept(state);
    if ((s.did_reset || s.other_login) && state->data)
        state->data->keep_answers_apart(state->data->self);
    state->pending_direct_slots = (struct u32_plan_value_pair_list){};
    if (account)
        state->data->note_account_answer(state->data->self, s.target.value.resource,
                                         &reply.value.second.value);
#if CORE_PLAN_LOCALIZED
    if (s.locale_choice.some && state->locale)
        state->locale->chosen = s.locale_choice.value.table;
#endif
    state->last_turn_reset = s.did_reset;
    state->settled = s.settled_view;
    struct u32_list written = prepared.second;
    settle_commit(&s, prepared.first, written);
    settle_save(&s, written);
    if (s.did_reset && self->plan->route_guards.count)
        state_session_discard_launches(self);
    dials_refill(self->styles, &self->core);
    state_state_rest(state, self->plan);
    state_session_ask_guards(self, s.did_reset, s.asked);
    *out = written;
    return true;
}
