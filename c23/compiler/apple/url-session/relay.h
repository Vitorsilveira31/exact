#ifndef APPLE_URL_RELAY_H
#define APPLE_URL_RELAY_H
#include "../url-session.h"

#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
struct url_relay {
    int listener, stop;
    struct socket_address target;
    bool direct;
    struct channel_sender *refused;
};
struct url_pending {
    struct url_session_task task;
    int cancel;
    struct url_relay *relay;
};
bool url_session_prepare(const struct sender_data_capability *sender, const struct url_request *request,
                         struct url_pending *pending, struct url_response *response, struct slice *error);
bool url_session_forward(struct url_relay *relay, struct slice *error);
void url_session_cancel(struct url_pending *pending);
void url_session_discard(struct url_relay *relay);
#endif
#endif
