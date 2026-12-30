#ifndef EXACT_ANDROID_HYBRID_IBEX_H
#define EXACT_ANDROID_HYBRID_IBEX_H
#include "hybrid.h"

#if EXACT_APP_HTTP && (!ANDROID_IBEX_CARRIER || !EXACT_LOCAL_CALLS)
#error "exact_app_http needs ibex-carrier and exact_local_calls"
#endif
#if EXACT_RUST_SOURCES && (ANDROID_IBEX_CARRIER || EXACT_LOCAL_CALLS)
#error "only one carrier may drain app sources"
#endif

#if ANDROID_IBEX_CARRIER
struct hybrid_ibex_request {
    uint64_t id;
    struct slice package, operation;
    struct u8_list args;
};
LIST(hybrid_ibex_requests, struct hybrid_ibex_request);
struct hybrid_http_transport;

// The runtime verifies the plan, bytecode and grants before binding any imports.
// Only the worker receives a transport. Calls on the owner cannot send requests.
struct hybrid_ibex_runtime {
    void *(*open)(const struct plan *plan, struct u8_list code, const struct hybrid_http_transport *transport,
                  struct slice *error);
    void (*close)(void *runtime);
    struct api_reply (*answer)(void *runtime, const struct api_call_data_capability *call);
#if EXACT_LOCAL_CALLS
    void *(*start)(void *runtime, const struct api_call_data_capability *call);
    bool (*take_reply)(void *call, struct api_reply *out);
    struct hybrid_ibex_requests (*take_requests)(void *call);
    bool (*complete)(void *call, uint64_t id, const struct u8_list_api_call_failure_result *result);
    void (*drop)(void *call);
#endif
#if EXACT_APP_HTTP
    bool (*sends)(void *runtime, const struct api_call_data_capability *call);
#endif
};
#if EXACT_IBEX_VM
const struct hybrid_ibex_runtime *hybrid_ibex_provider(void);
#endif

struct hybrid_ibex {
    const struct hybrid_ibex_runtime *api;
    void *runtime;
    struct u8_list code;
};

bool hybrid_ibex_open(struct hybrid_session *s, struct u8_list code, struct slice *error);
void hybrid_ibex_close(struct hybrid_session *s);
struct api_reply hybrid_ibex_answer(struct hybrid_session *s, const struct api_call_data_capability *call);
#if EXACT_LOCAL_CALLS
void *hybrid_ibex_begin(struct hybrid_ibex *ibex, const struct api_call_data_capability *call);
void *hybrid_ibex_start(struct hybrid_session *s, const struct api_call_data_capability *call);
bool hybrid_ibex_take_reply(void *call, struct api_reply *out);
struct hybrid_ibex_requests hybrid_ibex_take_requests(void *call);
bool hybrid_ibex_complete(void *call, uint64_t id, const struct u8_list_api_call_failure_result *result);
void hybrid_ibex_drop(void *call);
#else
bool hybrid_drive_ibex(struct hybrid_session *s);
#endif
#endif

#if EXACT_RUST_SOURCES
struct hybrid_source_registration {
    struct slice_list names;
    void *(*start)(void (*wake)(void *), void *context);
    void (*pump)(void *provider, struct hybrid_session *s, uint64_t now_ms);
    void (*close)(void *provider);
};
const struct hybrid_source_registration *hybrid_linked_sources(void);
bool hybrid_sources_open(struct hybrid_session *s, void (*wake)(void *), struct slice *error);
void hybrid_sources_close(struct hybrid_session *s);
bool hybrid_dispatch_sources(struct hybrid_session *s, uint64_t now_ms);
struct api_call_data_capability_list hybrid_source_calls(struct hybrid_session *s, uint64_t now_ms);
struct u64_list hybrid_source_cancels(struct hybrid_session *s);
enum verdict hybrid_source_complete(struct hybrid_session *s, const struct data_capability *cap,
                                    struct u8_list_api_call_failure_result result, uint64_t now_ms);
struct u32_u32_pair hybrid_http_counts(const struct hybrid_session *s);
#endif
#endif
