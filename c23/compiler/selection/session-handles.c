// session/src/handles.rs: one serialized verify worker and its retained handles.
#include "session-handles.h"
#include "verify/verify_worker.h"
#include "../base/thread.h"
#include "../diag/diag.h"
#include "../model/verdict.h"
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

struct verify_job {
    struct slice handle;
    struct json request;
    atomic_bool cancelled;
    atomic_bool ready;
    bool consumed;
    char *json;
    size_t length;
    bool allocation_failed;
    int64_t finished_at_ns;
};

struct session_work {
    struct slice handle, url;
    uint64_t started_ms;
    struct slice state, stage;
    uint64_t stage_elapsed_ms;
    bool finished;
    int64_t finished_at_ns;
    struct verify_job *job;
    struct json verdict;
};
LIST(session_work_list, struct session_work);
LIST(verify_job_list, struct verify_job *);

struct session_handle_wait {
    uint64_t seq;
    struct slice handle;
    int64_t by_ns;
    struct channel_sender *reply;
};
LIST(session_handle_wait_list, struct session_handle_wait);

struct session_handles {
    struct slice app, dir;
    struct session_work_list work;
    struct verify_job_list jobs_owned;
    struct session_handle_wait_list waiting;
    uint64_t next_ordinal;
    struct channel_sender *jobs;
    struct thread *worker;
    bool closing;
};

struct verify_worker_context {
    struct slice app;
    struct channel_receiver *jobs;
};

static uint64_t handles_now_ms(void) {
    int64_t now = clock_now();
    return now > 0 ? (uint64_t)(now / 1000000LL) : 0;
}

bool session_verify_cancelled(void *token) {
    return token && atomic_load_explicit((atomic_bool *)token, memory_order_relaxed);
}

static struct slice session_name(struct slice dir) {
    struct slice_option name = path_file_name(dir);
    return name.some ? name.value : (struct slice){};
}

static struct session_work *find_work(struct session_handles *handles, struct slice id) {
    EACH (work, handles->work)
        if (slice_equal(work->handle, id))
            return work;
    return nullptr;
}

static struct json outcome_json(const struct cli_outcome *outcome) {
    return OBJECT({TEXT("result"), json_clone(outcome->result)},
                  {TEXT("text"), json_text(slice_copy(outcome->text))},
                  {TEXT("findings"), json_clone(json_array(outcome->findings))});
}

static bool verify_job_receive(struct channel_receiver *jobs, struct verify_job **job) {
    thread_idle_begin();
    enum channel_answer waited = channel_wait(jobs);
    thread_idle_end();
    return waited == CHANNEL_OK && channel_try_receive(jobs, job) == CHANNEL_OK;
}

static struct cli_outcome worker_failure(struct slice error) {
    struct json finding = cli_diagnostic_new(
        &CLI_INTERNAL, error.length ? error : TEXT("the verify worker did not complete"));
    struct json_list findings = {};
    PUSH(&findings, finding);
    return cli_outcome_refused(findings);
}

static void *verify_worker_main(void *raw) {
    struct verify_worker_context *context = raw;
    struct verify_job *job = nullptr;
    while (verify_job_receive(context->jobs, &job)) {
        if (session_verify_cancelled(&job->cancelled))
            continue;
        struct arena *arena = arena_begin();
        struct cli_outcome outcome = {};
        struct slice error = {};
        bool completed = verify_worker_run(context->app, &job->request, &job->cancelled,
                                           session_verify_cancelled, &outcome, &error);
        if (!completed && !session_verify_cancelled(&job->cancelled))
            outcome = worker_failure(error);
        if (!session_verify_cancelled(&job->cancelled)) {
            struct slice encoded = json_print(outcome_json(&outcome));
            char *copy = malloc((size_t)encoded.length + 1);
            job->json = copy;
            job->length = encoded.length;
            job->allocation_failed = copy == nullptr;
            if (copy) {
                memcpy(copy, encoded.at, encoded.length);
                copy[encoded.length] = '\0';
            }
            job->finished_at_ns = clock_monotonic();
            atomic_store_explicit(&job->ready, true, memory_order_release);
        }
        arena_end(arena);
    }
    channel_receiver_drop(context->jobs);
    return nullptr;
}

struct session_handles *session_handles_new(struct slice app, struct slice dir) {
    struct session_handles *handles = NEW(struct session_handles);
    *handles = (struct session_handles){.app = app, .dir = dir, .next_ordinal = 1};
    return handles;
}

