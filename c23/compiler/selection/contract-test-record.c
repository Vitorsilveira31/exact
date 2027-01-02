// session/src/{state,record}.rs. Replay identity excludes the arrival timestamp.
#include "contract-test-record.h"
#include "../core-engine/development-state.h"
#include "../core-plan/state/failure-read.h"

struct test_record {
    struct u64_slice_map labels;
    struct u64_slice_map replies;
    struct slice_list between;
    struct json_list injected;
};

static struct test_record *record(struct contract_test *t) {
    if (!t->record)
        t->record = NEW(struct test_record);
    return t->record;
}

void contract_test_between(struct contract_test *t, struct slice operation) {
    if (t->report)
        PUSH(&record(t)->between, format("({}, {})", t->engine->log.turns.count, operation));
}

void contract_test_delivery(struct contract_test *t, uint32_t first, struct slice input, struct slice replay) {
    if (!t->report)
        return;
    struct api_turn_list turns = t->engine->log.turns;
    if (first >= turns.count || turns.at[first].cause.kind != API_CAUSE_DELIVER)
        return;
    struct test_record *r = record(t);
    u64_slice_map_put(&r->labels, first, input);
    if (replay.length)
        u64_slice_map_put(&r->replies, first, replay);
}

struct slice contract_test_failure_debug(const struct api_reply *reply, struct slice kind) {
    if (reply->kind == API_REPLY_FAILED)
        return format("Failed {{ kind: {}, message: {:?} }}", kind, reply->failed.message);
    struct api_call_failure failure = reply->called.error;
    struct slice code = failure.source_code.some ? format("Some({:?})", failure.source_code.value) : TEXT("None");
    return format("Called(Err(CallFailure {{ kind: {}, message: {:?}, source_code: {} }}))",
                  kind, failure.message, code);
}

void contract_test_injected(struct contract_test *t, uint32_t first, uint64_t ticket,
                            const struct api_reply *reply, struct slice failure) {
    if (!t->report)
        return;
    struct json value;
    struct slice label, debug;
    if (reply->kind == API_REPLY_RESPONSE) {
        const auto response = reply->response;
        struct json_list headers = {}, body = {};
        struct builder pairs = {}, bytes = {};
        EACH (pair, response.headers) {
            if (headers.count)
                put(&pairs, TEXT(", "));
            put_format(&pairs, "({:?}, {:?})", pair->first, pair->second);
            struct json_list fields = {};
            PUSH(&fields, json_text(pair->first));
            PUSH(&fields, json_text(pair->second));
            PUSH(&headers, json_array(fields));
        }
        EACH (byte, response.body) {
            if (body.count)
                put(&bytes, TEXT(", "));
            put_format(&bytes, "{}", (unsigned)*byte);
            PUSH(&body, json_u64(*byte));
        }
        struct json details = OBJECT({TEXT("status"), json_u64(response.status)},
                                     {TEXT("headers"), json_array(headers)},
                                     {TEXT("body"), json_array(body)});
        value = OBJECT({TEXT("Response"), details});
        label = format("response {}", response.status);
        debug = format("Response {{ status: {}, headers: [{}], body: [{}] }}", response.status,
                       built(&pairs), built(&bytes));
    } else {
        struct json details = OBJECT({TEXT("kind"), json_text(failure)},
                                     {TEXT("message"), json_text(reply->failed.message)});
        value = OBJECT({TEXT("Failed"), details});
        label = format("failed {} {:?}", failure, reply->failed.message);
        debug = contract_test_failure_debug(reply, failure);
    }
    PUSH(&record(t)->injected, OBJECT({TEXT("ticket"), json_u64(ticket)}, {TEXT("reply"), value}));
    contract_test_delivery(t, first, label, format("Deliver({}, Some({}))", ticket, debug));
}

void contract_test_called(struct contract_test *t, uint32_t first, uint64_t ticket, const struct api_reply *reply,
                          struct slice kind, bool injected) {
    if (!t->report)
        return;
    struct json result;
    struct slice label, debug;
    if (reply->called.ok) {
        struct json_list bytes = {};
        struct builder values = {};
        EACH (byte, reply->called.value) {
            if (bytes.count)
                put(&values, TEXT(", "));
            put_format(&values, "{}", (unsigned)*byte);
            PUSH(&bytes, json_u64(*byte));
        }
        result = OBJECT({TEXT("Ok"), json_array(bytes)});
        label = TEXT("called");
        debug = format("Called(Ok([{}]))", built(&values));
    } else {
        struct api_call_failure failure = reply->called.error;
        struct json details = OBJECT({TEXT("kind"), json_text(kind)}, {TEXT("message"), json_text(failure.message)});
        if (failure.source_code.some)
            json_set(&details, TEXT("source_code"), json_text(failure.source_code.value));
        result = OBJECT({TEXT("Err"), details});
        label = format("failed {} {:?}", kind, failure.message);
        debug = contract_test_failure_debug(reply, kind);
    }
    if (injected) {
        struct json value = OBJECT({TEXT("Called"), result});
        PUSH(&record(t)->injected, OBJECT({TEXT("ticket"), json_u64(ticket)}, {TEXT("reply"), value}));
    }
    contract_test_delivery(t, first, label, format("Deliver({}, Some({}))", ticket, debug));
}

