#include "script-worker.h"
#include "../base/thread.h"

struct script_worker {
    struct script_module *module;
    struct api_call_data_capability call;
    struct thread *thread;
    struct channel_sender *notify, *resume;
    struct channel_receiver *events, *answers;
    struct api_work_data_capability request;
    struct api_reply response, result;
    struct slice error;
    bool done;
};

static bool wait_for_answer(struct script_worker *worker) {
    thread_idle_begin();
    enum channel_answer status = channel_wait(worker->answers);
    thread_idle_end();
    return status == CHANNEL_OK && channel_try_receive(worker->answers, nullptr) == CHANNEL_OK;
}

static bool worker_fetch(void *raw, struct slice method, struct slice url,
                         struct slice_slice_pair_list headers, struct u8_list body,
                         struct api_reply *reply, struct slice *error) {
    struct script_worker *worker = raw;
    worker->request = (struct api_work_data_capability){
        .capability = worker->call.capability, .target = worker->call.target,
        .method = method, .url = url, .headers = headers, .body = body,
    };
    if (channel_send(worker->notify, nullptr) != CHANNEL_OK || !wait_for_answer(worker)) {
        *error = TEXT("The script request was cancelled");
        return false;
    }
    *reply = worker->response;
    return true;
}

static void *invoke(void *raw) {
    struct script_worker *worker = raw;
    struct arena *arena = arena_begin();
    struct script_fetch fetch = {.context = worker, .request = worker_fetch};
    const struct api_call_data_capability *call = &worker->call;
    bool one_shot = call->capability.info.kind.kind == PROTOCOL_KIND_ONE_SHOT;
    bool answered = false;
    if (!script_module_call(worker->module, call->source, one_shot, &fetch, call->args,
                            &worker->result, &answered, &worker->error) || !answered) {
        if (!worker->error.length)
            worker->error = TEXT("The script ended without a reply");
    }
    worker->done = true;
    // The reader copies the result out of this arena before it closes the channel.
    if (channel_send(worker->notify, nullptr) == CHANNEL_OK)
        wait_for_answer(worker);
    channel_sender_drop(worker->notify);
    channel_receiver_drop(worker->answers);
    arena_end(arena);
    return nullptr;
}

void script_worker_close(struct script_worker *worker) {
    if (!worker)
        return;
    channel_receiver_drop(worker->events);
    channel_sender_drop(worker->resume);
    if (worker->thread) {
        thread_join(worker->thread);
    } else {
        channel_sender_drop(worker->notify);
        channel_receiver_drop(worker->answers);
    }
    heap_release(worker);
}

bool script_worker_start(struct script_worker **out, struct script_module *module,
                         const struct api_call_data_capability *call, struct slice *error) {
    struct script_worker *worker = heap_allocate(sizeof *worker);
    *worker = (struct script_worker){.module = module, .call = *call};
    if (!channel_open(0, 1, &worker->notify, &worker->events)
        || !channel_open(0, 1, &worker->resume, &worker->answers)) {
        script_worker_close(worker);
        *error = TEXT("Could not open the script worker channels");
        return false;
    }
    struct file_error why = {};
    if (!thread_spawn(TEXT("script-worker"), 0, invoke, worker, &worker->thread, &why)) {
        script_worker_close(worker);
        *error = why.text;
        return false;
    }
    *out = worker;
    return true;
}

bool script_worker_next(struct script_worker *worker, const struct api_reply *answer,
                        struct api_work_data_capability *request, struct api_reply *result,
                        bool *done, struct slice *error) {
    if (answer) {
        // The driver owns the fixture through the next request or result and joins before teardown.
        worker->response = *answer;
        if (channel_send(worker->resume, nullptr) != CHANNEL_OK) {
            *error = TEXT("The script stopped before accepting its HTTP reply");
            return false;
        }
    }
    if (channel_receive(worker->events, nullptr) != CHANNEL_OK) {
        *error = TEXT("The script stopped without a result");
        return false;
    }
    *done = worker->done;
    if (!worker->done) {
        *request = worker->request;
        request->method = slice_copy(request->method);
        request->url = slice_copy(request->url);
        request->body = u8_list_clone(request->body);
        request->headers = COPY(request->headers);
        EACH (header, request->headers) {
            header->first = slice_copy(header->first);
            header->second = slice_copy(header->second);
        }
        return true;
    }
    if (worker->error.length) {
        *error = slice_copy(worker->error);
        return false;
    }
    *result = api_reply_clone(&worker->result);
    if (!result->called.ok) {
        struct api_call_failure *failure = &result->called.error;
        failure->message = slice_copy(failure->message);
        if (failure->source_code.some)
            failure->source_code.value = slice_copy(failure->source_code.value);
    }
    return true;
}
