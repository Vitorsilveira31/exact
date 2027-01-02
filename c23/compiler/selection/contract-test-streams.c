// session/src/state/streams.rs. A subscription keeps the schedule in force
// when the engine requested it. Reopening takes the latest schedule.
#include "contract-test-streams.h"
#include "contract-test-record.h"
#include "../core-engine/data/events.h"
#include "../js-value/js-value.h"
#include "../model/verdict.h"

struct schedule {
    struct slice resource;
    struct u32_stream_event_pair_list events;
    bool used;
};

struct subscription {
    uint64_t id;
    double start;
    struct schedule *schedule;
    struct data_capability capability;
    struct slice target;
    struct slice source;
    struct slice_list readers;
    struct js_value_shape shape;
    uint32_t next;
    uint32_t tries;
    bool opened;
    bool module;
};

LIST(schedule_list, struct schedule *);
LIST(subscription_list, struct subscription);

struct contract_test_streams {
    struct schedule_list fixtures;
    struct subscription_list active;
    struct slice_u32_map counts;
    double started_at;
    uint32_t starts;
};

static struct schedule *fixture(struct contract_test_streams *streams, struct slice name) {
    EACH (item, streams->fixtures)
        if (slice_equal((*item)->resource, name))
            return *item;
    return nullptr;
}

uint32_t contract_test_stream_subscription_count(const struct contract_test *t, struct slice source) {
    const uint32_t *count = t->streams ? slice_u32_map_get(t->streams->counts, source) : nullptr;
    return count ? *count : 0;
}

static const struct resources_row *find_resource(const struct plan *plan, struct slice name) {
    EACH (row, plan->resources)
        if (slice_equal(plan_str(plan, row->name), name))
            return row;
    return nullptr;
}

bool contract_test_local_stream(const struct plan *plan, struct slice source) {
    const struct modules_row *module = plan_module_named(plan, source);
    return module && module->live && !module->send
           && slice_starts(plan_str(plan, module->package), TEXT("local/"));
}

static bool start_allowed(struct contract_test *t, struct slice target, struct slice *error) {
    struct contract_test_streams *streams = t->streams;
    if (streams->started_at != t->now) {
        streams->started_at = t->now;
        streams->starts = 0;
    }
    if (++streams->starts <= 1000)
        return true;
    *error = format("Streams started more than 1000 times without the clock moving, the last one for {:?}. "
                    "A stream opens itself again, or two streams open each other.", target);
    return false;
}

static void update_readers(struct contract_test *t, struct subscription *sub, bool starting) {
    struct slice_list readers = core_engine_core_engine_stream_readers(t->engine, sub->id);
    if (!readers.count)
        PUSH(&readers, sub->target);
    EACH (name, readers) {
        if (slice_list_has(sub->readers, *name))
            continue;
        struct schedule *answer = fixture(t->streams, *name);
        if (!answer || (!starting && answer->used))
            continue;
        answer->used = true;
        if (!sub->schedule) {
            sub->schedule = answer;
            sub->start = t->now;
        } else if (!u32_stream_event_pair_list_equal(sub->schedule->events, answer->events)) {
            struct slice why = format("{:?} and {:?} read one call of `{}`, because they ask it the same question, "
                                      "so they get the same events. The test gives them different ones. "
                                      "Keep one `answer events` of the two, or give {:?} other arguments.",
                                      sub->schedule->resource, *name, sub->source, *name);
            PUSH(&t->result->failures, {*t->active, why});
        }
    }
    sub->readers = readers;
}

bool contract_test_stream_module_call(struct contract_test *t, const struct api_call_data_capability *call,
                                      struct slice *error) {
    if (!core_engine_core_engine_accepts_reply(t->engine, &call->capability))
        return true;
    const struct resources_row *row = find_resource(t->plan, call->target);
    if (!row || !slice_equal(plan_str(t->plan, row->source), call->source)) {
        *error = format("No resource {:?} reads the local stream `{}`", call->target, call->source);
        return false;
    }
    if (!t->streams)
        t->streams = NEW(struct contract_test_streams);
    struct contract_test_streams *streams = t->streams;
    TRY(start_allowed(t, call->target, error));
    struct subscription sub = {
        .id = call->capability.info.ticket,
        .start = t->now,
        .capability = data_capability_clone(&call->capability),
        .target = call->target,
        .source = call->source,
        .opened = true,
        .module = true,
    };
    TRY(js_value_shape_from_plan(t->plan, row->ty, &sub.shape, error));
    update_readers(t, &sub, true);
    slice_u32_map_put(&streams->counts, call->source, contract_test_stream_subscription_count(t, call->source) + 1);
    PUSH(&streams->active, sub);
    return true;
}