static uint64_t digest(uint64_t prefix, struct slice text) {
    uint64_t hash = prefix ? prefix : 0xcbf29ce484222325ULL;
    for (size_t i = 0; i < text.length; i++)
        hash = (hash ^ (uint8_t)text.at[i]) * 0x100000001b3ULL;
    return hash;
}

static struct slice target(const struct development_detail *d, uint32_t node) {
    return d && d->target.some ? d->target.value : format("node {}", node);
}

static struct slice event_input(const struct api_event *e, const struct development_detail *d,
                                struct slice *debug) {
    switch (e->kind) {
    case API_EVENT_BACK:
        *debug = TEXT("Event(Back)");
        return TEXT("back");
    case API_EVENT_REVEAL:
        *debug = format("Event(Reveal {{ node: {} }})", e->reveal.node);
        return format("reveal {}", target(d, e->reveal.node));
    case API_EVENT_TOUCH: {
        const struct touch *touch = &e->touch;
        struct slice phase = touch->phase == TOUCH_PHASE_DOWN ? TEXT("Down")
                             : touch->phase == TOUCH_PHASE_MOVE ? TEXT("Move") : TEXT("Up");
        struct slice offset = format("[{:?}, {:?}]", touch->offset.at[0], touch->offset.at[1]);
        *debug = format("Event(Touch(Touch {{ node: {}, mount: {}, phase: {}, offset: {}, client: [{:?}, {:?}] }}))",
                        touch->node, touch->mount, phase, offset, touch->client.at[0], touch->client.at[1]);
        return format("touch {} {} {}", phase, target(d, touch->node), offset);
    }
    case API_EVENT_PRESS:
        *debug = format("Event(Press {{ node: {} }})", e->press.node);
        return format("press {}", target(d, e->press.node));
    case API_EVENT_ENTER:
        *debug = format("Event(Enter {{ node: {} }})", e->enter.node);
        return format("enter {}", target(d, e->enter.node));
    case API_EVENT_CONTEXT_MENU:
        *debug = format("Event(ContextMenu {{ node: {} }})", e->context_menu.node);
        return format("contextmenu {}", target(d, e->context_menu.node));
    case API_EVENT_KEY:
        *debug = format("Event(Key {{ node: {}, key: {:?} }})", e->key.node, e->key.key);
        return format("key {} {}", target(d, e->key.node), json_print(json_text(e->key.key)));
    case API_EVENT_TEXT:
    case API_EVENT_PASTE: {
        bool paste = e->kind == API_EVENT_PASTE;
        bool secure = d && d->secure_input;
        uint32_t node = paste ? e->paste.node : e->text.node;
        struct slice text = secure ? TEXT("•••") : paste ? e->paste.text : e->text.text;
        *debug = secure ? TEXT("SecureInput") : format("Event({} {{ node: {}, text: {:?} }})",
                                                       paste ? TEXT("Paste") : TEXT("Text"), node, text);
        return format("type {} {}{}", target(d, node), paste ? TEXT("paste ") : TEXT(""),
                      json_print(json_text(text)));
    }
    case API_EVENT_CLOCK: {
        struct f64_option by = e->clock.by_ms;
        *debug = by.some ? format("Event(Clock {{ by_ms: Some({:?}) }})", by.value)
                         : TEXT("Event(Clock { by_ms: None })");
        return by.some ? format("clock +{}", by.value) : TEXT("clock +settle");
    }
    case API_EVENT_KEYBOARD_HEIGHT: {
        struct f32_option height = e->keyboard_height.points;
        *debug = height.some ? format("Event(KeyboardHeight {{ points: Some({:?}) }})", height.value)
                             : TEXT("Event(KeyboardHeight { points: None })");
        return height.some ? format("keyboard height {}", height.value) : TEXT("keyboard height clear");
    }
    default:
        return (struct slice){};
    }
}

