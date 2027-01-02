// session/src/test_faults.rs and state/replies.rs
#include "contract-test-calls.h"
#include "contract-test-record.h"
#include "contract-test-streams.h"
#include "script-module.h"
#include "script-values.h"
#include "script-worker.h"
#include "verify/verify_process.h"
#include "../base/file.h"
#include "../driver/driver.h"
#include "../core-engine/data/events.h"
#include "../js-value/js-value.h"
#include "../model/verdict.h"

struct call_rule {
    struct api_reply reply;
    struct u32_option left;
    struct syntax_span unmet;
    struct slice word;
};

struct call_deferral {
    struct test_send_replies held;
    struct syntax_span unmet;
};

MAP(call_rules, struct slice, struct call_rule, slice_order);
MAP(call_deferrals, struct slice, struct call_deferral, slice_order);

struct script_run {
    struct script_worker *worker;
    struct api_call_data_capability call;
    struct slice_list failures;
    bool last_refused, ready;
    struct api_reply response;
};

struct actor_call {
    uint64_t id, epoch;
    struct api_call_data_capability call;
};
LIST(actor_calls, struct actor_call);

struct actor_request {
    uint64_t id, vm_id, cause_id;
    struct api_work_data_capability cause;
    bool *any_refused;
};
LIST(actor_requests, struct actor_request);

struct script_job {
    uint64_t request;
    union {
        struct api_call_data_capability call;
        struct api_reply reply;
    };
};
LIST(script_jobs, struct script_job);

struct contract_test_actor {
    struct script_js *runtime;
    struct slice_list sources;
    struct actor_calls calls;
    struct actor_requests requests;
    uint64_t next_call, next_request, epoch;
};

struct test_calls {
    struct script_run active;
    struct script_jobs waiting;
    struct process_context *process;
    struct call_rules rules;
    struct call_deferrals deferred;
    struct test_send_replies opening;
    struct contract_test_actor actor;
};

static struct slice account_default(struct slice name) {
    if (slice_is(name, "exactAccount"))
        return TEXT("{\"state\":\"signed-out\",\"subject\":\"\",\"error\":\"\"}");
    if (slice_is(name, "exactSignIn"))
        return TEXT("{\"ok\":false,\"code\":\"cancelled\",\"message\":\"Offline test\",\"retryable\":false}");
    if (slice_is(name, "exactSignOut"))
        return TEXT("{\"ok\":true,\"code\":\"\",\"message\":\"\"}");
    return (struct slice){};
}

static const struct sources_row *source(const struct plan *plan, struct slice name) {
    EACH (row, plan->sources)
        if (slice_equal(plan_str(plan, row->name), name))
            return row;
    return nullptr;
}

// A separate source wins over an exported alias. Two modules with the
// same exported name require the unambiguous names used by the plan.
static struct slice planned(const struct plan *plan, struct slice name) {
    if (source(plan, name))
        return name;
    if (slice_is(name, "share") && source(plan, SHARE_SEND))
        return SHARE_SEND;
    struct slice alias = {};
    EACH (m, plan->modules) {
        if (!slice_equal(plan_str(plan, m->declared), name))
            continue;
        struct slice next = plan_str(plan, plan_source(plan, m->source)->name);
        if (alias.length && !slice_equal(alias, next))
            return name;
        alias = next;
    }
    return alias.length ? alias : name;
}

static struct slice exported(const struct plan *plan, struct slice name) {
    if (slice_equal(name, SHARE_SEND) && !source(plan, TEXT("share")))
        return TEXT("share");
    EACH (m, plan->modules) {
        struct slice alias = plan_str(plan, m->declared);
        if (slice_equal(plan_str(plan, plan_source(plan, m->source)->name), name)
            && slice_equal(planned(plan, alias), name))
            return alias;
    }
    return name;
}

static struct slice_list declared(const struct plan *plan) {
    struct slice_list names = queries_app_source_names(plan);
    EACH (m, plan->modules) {
        struct slice package = plan_str(plan, m->package);
        if (!m->live && (slice_starts(package, TEXT("local/"))
                         || (m->send && slice_starts(package, TEXT("@exact/")))))
            PUSH(&names, plan_str(plan, plan_source(plan, m->source)->name));
    }
    EACH (row, plan->sources) {
        struct slice name = plan_str(plan, row->name);
        if (account_default(name).length || slice_equal(name, SHARE_SEND))
            PUSH(&names, name);
    }
    return names;
}