static bool start_worker(struct session_handles *handles) {
    if (handles->worker)
        return true;
    struct verify_worker_context *context = NEW(struct verify_worker_context);
    context->app = handles->app;
    struct channel_receiver *jobs = nullptr;
    if (!channel_open(sizeof(struct verify_job *), SIZE_MAX, &handles->jobs, &jobs))
        return false;
    context->jobs = jobs;
    struct file_error error = {};
    if (!thread_spawn(TEXT("session-verify"), 0, verify_worker_main, context,
                      &handles->worker, &error)) {
        channel_sender_drop(handles->jobs);
        handles->jobs = nullptr;
        channel_receiver_drop(jobs);
        handles->worker = nullptr;
        return false;
    }
    return true;
}

static bool verify_request_valid(const struct json *request, struct session_refused *refused) {
    if (!request || request->kind != JSON_OBJECT) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                            .message = TEXT("invalid start_verify request")};
        return false;
    }
    const struct json *depth = json_get(request, TEXT("depth"));
    const struct json *states = json_get(request, TEXT("states"));
    const struct json *merge = json_get(request, TEXT("merge"));
    const struct json *offline = json_get(request, TEXT("offline_images"));
    const struct json *settings = json_get(request, TEXT("settings"));
    uint64_t number = 0;
    if ((depth && depth->kind != JSON_NULL
         && (!json_is_u64(depth, &number) || number > UINT32_MAX))
        || (states && states->kind != JSON_NULL && !json_is_u64(states, &number))
        || (merge && merge->kind != JSON_NULL && merge->kind != JSON_STRING)
        || (offline && offline->kind != JSON_BOOL)
        || (settings && settings->kind != JSON_OBJECT)) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                            .message = TEXT("invalid start_verify request fields")};
        return false;
    }
    if (merge && merge->kind == JSON_STRING
        && !slice_in(merge->string, "path", "key", "exact-state")) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                            .message = TEXT("invalid verify merge mode")};
        return false;
    }
    if (settings)
        EACH (entry, settings->object)
            if (entry->value.kind != JSON_NULL && entry->value.kind != JSON_STRING) {
                *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                                    .message = TEXT("invalid verify setting value")};
                return false;
            }
    return true;
}

static void supersede_running(struct session_handles *handles, struct slice newer) {
    EACH (work, handles->work) {
        if (slice_is(work->state, "running") && !slice_equal(work->handle, newer)) {
            if (work->job)
                atomic_store_explicit(&work->job->cancelled, true, memory_order_relaxed);
            struct json finding = cli_diagnostic_new(
                &SESSION_REFUSED,
                format("`{}` stopped without a receipt because `{}` started for the same app",
                       work->handle, newer));
            struct json fix = cli_fix_command(
                TEXT("Wait for the newer walk"), APPLICABILITY_POSSIBLY_WRONG,
                (struct slice_list){.at = (struct slice[]){TEXT("exact"), TEXT("wait"), newer,
                                                           TEXT("--within"), TEXT("600000")},
                                    .count = 5, .room = 5});
            cli_diagnostic_add_fix(&finding, fix);
            struct json_list findings = {};
            PUSH(&findings, finding);
            struct cli_outcome refused = cli_outcome_refused(findings);
            work->verdict = outcome_json(&refused);
            work->state = TEXT("refused");
            work->finished = true;
            work->finished_at_ns = clock_monotonic();
        }
    }
}

