// engine/worker/src/lib.rs. Android posts input and settlements, and reads one publication at a time.
#include "worker.h"
#include "../base/host.h"
#include "../base/thread.h"

enum { CAPACITY = 65 };
enum command_kind { INPUT, ACCEPT, REFUSE };
struct command {
    uint64_t sequence;
    enum command_kind kind;
    union {
        struct api_event input;
        struct acknowledgement ack;
    };
};

// The worker can wait outside a heap call. Only these uncollected fields are read while idle.
struct signals {
    struct mutex *lock, *gate;
    struct condition *ready;
    unsigned count;
    bool retry, stopping, closed;
};

struct android_worker {
    struct signals *signals;
    struct android_wake wake;
    const struct android_app *app;
    struct api_viewport viewport;
    uint64_t id;
    struct core_engine_core_engine *engine;
    struct slice boot_error;

    // Only the queue and publication cross threads. Neither an engine call nor a wake holds lock.
    struct command queue[CAPACITY];
    unsigned first;
    uint64_t next;
    bool active, notified, deferred;
    struct android_publication published;
};

static bool enqueue(struct android_worker *worker, struct command call, uint64_t *sequence,
                    struct slice *error) {
    struct signals *signals = worker->signals;
    mutex_lock(signals->lock);
    unsigned reserved = call.kind == INPUT ? 1 + worker->active : 0;
    if (signals->stopping || signals->count + reserved >= CAPACITY) {
        bool stopped = signals->stopping;
        mutex_unlock(signals->lock);
        enum verdict verdict = stopped ? VERDICT_ENDED : VERDICT_QUEUE_FULL;
        *error = format("{}: {}", stopped ? "Ended" : "QueueFull", verdict_fix(verdict));
        return false;
    }
    *sequence = call.sequence = ++worker->next;
    worker->queue[(worker->first + signals->count) % CAPACITY] = call;
    signals->count++;
    condition_signal(signals->ready);
    mutex_unlock(signals->lock);
    return true;
}

bool android_post(struct android_worker *worker, struct api_event input, uint64_t *sequence,
                  struct slice *error) {
    return enqueue(worker, (struct command){.kind = INPUT, .input = input}, sequence, error);
}

bool android_settle(struct android_worker *worker, struct acknowledgement ack, bool ok, uint64_t *sequence,
                    struct slice *error) {
    return enqueue(worker, (struct command){.kind = ok ? ACCEPT : REFUSE, .ack = ack}, sequence, error);
}

struct android_publication android_receive(struct android_worker *worker) {
    struct signals *signals = worker->signals;
    mutex_lock(signals->lock);
    struct android_publication batch = TAKE(&worker->published);
    worker->notified = false;
    if (worker->deferred && (batch.revision || batch.diagnostic.length)) {
        signals->retry = true;
        condition_signal(signals->ready);
    }
    mutex_unlock(signals->lock);
    return batch;
}

static enum verdict dispatch(struct core_engine_core_engine *engine, struct command call) {
    if (!engine)
        return VERDICT_ENDED;
    if (call.kind == ACCEPT)
        return core_engine_core_engine_acknowledge(engine, call.ack);
    if (call.kind == REFUSE)
        return core_engine_core_engine_refuse(engine, call.ack);
    enum verdict result = core_engine_core_engine_post(engine, call.input);
    if (result == VERDICT_QUEUED) {
        result = core_engine_core_engine_run(engine);
        core_engine_core_engine_forget_turns(engine, core_engine_core_engine_next_turn_index(engine));
    }
    return result;
}

static bool occupied(const struct android_worker *worker) {
    return worker->published.revision || worker->published.diagnostic.length;
}