bool contract_test_check_calls(const struct plan *plan, struct test_steps_step_list steps, struct slice *error) {
    EACH (step, steps) {
        struct slice word, name;
        switch (step->kind) {
        case TEST_STEPS_STEP_ANSWER_CALL:
            word = TEXT("answer call");
            name = step->answer_call.source;
            if (slice_is(name, "exactActivities")) {
                bool declared = false;
                struct host_facts facts = {.activities_json = {true, step->answer_call.body}};
                EACH (resource, plan->resources) {
                    if (!slice_equal(plan_str(plan, resource->source), name))
                        continue;
                    declared = true;
                    if (!host_facts_project_activities(plan, resource->ty, &facts).some) {
                        struct syntax_span span = step->answer_call.span;
                        *error = format("{}:{}: answer source {:?} needs every field that the app declares "
                                        "except `linked`, with its type", span.line, span.col, name);
                        return false;
                    }
                }
                if (declared)
                    continue;
            }
            break;
        case TEST_STEPS_STEP_FAIL_CALL:
            word = TEXT("fail call");
            name = step->fail_call.source;
            break;
        case TEST_STEPS_STEP_DEFER_CALL:
            word = TEXT("defer call");
            name = step->defer_call.source;
            break;
        case TEST_STEPS_STEP_RELEASE_CALL:
            word = TEXT("release call");
            name = step->release_call.source;
            break;
        default:
            continue;
        }
        struct slice_list names = declared(plan);
        if (slice_list_has(names, planned(plan, name)))
            continue;
        EACH (item, names)
            *item = exported(plan, *item);
        struct syntax_span span = test_steps_step_span(step);
        struct slice list = names.count ? slice_join(names, TEXT(", ")) : TEXT("none");
        *error = format("{}:{}: {} names undeclared app source {:?}; declared app sources: {}",
                        span.line, span.col, word, name, list);
        return false;
    }
    return true;
}

static bool answer_json(const struct plan *plan, struct slice name, struct slice json,
                        struct api_reply *reply, struct slice *error) {
    const struct sources_row *row = source(plan, name);
    if (!row) {
        *error = format("No source declared for {}", name);
        return false;
    }
    struct js_value_shape shape;
    struct plan_value value;
    TRY(js_value_shape_from_plan(plan, row->ty, &shape, error));
    TRY(decode_from_json_text(json, &shape, &value, error));
    *reply = (struct api_reply){.kind = API_REPLY_CALLED, .called = {.ok = true, .value = plan_value_to_bytes(&value)}};
    return true;
}

static struct slice call_kind(enum api_call_failure_kind kind) {
    switch (kind) {
    case API_CALL_FAILURE_KIND_UNKNOWN_SOURCE:
        return TEXT("UnknownSource");
    case API_CALL_FAILURE_KIND_BAD_ARGUMENTS:
        return TEXT("BadArguments");
    case API_CALL_FAILURE_KIND_UNAVAILABLE:
        return TEXT("Unavailable");
    }
    UNREACHABLE("test call failure");
}

static void unmet(struct contract_test *t, const struct call_rule *rule) {
    if (rule && rule->unmet.line)
        PUSH(&t->result->failures, {rule->unmet,
            format("line {}: `{}` matched no release", rule->unmet.line, rule->word)});
}

static struct call_rule fail_call(const struct test_steps_step *step, struct slice name) {
    const auto fault = step->fail_call;
    struct api_call_failure failure = {};
    struct slice word;
    if (fault.kind.kind == CALL_FAILURE_ERROR) {
        struct slice code = fault.kind.error;
        failure.kind = API_CALL_FAILURE_KIND_UNAVAILABLE;
        failure.message = format("[js:runtime] {}: Error: {}", fault.source, code);
        failure.source_code = (struct slice_option){true, code};
        word = format("error {:?}", code);
    } else {
        switch (fault.kind.kind_) {
        case CALL_FAILURE_KIND_UNKNOWN_SOURCE:
            failure.kind = API_CALL_FAILURE_KIND_UNKNOWN_SOURCE;
            word = TEXT("unknown-source");
            break;
        case CALL_FAILURE_KIND_BAD_ARGUMENTS:
            failure.kind = API_CALL_FAILURE_KIND_BAD_ARGUMENTS;
            word = TEXT("bad-arguments");
            break;
        case CALL_FAILURE_KIND_UNAVAILABLE:
            failure.kind = API_CALL_FAILURE_KIND_UNAVAILABLE;
            word = TEXT("unavailable");
            break;
        }
        failure.message = format("{}: the verification world returned {}", name, call_kind(failure.kind));
    }
    return (struct call_rule){
        .reply = {.kind = API_REPLY_CALLED, .called.error = failure},
        .left = {true, fault.times}, .unmet = fault.span,
        .word = format("fail call {:?} as {} times {}", fault.source, word, fault.times)};
}