bool session_handles_start_verify(struct session_handles *handles, const struct json *request,
                                  struct json *handle_json, struct session_refused *refused) {
    if (handles->closing) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("closed"),
                                            .message = TEXT("the session is closing")};
        return false;
    }
    if (!verify_request_valid(request, refused))
        return false;
    if (handles->next_ordinal == UINT64_MAX) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                            .message = TEXT("verify handle ordinal exhausted")};
        return false;
    }
    uint64_t ordinal = handles->next_ordinal;
    if (!path_is_file(path_join(handles->app, TEXT("app.contract")))) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                            .message = TEXT("the session has no app")};
        return false;
    }
    if (!start_worker(handles) || !handles->worker || !handles->jobs) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("internal"),
                                            .message = TEXT("the verify worker did not start")};
        return false;
    }
    struct slice id = format("{}/verify-{}", session_name(handles->dir), ordinal);
    const struct json *depth = json_get(request, TEXT("depth"));
    const struct json *states = json_get(request, TEXT("states"));
    struct slice depth_text = TEXT("None"), states_text = TEXT("None");
    uint64_t value = 0;
    if (depth && json_is_u64(depth, &value))
        depth_text = format("Some({})", value);
    if (states && json_is_u64(states, &value))
        states_text = format("Some({})", value);
    struct slice url = format("depth {}, states {}", depth_text, states_text);
    struct verify_job *job = NEW(struct verify_job);
    *job = (struct verify_job){.handle = id, .request = json_clone(*request)};
    atomic_init(&job->cancelled, false);
    atomic_init(&job->ready, false);
    struct session_work *work = NEW(struct session_work);
    *work = (struct session_work){.handle = id, .url = url, .started_ms = handles_now_ms(),
                                  .state = TEXT("running"), .stage = TEXT("walk"), .job = job};
    PUSH(&handles->work, *work);
    PUSH(&handles->jobs_owned, job);
    supersede_running(handles, id);
    if (channel_send(handles->jobs, &job) != CHANNEL_OK) {
        handles->work.count--;
        handles->jobs_owned.count--;
        *refused = (struct session_refused){.refused = true, .code = TEXT("internal"),
                                            .message = TEXT("the verify worker did not accept the job")};
        return false;
    }
    handles->next_ordinal++;
    *handle_json = OBJECT(
        {TEXT("handle"), json_text(id)}, {TEXT("kind"), json_text(TEXT("verify"))},
        {TEXT("host"), json_text(TEXT("hostless"))}, {TEXT("url"), json_text(url)},
        {TEXT("started_at_ms"), json_u64(work->started_ms)},
        {TEXT("state"), json_text(work->state)}, {TEXT("stage"), json_text(work->stage)},
        {TEXT("stage_elapsed_ms"), json_u64(work->stage_elapsed_ms)},
        {TEXT("verdict"), work->finished ? work->verdict : json_null()});
    return true;
}

bool session_handles_has(const struct session_handles *handles, struct slice id) {
    EACH (work, handles->work)
        if (slice_equal(work->handle, id))
            return true;
    return false;
}

bool session_handles_list(struct session_handles *handles, struct json *answer) {
    struct json_list rows = {};
    EACH (work, handles->work)
        PUSH(&rows, OBJECT(
            {TEXT("handle"), json_text(work->handle)}, {TEXT("kind"), json_text(TEXT("verify"))},
            {TEXT("host"), json_text(TEXT("hostless"))}, {TEXT("url"), json_text(work->url)},
            {TEXT("started_at_ms"), json_u64(work->started_ms)},
            {TEXT("state"), json_text(work->state)}, {TEXT("stage"), json_text(work->stage)},
            {TEXT("stage_elapsed_ms"), json_u64(work->finished
                                                       ? work->stage_elapsed_ms
                                                       : handles_now_ms() - work->started_ms)},
            {TEXT("verdict"), work->finished ? work->verdict : json_null()}));
    *answer = json_array(rows);
    return true;
}

static struct slice handles_reply_line(uint64_t seq, struct slice checkpoint, struct json result) {
    struct json reply = OBJECT({TEXT("seq"), json_u64(seq)},
                               {TEXT("checkpoint"), json_text(checkpoint)},
                               {TEXT("result"), result});
    return format("{}\n", json_print(reply));
}

static void handles_send(struct channel_sender *sender, uint64_t seq, struct slice checkpoint,
                         struct json result) {
    if (!sender)
        return;
    struct session_reply_message message = {handles_reply_line(seq, checkpoint, result)};
    channel_send(sender, &message);
    channel_sender_drop(sender);
}

bool session_handles_wait(struct session_handles *handles, struct slice id, uint64_t within_ms,
                          uint64_t seq, struct channel_sender *reply, bool *pending,
                          struct json *answer, struct session_refused *refused,
                          struct slice *checkpoint) {
    *pending = false;
    if (within_ms > 86400000ULL) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                            .message = TEXT("wait bound is over one day; use at most 86400000 ms")};
        return false;
    }
    struct session_work *work = find_work(handles, id);
    if (!work) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("busy"),
                                            .message = format("no handle `{}` in this session; run exact handles", id)};
        return false;
    }
    if (work->finished) {
        *answer = work->verdict;
        const struct json *cp = json_get(json_get(&work->verdict, TEXT("result")), TEXT("checkpoint"));
        if (cp && cp->kind == JSON_STRING)
            *checkpoint = cp->string;
        return true;
    }
    int64_t now = clock_monotonic();
    int64_t delta = within_ms > (uint64_t)(INT64_MAX / 1000000LL)
                        ? INT64_MAX : (int64_t)within_ms * 1000000LL;
    PUSH(&handles->waiting, ((struct session_handle_wait){
        .seq = seq, .handle = id, .by_ns = now + delta,
        .reply = channel_sender_clone(reply),
    }));
    *pending = true;
    return true;
}

