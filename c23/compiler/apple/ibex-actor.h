// js/ibex/src/actor.rs
#ifndef COMPILER_APPLE_IBEX_ACTOR_H
#define COMPILER_APPLE_IBEX_ACTOR_H
#include "ibex-carrier.h"

#if APPLE_SESSION_DATA_ACTOR && APPLE_SESSION_IBEX_CARRIER && APPLE_SESSION_APP_MODULES
struct ibex_actor_identity {
    uint64_t session, account_partition_epoch;
    struct u8_x32 bytecode_digest;
    uint64_t runtime_generation;
};

// Each retirement creates a distinct instance, even if all identity fields match.
struct ibex_actor_ticket {
    const void *instance;
    uint64_t id;
};

// The actor stays on the worker. Tokens and detached fetches live on the collected heap.
struct ibex_actor_runtime {
    void *(*new_stateful)(uint64_t epoch, struct slice *error);
    void (*close)(void *vm);
    void (*bind)(void *vm, struct ibex_actor_identity identity);
    const void *(*instance)(const void *vm);
    void (*retire)(void *vm);
    bool (*start_local_call)(void *vm, const void *instance, void *app, struct slice source,
                             struct u8_list args, struct ibex_actor_ticket *out, struct api_call_failure *error);
    bool (*take_request)(void *vm, struct ibex_local_request *out);
    void (*complete_reply)(void *vm, const void *instance, uint64_t id, struct u8_list_api_call_failure_result result);
    bool (*take_diagnostic)(void *vm, struct slice *out);
    bool (*take_reply)(void *vm, struct ibex_actor_ticket *ticket, struct api_reply *out);
#if EXACT_APP_HTTP
    void (*enable_http)(void *vm);
    void *(*take_fetch)(void *vm);
    void *(*send_fetch)(void *fetch, struct sender_data_capability sender);
    void (*complete_fetch)(void *vm, void *reply);
#endif
};
extern const struct ibex_actor_runtime IBEX_ACTOR_RUNTIME;
#endif
#endif