bool contract_test_stream_arm(struct contract_test *t, const struct test_steps_step *step, struct slice *error) {
    struct slice resource = step->answer_events.resource;
    if (!events_live_spec(&t->engine->calls.live, t->plan, resource).some) {
        const struct resources_row *row = find_resource(t->plan, resource);
        if (!row || !contract_test_local_stream(t->plan, plan_str(t->plan, row->source))) {
            *error = format("No stream resource named {:?}. Use a resource declared in event_streams or backed by a local module stream.", resource);
            return false;
        }
    }
    if (!t->streams)
        t->streams = NEW(struct contract_test_streams);
    struct schedule *schedule = BOX((struct schedule){.resource = resource, .events = step->answer_events.events});
    EACH (item, t->streams->fixtures) {
        if (slice_equal((*item)->resource, resource)) {
            *item = schedule;
            return true;
        }
    }
    PUSH(&t->streams->fixtures, schedule);
    return true;
}

static bool commands(struct contract_test *t, bool *changed, struct slice *error) {
    uint32_t first = t->engine->log.turns.count;
    struct stream_command_list batch = core_engine_core_engine_take_stream_commands(t->engine);
    for (uint32_t i = first; t->report && i < t->engine->log.turns.count; i++) {
        struct api_cause cause = t->engine->log.turns.at[i].cause;
        if (cause.kind == API_CAUSE_DELIVER)
            contract_test_delivery(t, i, TEXT("stream subscribe"), format("Stream({}, Subscribe)", cause.deliver));
    }
    *changed |= batch.count != 0;
    EACH (command, batch) {
        if (command->kind == STREAM_COMMAND_READ)
            continue;
        if (!t->streams)
            t->streams = NEW(struct contract_test_streams);
        struct contract_test_streams *streams = t->streams;
        if (command->kind == STREAM_COMMAND_STOP) {
            RETAIN(item, &streams->active, item->module || item->id != command->stop);
            continue;
        }
        if (command->kind != STREAM_COMMAND_START) {
            *error = TEXT("Unsupported stream command in a Contract test");
            return false;
        }
        uint64_t id = command->start.id;
        const struct connection *connection = u64_connection_map_get(t->engine->calls.live.open, id);
        if (!connection)
            continue;
        TRY(start_allowed(t, connection->work.target, error));
        PUSH(&streams->active, {
            .id = id, .start = t->now + command->start.wait_ms,
            .capability = data_capability_clone(&connection->work.capability),
            .target = connection->work.target,
        });
    }
    return true;
}

static double due(const struct subscription *sub) {
    if (!sub->opened)
        return sub->start;
    if (!sub->schedule || sub->next == sub->schedule->events.count)
        return INFINITY;
    uint32_t offset = sub->schedule->events.at[sub->next].first;
    return sub->start + offset;
}

double contract_test_stream_due(const struct contract_test *t, double until) {
    if (t->streams)
        EACH (sub, t->streams->active) {
            double at = due(sub);
            if (at < until)
                until = at;
        }
    return until;
}

static struct stream_turn end_stream(struct spec spec, struct slice why) {
    struct stream_turn event = {.kind = STREAM_TURN_END, .end.second = spec.on_end};
    if (why.length)
        event.end.first = (struct slice_slice_pair_option){true, {TEXT("error"), why}};
    return event;
}

