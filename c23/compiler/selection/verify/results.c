// session/verify/src/results.rs
// Included through results.inc after walk.inc, failure-replay.inc, and requests.inc.
#include "restart-replay.h"

struct verify_result_fault {
    int kind;
    struct slice text;
};

static void verify_call_ordering_check(struct verify_app *app, struct verify_walk *walk,
                                       const struct verify_input_list *path,
                                       const struct verify_observed *observed,
                                       const struct verify_release *released);

static bool verify_single_sample_value(const struct plan *plan, uint32_t ty, bool earlier,
                                       uint32_t *remaining, struct json *out) {
    if (*remaining == 0)
        return false;
    (*remaining)--;
    const struct types_row *row = &plan->types.at[ty];
    switch (row->kind) {
    case TYPE_KIND_NUMBER:
        *out = json_u64(earlier ? 1 : 2);
        return true;
    case TYPE_KIND_BOOL:
        *out = json_bool(earlier);
        return true;
    case TYPE_KIND_STRING:
        if (row->fields.len) {
            const struct fields_row *field = plan_field(plan, row->fields.start);
            *out = json_text(plan_str(plan, field->name));
        } else {
            *out = json_text(earlier ? TEXT("Earlier reply") : TEXT("Later reply"));
        }
        return true;
    case TYPE_KIND_UNIT:
    case TYPE_KIND_OPTION:
        *out = json_null();
        return true;
    case TYPE_KIND_LIST: {
        if (!row->elem.some)
            return false;
        struct json item = {};
        if (!verify_single_sample_value(plan, row->elem.value, earlier, remaining, &item))
            return false;
        *out = json_array_of(&item, 1);
        return true;
    }
    case TYPE_KIND_RECORD: {
        struct json record = json_object();
        for (uint32_t i = 0; i < row->fields.len; i++) {
            const struct fields_row *field = plan_field(plan, row->fields.start + i);
            struct json value = {};
            if (!verify_single_sample_value(plan, field->ty, earlier, remaining, &value))
                return false;
            json_set(&record, plan_str(plan, field->name), value);
        }
        *out = record;
        return true;
    }
    }
    return false;
}
static struct api_reply verify_single_packet(const struct plan *plan,
                                             const struct verify_work *work, bool earlier) {
    for (uint32_t i = 0; i < plan->resources.count; i++) {
        const struct resources_row *resource = &plan->resources.at[i];
        if (!slice_equal(plan_str(plan, resource->name), work->target))
            continue;
        struct slice source_name = plan_str(plan, resource->source);
        for (uint32_t j = 0; j < plan->fetches.count; j++) {
            const struct fetches_row *fetch = &plan->fetches.at[j];
            if (!slice_equal(plan_str(plan, plan->sources.at[fetch->source].name), source_name))
                continue;
            if (plan_str(plan, fetch->pointer).length
                || slice_equal(plan_str(plan, fetch->body), TEXT("graphql")))
                return verify_refusal_reply(earlier);
            uint32_t ty = plan->sources.at[fetch->source].ty;
            uint32_t remaining = 128;
            struct json value = {};
            if (!verify_single_sample_value(plan, ty, earlier, &remaining, &value))
                return verify_refusal_reply(earlier);
            struct slice body = json_print(value);
            struct api_reply reply = {.kind = API_REPLY_RESPONSE};
            reply.response.status = 200;
            reply.response.body = (struct u8_list){(uint8_t *)body.at, body.length, body.length};
            return reply;
        }
        return verify_refusal_reply(earlier);
    }
    return verify_refusal_reply(earlier);
}

static void verify_single_record(struct verify_walk *walk, struct slice name,
                                 struct verify_result_fault fault) {
    if (fault.kind == 1 && !walk->results.gap.length)
        walk->results.gap = format("{}: {}", name, fault.text);
    else if (fault.kind == 2 && !walk->results.violation.length)
        walk->results.violation = format("{}: {}", name, fault.text);
}

static struct verify_result_fault verify_single_arrive(
    struct verify_app *app, struct verify_walk *walk, struct core_engine_core_engine *engine,
    struct verify_collection_engine *collection, struct verify_release *released, uint64_t ticket,
    struct api_reply packet) {
    bool live = verify_release_pending(released, ticket) != nullptr;
    bool retired = verify_release_has_retired(released, ticket);
    const struct verify_work *request = verify_release_find(released, ticket);
    if (!request)
        return (struct verify_result_fault){1, format("ticket {} was not replayed", ticket)};
    struct data_capability capability = request->capability;
    struct verify_observed before = {};
    bool has_before = !live;
    if (has_before
        && !verify_key_observe(engine, app->plan, core_engine_core_engine_url(engine),
                               walk->world, released, &before))
        return (struct verify_result_fault){1, TEXT("the scene could not be read")};

    uint64_t before_turns = core_engine_core_engine_next_turn_index(engine);
    enum verdict verdict = core_engine_core_engine_deliver(engine, &capability, packet);
    if (live && verdict_delivered(verdict))
        verify_release_retire(released, ticket);
    struct slice error = {};
    if (!verify_settle(walk->world, engine, collection, released, &walk->unanswered, &error))
        return (struct verify_result_fault){1, error};
    if (has_before) {
        walk->results.retired++;
        struct verify_observed after = {};
        if (!verify_key_observe(engine, app->plan, core_engine_core_engine_url(engine),
                                walk->world, released, &after))
            return (struct verify_result_fault){1, TEXT("the scene could not be read")};
        bool effects = false;
        EACH (turn, core_engine_core_engine_turns(engine, before_turns))
            if (verify_turn_has_effects(turn))
                effects = true;
        if (verdict_delivered(verdict) || effects || after.key != before.key)
            return (struct verify_result_fault){
                2, format("{} reply changed the state for ticket {} ({})",
                          capability.info.ticket == ticket ? TEXT("retired") : TEXT("duplicate"),
                          ticket, slice_of(session_verdict_name(verdict)))};
        bool retired_verdict = verdict == VERDICT_CANCELLED || verdict == VERDICT_CONSUMED
                               || verdict == VERDICT_UNKNOWN_CAPABILITY
                               || verdict == VERDICT_WRONG_SESSION
                               || verdict == VERDICT_STALE_GENERATION;
        if (!retired || !retired_verdict)
            return (struct verify_result_fault){
                1, format("ticket {} settled with {}", ticket,
                          slice_of(session_verdict_name(verdict)))};
    } else if (!verdict_delivered(verdict)) {
        return (struct verify_result_fault){
            1, format("the first delivery of ticket {} was {}", ticket,
                      slice_of(session_verdict_name(verdict)))};
    }
    return (struct verify_result_fault){};
}

