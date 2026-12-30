// engine/carrier/src/drawing.rs and apple/canvas/session.rs
#include "draw-carrier.h"
#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
#include "../base/thread.h"
#include "../core-engine/drawing.h"
#include "../core-engine/drawing-run.h"
#include "canvas-commands.h"
#include <stdatomic.h>

#if EXACT_RUST_SOURCES && EXACT_CALTRAIN
#include "../apps/caltrain-map.h"
#if EXACT_APP_CALLS
#include "sources.h"
#define DRAW_SOURCE_CALLS 1
#endif
#endif

enum { DRAW_CAPACITY = 16 };
struct draw_work {
    bool retire;
    union {
        uint64_t recorder;
        struct draw_request request;
    };
};

struct wake_handle {
    uintptr_t context;
    void (*signal)(uintptr_t);
    void (*release)(uintptr_t);
    atomic_uint owners;
    atomic_bool stopped;
};

struct draw_recorder {
    uint32_t generation;
#if EXACT_RUST_SOURCES && EXACT_CALTRAIN
    struct caltrain_recorder map;
#endif
};
MAP(draw_recorders, uint64_t, struct draw_recorder, u64_order);

struct draw_worker {
    struct wake_handle *wake;
    struct channel_receiver *tasks;
    struct channel_sender *replies;
    atomic_size_t room;
    struct draw_recorders recorders;
};

#if DRAW_SOURCE_CALLS
struct source_job {
    struct api_call_drawing_capability call;
    atomic_bool cancelled;
};
MAP(source_jobs, uint64_t, struct source_job *, u64_order);
#endif

struct draw_carrier {
    struct draw_worker *worker;
    struct channel_sender *tasks;
    struct channel_sender *answers;
    struct channel_receiver *replies;
    struct u64_list retirements;
#if DRAW_SOURCE_CALLS
    struct channel_sender *queries;
    struct source_jobs pending;
    struct u64_list wire_cancelled;
#endif
};

static void release_wake(struct wake_handle *wake) {
    if (atomic_fetch_sub(&wake->owners, 1) == 1)
        wake->release(wake->context);
}

static void settle(struct wake_handle *wake, struct channel_sender *answers,
                   struct drawing_capability capability, struct api_reply reply) {
    struct drawing_capability_api_reply_pair pair = {capability, reply};
    if (channel_send(answers, &pair) == CHANNEL_OK)
        wake->signal(wake->context);
}

static struct api_reply failed(struct draw_failure failure) {
    return (struct api_reply){.kind = API_REPLY_DRAWN, .drawn.error = failure};
}

static struct api_reply unavailable(struct slice message) {
    return failed((struct draw_failure){.kind = DRAW_FAILURE_UNAVAILABLE, .unavailable = message});
}

#if EXACT_RUST_SOURCES && EXACT_CALTRAIN
// Count the op 5 envelope from logic/abi/src/draw.rs without copying the encoded values.
static bool request_fits(const struct draw_request *request) {
    size_t bytes = 85 + (request->environment.current_color.some ? 11 : 0);
    bytes += request->surface.length;
    bytes += request->args.count;
    EACH (name, request->names)
        bytes += 4 + (size_t)name->length;
    return bytes <= MAX_HOST_WORK_BYTES;
}

static struct api_reply draw_map(struct draw_worker *worker, const struct draw_request *request) {
    struct plan_value input;
    struct plan_error error;
    if (!plan_value_from_bytes(request->args, &input, &error) || input.kind != PLAN_VALUE_LIST)
        return unavailable(TEXT("draw arguments are not a list"));
    if (input.list.count != 5 || (request->names.count && request->names.count != input.list.count))
        return failed((struct draw_failure){
            .kind = DRAW_FAILURE_DRAWER,
            .drawer = format("{} expects 5 arguments, received {}", request->surface, input.list.count)});
    if (!request_fits(request))
        return unavailable(TEXT("logic ABI message too large"));

    struct draw_recorder *slot = draw_recorders_entry(&worker->recorders, request->recorder, nullptr);
    if (slot->generation != request->identity.generation)
        *slot = (struct draw_recorder){.generation = request->identity.generation};
    struct list_writer list;
    struct slice why;
    if (!caltrain_record_2d(&slot->map, request->environment.p3, request->surface, input.list,
                            request->content.width, request->content.height, &list, &why)
        || (list.ops && !canvas_commands_validate_list(list.bytes, &why))) {
        draw_recorders_remove(&worker->recorders, request->recorder, nullptr);
        return failed((struct draw_failure){.kind = DRAW_FAILURE_DRAWER, .drawer = why});
    }
    struct api_reply reply = {.kind = API_REPLY_DRAWN, .drawn.ok = true};
    if (list.ops)
        PUSH(&reply.drawn.value.lists, list.bytes);
    return reply;
}
#endif

