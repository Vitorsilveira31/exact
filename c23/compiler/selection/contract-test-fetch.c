// session/src/test_faults.rs, test_driver/fetch.rs and state/replies.rs
#include "contract-test-record.h"
#include "contract-test-calls.h"
#include "contract-test-collection-served.h"
#include "contract-test-request.h"
#include "../model/verdict.h"

struct fetch_selector {
    struct slice prefix;
    struct slice_option method;
};

struct fetch_fixture {
    struct fetch_selector selector;
    struct api_reply reply;
    struct u32_option left;
    struct slice word;
    uint32_t unmet_line;
};
LIST(fetch_fixtures, struct fetch_fixture);

struct test_response {
    uint32_t request;
    struct api_reply reply;
    bool served;
    bool script;
    uint64_t actor_request;
};
LIST(test_responses, struct test_response);

struct fetch_deferral {
    struct fetch_selector selector;
    struct test_responses pending;
    struct syntax_span unmet;
};
LIST(fetch_deferrals, struct fetch_deferral);

struct contract_test_fetch {
    struct fetch_fixtures fixtures;
    struct fetch_deferrals deferrals;
    struct test_responses opening;
    // Request assertions consume one batch. Fetch assertions see every release.
    struct api_work_data_capability_list issued;
    uint32_t batch;
};

static struct slice selector_word(struct fetch_selector s) {
    return s.method.some ? format("fetch {:?} method {}", s.prefix, s.method.value)
                         : format("fetch {:?}", s.prefix);
}

static bool same(struct fetch_selector a, struct fetch_selector b) {
    return slice_equal(a.prefix, b.prefix) && slice_option_equal(a.method, b.method);
}

static bool matches(struct fetch_selector s, const struct api_work_data_capability *request) {
    return slice_starts(request->url, s.prefix)
           && (!s.method.some || slice_equal(request->method, s.method.value));
}

static bool better(struct fetch_selector a, struct fetch_selector b) {
    if (a.prefix.length != b.prefix.length)
        return a.prefix.length > b.prefix.length;
    return a.method.some && !b.method.some;
}

static bool fixture_met(const struct fetch_fixture *rule, struct slice *error) {
    if (!rule->unmet_line)
        return true;
    *error = format("line {}: `{}` matched no release", rule->unmet_line, rule->word);
    return false;
}

static void idle_fetch(struct contract_test *t, const struct fetch_deferral *rule) {
    if (!rule->unmet.line)
        return;
    struct slice why = format("line {}: `defer {}` held no reply. Check its prefix and method, and put it before "
                              "the request. For a request made at launch, start the test with `before data`.",
                              rule->unmet.line, selector_word(rule->selector));
    PUSH(&t->result->failures, {rule->unmet, why});
}

bool contract_test_fetch_finish(struct contract_test *t, struct slice *error) {
    if (t->fetch) {
        EACH (rule, t->fetch->fixtures)
            TRY(fixture_met(rule, error));
        EACH (rule, t->fetch->deferrals)
            idle_fetch(t, rule);
    }
    return true;
}

static struct slice failure_name(enum api_failure_kind kind) {
    switch (kind) {
    case API_FAILURE_KIND_NETWORK:
        return TEXT("Network");
    case API_FAILURE_KIND_TIMEOUT:
        return TEXT("Timeout");
    case API_FAILURE_KIND_REFUSED:
        return TEXT("Refused");
    case API_FAILURE_KIND_STATUS:
        return TEXT("Status");
    case API_FAILURE_KIND_DECODE:
        return TEXT("Decode");
    }
    UNREACHABLE("fetch failure");
}

