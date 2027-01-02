// session/verify/src/world.rs::Process, transported over exact_engine_carrier's line protocol.
#ifndef EXACT_SELECTION_VERIFY_PROCESS_TRANSPORT_H
#define EXACT_SELECTION_VERIFY_PROCESS_TRANSPORT_H

#include <stddef.h>
#include <stdint.h>

enum verify_carrier_event {
    VERIFY_CARRIER_ANSWERED,
    VERIFY_CARRIER_ENDED,
    VERIFY_CARRIER_WRITE_FAILED,
    VERIFY_CARRIER_TIMEOUT,
    VERIFY_CARRIER_CANCELLED,
};

struct verify_process_transport;
void verify_process_transport_set_cancel(struct verify_process_transport *process, void *context,
                                         bool (*cancelled)(void *));

// executable is one argv word. arguments are exact argv words; no shell is involved.
// stdin/stdout are piped and stderr is inherited, like Rust's Carrier::start.
// On failure, *error is malloc-owned and the caller frees it.
struct verify_process_transport *verify_process_transport_spawn(
    const char *executable, const char *const *arguments, size_t argument_count,
    const char **error);

// args are the plan-value encoding bytes; Rust serializes Vec<u8> as a JSON number array.
// reply_json is a borrowed complete JSON value, valid until the next receive or drop.
enum verify_carrier_event verify_process_transport_ask(
    struct verify_process_transport *process, uint64_t key,
    const uint8_t *source, size_t source_count,
    const uint8_t *args, size_t args_count, uint64_t timeout_ms,
    void *arena, uint64_t *answered_key, const uint8_t **reply_json,
    size_t *reply_json_count, const char **error);

// Cancels the owned child: close stdin, SIGKILL if still running, and waitpid it.
void verify_process_transport_cancel(struct verify_process_transport *process);
// Same teardown as Rust Carrier::drop; idempotent for NULL.
void verify_process_transport_drop(struct verify_process_transport *process);

#endif