static void publish(struct android_worker *worker, uint64_t sequence, enum verdict verdict) {
    struct signals *signals = worker->signals;
    mutex_lock(signals->lock);
    bool take = !signals->count && !occupied(worker);
    if (!signals->count) {
        worker->deferred = !take;
        signals->retry = false;
    }
    mutex_unlock(signals->lock);

    struct scene_revision *revision = nullptr;
    struct slice diagnostic = {};
    if (take && worker->engine) {
        struct scene_revision_option next = {};
        if (core_engine_core_engine_take_revision(worker->engine, &next, &diagnostic) && next.some)
            revision = BOX(next.value);
    } else if (take) {
        diagnostic = TAKE(&worker->boot_error);
    }

    mutex_lock(signals->lock);
    bool available = revision || diagnostic.length;
    if (available) {
        worker->published.revision = revision;
        worker->published.diagnostic = diagnostic;
    }
    if (sequence) {
        PUSH(&worker->published.notifications, (struct u64_verdict_pair){sequence, verdict});
        available |= verdict != VERDICT_ACCEPTED && verdict != VERDICT_QUEUED && verdict != VERDICT_IDLE
                     && verdict != VERDICT_DROPPED;
    }
    worker->active = false;
    bool notify = available && !worker->notified;
    worker->notified |= available;
    mutex_unlock(signals->lock);

    if (notify) {
        mutex_lock(signals->gate);
        if (!signals->closed)
            worker->wake.invoke(worker->wake.context);
        mutex_unlock(signals->gate);
    }
}

static void step(struct android_worker *worker) {
    struct signals *signals = worker->signals;
    mutex_lock(signals->lock);
    if (signals->stopping) {
        mutex_unlock(signals->lock);
        return;
    }
    struct command call = {};
    if (signals->count) {
        call = TAKE(&worker->queue[worker->first]);
        worker->first = (worker->first + 1) % CAPACITY;
        signals->count--;
        worker->active = true;
    } else {
        signals->retry = false;
    }
    mutex_unlock(signals->lock);
    enum verdict verdict = call.sequence ? dispatch(worker->engine, call) : VERDICT_IDLE;
    publish(worker, call.sequence, verdict);
}

static void free_signals(struct signals *signals) {
    condition_free(signals->ready);
    mutex_free(signals->gate);
    mutex_free(signals->lock);
    heap_release(signals);
}

static void *run(void *argument) {
    struct android_worker *worker = argument;
    struct signals *signals = worker->signals;
    worker->engine = android_boot(worker->app, worker->id, worker->viewport, &worker->boot_error);
    publish(worker, 0, VERDICT_IDLE);
    for (;;) {
        thread_idle_begin();
        mutex_lock(signals->lock);
        while (!signals->stopping && !signals->count && !signals->retry)
            condition_wait(signals->ready, signals->lock);
        bool stopping = signals->stopping;
        mutex_unlock(signals->lock);
        thread_idle_end();
        if (stopping)
            break;
        step(worker);
    }
    worker->wake.release(worker->wake.context);
    free_signals(signals);
    collect_soon();
    return nullptr;
}

struct android_worker *android_start(const struct android_app *app, uint64_t id, struct api_viewport viewport,
                                     struct android_wake wake, struct slice *error) {
    struct android_worker *worker = NEW(struct android_worker);
    worker->signals = heap_allocate(sizeof *worker->signals);
    worker->signals->lock = mutex_new();
    worker->signals->gate = mutex_new();
    worker->signals->ready = condition_new();
    worker->app = app;
    worker->id = id;
    worker->viewport = viewport;
    worker->wake = wake;
    struct thread *thread;
    struct file_error failure = {};
    if (!thread_spawn(TEXT("exact.engine"), 0, run, worker, &thread, &failure)) {
        free_signals(worker->signals);
        *error = format("start the session's engine thread: {}", failure.text);
        return nullptr;
    }
    thread_detach(thread);
    return worker;
}

void android_stop(struct android_worker *worker) {
    struct signals *signals = worker->signals;
    mutex_lock(signals->gate);
    signals->closed = true;
    mutex_unlock(signals->gate);
    mutex_lock(signals->lock);
    signals->stopping = true;
    condition_signal(signals->ready);
    mutex_unlock(signals->lock);
}