static bool arm(struct contract_test_fetch *f, const struct test_steps_step *step, struct slice *error) {
    struct fetch_fixture rule = {};
    bool pass = step->kind == TEST_STEPS_STEP_PASS_FETCH;
    if (pass) {
        rule.selector.prefix = step->pass_fetch.prefix;
    } else if (step->kind == TEST_STEPS_STEP_ANSWER_FETCH) {
        const auto answer = step->answer_fetch;
        rule.selector = (struct fetch_selector){answer.prefix, answer.method};
        rule.reply.kind = API_REPLY_RESPONSE;
        rule.reply.response.status = answer.status;
        rule.reply.response.headers = answer.headers;
        rule.reply.response.body = bytes_of_text(answer.body);
        rule.word = format("answer fetch {:?}", answer.prefix);
    } else {
        const auto fail = step->fail_fetch;
        rule.selector.prefix = fail.prefix;
        rule.reply.kind = API_REPLY_FAILED;
        static const enum api_failure_kind kinds[] = {
            [FETCH_FAILURE_TIMEOUT] = API_FAILURE_KIND_TIMEOUT,
            [FETCH_FAILURE_REFUSED] = API_FAILURE_KIND_REFUSED,
            [FETCH_FAILURE_STATUS] = API_FAILURE_KIND_STATUS,
            [FETCH_FAILURE_DECODE] = API_FAILURE_KIND_DECODE,
        };
        rule.reply.failed.kind = fail.kind.some ? kinds[fail.kind.value] : API_FAILURE_KIND_NETWORK;
        rule.left = fail.times;
        rule.unmet_line = fail.times.some ? fail.span.line : 0;
        struct builder word = {};
        put_format(&word, "fail fetch {:?}", fail.prefix);
        if (fail.kind.some)
            put_format(&word, " as {}", slice_ascii_lower(failure_name(rule.reply.failed.kind)));
        if (fail.times.some)
            put_format(&word, " times {}", fail.times.value);
        rule.word = built(&word);
    }
    for (uint32_t i = f->fixtures.count; i > 0; i--) {
        struct fetch_fixture *prior = &f->fixtures.at[i - 1];
        if (pass ? slice_equal(prior->selector.prefix, rule.selector.prefix)
                 : same(prior->selector, rule.selector)) {
            TRY(fixture_met(prior, error));
            REMOVE(&f->fixtures, i - 1, 1);
        }
    }
    if (!pass)
        PUSH(&f->fixtures, rule);
    return true;
}

static bool accepts(struct contract_test *t, const struct test_response *response) {
    if (response->actor_request)
        return contract_test_actor_waiting(t, response->actor_request);
    const struct data_capability *cap = &t->fetch->issued.at[response->request].capability;
    return response->served ? t->collection->served->ticket == cap->info.ticket
                            : core_engine_core_engine_accepts_reply(t->engine, cap);
}

static bool hold_response(struct contract_test_fetch *f, struct test_response response) {
    const struct api_work_data_capability *request = &f->issued.at[response.request];
    struct fetch_deferral *best = nullptr;
    EACH (d, f->deferrals)
        if (matches(d->selector, request) && (!best || better(d->selector, best->selector)))
            best = d;
    if (!best)
        return false;
    best->unmet = (struct syntax_span){};
    PUSH(&best->pending, response);
    return true;
}

static bool respond(struct contract_test *t, struct test_response response, bool releasing,
                    struct slice *error) {
    const struct api_work_data_capability *request = &t->fetch->issued.at[response.request];
    const struct data_capability *cap = &request->capability;
    if (!accepts(t, &response))
        return true;
    if (!releasing && hold_response(t->fetch, response)) {
        if (!response.script && !response.served)
            contract_test_record_hit(t, request, &response.reply);
        return true;
    }
    if (response.actor_request) {
        contract_test_script_actor_release(t, response.actor_request, &response.reply);
        return true;
    }
    if (response.script)
        return contract_test_script_release(t, cap, &response.reply, error);
    struct slice failure = response.reply.kind == API_REPLY_FAILED
        ? failure_name(response.reply.failed.kind) : (struct slice){};
    if (response.served) {
        uint32_t first = t->engine->log.turns.count;
        TRY(contract_test_served_deliver(t, cap->info.ticket, &response.reply, error));
        contract_test_record_hit(t, request, &response.reply);
        contract_test_response(t, first, cap->info.ticket, &response.reply, failure);
        return true;
    }
    bool arranged = response.reply.kind == API_REPLY_FAILED
                    || (response.reply.kind == API_REPLY_RESPONSE
                        && (response.reply.response.status < 200 || response.reply.response.status >= 300));
    struct test_send_reply ready = {.work = *request, .reply = response.reply,
                                    .failure = failure, .arranged = arranged};
    TRY(contract_test_send_reply(t, ready, releasing, error));
    if (!releasing)
        contract_test_record_hit(t, request, &response.reply);
    return true;
}