static struct slice turn_input(const struct contract_test *t, uint32_t i, const struct api_turn *turn,
                               struct slice *debug) {
    const struct api_cause *cause = &turn->cause;
    switch (cause->kind) {
    case API_CAUSE_OPEN:
        *debug = format("Open({:?})", cause->open);
        return format("open {}", cause->open);
    case API_CAUSE_EVENT: {
        const struct development_detail *d = t->engine->inspect.dev
            ? u64_development_detail_map_get(t->engine->inspect.dev->details, turn->index) : nullptr;
        return event_input(&cause->event, d, debug);
    }
    case API_CAUSE_DELIVER: {
        const struct slice *label = t->record ? u64_slice_map_get(t->record->labels, i) : nullptr;
        const struct slice *reply = t->record ? u64_slice_map_get(t->record->replies, i) : nullptr;
        if (reply)
            *debug = *reply;
        return format("deliver {} {}", cause->deliver, label ? *label : TEXT("reply absent"));
    }
    case API_CAUSE_EDIT:
        *debug = TEXT("Edit");
        return format("edit {}", cause->edit);
    default:
        return (struct slice){};
    }
}

// A later delivery can clear the same target before the next assertion.
void contract_test_observe_delivery(struct contract_test *t, struct slice target,
                                    enum verdict verdict, bool arranged) {
    if (!t->engine->session.some || (verdict != VERDICT_ACCEPTED && verdict != VERDICT_REPLY_REFUSED))
        return;
    struct failure_target_slice_pair_option failure =
        state_session_target_failure(&t->engine->session.value, target);
    if (!failure.some)
        return;
    bool send = failure.value.first.kind == FAILURE_TARGET_MUTATION;
    if (send)
        slice_set_add(&t->refused_sends, target);
    if (arranged)
        return;
    struct slice message = failure.value.second;
    if (slice_contains(message, TEXT("the answer does not fit its type")))
        PUSH(&t->result->unusable, message);
    PUSH(&t->pending_failures, format("{} {} failed: {}", send ? TEXT("send") : TEXT("resource"),
                                      target, message));
}

void contract_test_observe_refusals(struct contract_test *t) {
    if (!t->engine || !t->engine->inspect.dev)
        return;
    struct api_turn_list turns = t->engine->log.turns;
    for (uint32_t i = t->failure_turn; i < turns.count; i++) {
        const struct api_turn *turn = &turns.at[i];
        if (turn->verdict != VERDICT_COMMIT_REFUSED && turn->verdict != VERDICT_REPLY_REFUSED)
            continue;
        const struct development_detail *detail =
            u64_development_detail_map_get(t->engine->inspect.dev->details, turn->index);
        if (!detail || !detail->refusal.some)
            continue;
        struct slice cause = detail->refusal.value;
        if (turn->cause.kind == API_CAUSE_DELIVER)
            PUSH(&t->result->unusable, cause);
        struct slice debug = {};
        struct slice input = turn_input(t, i, turn, &debug);
        struct slice commit = turn->verdict == VERDICT_COMMIT_REFUSED
            ? format("commit refused: {}; nothing changed", cause)
            : format("reply refused as invalid: {}. Request settled as failed", cause);
        PUSH(&t->pending_failures, format("turn {} (`{}`): {}", turn->index, input, commit));
    }
    t->failure_turn = turns.count;
}

void contract_test_record(struct contract_test *t, struct contract_test_result *result) {
    if (!t->engine)
        return;
    contract_test_observe_refusals(t);
    t->failure_turn = 0;
    if (!t->report)
        return;
    uint64_t hash = 0, moved = 0;
    bool complete = true;
    struct api_turn_list turns = t->engine->log.turns;
    for (uint32_t i = 0; i < turns.count; i++) {
        const struct api_turn *turn = &turns.at[i];
        struct slice debug = {};
        struct slice input = turn_input(t, i, turn, &debug);
        if (input.length) {
            PUSH(&result->inputs, input);
            const struct development_detail *detail =
                t->engine->inspect.dev
                    ? u64_development_detail_map_get(t->engine->inspect.dev->details, turn->index)
                    : nullptr;
            PUSH(&result->handler_actions,
                 detail && detail->handler.some ? detail->handler.value : (struct slice){});
            PUSH(&result->skipped_actions, detail && detail->skipped_action);
        }
        if (turn->verdict == VERDICT_COMMIT_REFUSED && turn->cause.kind == API_CAUSE_EVENT
            && turn->cause.event.kind != API_EVENT_CLOCK)
            continue;
        complete &= debug.length != 0;
        hash = digest(hash, debug);
        moved++;
    }
    if (t->record) {
        EACH (op, t->record->between)
            hash = digest(hash, *op);
        EACH (hit, t->record->injected)
            PUSH(&result->injected, *hit);
        t->record = nullptr;
    }
    result->checkpoint = complete && t->engine->inspect.dev
        ? format("{}.{:016x}", moved, hash) : (struct slice){};
}
