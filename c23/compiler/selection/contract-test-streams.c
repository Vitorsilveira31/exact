// session/src/state/streams.rs. A subscription keeps the schedule in force
// when the engine requested it. Reopening takes the latest schedule.
#include "contract-test-streams.h"
#include "contract-test-record.h"
#include "../core-engine/data/events.h"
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
    uint32_t next;
    uint32_t tries;
    bool opened;
};

LIST(schedule_list, struct schedule *);
LIST(subscription_list, struct subscription);

struct contract_test_streams {
    struct schedule_list fixtures;
    struct subscription_list active;
    double started_at;
    uint32_t starts;
};

static struct schedule *fixture(struct contract_test_streams *streams, struct slice name) {
    EACH (item, streams->fixtures)
        if (slice_equal((*item)->resource, name))
            return *item;
    return nullptr;
}

bool contract_test_stream_arm(struct contract_test *t, const struct test_steps_step *step, struct slice *error) {
    struct slice resource = step->answer_events.resource;
    if (!events_live_spec(&t->engine->calls.live, t->plan, resource).some) {
        *error = format("No stream resource named {:?}. Use a resource declared in event_streams.", resource);
        return false;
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
            RETAIN(item, &streams->active, item->id != command->stop);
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
        if (streams->started_at != t->now) {
            streams->started_at = t->now;
            streams->starts = 0;
        }
        if (++streams->starts > 1000) {
            *error = format("Streams started more than 1000 times without the clock moving, the last one for {:?}",
                            connection->work.target);
            return false;
        }
        PUSH(&streams->active, {.id = id, .start = t->now + command->start.wait_ms});
    }
    return true;
}

static double due(const struct subscription *sub) {
    if (!sub->opened)
        return sub->start;
    if (sub->next == sub->schedule->events.count)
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
static bool present_stream(struct contract_test *t, uint64_t id, struct connection connection,
                           struct stream_turn event, struct slice *error) {
    uint64_t ticket = connection.work.capability.info.ticket;
    struct slice_list readers = core_engine_core_engine_stream_readers(t->engine, ticket);
    if (!readers.count)
        PUSH(&readers, connection.work.target);
    bool invalid = false;
    for (;;) {
        uint32_t first = t->engine->log.turns.count;
        enum verdict result = core_engine_core_engine_stream_turn(t->engine, &connection.work.capability, &event);
        if (t->report)
            record_stream(t, first, &event);
        bool refused = result == VERDICT_COMMIT_REFUSED || result == VERDICT_REPLY_REFUSED;
        if (result != VERDICT_ACCEPTED && !refused) {
            *error = format("Stream {} delivery was refused ({})", connection.work.target,
                            session_verdict_debug(result));
            return false;
        }
        if (event.kind == STREAM_TURN_END) {
            events_live_stop(&t->engine->calls.live, id);
            break;
        }
        if (!refused)
            break;
        invalid |= result == VERDICT_REPLY_REFUSED;
        event = end_stream(connection.spec, TEXT("Invalid stream event"));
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
    TRY(commands(t, changed, error));
    if (!t->streams)
        return true;
    EACH (sub, t->streams->active) {
        if (due(sub) > t->now)
            continue;
        *changed = true;
        const struct connection *connection = u64_connection_map_get(t->engine->calls.live.open, sub->id);
        if (!connection) {
            REMOVE(&t->streams->active, (uint32_t)(sub - t->streams->active.at), 1);
            return true;
        }
        // A reconnect reads the schedule in force after the wait, and only then counts as a request.
        if (!sub->opened) {
            contract_test_fetch_stream(t, connection->work);
            struct slice resource = connection->work.target;
            sub->schedule = fixture(t->streams, resource);
            if (!sub->schedule)
                sub->schedule = BOX((struct schedule){.resource = resource});
            sub->schedule->used = true;
            sub->opened = true;
            sub->next = 0;
            if (!connection->spec.on_open.some)
                return true;
            struct stream_turn open = {.kind = STREAM_TURN_OPEN, .open = connection->spec.on_open.value};
            return present_stream(t, sub->id, *connection, open, error);
        }
        struct stream_turn event = take(sub, connection->spec, t->now);
        return present_stream(t, sub->id, *connection, event, error);
    }
    return true;
}

void contract_test_stream_reload(struct contract_test *t) {
    if (!t->streams)
        return;
    t->streams->active.count = 0;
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