static struct stream_turn take(struct subscription *sub, struct spec spec, double now) {
    const struct stream_event *event = &sub->schedule->events.at[sub->next++].second;
    if (event->kind == STREAM_EVENT_VALUE) {
        sub->tries = 0;
        return (struct stream_turn){.kind = STREAM_TURN_EVENT, .event = {event->value, spec.on_event}};
    }
    if (spec.reconnect) {
        if (now - sub->start >= 30000)
            sub->tries = 0;
        uint32_t wait = sub->tries < 5 ? 1000u << sub->tries : 30000;
        sub->tries++;
        sub->start = now + wait;
        sub->opened = false;
        return (struct stream_turn){.kind = STREAM_TURN_LOST};
    }
    return end_stream(spec, event->kind == STREAM_EVENT_ERROR ? TEXT("Stream interrupted") : (struct slice){});
}

static struct stream_turn take_module(struct subscription *sub, bool *invalid) {
    const struct stream_event *event = &sub->schedule->events.at[sub->next++].second;
    if (event->kind == STREAM_EVENT_CLOSE)
        return (struct stream_turn){.kind = STREAM_TURN_END};
    if (event->kind == STREAM_EVENT_ERROR)
        return end_stream((struct spec){}, TEXT("Stream interrupted"));
    struct plan_value value;
    struct slice error = {};
    if (!decode_from_json_text(event->value, &sub->shape, &value, &error)) {
        *invalid = true;
        return end_stream((struct spec){}, TEXT("Invalid stream value"));
    }
    return (struct stream_turn){.kind = STREAM_TURN_SAMPLE, .sample = value};
}

static struct slice sample_debug(const struct plan_value *value) {
    switch (value->kind) {
    case PLAN_VALUE_NUMBER:
        return format("Number({:?})", value->number);
    case PLAN_VALUE_BOOL:
        return format("Bool({})", value->bool_);
    case PLAN_VALUE_STR:
        return format("Str({:?})", value->str);
    case PLAN_VALUE_UNIT:
        return TEXT("Unit");
    case PLAN_VALUE_OPTION:
        return value->option ? format("Option(Some({}))", sample_debug(value->option)) : TEXT("Option(None)");
    case PLAN_VALUE_LIST:
    case PLAN_VALUE_RECORD: {
        bool list = value->kind == PLAN_VALUE_LIST;
        struct plan_value_list values = list ? value->list : value->record;
        struct slice_list parts = {};
        EACH (item, values)
            PUSH(&parts, sample_debug(item));
        return format("{}([{}])", list ? TEXT("List") : TEXT("Record"), slice_join(parts, TEXT(", ")));
    }
    }
    UNREACHABLE("stream sample");
}

static void record_stream(struct contract_test *t, uint32_t first, const struct stream_turn *turn) {
    struct api_turn_list turns = t->engine->log.turns;
    if (first >= turns.count || turns.at[first].cause.kind != API_CAUSE_DELIVER)
        return;
    struct slice label, event;
    switch (turn->kind) {
    case STREAM_TURN_OPEN:
        label = TEXT("stream open");
        event = format("Open(ActionsId({}))", turn->open);
        break;
    case STREAM_TURN_EVENT:
        label = TEXT("stream event");
        event = format("Event({:?}, ActionsId({}))", turn->event.first, turn->event.second);
        break;
    case STREAM_TURN_SAMPLE:
        label = TEXT("stream event");
        event = format("Sample({})", sample_debug(&turn->sample));
        break;
    case STREAM_TURN_JOIN:
        label = TEXT("stream latest value");
        event = TEXT("Join");
        break;
    case STREAM_TURN_LOST:
        label = TEXT("stream lost");
        event = TEXT("Lost");
        break;
    case STREAM_TURN_END: {
        struct slice_slice_pair_option why = turn->end.first;
        struct u32_option action = turn->end.second;
        label = why.some ? TEXT("stream error") : TEXT("stream close");
        struct slice failure = why.some ? format("Some(({:?}, {:?}))", why.value.first, why.value.second) : TEXT("None");
        struct slice end = action.some ? format("Some(ActionsId({}))", action.value) : TEXT("None");
        event = format("End({}, {})", failure, end);
        break;
    }
    default:
        return;
    }
    contract_test_delivery(t, first, label, format("Stream({}, {})", turns.at[first].cause.deliver, event));
}

