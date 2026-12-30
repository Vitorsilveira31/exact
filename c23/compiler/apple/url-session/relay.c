// apple/src/url_session.rs, one connection to the address admitted by the carrier (LLP 1133.036 D5).
#include "relay.h"
#if APPLE_SESSION_IBEX_CARRIER && EXACT_APP_HTTP
#include <errno.h>
#include <fcntl.h>

static bool request_head(const struct url_request *req, bool plain, bool direct, struct socket_address bound,
                         struct slice *out, struct slice *error) {
    struct builder head = {};
    if (direct) {
        struct slice rest;
        if (!slice_split_once(req->url, TEXT("://"), nullptr, &rest)) {
            *error = TEXT("Invalid HTTP URL");
            return false;
        }
        uint32_t end = 0;
        while (end < rest.length && rest.at[end] != '/' && rest.at[end] != '?' && rest.at[end] != '#')
            ++end;
        put_format(&head, "{}://{}{}\n{}\n0\nHost\n{}", plain ? TEXT("http") : TEXT("https"),
                   socket_address_text(bound), slice_from(rest, end), req->method, slice_to(rest, end));
    } else
        put_format(&head, "{}\n{}\n{}", req->url, req->method, bound.port);
    EACH (field, req->headers)
        put_format(&head, "\n{}\n{}", field->first, field->second);
    *out = built(&head);
    return true;
}

static bool start_task(const struct sender_data_capability *sender, const struct url_request *req,
                       struct slice head, struct channel_sender *events, struct url_session_task *task,
                       struct slice *error) {
    task->second = sender->control;
    const uint8_t *bytes = (const uint8_t *)head.at;
#if EXACT_APP_UPLOAD
    if (req->file) {
        if (!sender->upload.some || !req->file->progress) {
            *error = TEXT("the host installed no file sender");
            return false;
        }
        int file = fcntl(req->file->file, F_DUPFD_CLOEXEC, 0);
        if (file < 0) {
            *error = file_error_last().text;
            return false;
        }
        struct hop *hop = hold(BOX((struct hop){events, req->file->progress}));
        task->first = sender->upload.value.start(bytes, head.length, file, req->file->start,
                                                 req->file->length, hop, upload_event);
        return true;
    }
#else
    (void)error;
#endif
    auto start = sender->start;
#if EXACT_APP_DOWNLOAD
    if (req->saves && sender->download.some)
        start = sender->download.value.start;
#endif
    task->first = start(bytes, head.length, req->body.at, req->body.count, events, url_session_event);
    return true;
}

bool url_session_prepare(const struct sender_data_capability *sender, const struct url_request *req,
                         struct url_pending *pending, struct url_response *response, struct slice *error) {
    struct slice host = slice_trim_end_of(req->host, TEXT("."));
    bool plain = slice_starts(req->url, TEXT("http://"));
    if (!plain && !slice_starts(req->url, TEXT("https://"))) {
        *error = TEXT("Invalid HTTP URL");
        return false;
    }
    if (EXACT_MACOS && !plain && slice_is(host, "localhost")) {
        *error = TEXT("For HTTPS to localhost on macOS, grant and use a loopback IP");
        return false;
    }
    struct ip_address ip = socket_address_ip(req->peer), literal;
    bool local = ip_address_is_loopback(ip);
    bool direct = plain || (local && ip_address_parse(slice_trim_of(host, TEXT("[]")), &literal));
    struct ip_address bind = direct && local ? ip : (struct ip_address){IP_V4, {127, 0, 0, 1}};
    struct url_relay *relay = BOX((struct url_relay){
        .listener = SOCKET_NONE, .stop = SOCKET_NONE, .target = req->peer, .direct = direct});
    struct socket_address bound;
    int pair[2];
    struct file_error failure = {};
    if (!tcp_listen(socket_address_new(bind, 0), &relay->listener, &failure)
        || !socket_local_address(relay->listener, &bound, &failure) || !socket_pair(pair, &failure)) {
        socket_close(relay->listener);
        *error = failure.text;
        return false;
    }
    relay->stop = pair[1];
    struct channel_sender *events = nullptr;
    struct slice head;
    bool ok = request_head(req, plain, direct, bound, &head, error);
    if (ok
        && (!url_session_events(&events, &response->events)
            || !channel_open(sizeof(struct slice), 1, &relay->refused, &response->refusal))) {
        *error = TEXT("HTTP callback channel unavailable");
        ok = false;
    }
    if (!ok || !start_task(sender, req, head, events, &pending->task, error)) {
        channel_sender_drop(events);
        url_session_discard(relay);
        socket_close(pair[0]);
        url_session_response_drop(response);
        return false;
    }
    pending->cancel = pair[0];
    pending->relay = relay;
    return true;
}

