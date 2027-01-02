// session/src/handles.rs: session-owned verify handles and waits.
#ifndef EXACT_SELECTION_SESSION_HANDLES_H
#define EXACT_SELECTION_SESSION_HANDLES_H

#include "session-connection.h"
#include "session-state.h"

struct session_handles;

// The token is a live atomic_bool owned by the session handle until the worker returns.
bool session_verify_cancelled(void *token);
struct session_handles *session_handles_new(struct slice app, struct slice dir);
bool session_handles_start_verify(struct session_handles *handles, const struct json *request,
                                  struct json *handle, struct session_refused *refused);
bool session_handles_has(const struct session_handles *handles, struct slice handle);
bool session_handles_list(struct session_handles *handles, struct json *answer);
bool session_handles_wait(struct session_handles *handles, struct slice handle,
                          uint64_t within_ms, uint64_t seq, struct channel_sender *reply,
                          bool *pending, struct json *answer, struct session_refused *refused,
                          struct slice *checkpoint);
int64_t session_handles_deadline(const struct session_handles *handles);
bool session_handles_poll(struct session_handles *handles);
void session_handles_expire_at(struct session_handles *handles, int64_t now_ns,
                               struct slice checkpoint);
void session_handles_close(struct session_handles *handles);

#endif
