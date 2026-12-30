#ifndef APPLE_URL_SESSION_H
#define APPLE_URL_SESSION_H
#include "apple.h"
#include "../base/socket.h"
#include "../base/thread.h"
#include "mac-calls/work.h"

#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
#if EXACT_APP_UPLOAD
#include <stdatomic.h>
struct upload_progress {
    _Atomic uint64_t sent, total;
};
struct upload_part {
    int file;
    uint64_t start, length;
    struct upload_progress *progress;
};
#endif

// The carrier checks the URL, headers, grants and all resolved addresses before selecting the peer.
struct url_request {
    struct slice url, method, host;
    struct socket_address peer;
    struct slice_slice_pair_list headers;
    struct u8_list body;
#if EXACT_APP_UPLOAD
    const struct upload_part *file;
#endif
#if EXACT_APP_DOWNLOAD
    bool saves;
#endif
};
struct url_pending;
struct url_response {
    void *owner;
    uint64_t ticket;
    struct url_pending *pending;
    uint16_t status;
    struct slice_slice_pair_list headers;
    struct channel_receiver *events, *refusal;
};
void *mac_http_new(void);
#if APPLE_SESSION_DATA_ACTOR
void *mac_http_actor_new(void);
#endif
void mac_http_enter(void *http, uint64_t ticket);
void mac_http_issue(void *http, mac_batch calls);
void mac_http_finish(void *http, mac_answers answers);
void mac_http_retain(void *http, struct core_engine_core_engine *engine);

// Only the carrier calls this, after admission. Drop the response on every successful start,
// including when the response head exceeds the budget or reading the body fails.
bool url_session_start(const struct sender_data_capability *sender, const struct url_request *request,
                       struct url_response *response, struct slice *error);
void url_session_release(struct url_response *response);
bool url_session_events(struct channel_sender **sender, struct channel_receiver **receiver);
bool url_session_response(struct url_response *response, bool (*reserve)(void *, size_t, struct slice *),
                          void *context, struct slice *error);
// The empty chunk marks the end of the body.
bool url_session_chunk(struct url_response *response, struct slice *chunk, struct slice *error);
void url_session_response_drop(struct url_response *response);
#endif
#endif