void url_session_cancel(struct url_pending *pending) {
    if (pending) {
        url_session_task_drop(&pending->task);
        socket_close(pending->cancel);
    }
}

void url_session_discard(struct url_relay *relay) {
    socket_close(relay->listener);
    socket_close(relay->stop);
    channel_sender_drop(relay->refused);
}

static bool ready(int fd, int stop) {
    enum socket_ready answer;
    thread_idle_begin();
    bool ok = socket_wait(fd, false, stop, 30000, &answer, nullptr);
    thread_idle_end();
    return ok && answer == SOCKET_READY;
}

static bool next_byte(int client, int stop, uint8_t *byte) {
    size_t count;
    return ready(client, stop) && socket_read(client, byte, 1, &count, nullptr) && count == 1;
}

// Consume URLSession's SOCKS5 greeting and request. The supplied destination is discarded.
static bool handshake(int client, int stop) {
    uint8_t byte, count;
    if (!next_byte(client, stop, &byte) || byte != 5 || !next_byte(client, stop, &count))
        return false;
    bool anonymous = false;
    for (unsigned i = 0; i < count; i++) {
        if (!next_byte(client, stop, &byte))
            return false;
        anonymous |= !byte;
    }
    if (!anonymous || !socket_write_all(client, TEXT("\x05\0"), nullptr))
        return false;
    const uint8_t connect[] = {5, 1, 0};
    for (unsigned i = 0; i < sizeof connect; i++)
        if (!next_byte(client, stop, &byte) || byte != connect[i])
            return false;
    if (!next_byte(client, stop, &byte))
        return false;
    if (byte == 1)
        count = 4;
    else if (byte == 4)
        count = 16;
    else if (byte != 3 || !next_byte(client, stop, &count))
        return false;
    for (unsigned i = 0; i < (unsigned)count + 2; i++)
        if (!next_byte(client, stop, &byte))
            return false;
    return true;
}

struct direction {
    int from, to;
};

static void *copy_then_close(void *raw) {
    struct direction pipe = *(struct direction *)raw;
    char buf[8192];
    size_t length;
    thread_idle_begin();
    while (socket_read(pipe.from, buf, sizeof buf, &length, nullptr) && length) {
        if (!socket_write_all(pipe.to, (struct slice){buf, (uint32_t)length}, nullptr))
            break;
    }
    socket_shutdown(pipe.from, true, nullptr);
    socket_shutdown(pipe.to, true, nullptr);
    socket_close(pipe.from);
    socket_close(pipe.to);
    thread_idle_end();
    return nullptr;
}

static void *forward(void *raw) {
    struct url_relay *relay = raw;
    struct file_error failure = {};
    int client = SOCKET_NONE, upstream = SOCKET_NONE;
    if (!socket_nonblocking(relay->listener, true, &failure) || !ready(relay->listener, relay->stop)
        || !tcp_accept(relay->listener, &client, nullptr, &failure))
        goto done;
    // A retry must never send this request a second time.
    socket_close(relay->listener);
    relay->listener = SOCKET_NONE;
    if (!socket_nonblocking(client, false, &failure) || (!relay->direct && !handshake(client, relay->stop)))
        goto done;
    if (!tcp_connect_until(relay->target, relay->stop, 30000, &upstream, &failure))
        goto done;
    if (!relay->direct && !socket_write_all(client, TEXT("\x05\0\0\x01\0\0\0\0\0\0"), &failure))
        goto done;
    struct direction *upload = BOX((struct direction){SOCKET_NONE, SOCKET_NONE});
    struct thread *worker;
    if (!socket_clone(client, &upload->from, &failure) || !socket_clone(upstream, &upload->to, &failure)
        || !thread_spawn(TEXT(""), 0, copy_then_close, upload, &worker, &failure)) {
        socket_close(upload->from);
        socket_close(upload->to);
        goto done;
    }
    thread_detach(worker);
    copy_then_close(&(struct direction){upstream, client});
    upstream = client = SOCKET_NONE;
done:
    socket_close(client);
    socket_close(upstream);
    channel_send(relay->refused, &failure.text);
    url_session_discard(relay);
    return nullptr;
}

bool url_session_forward(struct url_relay *relay, struct slice *error) {
    struct file_error failure;
    struct thread *worker;
    if (!thread_spawn(TEXT("exact-http-relay"), 0, forward, relay, &worker, &failure)) {
        url_session_discard(relay);
        *error = failure.text;
        return false;
    }
    thread_detach(worker);
    return true;
}
#endif