static struct test_calls *calls(struct contract_test *t) {
    if (!t->calls)
        t->calls = NEW(struct test_calls);
    return t->calls;
}

static void idle_deferral(struct contract_test *t, struct slice name, struct syntax_span span) {
    if (span.line) {
        struct slice why = format("line {}: `defer call {:?}` held no reply. Put it before the step that makes "
                                  "the call. A call that app.ts makes itself is not held.", span.line, name);
        PUSH(&t->result->failures, {span, why});
    }
}

static bool defer_call(struct contract_test *t, const struct test_steps_step *step, struct slice *error) {
    struct test_calls *c = calls(t);
    bool adding = step->kind == TEST_STEPS_STEP_DEFER_CALL;
    struct slice target = adding ? step->defer_call.source : step->release_call.source;
    struct slice name = planned(t->plan, target);
    struct call_deferral *rule = call_deferrals_get(c->deferred, name);
    if (adding) {
        if (rule) {
            *error = format("Already deferring `call {:?}`. Use `release call {:?}` first.", target, target);
            return false;
        }
        call_deferrals_put(&c->deferred, name, (struct call_deferral){.unmet = step->defer_call.span});
        return true;
    }
    if (!rule) {
        *error = format("No deferral for `call {:?}`. Use `defer call {:?}` first.", target, target);
        return false;
    }
    RETAIN(r, &rule->held, core_engine_core_engine_accepts_reply(t->engine, &r->work.capability));
    struct u32_option times = step->release_call.times;
    uint32_t count = times.some ? times.value : rule->held.count;
    if (count > rule->held.count) {
        *error = format("`release call {:?} times {}` found {} pending", target, count, rule->held.count);
        return false;
    }
    for (uint32_t i = 0; i < count; i++)
        TRY(contract_test_send_reply(t, rule->held.at[i], false, error));
    if (!times.some) {
        idle_deferral(t, target, rule->unmet);
        call_deferrals_remove(&c->deferred, name, nullptr);
    } else if (count) {
        REMOVE(&rule->held, 0, count);
    }
    return true;
}

bool contract_test_call_step(struct contract_test *t, const struct test_steps_step *step, struct slice *error) {
    if (step->kind == TEST_STEPS_STEP_DEFER_CALL || step->kind == TEST_STEPS_STEP_RELEASE_CALL)
        return defer_call(t, step, error);
    struct call_rule rule = {};
    struct slice name;
    if (step->kind == TEST_STEPS_STEP_FAIL_CALL) {
        name = planned(t->plan, step->fail_call.source);
        rule = fail_call(step, name);
    } else {
        const auto answer = step->answer_call;
        name = planned(t->plan, answer.source);
        struct slice why;
        if (!answer_json(t->plan, name, answer.body, &rule.reply, &why)) {
            struct slice message = format("{}:{}: answer call {:?}: {}", answer.span.line, answer.span.col,
                                          answer.source, why);
            PUSH(&t->result->failures, {answer.span, message});
            return true;
        }
    }
    struct test_calls *c = calls(t);
    unmet(t, call_rules_get(c->rules, name));
    call_rules_put(&c->rules, name, rule);
    return true;
}

void contract_test_retire_actor_reply(struct contract_test *t, struct test_send_reply *answer) {
    if (!answer->actor || !t->engine
        || answer->actor_epoch == core_engine_core_engine_navigation_epoch(t->engine))
        return;
    answer->actor = false;
    answer->actor_epoch = 0;
    answer->reply = (struct api_reply){
        .kind = API_REPLY_CALLED,
        .called.error = {
            .kind = API_CALL_FAILURE_KIND_UNAVAILABLE,
            .message = format("{}: [js:retired]", answer->work.url),
        },
    };
    answer->failure = call_kind(API_CALL_FAILURE_KIND_UNAVAILABLE);
    answer->arranged = false;
}