static bool defer(struct contract_test *t, const struct test_steps_step *step, struct slice *error) {
    struct contract_test_fetch *f = t->fetch;
    bool adding = step->kind == TEST_STEPS_STEP_DEFER_FETCH;
    struct fetch_selector s = adding
        ? (struct fetch_selector){step->defer_fetch.prefix, step->defer_fetch.method}
        : (struct fetch_selector){step->release_fetch.prefix, step->release_fetch.method};
    struct slice word = selector_word(s);
    for (uint32_t i = 0; i < f->deferrals.count; i++) {
        struct fetch_deferral *d = &f->deferrals.at[i];
        if (!same(d->selector, s))
            continue;
        if (adding) {
            *error = format("Already deferring `{}`. Use `release {}` first.", word, word);
            return false;
        }
        RETAIN(r, &d->pending, accepts(t, r));
        struct u32_option times = step->release_fetch.times;
        uint32_t count = times.some ? times.value : d->pending.count;
        if (count > d->pending.count) {
            *error = format("`release {} times {}` found {} pending", word, count, d->pending.count);
            return false;
        }
        for (uint32_t n = 0; n < count; n++)
            TRY(respond(t, d->pending.at[n], true, error));
        if (times.some) {
            REMOVE(&d->pending, 0, count);
        } else {
            idle_fetch(t, d);
            REMOVE(&f->deferrals, i, 1);
        }
        return true;
    }
    if (!adding) {
        *error = format("No deferral for `{}`. Use `defer {}` first.", word, word);
        return false;
    }
    PUSH(&f->deferrals, {.selector = s, .unmet = step->defer_fetch.span});
    return true;
}

// As in session/src/state/replies.rs, a missing credential stops a release
// before a test response can consume it. The runner never reads host secrets.
static struct slice unsigned_request(struct contract_test *t, struct slice_slice_pair_list headers) {
    EACH (header, headers) {
        if (!slice_contains(header->second, TEXT("\1")))
            continue;
        struct state_state *state = mounted_state_as_mut(&t->engine->session.value.state);
        struct book *book = state ? state->data : nullptr;
        struct slice_option seal = book ? book->account_seal(book->self) : (struct slice_option){};
        struct slice_list parts = slice_split(header->second, TEXT("\1"));
        struct slice name;
        if (!seal.some || parts.count < 3 || !slice_strip_prefix(parts.at[1], seal.value, &name) || !name.length)
            return format("the header `{}` carries a credential handle this session did not seal, "
                          "so nothing was sent", header->first);
        return format("the kept secret `{}` its header `{}` names is absent, so nothing was sent", name, header->first);
    }
    return (struct slice){};
}

static struct fetch_fixture *take_fixture(struct contract_test_fetch *f,
                                          const struct api_work_data_capability *request,
                                          bool *answers, struct api_reply *reply) {
    struct fetch_fixture *best = nullptr;
    EACH (rule, f->fixtures) {
        *answers |= rule->reply.kind == API_REPLY_RESPONSE;
        if (rule->left.some && !rule->left.value)
            continue;
        if (matches(rule->selector, request) && (!best || better(rule->selector, best->selector)))
            best = rule;
    }
    if (!best)
        return nullptr;
    *reply = api_reply_clone(&best->reply);
    if (reply->kind == API_REPLY_FAILED) {
        enum api_failure_kind kind = reply->failed.kind;
        reply->failed.message = kind == API_FAILURE_KIND_NETWORK
            ? format("fetch failed (driver fault): {}", request->url)
            : format("the verification world returned {} for {}", failure_name(kind), request->url);
    }
    if (best->left.some)
        best->left.value--;
    best->unmet_line = 0;
    return best;
}

static struct slice missing_reply(const struct api_work_data_capability *request) {
    return format("No reply for {} {}. Add `answer fetch` or `fail fetch`.", request->method, request->url);
}

void contract_test_script_fetch(struct contract_test *t, struct api_work_data_capability work,
                                uint64_t actor_request, struct api_reply *reply,
                                bool *matched, bool *held) {
    *matched = false;
    *held = false;
    if (!t->fetch)
        t->fetch = NEW(struct contract_test_fetch);
    struct slice why = unsigned_request(t, work.headers);
    if (why.length) {
        *reply = (struct api_reply){.kind = API_REPLY_FAILED,
                                    .failed = {.kind = API_FAILURE_KIND_REFUSED, .message = why}};
        return;
    }
    struct contract_test_fetch *f = t->fetch;
    PUSH(&f->issued, work);
    bool answers = false;
    if (!take_fixture(f, &work, &answers, reply)) {
        why = missing_reply(&work);
        PUSH(&t->result->failures, {*t->active, why});
        *reply = (struct api_reply){.kind = API_REPLY_FAILED,
                                    .failed = {.kind = API_FAILURE_KIND_NETWORK, .message = why}};
        return;
    }
    if (reply->kind == API_REPLY_FAILED
        && (reply->failed.kind == API_FAILURE_KIND_STATUS || reply->failed.kind == API_FAILURE_KIND_DECODE)) {
        why = format("app.ts reads the response to {} {} itself, so `fail fetch` cannot fail it "
                     "`as {}`. Give the response with `answer fetch`.",
                     work.method, work.url, slice_ascii_lower(failure_name(reply->failed.kind)));
        PUSH(&t->result->failures, {*t->active, why});
    }
    *matched = true;
    contract_test_record_hit(t, &work, reply);
    struct test_response response = {.request = f->issued.count - 1, .reply = *reply, .script = true,
                                     .actor_request = actor_request};
    if (t->before_data || (actor_request && t->burst)) {
        PUSH(&f->opening, response);
        *held = true;
    } else {
        *held = hold_response(f, response);
    }
}

