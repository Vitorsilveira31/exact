// session/src/connection.rs and the socket claim of session/src/lib.rs
#include "session-connection.h"
uint64_t session_digest(uint64_t from, struct slice bytes);
#include "../base/file.h"
#include "../base/thread.h"
#include <dlfcn.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

struct slice session_socket_path(struct slice dir) {
    struct slice canonical = {};
    struct file_error io = {};
    struct slice name_dir = path_canonical(dir, &canonical, &io) ? canonical : dir;
    uint64_t name = session_digest(0, name_dir);
    return path_join(directory_temporary(), format("exact-sock-{:016x}", name));
}

bool session_connection_canonical_destination(struct slice path, struct slice *out,
                                              struct slice *error) {
    struct slice absolute = path;
    if (!path_is_absolute(absolute)) {
        struct slice cwd = {};
        struct file_error io = {};
        if (!directory_current(&cwd, &io)) {
            *error = io.text;
            return false;
        }
        absolute = path_join(cwd, path);
    }
    struct slice_list ancestors = path_ancestors(absolute);
    struct slice resolved = {};
    struct slice suffix = {};
    bool found = false;
    EACH (prefix, ancestors) {
        struct slice canonical = {};
        struct file_error io = {};
        if (path_canonical(*prefix, &canonical, &io)) {
            resolved = canonical;
            struct slice_option rest = path_strip_prefix(absolute, *prefix);
            if (rest.some)
                suffix = rest.value;
            found = true;
            break;
        }
        if (io.kind != FILE_NOT_FOUND || !path_parent(*prefix).some) {
            *error = io.text;
            return false;
        }
    }
    if (!found) {
        *error = TEXT("no existing ancestor directory");
        return false;
    }
    struct path_component_list components = path_components(suffix);
    EACH (component, components) {
        if (component->kind == PATH_CURRENT || component->kind == PATH_ROOT
            || component->kind == PATH_PREFIX)
            continue;
        if (component->kind == PATH_PARENT) {
            struct slice_option parent = path_parent(resolved);
            if (parent.some)
                resolved = parent.value;
            continue;
        }
        resolved = path_join(resolved, component->text);
    }
    *out = resolved;
    return true;
}

static bool unix_address(struct slice path, struct sockaddr_un *address) {
    if (path.length >= sizeof address->sun_path)
        return false;
    *address = (struct sockaddr_un){};
    address->sun_family = AF_UNIX;
    memcpy(address->sun_path, path.at, path.length);
    return true;
}

typedef int (*socket_bind_fn)(int, const struct sockaddr *, socklen_t);

static int unix_bind(int fd, const struct sockaddr *address, socklen_t length) {
    // The compiler's lowering has a C function named bind; call the platform's directly.
#ifdef __APPLE__
    void *handle = dlopen("/usr/lib/libSystem.B.dylib", RTLD_LAZY | RTLD_LOCAL);
#else
    void *handle = dlopen("libc.so.6", RTLD_LAZY | RTLD_LOCAL);
#endif
    if (!handle)
        return -1;
    socket_bind_fn real = (socket_bind_fn)(uintptr_t)dlsym(handle, "bind");
    if (!real) {
        dlclose(handle);
        return -1;
    }
    int result = real(fd, address, length);
    dlclose(handle);
    return result;
}

static bool unix_connect(struct slice path) {
    struct sockaddr_un address = {};
    if (!unix_address(path, &address))
        return false;
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0)
        return false;
    bool ok = connect(fd, (struct sockaddr *)&address, sizeof address) == 0;
    close(fd);
    return ok;
}

bool session_connection_claim(struct slice path, int32_t *listener, bool *attached,
                              struct slice *error) {
    *listener = -1;
    *attached = false;
    struct slice own;
    uint64_t nanos = (uint64_t)clock_now() % 1000000000ULL;
    own = format("{}.{}.{}", path, process_id(), nanos);
    struct sockaddr_un address = {};
    if (!unix_address(own, &address)) {
        *error = TEXT("socket path is too long");
        return false;
    }
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        *error = file_error_last().text;
        return false;
    }
    if (unix_bind(fd, (struct sockaddr *)&address, sizeof address) != 0) {
        *error = file_error_last().text;
        close(fd);
        return false;
    }
    if (listen(fd, 128) != 0) {
        *error = file_error_last().text;
        close(fd);
        unlink(slice_c(own));
        return false;
    }
    bool claimed = false;
    for (;;) {
        struct file_error io = {};
        if (file_hard_link(own, path, &io)) {
            claimed = true;
            break;
        }
        if (io.kind != FILE_ALREADY_EXISTS) {
            *error = io.text;
            break;
        }
        if (unix_connect(path)) {
            *attached = true;
            break;
        }
        struct file_information before = {}, after = {};
        bool had = file_link_status(path, &before, nullptr);
        if (!unix_connect(path) && had && file_link_status(path, &after, nullptr)
            && after.node == before.node)
            unlink(slice_c(path));
    }
    unlink(slice_c(own));
    if (claimed) {
        *listener = fd;
        return true;
    }
    close(fd);
    return *attached || !error->length;
}

struct connection_worker {
    int fd;
    struct channel_sender *inbox;
};

static bool write_all(int fd, struct slice bytes) {
    size_t sent = 0;
    while (sent < bytes.length) {
        ssize_t wrote = send(fd, bytes.at + sent, bytes.length - sent, 0);
        if (wrote <= 0) {
            if (wrote < 0 && errno == EINTR)
                continue;
            return false;
        }
        sent += (size_t)wrote;
    }
    return true;
}