static bool inject(struct contract_test *t, struct test_send_reply answer, struct slice *error) {
    if (!core_engine_core_engine_accepts_reply(t->engine, &answer.work.capability))
        return true;
    struct call_deferral *rule = call_deferrals_get(t->calls->deferred, answer.work.url);
    if (rule) {
        rule->unmet = (struct syntax_span){};
        PUSH(&rule->held, answer);
    } else {
        TRY(contract_test_send_reply(t, answer, false, error));
    }
    if (answer.injected)
        contract_test_record_hit(t, &answer.work, &answer.reply);
    return true;
}

static bool load_carrier(struct contract_test *t, struct slice *error) {
    struct slice app = {};
    struct compile_error_list errors = {};
    if (!t->map || !t->map->sources || !t->map->sources->paths.count
        || !driver_app_root(t->map->sources->paths.at[0], &app, &errors)) {
        *error = TEXT("Cannot locate the app directory for the test");
        return false;
    }
    if (path_is_file(path_join(app, TEXT("data/Cargo.toml")))) {
        t->calls->process = verify_process_open(app, root_checkout(), error);
        return t->calls->process != nullptr;
    }
    t->script = NEW(struct script_module);
    TRY(script_module_compile(t->script, app, t->plan, error));
    if (t->map->sources->manifest.some) {
        struct contract_test_actor *actor = &t->calls->actor;
        struct slice_list sources = manifest_data_actor(&t->map->sources->manifest.value);
        EACH (name, sources)
            PUSH(&actor->sources, planned(t->plan, *name));
        actor->epoch = core_engine_core_engine_navigation_epoch(t->engine);
    }
    return true;
}

static void stop_script(struct script_run *run) {
    if (run->worker)
        script_worker_close(run->worker);
    *run = (struct script_run){};
}

bool contract_test_script_release(struct contract_test *t, const struct data_capability *cap,
                                  const struct api_reply *reply, struct slice *error) {
    struct script_run *run = &t->calls->active;
    if (!run->worker || run->ready || !data_capability_equal(&run->call.capability, cap)) {
        *error = TEXT("The held HTTP reply does not belong to the waiting function");
        return false;
    }
    run->response = *reply;
    run->ready = true;
    return true;
}

static struct test_send_reply call_answer(const struct api_call_data_capability *call) {
    return (struct test_send_reply){.work = {.capability = call->capability, .target = call->target,
                                            .method = TEXT("call"), .url = call->source, .body = call->args}};
}

static bool advance_script(struct contract_test *t, struct slice *error) {
    struct script_run *run = &t->calls->active;
    struct test_send_reply answer = call_answer(&run->call);
    const struct api_reply *resume = run->ready ? &run->response : nullptr;
    run->ready = false;
    for (;;) {
        struct api_work_data_capability work = {};
        bool done;
        TRY(script_worker_next(run->worker, resume, &work, &answer.reply, &done, error));
        if (done)
            break;
        bool matched, held;
        contract_test_script_fetch(t, work, 0, &run->response, &matched, &held);
        resume = &run->response;
        if (matched) {
            run->last_refused = resume->kind == API_REPLY_FAILED
                || resume->response.status < 200 || resume->response.status >= 300;
            if (resume->kind == API_REPLY_FAILED)
                PUSH(&run->failures, resume->failed.message);
        }
        if (held)
            return true;
    }
    if (!answer.reply.called.ok) {
        t->failed_script_target = run->call.target;
        t->failed_script_message = answer.reply.called.error.message;
        answer.failure = call_kind(answer.reply.called.error.kind);
        answer.arranged = run->last_refused;
        EACH (message, run->failures)
            answer.arranged |= slice_contains(t->failed_script_message, *message);
    } else if (slice_equal(t->failed_script_target, run->call.target)) {
        t->failed_script_message = (struct slice){};
    }
    stop_script(run);
    if (t->before_data) {
        PUSH(&t->calls->opening, answer);
        return true;
    }
    return inject(t, answer, error);
}

static struct actor_call *actor_call_get(struct contract_test_actor *actor, uint64_t id) {
    EACH (call, actor->calls)
        if (call->id == id)
            return call;
    return nullptr;
}