static bool observe(struct contract_test *t, const struct api_work_data_capability *request, bool served,
                    struct slice *error) {
    struct slice why = unsigned_request(t, request->headers);
    if (why.length) {
        if (!core_engine_core_engine_accepts_reply(t->engine, &request->capability))
            return true;
        struct api_reply reply = {.kind = API_REPLY_FAILED,
                                  .failed = {.kind = API_FAILURE_KIND_REFUSED, .message = why}};
        uint32_t first = t->engine->log.turns.count;
        enum verdict verdict = core_engine_core_engine_deliver(t->engine, &request->capability, reply);
        contract_test_observe_delivery(t, request->target, verdict, true);
        if (!verdict_delivered(verdict) && verdict != VERDICT_DELAYED) {
            *error = format("the door refused the test reply: {}", session_verdict_debug(verdict));
            return false;
        }
        contract_test_delivery(t, first, format("failed Refused {:?}", why),
            format("Deliver({}, Some(Failed {{ kind: Refused, message: {:?} }}))", request->capability.info.ticket, why));
        return true;
    }
    struct contract_test_fetch *f = t->fetch;
    uint32_t index = f->issued.count;
    PUSH(&f->issued, *request);
    if (!served && !core_engine_core_engine_accepts_reply(t->engine, &request->capability))
        return true;
    struct test_response response = {.request = index, .served = served};
    bool answers = false;
    struct fetch_fixture *best = take_fixture(f, request, &answers, &response.reply);
    if (!best) {
        if (!answers)
            return true;
        *error = missing_reply(request);
        return false;
    }
    if (t->burst || (t->before_data && response.reply.kind == API_REPLY_RESPONSE)) {
        PUSH(&f->opening, response);
    } else if (!respond(t, response, false, error)) {
        *error = format("{}: {}", best->word, *error);
        return false;
    }
    return true;
}

bool contract_test_fetch_pump(struct contract_test *t, struct api_work_data_capability_list work,
                              bool *changed, struct slice *error) {
    if (!t->fetch && !work.count)
        return true;
    if (!t->fetch)
        t->fetch = NEW(struct contract_test_fetch);
    *changed |= work.count != 0;
    if (!t->before_data) {
        struct test_responses ready = TAKE(&t->fetch->opening);
        *changed |= ready.count != 0;
        EACH (response, ready)
            TRY(respond(t, *response, false, error));
    }
    EACH (request, work)
        TRY(observe(t, request, false, error));
    return true;
}

bool contract_test_served_fetch(struct contract_test *t, struct api_work_data_capability work, struct slice *error) {
    if (!t->fetch)
        t->fetch = NEW(struct contract_test_fetch);
    return observe(t, &work, true, error);
}

// The stream schedule owns the reply. Its HTTP request still counts.
void contract_test_fetch_stream(struct contract_test *t, struct api_work_data_capability request) {
    if (!t->fetch)
        t->fetch = NEW(struct contract_test_fetch);
    PUSH(&t->fetch->issued, request);
}

void contract_test_fetch_reload(struct contract_test *t) {
    if (!t->fetch)
        return;
    t->fetch->opening.count = 0;
    EACH (rule, t->fetch->deferrals)
        idle_fetch(t, rule);
    t->fetch->deferrals.count = 0;
    contract_test_fetch_input(t);
}

void contract_test_fetch_input(struct contract_test *t) {
    if (t->fetch)
        t->fetch->batch = t->fetch->issued.count;
}