// The test driver presents a decoded value directly to the engine. The authored
// error when the callback itself refused is the same as for an invalid value.
static bool present_stream(struct contract_test *t, struct subscription *sub, struct spec spec,
                           struct stream_turn event, bool invalid, struct slice *error) {
    uint64_t ticket = sub->capability.info.ticket;
    struct slice_list readers = sub->readers;
    if (!readers.count)
        PUSH(&readers, sub->target);
    for (;;) {
        uint32_t first = t->engine->log.turns.count;
        enum verdict result = core_engine_core_engine_stream_turn(t->engine, &sub->capability, &event);
        if (t->report)
            record_stream(t, first, &event);
        bool refused = result == VERDICT_COMMIT_REFUSED || result == VERDICT_REPLY_REFUSED;
        if (result != VERDICT_ACCEPTED && !refused) {
            *error = format("Stream {} delivery was refused ({})", sub->target,
                            session_verdict_debug(result));
            return false;
        }
        if (event.kind == STREAM_TURN_END) {
            if (!sub->module)
                events_live_stop(&t->engine->calls.live, sub->id);
            REMOVE(&t->streams->active, (uint32_t)(sub - t->streams->active.at), 1);
            break;
        }
        if (!refused)
            break;
        invalid |= result == VERDICT_REPLY_REFUSED;
        event = end_stream(spec, TEXT("Invalid stream event"));
    }
    struct slice_list reading = core_engine_core_engine_stream_readers(t->engine, ticket);
    if (invalid || reading.count) {
        EACH (name, readers)
            if (invalid || !slice_list_has(reading, *name))
                contract_test_observe_failure(t, *name, false);
    }
    return true;
}

bool contract_test_stream_turn(struct contract_test *t, bool *changed, struct slice *error) {
    core_engine_core_engine_take_cancelled(t->engine);
    if (t->before_data)
        return true;
    TRY(commands(t, changed, error));
    if (!t->streams)
        return true;
    RETAIN(item, &t->streams->active, core_engine_core_engine_accepts_reply(t->engine, &item->capability));
    struct u64_option joined = core_engine_core_engine_joined_stream(t->engine);
    struct subscription *sub = nullptr;
    double earliest = INFINITY;
    EACH (item, t->streams->active) {
        if (item->module)
            update_readers(t, item, false);
        double at = due(item);
        if (item->module && joined.some && item->id == joined.value)
            at = fmin(at, t->now);
        if (at <= t->now && at < earliest) {
            earliest = at;
            sub = item;
        }
    }
    if (!sub)
        return true;
    *changed = true;
    if (sub->module) {
        bool invalid = false;
        struct stream_turn event = joined.some && sub->id == joined.value
            ? (struct stream_turn){.kind = STREAM_TURN_JOIN}
            : take_module(sub, &invalid);
        return present_stream(t, sub, (struct spec){}, event, invalid, error);
    }
    const struct connection *connection = u64_connection_map_get(t->engine->calls.live.open, sub->id);
    if (!connection) {
        REMOVE(&t->streams->active, (uint32_t)(sub - t->streams->active.at), 1);
        return true;
    }
    // A reconnect reads the schedule in force after the wait, and only then counts as a request.
    if (!sub->opened) {
        contract_test_fetch_stream(t, connection->work);
        sub->schedule = fixture(t->streams, sub->target);
        if (sub->schedule)
            sub->schedule->used = true;
        sub->opened = true;
        sub->next = 0;
        if (!connection->spec.on_open.some)
            return true;
        struct stream_turn open = {.kind = STREAM_TURN_OPEN, .open = connection->spec.on_open.value};
        return present_stream(t, sub, connection->spec, open, false, error);
    }
    struct stream_turn event = take(sub, connection->spec, t->now);
    return present_stream(t, sub, connection->spec, event, false, error);
}

void contract_test_stream_reload(struct contract_test *t) {
    if (!t->streams)
        return;
    t->streams->active.count = 0;
    t->streams->counts = (struct slice_u32_map){};
    t->streams->starts = 0;
}

bool contract_test_stream_finish(const struct contract_test *t, struct slice *error) {
    if (t->streams)
        EACH (item, t->streams->fixtures) {
            if (!(*item)->used) {
                *error = format("No subscription took the schedule for {:?}", (*item)->resource);
                return false;
            }
        }
    return true;
}