static struct actor_request *actor_request_get(struct contract_test_actor *actor, uint64_t id) {
    EACH (request, actor->requests)
        if (request->id == id)
            return request;
    return nullptr;
}

static bool actor_refused(const struct api_reply *reply) {
    if (reply->kind == API_REPLY_FAILED)
        return true;
    return reply->kind == API_REPLY_RESPONSE
           && (reply->response.status < 200 || reply->response.status >= 300);
}

static struct slice actor_result_error(const struct json *result) {
    struct json ok = json_member(result, TEXT("ok"));
    struct json message = json_member(result, TEXT("message"));
    return ok.kind == JSON_BOOL && !ok.boolean && message.kind == JSON_STRING
               ? message.string : (struct slice){};
}

static void actor_end(struct contract_test_actor *actor) {
    script_js_close(actor->runtime);
    actor->runtime = nullptr;
    actor->calls.count = 0;
    actor->requests.count = 0;
}

static bool actor_result(struct contract_test *t, const struct script_actor_result *result, bool arranged,
                         struct slice *error) {
    struct contract_test_actor *actor = &t->calls->actor;
    struct actor_call *saved = actor_call_get(actor, result->id);
    if (!saved)
        return true;
    struct api_call_data_capability call = saved->call;
    uint64_t epoch = saved->epoch;
    uint32_t index = (uint32_t)(saved - actor->calls.at);
    REMOVE(&actor->calls, index, 1);
    struct test_send_reply answer = call_answer(&call);
    if (result->unsettled) {
        answer.reply = (struct api_reply){
            .kind = API_REPLY_CALLED,
            .called.error = {
                .kind = API_CALL_FAILURE_KIND_UNAVAILABLE,
                .message = format("[js:unsettled-microtask] {}: unsettled microtask or pending promise: "
                                  "export `{}` returned an unsettled Promise", call.source, call.source),
            },
        };
    } else {
        TRY(script_reply(t->plan, call.source, &result->result, &answer.reply, error));
    }
    answer.actor = true;
    answer.actor_epoch = epoch;
    answer.arranged = arranged;
    if (!answer.reply.called.ok) {
        answer.failure = call_kind(answer.reply.called.error.kind);
        t->failed_script_target = call.target;
        t->failed_script_message = answer.reply.called.error.message;
    } else if (slice_equal(t->failed_script_target, call.target)) {
        t->failed_script_message = (struct slice){};
    }
    if (t->before_data || t->burst) {
        PUSH(&t->calls->opening, answer);
        return true;
    }
    return inject(t, answer, error);
}

static bool actor_turn(struct contract_test *t, uint64_t cause_id, struct api_work_data_capability cause,
                       bool cause_refused, bool previous_refused, struct script_actor_turn turn,
                       struct slice *error) {
    struct contract_test_actor *actor = &t->calls->actor;
    struct slice origin_error = {};
    if (previous_refused)
        EACH (result, turn.results)
            if (result->id == cause_id) {
                origin_error = actor_result_error(&result->result);
                break;
            }
    EACH (result, turn.results) {
        struct slice thrown = actor_result_error(&result->result);
        bool arranged = cause_refused
                        || (origin_error.length && slice_equal(thrown, origin_error));
        TRY(actor_result(t, result, arranged, error));
    }
    // A rejection without a ticket explains a missing request. Only delivered failures
    // enter the engine's failure watch.
    EACH (fault, turn.faults) {
        t->failed_script_target = TEXT("dataActor");
        t->failed_script_message = *fault;
    }
    // Sibling requests can settle the same promise in a different turn.
    bool *any_refused = turn.requests.count ? BOX(false) : nullptr;
    EACH (request, turn.requests) {
        uint64_t global = ++actor->next_request;
        if (!global)
            global = ++actor->next_request;
        struct actor_request saved = {
            .id = global, .vm_id = request->id, .cause_id = cause_id,
            .cause = cause, .any_refused = any_refused,
        };
        PUSH(&actor->requests, saved);
        struct api_work_data_capability work = {
            .capability = cause.capability,
            .target = cause.target,
            .method = request->method,
            .url = request->url,
            .headers = request->headers,
            .body = request->body,
        };
        struct api_reply reply = {};
        bool matched, held;
        contract_test_script_fetch(t, work, global, &reply, &matched, &held);
        if (!held)
            contract_test_script_actor_release(t, global, &reply);
    }
    return true;
}