int64_t session_handles_deadline(const struct session_handles *handles) {
    int64_t soonest = -1;
    EACH (wait, handles->waiting)
        if (soonest < 0 || wait->by_ns < soonest)
            soonest = wait->by_ns;
    return soonest;
}

bool session_handles_poll(struct session_handles *handles) {
    bool completed = false;
    for (uint32_t i = 0; i < handles->jobs_owned.count; i++) {
        struct verify_job *job = handles->jobs_owned.at[i];
        if (job->consumed || !atomic_load_explicit(&job->ready, memory_order_acquire))
            continue;
        job->consumed = true;
        struct session_work *work = find_work(handles, job->handle);
        if (!work || work->finished) {
            free(job->json);
            job->json = nullptr;
            continue;
        }
        completed = true;
        struct slice parse_error = {};
        if (job->allocation_failed) {
            struct cli_outcome failed =
                worker_failure(TEXT("the verify receipt could not be allocated"));
            work->verdict = outcome_json(&failed);
        } else if (!json_parse((struct slice){job->json, (uint32_t)job->length},
                               &work->verdict, &parse_error)) {
            struct cli_outcome invalid = worker_failure(
                format("the verify worker returned an invalid receipt: {}", parse_error));
            work->verdict = outcome_json(&invalid);
        }
        free(job->json);
        job->json = nullptr;
        const struct json *findings = json_get(&work->verdict, TEXT("findings"));
        work->state = findings && findings->kind == JSON_ARRAY && findings->array.count
                          ? TEXT("refused") : TEXT("passed");
        work->finished = true;
        work->finished_at_ns = job->finished_at_ns;
        uint64_t now = handles_now_ms();
        work->stage_elapsed_ms = now >= work->started_ms ? now - work->started_ms : 0;
    }
    return completed;
}

void session_handles_expire_at(struct session_handles *handles, int64_t now_ns,
                               struct slice checkpoint) {
    for (uint32_t i = 0; i < handles->waiting.count;) {
        struct session_handle_wait wait = handles->waiting.at[i];
        struct session_work *work = find_work(handles, wait.handle);
        if (!work) {
            handles_send(wait.reply, wait.seq, checkpoint,
                         OBJECT({TEXT("Err"), OBJECT({TEXT("code"), json_text(TEXT("busy"))},
                                                     {TEXT("message"), json_text(TEXT("verify handle disappeared"))})}));
            handles->waiting.at[i] = handles->waiting.at[--handles->waiting.count];
            continue;
        }
        if (!work->finished && wait.by_ns > now_ns) {
            i++;
            continue;
        }
        struct json result = {};
        struct slice wait_checkpoint = checkpoint;
        if (work->finished && work->finished_at_ns <= wait.by_ns) {
            result = OBJECT({TEXT("Ok"), OBJECT({TEXT("open_done"), work->verdict})});
            const struct json *cp = json_get(json_get(&work->verdict, TEXT("result")), TEXT("checkpoint"));
            if (cp && cp->kind == JSON_STRING)
                wait_checkpoint = cp->string;
        } else {
            result = OBJECT({TEXT("Err"), OBJECT({TEXT("code"), json_text(TEXT("missed"))},
                                                   {TEXT("message"), json_text(format(
                                                       "{} not within the bound; last stage: walk",
                                                       wait.handle))})});
        }
        handles_send(wait.reply, wait.seq, wait_checkpoint, result);
        handles->waiting.at[i] = handles->waiting.at[--handles->waiting.count];
    }
}

void session_handles_close(struct session_handles *handles) {
    if (!handles || handles->closing)
        return;
    handles->closing = true;
    EACH (work, handles->work)
        if (work->job)
            atomic_store_explicit(&work->job->cancelled, true, memory_order_relaxed);
    for (uint32_t i = 0; i < handles->waiting.count; i++) {
        struct session_handle_wait wait = handles->waiting.at[i];
        handles_send(wait.reply, wait.seq, (struct slice){},
                     OBJECT({TEXT("Err"), OBJECT({TEXT("code"), json_text(TEXT("closed"))},
                                                 {TEXT("message"), json_text(TEXT("the session has closed"))})}));
    }
    handles->waiting.count = 0;
    if (handles->jobs) {
        channel_sender_drop(handles->jobs);
        handles->jobs = nullptr;
    }
    if (handles->worker) {
        thread_join(handles->worker);
        handles->worker = nullptr;
    }
    EACH (job, handles->jobs_owned) {
        free((*job)->json);
        (*job)->json = nullptr;
    }
}