static struct api_reply draw(struct draw_worker *worker, const struct draw_request *request) {
    if (atomic_load(&worker->wake->stopped))
        return unavailable(format("{}: drawing executor stopped", request->surface));
#if EXACT_RUST_SOURCES && EXACT_CALTRAIN
    if (slice_is(request->surface, "map"))
        return draw_map(worker, request);
#endif
    return failed((struct draw_failure){.kind = DRAW_FAILURE_UNKNOWN_SURFACE,
                                         .unknown_surface = request->surface});
}

static bool receive(struct draw_worker *worker, void *value) {
    struct channel_receiver *tasks = worker->tasks;
    thread_idle_begin();
    enum channel_answer status = channel_wait(tasks);
    thread_idle_end();
    return status == CHANNEL_OK && channel_try_receive(tasks, value) == CHANNEL_OK;
}

static void finish(struct draw_worker *worker) {
    channel_receiver_drop(worker->tasks);
    channel_sender_drop(worker->replies);
    release_wake(worker->wake);
}

static void *draw_loop(void *context) {
    struct draw_worker *worker = context;
    struct draw_work task;
    while (receive(worker, &task)) {
        if (!atomic_fetch_add(&worker->room, 1))
            worker->wake->signal(worker->wake->context);
        if (task.retire)
            draw_recorders_remove(&worker->recorders, task.recorder, nullptr);
        else
            settle(worker->wake, worker->replies, task.request.capability, draw(worker, &task.request));
    }
    finish(worker);
    return nullptr;
}

#if DRAW_SOURCE_CALLS
// Calls can block independently of drawing and never consume a drawing slot.
static void *source_loop(void *context) {
    struct draw_worker *worker = context;
    struct source_job *job;
    while (receive(worker, &job)) {
        if (atomic_load(&job->cancelled) || atomic_load(&worker->wake->stopped))
            continue;
        struct api_reply reply = apple_sources_reply(job->call.source, job->call.args);
        if (!atomic_load(&job->cancelled))
            settle(worker->wake, worker->replies, job->call.capability, reply);
    }
    finish(worker);
    return nullptr;
}

static bool forget_job(struct draw_carrier *self, uint64_t ticket, struct source_job **job) {
    if (!source_jobs_remove(&self->pending, ticket, job))
        return false;
    self->pending.at[self->pending.count] = (struct source_jobs_entry){};
    return true;
}

static void cancel_jobs(struct draw_carrier *self, struct core_drawing *engine) {
    struct u64_list cancelled = drawing_take_cancelled(engine);
    EACH (ticket, cancelled) {
        struct source_job *job;
        if (forget_job(self, *ticket, &job))
            atomic_store(&job->cancelled, true);
        else
            PUSH(&self->wire_cancelled, *ticket);
    }
}

static void post_calls(struct draw_carrier *self, struct core_drawing *engine) {
    struct api_call_drawing_capability_list calls = drawing_take_calls(engine);
    EACH (call, calls) {
        struct source_job *job = NEW(struct source_job);
        job->call = *call;
        atomic_init(&job->cancelled, false);
        uint64_t ticket = drawing_info(&call->capability).ticket;
        source_jobs_put(&self->pending, ticket, job);
        if (channel_try_send(self->queries, &job) != CHANNEL_OK) {
            struct api_reply reply = {.kind = API_REPLY_CALLED};
            reply.called.error = api_call_failure_new(API_CALL_FAILURE_KIND_UNAVAILABLE,
                                                       TEXT("the app's source worker stopped"));
            settle(self->worker->wake, self->answers, call->capability, reply);
        }
    }
}
#endif

static bool start_worker(struct draw_worker *worker, struct channel_sender *answers,
                         struct channel_sender **tasks, size_t size, size_t capacity, struct slice name,
                         void *(*run)(void *), struct slice *error) {
    if (!channel_open(size, capacity, tasks, &worker->tasks)) {
        *error = TEXT("the worker queue could not be opened");
        return false;
    }
    atomic_fetch_add(&worker->wake->owners, 1);
    worker->replies = channel_sender_clone(answers);
    struct file_error failure;
    struct thread *thread;
    if (!thread_spawn(name, 0, run, worker, &thread, &failure)) {
        finish(worker);
        *error = format("the {} worker did not start: {}", name, failure.text);
        return false;
    }
    thread_detach(thread);
    return true;
}

