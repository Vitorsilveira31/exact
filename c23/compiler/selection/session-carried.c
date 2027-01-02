#include "session-carried.h"
#include "session-state-internal.h"
#include "verify/verify_process.h"
#include "../base/thread.h"
#include "../driver/driver.h"
#include <stdatomic.h>

struct session_call_job {
    struct arena storage;
    uint64_t dispatch;
    struct capability_info capability;
    struct slice source;
    struct u8_list args;
    struct api_reply answer;
};

struct session_carrier {
    struct slice app, checkout, failure;
    struct thread *worker;
    struct channel_sender *send, *inbox;
    struct channel_receiver *jobs;
    uint64_t next_dispatch;
    atomic_bool stopping;
};

static void discard_job(void *raw) {
    struct session_call_job *job = *(struct session_call_job **)raw;
    arena_free(&job->storage);
    heap_release(job);
}

void session_discard_message(void *raw) {
    struct session_message *message = raw;
    if (message->kind == SESSION_MSG_CARRIED)
        discard_job(&message->carried);
    else {
        channel_sender_drop(message->reply);
        channel_receiver_drop(message->ack);
    }
}

static struct api_reply unavailable(struct slice source, struct slice error) {
    return (struct api_reply){
        .kind = API_REPLY_CALLED,
        .called.error = api_call_failure_new(API_CALL_FAILURE_KIND_UNAVAILABLE,
                                              format("{}: {}", source, error)),
    };
}

static bool stopping(void *raw) {
    struct session_carrier *carrier = raw;
    return atomic_load_explicit(&carrier->stopping, memory_order_acquire);
}

static void *carry(void *raw) {
    struct session_carrier *carrier = raw;
    struct arena *arena = arena_begin();
    struct slice error = {};
    struct process_context *process = verify_process_open_cancellable(
        carrier->app, carrier->checkout, &error, carrier, stopping);
    while (!stopping(carrier)) {
        thread_idle_begin();
        enum channel_answer ready = channel_wait(carrier->jobs);
        thread_idle_end();
        struct session_call_job *job = nullptr;
        if (ready != CHANNEL_OK || stopping(carrier)
            || channel_try_receive(carrier->jobs, &job) != CHANNEL_OK)
            break;
        arena_open(&job->storage);
        job->answer = process ? verify_process_call(process, job->source, job->args)
                              : unavailable(job->source, error);
        arena_leave(&job->storage);
        struct session_message message = {.kind = SESSION_MSG_CARRIED, .carried = job};
        if (channel_send(carrier->inbox, &message) != CHANNEL_OK) {
            discard_job(&job);
            break;
        }
    }
    verify_process_close(process);
    channel_receiver_drain_drop(carrier->jobs, discard_job);
    channel_sender_drop(carrier->inbox);
    arena_end(arena);
    return nullptr;
}

static struct session_carrier *start(struct slice app, struct channel_sender *inbox) {
    struct session_carrier *carrier = NEW(struct session_carrier);
    if (!path_is_file(path_join(app, TEXT("data/Cargo.toml")))) {
        carrier->failure = TEXT("no app carrier is configured; start the session with the app's data carrier");
        return carrier;
    }
    carrier->app = app;
    carrier->checkout = root_checkout();
    atomic_init(&carrier->stopping, false);
    if (!channel_open(sizeof(struct session_call_job *), SIZE_MAX, &carrier->send, &carrier->jobs)) {
        carrier->failure = TEXT("could not open the data process queue");
        return carrier;
    }
    carrier->inbox = channel_sender_clone(inbox);
    struct file_error error = {};
    if (!thread_spawn(TEXT("session-data"), 0, carry, carrier, &carrier->worker, &error)) {
        channel_sender_drop(carrier->inbox);
        channel_receiver_drop(carrier->jobs);
        channel_sender_drop(carrier->send);
        carrier->failure = format("could not start the data process worker: {}", error.text);
    }
    return carrier;
}

void session_carrier_dispatch(struct session_carrier **owner, struct session_state *state,
                              struct channel_sender *inbox) {
    if (!state || !state->asked.count || state->factory->replay_calls)
        return;
    if (!*owner)
        *owner = start(state->app, inbox);
    struct session_carrier *carrier = *owner;
    while (state->asked.count) {
        struct session_seen_list calls = {};
        session_state_take_asked(state, &calls);
        EACH (call, calls) {
            struct session_book_entry *entry = session_state_book_find(state, call->capability.ticket);
            if (!entry || !session_state_outstanding(state, call->capability.ticket))
                continue;
            if (entry->dispatch) {
                if (entry->saved)
                    session_state_answer(state, entry->info, api_reply_clone(entry->saved));
                continue;
            }
            if (!carrier->worker) {
                session_state_answer(state, entry->info, unavailable(call->url, carrier->failure));
                continue;
            }
            struct session_call_job *job = heap_allocate(sizeof *job);
            entry->dispatch = ++carrier->next_dispatch;
            job->dispatch = entry->dispatch;
            job->capability = call->capability;
            arena_open(&job->storage);
            job->source = slice_copy(call->url);
            job->args = u8_list_clone(call->body);
            arena_leave(&job->storage);
            if (channel_send(carrier->send, &job) == CHANNEL_OK)
                continue;
            discard_job(&job);
            session_state_answer(state, call->capability,
                                 unavailable(call->url, TEXT("the data process worker stopped")));
        }
    }
}

void session_carrier_deliver(struct session_state *state, struct session_call_job *job) {
    struct session_book_entry *entry = session_state_book_find(state, job->capability.ticket);
    if (entry && entry->dispatch == job->dispatch && capability_info_equal(&entry->info, &job->capability)) {
        struct api_reply reply = api_reply_clone(&job->answer);
        if (!reply.called.ok) {
            struct api_call_failure *failure = &reply.called.error;
            failure->message = slice_copy(failure->message);
            if (failure->source_code.some)
                failure->source_code.value = slice_copy(failure->source_code.value);
        }
        entry->saved = BOX(reply);
        if (session_state_outstanding(state, entry->info.ticket))
            session_state_answer(state, job->capability, api_reply_clone(&reply));
    }
    discard_job(&job);
}

void session_carrier_close(struct session_carrier *carrier) {
    if (!carrier || !carrier->worker)
        return;
    atomic_store_explicit(&carrier->stopping, true, memory_order_release);
    channel_sender_drop(carrier->send);
    thread_join(carrier->worker);
}