static bool send_request(struct channel_sender *inbox, struct session_message message,
                         struct channel_receiver *reply_receiver, struct session_reply_message *reply) {
    // A successful send transfers both endpoints to the session loop.
    if (channel_send(inbox, &message) != CHANNEL_OK) {
        channel_sender_drop(message.reply);
        channel_receiver_drop(message.ack);
        return false;
    }
    return channel_receive(reply_receiver, reply) == CHANNEL_OK;
}

static void *connection_thread(void *raw) {
    struct connection_worker *worker = raw;
    int fd = worker->fd;
    int dup_fd = dup(fd);
    if (dup_fd < 0) {
        close(fd);
        return nullptr;
    }
    FILE *input = fdopen(dup_fd, "r");
    if (!input) {
        close(dup_fd);
        close(fd);
        return nullptr;
    }
    char *line = nullptr;
    size_t room = 0;
    uint64_t next = 1;
    for (;;) {
        ssize_t got = getline(&line, &room, input);
        if (got <= 0)
            break;
        struct arena *arena = arena_begin();
        struct json parsed = {};
        struct slice parse_error = {};
        bool is_request = json_parse((struct slice){line, (uint32_t)got}, &parsed, &parse_error);
        struct session_message message = {.seq = 0, .op_json = {}, .error_code = {}, .error_message = {}};
        bool close = false;
        if (!is_request) {
            message.kind = SESSION_MSG_CALL;
            message.seq = 0;
            message.error_code = TEXT("malformed");
            message.error_message = format("not a request: {}", parse_error);
        } else {
            const struct json *seq_value = json_get(&parsed, TEXT("seq"));
            const struct json *op = json_get(&parsed, TEXT("op"));
            uint64_t seq = 0;
            bool has_seq = seq_value
                           && (seq_value->kind == JSON_UNSIGNED
                               || (seq_value->kind == JSON_SIGNED && seq_value->negative >= 0));
            if (seq_value) {
                if (seq_value->kind == JSON_UNSIGNED)
                    seq = seq_value->whole;
                else if (seq_value->kind == JSON_SIGNED && seq_value->negative >= 0)
                    seq = (uint64_t)seq_value->negative;
            }
            if (!has_seq || !op) {
                message.kind = SESSION_MSG_CALL;
                message.seq = 0;
                message.error_code = TEXT("malformed");
                message.error_message =
                    format("not a request: missing field `{}`", has_seq ? TEXT("op") : TEXT("seq"));
            } else if (seq != next) {
                message.kind = SESSION_MSG_CALL;
                message.seq = seq;
                message.error_code = TEXT("out-of-order");
                message.error_message = format("request {} arrived where {} was due", seq, next);
            } else if (op->kind == JSON_STRING && slice_is(op->string, "close")) {
                message.kind = SESSION_MSG_CLOSE;
                message.seq = seq;
                close = true;
            } else {
                next++;
                message.kind = SESSION_MSG_CALL;
                message.seq = seq;
                message.op_json = json_print(*op);
            }
        }
        struct channel_sender *reply_sender = nullptr;
        struct channel_receiver *reply_receiver = nullptr;
        if (!channel_open(sizeof(struct session_reply_message), 1, &reply_sender, &reply_receiver)) {
            arena_end(arena);
            break;
        }
        message.reply = reply_sender;
        struct channel_sender *ack_sender = nullptr;
        struct channel_receiver *ack_receiver = nullptr;
        if (close
            && !channel_open(sizeof(uint8_t), 1, &ack_sender, &ack_receiver)) {
            channel_sender_drop(reply_sender);
            channel_receiver_drop(reply_receiver);
            arena_end(arena);
            break;
        }
        if (close)
            message.ack = ack_receiver;
        struct session_reply_message reply = {};
        bool ok = send_request(worker->inbox, message, reply_receiver, &reply);
        if (ok)
            ok = write_all(fd, reply.line);
        if (close) {
            if (ok && ack_sender) {
                uint8_t done = 1;
                channel_send(ack_sender, &done);
            }
            if (ack_sender)
                channel_sender_drop(ack_sender);
        }
        channel_receiver_drop(reply_receiver);
        arena_end(arena);
        if (got && room > 64 * 1024) {
            free(line);
            line = nullptr;
            room = 0;
        }
        if (close || !ok)
            break;
    }
    free(line);
    fclose(input);
    close(fd);
    return nullptr;
}

struct accept_context {
    int listener;
    struct channel_sender *inbox;
    int next_id;
};

static void *accept_thread(void *raw) {
    struct accept_context *context = raw;
    for (;;) {
        int fd = accept(context->listener, nullptr, nullptr);
        if (fd < 0) {
            if (errno == EINTR)
                continue;
            break;
        }
        struct connection_worker *worker = NEW(struct connection_worker);
        worker->fd = fd;
        worker->inbox = context->inbox;
        struct thread *thread = nullptr;
        struct file_error io = {};
        if (!thread_spawn(TEXT("session-connection"), 0, connection_thread, worker, &thread, &io)) {
            close(fd);
            continue;
        }
        thread_detach(thread);
    }
    return nullptr;
}

bool session_connection_accept(int32_t listener, struct channel_sender *inbox, struct slice *error) {
    struct accept_context *context = NEW(struct accept_context);
    *context = (struct accept_context){.listener = listener, .inbox = inbox, .next_id = 0};
    struct thread *thread = nullptr;
    struct file_error io = {};
    if (!thread_spawn(TEXT("session-accept"), 0, accept_thread, context, &thread, &io)) {
        *error = io.text;
        return false;
    }
    thread_detach(thread);
    return true;
}
