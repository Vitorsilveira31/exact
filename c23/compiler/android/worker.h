// The subset of engine/worker/src/lib.rs used by android/session/src/boot.rs.
#ifndef EXACT_ANDROID_WORKER_H
#define EXACT_ANDROID_WORKER_H
#include "session.h"
#include "../core-engine/core-engine.h"

struct android_app {
    struct plan_input input;
    struct core_plan_links links;
    struct slice files, cache;
};

struct android_worker;
struct android_notifications {
    struct u64_verdict_pair *at;
    uint32_t count, room;
};
struct android_publication {
    struct scene_revision *revision;
    struct slice diagnostic;
    struct android_notifications notifications;
};

struct core_engine_core_engine *android_boot(const struct android_app *app, uint64_t id,
                                             struct api_viewport viewport, struct slice *error);

struct android_worker *android_start(const struct android_app *app, uint64_t id, struct api_viewport viewport,
                                     struct android_wake wake, struct slice *error);
void android_stop(struct android_worker *worker);
struct android_publication android_receive(struct android_worker *worker);
bool android_post(struct android_worker *worker, struct api_event input, uint64_t *sequence,
                  struct slice *error);
bool android_settle(struct android_worker *worker, struct acknowledgement ack, bool ok, uint64_t *sequence,
                    struct slice *error);
#endif
