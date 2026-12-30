// apple/src/url_session.rs
#include "url-session.h"
#include "../base/host.h"

#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
// A cookie starts at a comma when a name and `=` follow it: the text up to the first `,`, `;` or `=`
// must be `=`, not empty, and without white space.
static bool url_session_starts_cookie(struct slice text) {
    text = slice_trim_start(text);
    for (uint32_t end = 0; end < text.length; end++) {
        if (text.at[end] != ',' && text.at[end] != ';' && text.at[end] != '=')
            continue;
        if (end == 0 || text.at[end] != '=')
            return false;
        struct slice name = slice_to(text, end);
        for (uint32_t i = 0; i < name.length;) {
            if (is_whitespace(next_code_point(name, &i)))
                return false;
        }
        return true;
    }
    return false;
}

// url_session.rs:125-141
// `HTTPURLResponse` joins repeated `Set-Cookie` fields with commas. A comma separates two cookies
// when a name and `=` follow it. The comma of an `Expires` date has a day after it.
static struct slice_list url_session_split_cookies(struct slice joined) {
    struct slice_list cookies = {};
    struct slice text = joined;
    for (;;) {
        uint32_t comma = NONE;
        for (uint32_t at = 0; at < text.length && comma == NONE; at++) {
            if (text.at[at] == ',' && url_session_starts_cookie(slice_from(text, at + 1)))
                comma = at;
        }
        if (comma == NONE) {
            PUSH(&cookies, text);
            return cookies;
        }
        PUSH(&cookies, slice_to(text, comma));
        text = slice_trim_start(slice_from(text, comma + 1));
    }
}

// url_session.rs:181-183
void url_session_task_drop(struct url_session_task *self) {
    self->second(self->first, false);
}

// js/ibex/src/capsec_carriers.rs, HttpEvent. Only a reservation carries an owned channel end.
struct event_message {
    enum : uint8_t { URL_RESERVE_HEAD, URL_HEAD, URL_CHUNK, URL_END, URL_TRANSPORT_ERROR } kind;
    union {
        struct {
            size_t bytes;
            struct channel_sender *allow;
        };
        struct {
            uint16_t status;
            struct slice_slice_pair_list headers;
        };
        struct slice bytes_or_error;
    };
};

bool url_session_events(struct channel_sender **sender, struct channel_receiver **receiver) {
    return channel_open(sizeof(struct event_message), 4, sender, receiver);
}

static void discard_event(void *value) {
    struct event_message *event = value;
    if (event->kind == URL_RESERVE_HEAD)
        channel_sender_drop(event->allow);
}

static bool reserve_head(struct channel_sender *events, size_t total) {
    struct event_message msg = {.kind = URL_RESERVE_HEAD, .bytes = total};
    struct channel_receiver *answer;
    if (!channel_open(0, 0, &msg.allow, &answer))
        return false;
    bool sent = channel_send(events, &msg) == CHANNEL_OK;
    if (!sent)
        channel_sender_drop(msg.allow);
    bool accepted = sent && channel_receive(answer, nullptr) == CHANNEL_OK;
    channel_receiver_drop(answer);
    return accepted;
}

static bool send_head(struct channel_sender *events, uint16_t status, struct slice fields) {
    struct event_message msg = {.kind = URL_HEAD, .status = status};
    if (fields.length) {
        if (!text_is_utf8(fields))
            return false;
        struct slice_list lines = slice_split(fields, TEXT("\n"));
        if (lines.count % 2)
            return false;
        for (uint32_t i = 0; i < lines.count; i += 2) {
            struct slice name = lines.at[i], value = lines.at[i + 1];
            if (slice_is_ignore_case(name, "set-cookie")) {
                EACH (cookie, url_session_split_cookies(value))
                    PUSH(&msg.headers, {name, *cookie});
            } else
                PUSH(&msg.headers, {name, value});
        }
        size_t bytes = 3;
        EACH (pair, msg.headers)
            bytes += (size_t)pair->first.length + pair->second.length;
        if (!reserve_head(events, bytes))
            return false;
        EACH (pair, msg.headers) {
            pair->first = slice_copy(pair->first);
            pair->second = slice_copy(pair->second);
        }
    }
    return channel_send(events, &msg) == CHANNEL_OK;
}

bool url_session_event(const void *out, uint8_t kind, uint16_t status, const uint8_t *data, size_t len) {
    HOST_CALL;
    struct channel_sender *events = (struct channel_sender *)out;
    if (kind == 4)
        return reserve_head(events, len);
    if (!data)
        len = 0;
    if (kind == 0)
        return len <= UINT32_MAX
               && send_head(events, status, (struct slice){(const char *)data, (uint32_t)len});
    if (kind == 1) {
        // The delegate chooses the callback length. Limit each of the four queue slots to 64 KiB.
        while (len) {
            uint32_t n = len > 65536 ? 65536 : (uint32_t)len;
            struct event_message msg = {.kind = URL_CHUNK, .bytes_or_error = {copied(data, n), n}};
            if (channel_send(events, &msg) != CHANNEL_OK)
                return false;
            data += n;
            len -= n;
        }
        return true;
    }
    struct event_message msg = {.kind = URL_END};
    if (kind != 2) {
        msg.kind = URL_TRANSPORT_ERROR;
        msg.bytes_or_error = lossy_utf8((const char *)data, len);
    }
    bool sent = channel_send(events, &msg) == CHANNEL_OK;
    channel_sender_drop(events);
    return sent;
}

bool url_session_response(struct url_response *response, bool (*reserve)(void *, size_t, struct slice *),
                          void *context, struct slice *error) {
    struct event_message msg;
    while (channel_receive(response->events, &msg) == CHANNEL_OK) {
        if (msg.kind == URL_RESERVE_HEAD) {
            bool allowed = reserve(context, msg.bytes, error);
            if (allowed)
                channel_send(msg.allow, nullptr);
            channel_sender_drop(msg.allow);
            if (!allowed)
                return false;
        } else if (msg.kind == URL_HEAD) {
            response->status = msg.status;
            response->headers = msg.headers;
            return true;
        } else if (msg.kind == URL_TRANSPORT_ERROR) {
            *error = msg.bytes_or_error;
            // URLSession sees only a closed connection when the upstream connect fails.
            struct slice refusal;
            if (channel_receive_for(response->refusal, &refusal, 1000000000) == CHANNEL_OK && refusal.length)
                *error = refusal;
            return false;
        } else
            break;
    }
    *error = TEXT("the HTTP sender ended without a response");
    return false;
}

bool url_session_chunk(struct url_response *response, struct slice *chunk, struct slice *error) {
    struct event_message msg;
    if (channel_receive(response->events, &msg) == CHANNEL_OK) {
        if (msg.kind == URL_CHUNK || msg.kind == URL_END) {
            *chunk = msg.kind == URL_CHUNK ? msg.bytes_or_error : TEXT("");
            return true;
        }
        if (msg.kind == URL_TRANSPORT_ERROR) {
            *error = msg.bytes_or_error;
            return false;
        }
        discard_event(&msg);
    }
    *error = TEXT("HTTP response interrupted");
    return false;
}

void url_session_response_drop(struct url_response *response) {
    channel_receiver_drain_drop(response->events, discard_event);
    channel_receiver_drop(response->refusal);
    url_session_release(response);
    *response = (struct url_response){};
}
#endif
