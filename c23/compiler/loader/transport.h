// loader/src/lib.rs and core.rs
#ifndef EXACT_LOADER_TRANSPORT_H
#define EXACT_LOADER_TRANSPORT_H
#include "../core-engine/core-engine.h"

#if EXACT_APPLE_CANVAS && EXACT_CANVAS_DRAW && CORE_ENGINE_CANVAS_DRAW
// A loader and all its waiters belong to one engine incarnation. Dispatch at waiter
// boundaries so coalescing, cache hits and revalidation follow the same engine path.
struct loader_engine {
    void *context;
    struct u64_list (*take_cancelled)(void *context);
    void (*issued)(void *context, const struct api_work_data_capability *work);
    enum verdict (*deliver)(void *context, const struct data_capability *capability, struct api_reply reply);
};
void loader_bind_engine(struct core_state_data_capability *state, struct loader_engine engine);
#endif

struct loader_transport {
    void *context;
    void (*start)(void *context, struct exchange exchange, const struct api_work_unit *request);
    void (*abort)(void *context, const struct exchange *exchange);
};

struct exchange_verdict_pair_list loader_pump_ready(struct core_state_data_capability *state,
                                                     struct core_engine_core_engine *engine,
                                                     struct loader_transport transport, uint64_t now,
                                                     size_t *already_reported);
#endif
