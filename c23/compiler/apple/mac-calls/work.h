// apple/src/mac_calls.rs
#ifndef APPLE_MAC_CALLS_WORK_H
#define APPLE_MAC_CALLS_WORK_H
#include "../apple.h"
#include "../../base/thread.h"

#if EXACT_MAC_STORE || APPLE_SESSION_IBEX_CARRIER
// The ordinary calls of a Core session always carry data capabilities. The selected engine's
// batch may also carry a drawing envelope, which the worker must return unchanged.
#if EXACT_SOUNDS
typedef struct data_capability mac_ticket;
typedef struct api_call_data_capability mac_call;
typedef struct api_call_data_capability_list mac_batch;
typedef struct data_capability_api_reply_pair_list mac_answers;
#else
typedef struct drawing_capability mac_ticket;
typedef struct api_call_drawing_capability mac_call;
typedef struct api_call_drawing_capability_list mac_batch;
typedef struct drawing_capability_api_reply_pair_list mac_answers;
#endif

static inline struct data_capability mac_data(mac_ticket ticket) {
#if EXACT_SOUNDS
    return ticket;
#else
    if (ticket.value.kind != DRAWING_DOOR_ORDINARY)
        UNREACHABLE("a draw cannot enter the app worker");
    return ticket.value.ordinary.first;
#endif
}

static inline mac_ticket mac_ordinary(struct data_capability cap) {
#if EXACT_SOUNDS
    return cap;
#else
    return (mac_ticket){.value = {.kind = DRAWING_DOOR_ORDINARY, .ordinary.first = cap}};
#endif
}

#if EXACT_MAC_STORE
// The app supplies the store and its declared sources alongside the selected archive.
struct mac_store {
    struct slice sources;
    void *(*open)(struct slice library, struct slice *error);
    struct api_reply (*call)(void *store, struct slice source, struct u8_list args);
    void (*close)(void *store);
};
extern const struct mac_store MAC_STORE;
#endif

struct mac_message {
#if EXACT_MAC_STORE
    struct mac_calls_wake discard;
#endif
    struct mac_calls_request request;
};

#if APPLE_SESSION_IBEX_CARRIER && APPLE_SESSION_APP_MODULES
struct mac_dispatch {
    struct data_capability capability;
    void *request;
    uint64_t id;
#if APPLE_SESSION_DATA_ACTOR
    struct lease_option lease;
    void *actor;
#endif
};
struct app_modules_nested_data_capability_list worker_drain_nested(const struct worker *self);
void jobs_drop(struct jobs *self);
#endif

#if APPLE_SESSION_DATA_ACTOR
// One name per line, supplied by the product that selected the actor.
extern const struct actor_sources MAC_ACTOR_SOURCES;
struct scope actor_scope_new(void);
void actor_drop(struct actor *self);
struct data_capability_api_reply_pair_list actor_start(struct actor *self, void *ibex,
                                                        struct api_call_data_capability call, struct lease lease,
                                                        struct channel_sender *dispatch);
struct data_capability_api_reply_pair_list actor_complete(struct actor *self, void *actor,
    struct u8_list_api_call_failure_result_option result, struct channel_sender *dispatch);
#if EXACT_APP_HTTP
void actor_configure_http(struct actor *self, struct sender_data_capability sender, struct channel_sender *resume);
struct data_capability_api_reply_pair_list actor_fetched(struct actor *self, void *reply,
    struct lease lease, struct data_capability cap, struct channel_sender *dispatch);
#endif
#endif
#endif
#endif