struct draw_carrier *draw_carrier_start(uintptr_t wake, void (*signal)(uintptr_t),
                                        void (*release)(uintptr_t), struct slice *error) {
    struct draw_carrier *self = NEW(struct draw_carrier);
    self->worker = NEW(struct draw_worker);
    atomic_init(&self->worker->room, DRAW_CAPACITY);
    struct wake_handle *handle = NEW(struct wake_handle);
    handle->context = wake;
    handle->signal = signal;
    handle->release = release;
    atomic_init(&handle->owners, 1);
    atomic_init(&handle->stopped, false);
    self->worker->wake = handle;
    if (!channel_open(sizeof(struct drawing_capability_api_reply_pair), SIZE_MAX,
                      &self->answers, &self->replies)) {
        *error = TEXT("the drawing reply queue could not be opened");
        goto failed_start;
    }
    if (!start_worker(self->worker, self->answers, &self->tasks, sizeof(struct draw_work),
                      DRAW_CAPACITY, TEXT("exact.draw"), draw_loop, error))
        goto failed_start;
#if DRAW_SOURCE_CALLS
    struct draw_worker *source = NEW(struct draw_worker);
    source->wake = handle;
    if (!start_worker(source, self->answers, &self->queries, sizeof(struct source_job *), SIZE_MAX,
                      TEXT("exact.sources"), source_loop, error))
        goto failed_start;
#endif
    return self;

failed_start:
    draw_carrier_close(self);
    return nullptr;
}

void draw_carrier_close(struct draw_carrier *self) {
    if (!self)
        return;
    struct wake_handle *wake = self->worker->wake;
    atomic_store(&wake->stopped, true);
    channel_receiver_drop(self->replies);
    channel_sender_drop(self->answers);
    channel_sender_drop(self->tasks);
#if DRAW_SOURCE_CALLS
    channel_sender_drop(self->queries);
#endif
    // Detached workers retain the wake context until their last in-flight callback returns.
    release_wake(wake);
}

static enum channel_answer post(struct draw_carrier *self, const struct draw_work *task) {
    struct draw_worker *worker = self->worker;
    if (atomic_load(&worker->wake->stopped))
        return CHANNEL_DISCONNECTED;
    size_t room = atomic_load(&worker->room);
    while (room && !atomic_compare_exchange_weak(&worker->room, &room, room - 1)) {
    }
    if (!room)
        return CHANNEL_FULL;
    enum channel_answer status = channel_try_send(self->tasks, task);
    if (status != CHANNEL_OK)
        atomic_fetch_add(&worker->room, 1);
    return status;
}

// The source worker and the wire loader can poll in either order on the owner turn.
struct u64_list draw_carrier_take_cancelled([[maybe_unused]] struct draw_carrier *self,
                                            struct core_drawing *engine) {
#if DRAW_SOURCE_CALLS
    cancel_jobs(self, engine);
    return TAKE(&self->wire_cancelled);
#else
    return drawing_take_cancelled(engine);
#endif
}

bool draw_carrier_pump(struct draw_carrier *self, struct core_drawing *engine, size_t *work,
                       struct slice *error) {
#if DRAW_SOURCE_CALLS
    if (self->pending.count)
        cancel_jobs(self, engine);
#endif
    struct drawing_capability_api_reply_pair pair;
    while (channel_try_receive(self->replies, &pair) == CHANNEL_OK) {
        if (pair.second.kind == API_REPLY_DRAWN) {
            if (work)
                ++work[1];
        }
#if DRAW_SOURCE_CALLS
        else if (!forget_job(self, drawing_info(&pair.first).ticket, nullptr))
            continue;
#endif
        drawing_deliver(engine, &pair.first, pair.second);
    }
#if DRAW_SOURCE_CALLS
    post_calls(self, engine);
#endif
    struct u64_list retired = drawing_take_draw_retirements(engine);
    EXTEND(&self->retirements, retired);
    uint32_t sent = 0;
    EACH (recorder, self->retirements) {
        struct draw_work task = {.retire = true, .recorder = *recorder};
        enum channel_answer status = post(self, &task);
        if (status == CHANNEL_FULL) {
            REMOVE(&self->retirements, 0, sent);
            return true;
        }
        if (status == CHANNEL_DISCONNECTED)
            break;
        ++sent;
    }
    self->retirements.count = 0;
    drawing_draw_queue_room(engine, atomic_load(&self->worker->wake->stopped)
                                        ? SIZE_MAX : atomic_load(&self->worker->room));
    struct draw_request_list requests;
    if (!drawing_take_draws(engine, &requests, error))
        return false;
    EACH (request, requests) {
        if (work)
            ++work[0];
        struct draw_work task = {.request = *request};
        enum channel_answer status = post(self, &task);
        if (status == CHANNEL_FULL)
            settle(self->worker->wake, self->answers, request->capability,
                   failed((struct draw_failure){.kind = DRAW_FAILURE_FULL}));
        else if (status == CHANNEL_DISCONNECTED)
            drawing_deliver(engine, &request->capability, unavailable(TEXT("the drawing worker stopped")));
    }
    return true;
}
#endif
