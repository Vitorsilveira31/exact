// Session-owned services at the boundary between the Apple host and the .ibc runtime.
#ifndef COMPILER_APPLE_IBEX_CARRIER_H
#define COMPILER_APPLE_IBEX_CARRIER_H
#include "apple.h"

#if APPLE_SESSION_SHARE_HANDLER
struct ibex_stateless_call {
    struct slice module, name;
    struct u8_list bytecode;
    const struct js_value_shape *arguments;
    struct js_value_shape result;
    struct plan_value_list values;
    size_t memory_limit_bytes, max_stack_bytes;
    uint64_t runaway_timeout_ms;
    bool disable_eval, freeze_intrinsics;
    bool allow_clock, allow_crypto_random;
};

// Run once in a fresh realm, with no access to the app's carrier or services.
bool ibex_stateless_call(const struct ibex_stateless_call *call, struct plan_value *out);
#endif

#if APPLE_SESSION_IBEX_CARRIER
struct ibex_secret_store {
    const void *context;
    bool (*read)(const void *, struct slice, struct slice_option *, struct slice *);
    bool (*write)(const void *, struct slice, struct slice_option_option, struct slice_option,
                  bool *, struct slice *);
};

#if APPLE_SESSION_APP_MODULES
struct ibex_local_request {
    uint64_t id;
    struct slice package, operation;
    struct u8_list args;
};
LIST(ibex_local_requests, struct ibex_local_request);
const struct modules_row *ibex_local_operation(const struct plan *plan,
                                               const struct ibex_local_request *request, bool background);

typedef void (*ibex_local_start)(void *, uint64_t, const uint8_t *, size_t, const uint8_t *, size_t);
void *exact_ibex_local_bridge_create(void);
void exact_ibex_local_bridge_complete(void *raw, uint64_t id, bool ok, const uint8_t *body, size_t length);
void exact_ibex_local_bridge_cancel(void *raw);
void exact_ibex_local_bridge_free(void *raw);
#endif

// The runtime verifies the module and binds its imports only to grants in the verified bytecode.
// Its handles live on the collected heap for as long as the carrier or call holds them.
struct ibex_runtime {
    void *(*from_plan)(const struct plan *, struct u8_list bytecode, struct slice *error);
    bool (*with_secret_store)(void *runtime, struct ibex_secret_store store, struct slice *error);
#if EXACT_APP_HTTP
    bool (*with_http_transport)(void *runtime, struct sender_data_capability sender, struct slice *error);
#endif
    struct api_reply (*reply)(void *runtime, struct slice_protocol_kind_pair_option target,
                              struct slice source, struct u8_list args);
    void (*close)(void *runtime);
#if APPLE_SESSION_APP_MODULES
    void *(*start_local_call)(void *runtime, struct slice source, struct u8_list args);
    void *(*start_local_answer)(void *runtime, const struct api_call_data_capability *call,
                                struct protocol_kind kind);
    bool (*take_reply)(void *job, struct api_reply *reply);
    struct ibex_local_requests (*take_requests)(void *job);
    bool (*complete_reply)(void *job, uint64_t id, struct u8_list_api_call_failure_result result);
    void (*drop_call)(void *job);
#endif
};

const struct ibex_runtime *apple_ibex_provider(const struct apple_ibex_carrier *holder);
void *apple_ibex_runtime(const struct apple_ibex_carrier *holder);
#if EXACT_APP_HTTP
bool apple_ibex_configure_http(struct apple_ibex_carrier *holder, struct sender_data_capability sender);
#endif

bool exact_ibex_carrier_call(void *raw, const uint8_t *source, size_t source_len,
                             const uint8_t *args, size_t args_len, const uint8_t **out_ptr, size_t *out_len);
const uint8_t *exact_ibex_carrier_error(void *raw, size_t *len);
void exact_ibex_carrier_free(void *raw);
bool exact_ibex_carrier_pump_session(void *session, void *carrier);
#endif
#endif