static void verify_results_check(struct verify_app *app, struct verify_walk *walk,
                                 const struct verify_input_list *path,
                                 const struct verify_observed *observed,
                                 const struct verify_release *released) {
    struct verify_result_checks *checks = &walk->results;
    for (uint32_t li = 0; li < released->latest.count; li++) {
        if (verify_cancelled(app))
            return;
        uint64_t ticket = released->latest.at[li];
        const struct verify_work *newer = verify_release_find((struct verify_release *)released,
                                                              ticket);
        if (!newer)
            continue;
        if (path->count == 1 && !checks->restart.some
            && verify_release_is_pending((struct verify_release *)released, ticket)) {
            bool found = false;
            for (uint32_t i = 0; i < checks->roots.count; i++) {
                struct verify_result_root *root = &checks->roots.at[i];
                if (root->ticket != ticket || !slice_equal(root->target, newer->target))
                    continue;
                found = true;
                if (!slice_equal(root->older_url, observed->url)
                    && !slice_equal(root->newer_url, newer->url)) {
                    checks->restart = (struct verify_restart){
                        .some = true,
                        .older = root->older_url,
                        .newer = observed->url,
                        .ticket = ticket,
                        .target = newer->target,
                    };
                    struct verify_work expected = {.ticket = ticket, .target = newer->target};
                    struct api_reply old_reply = verify_single_packet(app->plan, &expected, true);
                    struct verify_restart_outcome outcome = {};
                    if (!verify_restart_replay(app->app, checks->restart.older,
                                               checks->restart.newer, checks->restart.target,
                                               ticket, old_reply, &outcome)) {
                        if (!checks->gap.length)
                            checks->gap = format("restart replay for ticket {}: {}", ticket,
                                                 outcome.error);
                    } else if (outcome.violation.length && !checks->violation.length) {
                        checks->violation =
                            format("restart replay for ticket {}: {}", ticket,
                                   outcome.violation);
                    }
                }
                break;
            }
            if (!found)
                PUSH(&checks->roots, ((struct verify_result_root){ticket, newer->target,
                                                                    observed->url, newer->url}));
        }

        struct slice name = format("single result for ticket {} after {}",
                                   ticket, verify_path_text(path));
        struct core_engine_core_engine *engine = nullptr;
        struct verify_collection_engine *collection = nullptr;
        struct slice error = {};
        if (!verify_make_engine(app, &engine, &collection, &error)) {
            verify_single_record(walk, name, (struct verify_result_fault){1, error});
            continue;
        }
        struct verify_release replayed = {};
        struct verify_drive_result result = {};
        if (!verify_drive_engine(app, walk->world, engine, collection, &walk->unanswered, path,
                                 &replayed, false, &result, &error)) {
            verify_single_record(walk, name, (struct verify_result_fault){1, error});
            continue;
        }
        if (!result.ok) {
            verify_single_record(walk, name, (struct verify_result_fault){1, result.error});
            continue;
        }
        if (path->count <= walk->depth) {
            struct api_event tick = {.kind = API_EVENT_CLOCK};
            tick.clock.by_ms.some = true;
            tick.clock.by_ms.value = 0;
            enum verdict accepted = core_engine_core_engine_post(engine, tick);
            if (accepted == VERDICT_QUEUED)
                accepted = core_engine_core_engine_run(engine);
            if (accepted == VERDICT_ACCEPTED)
                checks->late++;
            if (!verify_settle(walk->world, engine, collection, &replayed, &walk->unanswered,
                               &error)) {
                verify_single_record(walk, name, (struct verify_result_fault){1, error});
                continue;
            }
        }

        const struct verify_work *current = verify_release_find(&replayed, ticket);
        if (!current) {
            verify_single_record(
                walk, name,
                (struct verify_result_fault){1, format("ticket {} was not replayed", ticket)});
            continue;
        }
        struct api_reply reply = verify_single_packet(app->plan, current, false);
        struct verify_result_fault fault =
            verify_single_arrive(app, walk, engine, collection, &replayed, ticket, reply);
        if (fault.kind) {
            verify_single_record(walk, name, fault);
            continue;
        }
        checks->duplicates++;
        fault = verify_single_arrive(app, walk, engine, collection, &replayed, ticket, reply);
        if (fault.kind)
            verify_single_record(walk, name, fault);

        uint64_t older = 0;
        if (verify_release_has_earlier(&replayed, ticket, &older)) {
            const struct verify_work *request = verify_release_find(&replayed, older);
            if (request) {
                struct api_reply older_reply = verify_single_packet(app->plan, request, true);
                checks->pairs++;
                fault = verify_single_arrive(app, walk, engine, collection, &replayed, older,
                                             older_reply);
                if (fault.kind)
                    verify_single_record(walk, name, fault);
            }
        }
    }
    verify_call_ordering_check(app, walk, path, observed, released);
}