static bool actor_call_start(struct contract_test *t, const struct api_call_data_capability *call,
                             struct slice *error) {
    struct contract_test_actor *actor = &t->calls->actor;
    if (!actor->runtime)
        TRY(script_js_actor_open(t->script->program, &t->script->grants, &actor->runtime, error));
    uint64_t id = ++actor->next_call;
    if (!id)
        id = ++actor->next_call;
    PUSH(&actor->calls, ((struct actor_call){
        .id = id, .epoch = core_engine_core_engine_navigation_epoch(t->engine), .call = *call,
    }));
    struct json args = {};
    TRY(script_arguments(t->script->plan, call->source, call->args, &args, error));
    struct script_actor_turn turn = {};
    if (!script_js_actor_call(actor->runtime, id, call->source, &args, &turn, error))
        return false;
    return actor_turn(t, id, call_answer(call).work, false, false, turn, error);
}

bool contract_test_actor_waiting(struct contract_test *t, uint64_t request) {
    return t->calls && actor_request_get(&t->calls->actor, request);
}

void contract_test_script_actor_release(struct contract_test *t, uint64_t request,
                                        const struct api_reply *reply) {
    if (contract_test_actor_waiting(t, request))
        PUSH(&t->calls->waiting, {.request = request, .reply = *reply});
}

static bool actor_follow_navigation(struct contract_test *t, struct slice *error) {
    struct test_calls *calls = t->calls;
    struct contract_test_actor *actor = &calls->actor;
    uint64_t epoch = core_engine_core_engine_navigation_epoch(t->engine);
    if (!actor->sources.count || epoch == actor->epoch)
        return true;
    EACH (saved, actor->calls) {
        struct test_send_reply answer = call_answer(&saved->call);
        answer.actor = true;
        answer.actor_epoch = saved->epoch;
        contract_test_retire_actor_reply(t, &answer);
        TRY(inject(t, answer, error));
    }
    for (uint32_t i = 0; i < calls->waiting.count;) {
        struct script_job job = calls->waiting.at[i];
        if (!job.request && !slice_list_has(actor->sources, job.call.source)) {
            i++;
            continue;
        }
        REMOVE(&calls->waiting, i, 1);
        if (job.request)
            continue;
        struct test_send_reply answer = call_answer(&job.call);
        answer.actor = true;
        answer.actor_epoch = actor->epoch;
        contract_test_retire_actor_reply(t, &answer);
        TRY(inject(t, answer, error));
    }
    actor_end(actor);
    actor->epoch = epoch;
    return true;
}

static bool actor_resume(struct contract_test *t, struct script_job job, struct slice *error) {
    struct contract_test_actor *actor = &t->calls->actor;
    struct actor_request *request = actor_request_get(actor, job.request);
    if (!request)
        return true;
    struct actor_request saved = *request;
    REMOVE(&actor->requests, (uint32_t)(request - actor->requests.at), 1);
    bool previous = *saved.any_refused;
    bool refused = actor_refused(&job.reply);
    *saved.any_refused |= refused;
    struct script_actor_turn turn = {};
    TRY(script_js_actor_answer(actor->runtime, saved.vm_id, &job.reply, &turn, error));
    return actor_turn(t, saved.cause_id, saved.cause, refused, previous, turn, error);
}

static bool run_scripts(struct contract_test *t, bool *changed, struct slice *error) {
    struct test_calls *c = t->calls;
    struct script_run *run = &c->active;
    if (run->worker && !core_engine_core_engine_accepts_reply(t->engine, &run->call.capability))
        stop_script(run);
    if (run->ready) {
        *changed = true;
        TRY(advance_script(t, error));
    }
    uint32_t turns = 0;
    while (!run->worker && c->waiting.count) {
        TRY(actor_follow_navigation(t, error));
        if (!c->waiting.count)
            break;
        if (turns++ == 65536) {
            *error = TEXT("The dataActor's requests did not settle");
            return false;
        }
        struct script_job job = c->waiting.at[0];
        REMOVE(&c->waiting, 0, 1);
        *changed = true;
        if (job.request) {
            TRY(actor_resume(t, job, error));
        } else if (slice_list_has(c->actor.sources, job.call.source)) {
            TRY(actor_call_start(t, &job.call, error));
        } else if (core_engine_core_engine_accepts_reply(t->engine, &job.call.capability)) {
            run->call = job.call;
            TRY(script_worker_start(&run->worker, t->script, &run->call, error));
            TRY(advance_script(t, error));
        }
    }
    return true;
}