static struct slice issued_text(struct api_work_data_capability_list issued) {
    if (!issued.count)
        return TEXT("no HTTP requests");
    struct slice_list labels = {};
    EACH (request, issued) {
        struct slice body = lossy_utf8((const char *)request->body.at, request->body.count);
        PUSH(&labels, slice_trim_end(format("{} {} {}", request->method, request->url, body)));
    }
    return slice_join(labels, TEXT(", "));
}

static struct slice unsent(const struct contract_test *t) {
    struct slice_list lines = slice_lines(t->failed_script_message);
    return lines.count ? format(". The last failed app call: {}{}", lines.at[0],
                                contract_test_import_fetch(t->failed_script_message)) : (struct slice){};
}

static bool check_requests(struct contract_test *t, const struct test_steps_step *step,
                           struct slice *error) {
    struct contract_test_fetch *f = t->fetch;
    struct api_work_data_capability_list issued = SUBLIST(f->issued, f->batch, f->issued.count);
    f->batch = f->issued.count;
    struct slice wanted = TEXT("no HTTP requests");
    struct slice hint = {};
    if (step->kind == TEST_STEPS_STEP_EXPECT_NO_REQUESTS) {
        if (!issued.count)
            return true;
    } else {
        const auto expect = step->expect_request;
        struct json expected = {};
        bool unsupported = false;
        if (expect.body.some && !contract_test_request_body(expect.body.value, &expected, &unsupported, error)) {
            *error = format("expected JSON body: {}", *error);
            return false;
        }
        if (!issued.count)
            hint = unsent(t);
        if (issued.count == 1 && slice_equal(issued.at[0].method, expect.method)
            && slice_equal(issued.at[0].url, expect.url)) {
            struct u8_list bytes = issued.at[0].body;
            if (!bytes.count) {
                if (!expect.body.some || expected.kind == JSON_NULL)
                    return true;
            } else if (!expect.body.some) {
                hint = TEXT(" (request carried a JSON body; include the expected body after the URL)");
            } else {
                struct json actual = {};
                struct slice body = text_of_bytes(bytes);
                if (contract_test_request_body(body, &actual, &unsupported, error) && json_equal(actual, expected))
                    return true;
                if (unsupported)
                    return false;
            }
        }
        wanted = expect.body.some ? format("exactly one {} {} {}", expect.method, expect.url, expect.body.value)
                                  : format("exactly one {} {}", expect.method, expect.url);
    }
    *error = format("expected {}, released {}{}", wanted, issued_text(issued), hint);
    return false;
}

static bool check_fetch(const struct contract_test *t, struct fetch_assertion assertion,
                        struct slice *error) {
    struct fetch_selector s = {assertion.prefix, assertion.method};
    uint32_t count = 0;
    const struct api_work_data_capability *last = nullptr;
    EACH (request, t->fetch->issued) {
        if (matches(s, request)) {
            count++;
            last = request;
        }
    }
    if (assertion.check.kind == FETCH_CHECK_TIMES) {
        if (count == assertion.check.times)
            return true;
        *error = format("{} expected {}, got {}{}", selector_word(s), assertion.check.times, count,
                        count < assertion.check.times ? unsent(t) : (struct slice){});
        return false;
    }
    if (!last) {
        *error = format("no matching {}{}", selector_word(s), unsent(t));
        return false;
    }
    struct slice name = assertion.check.has_header;
    EACH (header, last->headers)
        if (slice_equal_ignore_case(header->first, name))
            return true;
    *error = format("last {} missing header {:?}", selector_word(s), name);
    return false;
}

bool contract_test_fetch_step(struct contract_test *t, const struct test_steps_step *step, struct slice *error) {
    if (!t->fetch)
        t->fetch = NEW(struct contract_test_fetch);
    switch (step->kind) {
    case TEST_STEPS_STEP_ANSWER_FETCH:
    case TEST_STEPS_STEP_FAIL_FETCH:
    case TEST_STEPS_STEP_PASS_FETCH:
        return arm(t->fetch, step, error);
    case TEST_STEPS_STEP_DEFER_FETCH:
    case TEST_STEPS_STEP_RELEASE_FETCH:
        return defer(t, step, error);
    case TEST_STEPS_STEP_EXPECT_FETCH:
        return check_fetch(t, step->expect_fetch.assertion, error);
    case TEST_STEPS_STEP_EXPECT_NO_REQUESTS:
    case TEST_STEPS_STEP_EXPECT_REQUEST:
        return check_requests(t, step, error);
    default:
        UNREACHABLE("contract test fetch step");
    }
}