static bool answer_call(struct contract_test *t, const struct api_call_data_capability *call, struct slice *error) {
    if (!core_engine_core_engine_accepts_reply(t->engine, &call->capability))
        return true;
    struct test_calls *c = calls(t);
    struct call_rule *rule = call_rules_get(c->rules, call->source);
    bool carried = false;
    struct test_send_reply answer = call_answer(call);
    if (rule && (!rule->left.some || rule->left.value)) {
        answer.reply = api_reply_clone(&rule->reply);
        answer.injected = true;
        answer.arranged = !answer.reply.called.ok;
        if (rule->left.some)
            rule->left.value--;
        rule->unmet = (struct syntax_span){};
    } else {
        struct slice json = account_default(call->source);
        if (json.length) {
            TRY(answer_json(t->plan, call->source, json, &answer.reply, error));
        } else if (slice_list_has(t->script ? t->script->sources : queries_app_source_names(t->plan),
                                  call->source)) {
            if (!t->script && !c->process)
                TRY(load_carrier(t, error));
            carried = true;
            t->result->carrier_asks++;
            if (c->process) {
                answer.reply = verify_process_call(c->process, call->source, call->args);
            } else if (!t->result->withhold_http) {
                PUSH(&c->waiting, {.call = api_call_data_capability_clone(call)});
                return true;
            } else {
                bool one_shot = call->capability.info.kind.kind == PROTOCOL_KIND_ONE_SHOT;
                bool answered;
                TRY(script_module_call(t->script, call->source, one_shot, nullptr, call->args,
                                       &answer.reply, &answered, error));
                if (!answered)
                    return true;
            }
        } else {
            struct slice name = exported(t->plan, call->source);
            struct slice why = format("No double for {:?}. Add an answer call or fail call step.", name);
            PUSH(&t->result->failures, {*t->active, why});
            answer.reply = (struct api_reply){.kind = API_REPLY_CALLED,
                .called.error = {.kind = API_CALL_FAILURE_KIND_UNAVAILABLE, .message = why}};
        }
    }
    if (!answer.reply.called.ok)
        answer.failure = call_kind(answer.reply.called.error.kind);
    if (t->burst || (t->before_data && (answer.injected || carried))) {
        PUSH(&c->opening, answer);
        return true;
    }
    return inject(t, answer, error);
}

bool contract_test_call_pump(struct contract_test *t, bool *changed, struct slice *error) {
    if (!t->before_data && t->calls && t->calls->opening.count) {
        struct test_send_replies ready = TAKE(&t->calls->opening);
        *changed = true;
        EACH (answer, ready)
            TRY(inject(t, *answer, error));
    }
    if (t->calls)
        TRY(actor_follow_navigation(t, error));
    struct api_call_data_capability_list issued = core_engine_core_engine_take_test_calls(t->engine);
    *changed |= issued.count != 0;
    EACH (call, issued) {
        if (contract_test_local_stream(t->plan, call->source))
            TRY(contract_test_stream_module_call(t, call, error));
        else
            TRY(answer_call(t, call, error));
    }
    return !t->calls || run_scripts(t, changed, error);
}

void contract_test_call_reload(struct contract_test *t) {
    t->failed_script_message = (struct slice){};
    if (t->calls) {
        actor_end(&t->calls->actor);
        stop_script(&t->calls->active);
        t->calls->waiting.count = 0;
        verify_process_close(t->calls->process);
        t->calls->process = nullptr;
        t->calls->opening.count = 0;
        EACH (rule, t->calls->deferred)
            idle_deferral(t, rule->key, rule->value.unmet);
        t->calls->deferred.count = 0;
    }
}

void contract_test_call_finish(struct contract_test *t) {
    if (!t->calls)
        return;
    actor_end(&t->calls->actor);
    stop_script(&t->calls->active);
    verify_process_close(t->calls->process);
    EACH (rule, t->calls->rules)
        unmet(t, &rule->value);
    EACH (rule, t->calls->deferred)
        idle_deferral(t, rule->key, rule->value.unmet);
}
