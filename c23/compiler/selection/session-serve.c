// session/src/serve.rs and the `--session` entry of session/src/lib.rs
#include "session-serve.h"
#include "session-connection.h"
#include "session-startup.h"
#include "session-hosts.h"
#include "../base/file.h"
#include "../base/thread.h"
#include "../model/verdict.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/un.h>
#include <unistd.h>

enum : uint64_t {
    LONGEST_WAIT_MS = 86400000,
};

struct session_waiting {
    uint64_t seq;
    struct slice host;
    struct json until;
    int64_t by_ns;
    int64_t next_ns;
    bool once;
    struct channel_sender *reply;
};
LIST(session_waiting_list, struct session_waiting);

static int64_t monotonic_ns(void) {
    return clock_monotonic();
}

static struct slice reply_line(uint64_t seq, struct slice checkpoint, struct json result) {
    struct json reply = json_object();
    json_set(&reply, TEXT("seq"), json_u64(seq));
    json_set(&reply, TEXT("checkpoint"), json_text(checkpoint));
    json_set(&reply, TEXT("result"), result);
    struct builder out = {};
    json_put(&out, reply);
    put_byte(&out, '\n');
    return built(&out);
}

static struct slice ok_line(uint64_t seq, struct slice checkpoint, struct json answer) {
    return reply_line(seq, checkpoint, OBJECT({TEXT("Ok"), answer}));
}

static struct slice err_line(uint64_t seq, struct slice checkpoint, struct slice code,
                             struct slice message) {
    return reply_line(seq, checkpoint,
                      OBJECT({TEXT("Err"),
                              OBJECT({TEXT("code"), json_text(code)},
                                     {TEXT("message"), json_text(message)})}));
}

static void send_message(struct channel_sender *sender, struct session_reply_message reply) {
    if (sender) {
        channel_send(sender, &reply);
        channel_sender_drop(sender);
    }
}

static struct slice current_checkpoint(struct session_state *state) {
    if (!state)
        return TEXT("0.cbf29ce484222325");
    return session_state_checkpoint(state);
}

static void check_waiting(struct session_waiting_list *waiting, struct session_state *state,
                          struct session_hosts *hosts) {
    int64_t now = monotonic_ns();
    for (uint32_t i = 0; i < waiting->count;) {
        struct session_waiting *entry = &waiting->at[i];
        if (entry->next_ns > now && now < entry->by_ns) {
            i++;
            continue;
        }
        struct slice seen = {};
        bool met = false;
        struct session_refused refused = {};
        if (entry->host.length) {
            if (!session_hosts_holds(hosts, entry->host, &entry->until, &seen, &met, &refused)) {
                struct slice checkpoint = session_hosts_checkpoint(hosts, entry->host);
                struct session_reply_message reply =
                    {err_line(entry->seq, checkpoint, refused.code, refused.message)};
                send_message(entry->reply, reply);
                waiting->at[i] = waiting->at[--waiting->count];
                continue;
            }
        } else {
            session_state_holds(state, &entry->until, &seen, &met);
        }
        struct slice checkpoint = entry->host.length
                                      ? session_hosts_checkpoint(hosts, entry->host)
                                      : current_checkpoint(state);
        if (met) {
            struct json answer = OBJECT({TEXT("held"), json_text(seen)});
            struct session_reply_message reply = {ok_line(entry->seq, checkpoint, answer)};
            send_message(entry->reply, reply);
            waiting->at[i] = waiting->at[--waiting->count];
            continue;
        }
        if (now >= entry->by_ns) {
            struct slice message = format("not within the bound; last seen: {}", seen);
            struct session_reply_message reply =
                {err_line(entry->seq, checkpoint, TEXT("missed"), message)};
            send_message(entry->reply, reply);
            waiting->at[i] = waiting->at[--waiting->count];
            continue;
        }
        entry->next_ns = entry->by_ns;
        i++;
    }
}

static int64_t soonest_waiting(const struct session_waiting_list *waiting) {
    if (!waiting->count)
        return -1;
    int64_t soonest = waiting->at[0].by_ns;
    for (uint32_t i = 1; i < waiting->count; i++)
        if (waiting->at[i].by_ns < soonest)
            soonest = waiting->at[i].by_ns;
    return soonest;
}

static bool start_wait(struct session_state *state, struct session_hosts *hosts, uint64_t seq,
                       const struct json *body, struct channel_sender *sender,
                       struct session_waiting_list *waiting) {
    if (!body || body->kind != JSON_OBJECT) {
        struct session_reply_message reply =
            {err_line(seq, current_checkpoint(state), TEXT("malformed"),
                      TEXT("not a request: invalid wait"))};
        send_message(sender, reply);
        return false;
    }
    const struct json *until = json_get(body, TEXT("until"));
    const struct json *within_value = json_get(body, TEXT("within_ms"));
    if (!until || !within_value) {
        struct session_reply_message reply =
            {err_line(seq, current_checkpoint(state), TEXT("malformed"),
                      format("not a request: missing field `{}`",
                             !until ? TEXT("until") : TEXT("within_ms")))};
        send_message(sender, reply);
        return false;
    }
    uint64_t within_ms = 0;
    if (within_value->kind == JSON_UNSIGNED)
        within_ms = within_value->whole;
    else if (within_value->kind == JSON_SIGNED && within_value->negative >= 0)
        within_ms = (uint64_t)within_value->negative;
    else {
        struct session_reply_message reply =
            {err_line(seq, current_checkpoint(state), TEXT("malformed"),
                      TEXT("not a request: invalid fill for `within_ms`"))};
        send_message(sender, reply);
        return false;
    }
    const struct json *host = json_get(body, TEXT("host"));
    struct slice host_name = {};
    if (host && host->kind != JSON_NULL) {
        if (host->kind != JSON_STRING) {
            struct session_reply_message reply =
                {err_line(seq, current_checkpoint(state), TEXT("malformed"),
                          TEXT("not a request: invalid fill for `host`"))};
            send_message(sender, reply);
            return false;
        }
        host_name = host->string;
    }
    if (within_ms > LONGEST_WAIT_MS) {
        struct slice message =
            format("a bound of {} ms is over {} ms", within_ms, (uint64_t)LONGEST_WAIT_MS);
        struct session_reply_message reply =
            {err_line(seq, current_checkpoint(state), TEXT("malformed"), message)};
        send_message(sender, reply);
        return false;
    }
    struct json until_copy = json_clone(*until);
    struct session_refused refused = {};
    if (host_name.length) {
        if (!session_hosts_admit_wait(hosts, host_name, &until_copy, &refused)) {
            struct session_reply_message reply =
                {err_line(seq, session_hosts_checkpoint(hosts, host_name), refused.code,
                          refused.message)};
            send_message(sender, reply);
            return false;
        }
    } else if (!session_state_admit_wait(state, until, &refused)) {
        struct session_reply_message reply =
            {err_line(seq, current_checkpoint(state), refused.code, refused.message)};
        send_message(sender, reply);
        return false;
    }
    int64_t now = monotonic_ns();
    int64_t by_ns = now + (int64_t)within_ms * 1000000LL;
    PUSH(waiting, ((struct session_waiting){
                      .seq = seq,
                      .host = host_name,
                      .until = until_copy,
                      .by_ns = by_ns,
                      .next_ns = now,
                      .once = within_ms == 0,
                      .reply = sender,
                  }));
    return true;
}

static bool is_no_host_op(const struct json *op) {
    if (!op || op->kind != JSON_OBJECT || op->object.count != 1)
        return false;
    struct slice name = op->object.at[0].key;
    return slice_is(name, "host") || slice_is(name, "reopen_host")
           || slice_is(name, "edit_host_token") || slice_is(name, "undo_host")
           || slice_is(name, "start_open") || slice_is(name, "start_live_open")
           || slice_is(name, "wait_handle");
}

static void cleanup_socket(struct slice path, struct slice dir) {
    struct file_error io = {};
    file_remove(path, &io);
    struct file_error ignored = {};
    directory_remove(dir, &ignored);
}

static void prepare_dir(struct slice app, struct slice dir, struct slice *error) {
    struct file_error io = {};
    if (!directory_make_all(dir, &io)) {
        *error = format("{}: {}", dir, io.text);
        return;
    }
    struct slice root = path_join(app, TEXT(".exact"));
    if (path_starts_with(dir, root) && !path_is_file(path_join(root, TEXT(".gitignore")))) {
        struct file_error ignored = {};
        file_write(path_join(root, TEXT(".gitignore")), bytes_of_text(TEXT("*\n")), &ignored);
    }
}

static bool ensure_session_engine(struct session_state **state,
                                  struct session_engine_factory *factory, struct slice app,
                                  struct slice name, struct slice dir, struct slice *error) {
    if (*state)
        return true;
    struct core_engine_core_engine *engine = nullptr;
    if (!factory->create(factory->context, &engine, error))
        return false;
    *state = session_state_new(engine, (const struct session_engine_factory *)factory, app, name,
                               dir);
    return true;
}

int session_serve_main(struct slice app, struct slice dir, bool deferred) {
    struct arena *arena = arena_begin();
    (void)arena;
    struct slice error = {};
    struct slice absolute = {};
    if (!session_connection_canonical_destination(dir, &absolute, &error)) {
        print(format("refused: {}: {}\n", dir, error));
        return 1;
    }
    dir = absolute;
    struct file_information status = {};
    struct file_error io = {};
    if (file_status(dir, &status, &io)) {
        if (status.kind != FILE_DIRECTORY) {
            print(format("refused: {}: pass a directory for the session\n", dir));
            return 1;
        }
    } else if (io.kind != FILE_NOT_FOUND) {
        print(format("refused: {}: {}\n", dir, io.text));
        return 1;
    }
    struct slice socket_path = session_socket_path(dir);
    if (socket_path.length >= sizeof(((struct sockaddr_un *)0)->sun_path)) {
        print(format("refused: {}: socket path too long\n", socket_path));
        return 1;
    }
    int32_t listener = -1;
    bool attached = false;
    if (!session_connection_claim(socket_path, &listener, &attached, &error)) {
        print(format("refused: {}: {}\n", socket_path, error));
        return 1;
    }
    if (attached) {
        print(TEXT("attached\n"));
        fflush(stdout);
        return 0;
    }
    struct slice canonical_app = {};
    struct file_error app_io = {};
    if (!path_canonical(app, &canonical_app, &app_io)) {
        print(format("refused: Open app directory {}: {}; pass an existing app directory\n", app,
                     app_io.text));
        cleanup_socket(socket_path, dir);
        return 1;
    }
    app = canonical_app;
    struct session_engine_factory *factory = NEW(struct session_engine_factory);
    *factory = session_startup_factory(app);
    struct core_engine_core_engine *engine = nullptr;
    if (!deferred && !factory->create(factory->context, &engine, &error)) {
        print(format("refused: {}\n", error));
        cleanup_socket(socket_path, dir);
        return 1;
    }
    prepare_dir(app, dir, &error);
    if (error.length) {
        print(format("refused: {}\n", error));
        cleanup_socket(socket_path, dir);
        return 1;
    }
    struct slice name = {};
    struct slice_option name_option = path_file_name(dir);
    if (name_option.some)
        name = name_option.value;
    struct session_state *state = deferred ? nullptr
                                           : session_state_new(engine, factory, app, name, dir);
    struct session_hosts *hosts = session_hosts_new(app, dir);
    struct channel_sender *inbox_sender = nullptr;
    struct channel_receiver *inbox = nullptr;
    if (!channel_open(sizeof(struct session_message), SIZE_MAX, &inbox_sender, &inbox)) {
        print(TEXT("refused: the session inbox could not be opened\n"));
        cleanup_socket(socket_path, dir);
        return 1;
    }
    if (!session_connection_accept(listener, inbox_sender, &error)) {
        print(format("refused: {}\n", error));
        cleanup_socket(socket_path, dir);
        return 1;
    }
    print(TEXT("ready\n"));
    fflush(stdout);
    struct session_waiting_list waiting = {};
    bool closed = false;
    bool engine_used = !deferred;
    while (!closed) {
        int64_t soonest = soonest_waiting(&waiting);
        int64_t now = monotonic_ns();
        int64_t timeout_ns = -1;
        if (soonest >= 0)
            timeout_ns = soonest > now ? soonest - now : 0;
        struct session_message message = {};
        enum channel_answer got = timeout_ns < 0
                                      ? channel_receive(inbox, &message)
                                      : channel_receive_for(inbox, &message, timeout_ns);
        uint64_t host_sent_before = hosts->sent;
        if (got == CHANNEL_OK) {
            if (message.kind == SESSION_MSG_CLOSE) {
                struct slice checkpoint = engine_used ? current_checkpoint(state) : (struct slice){};
                struct json_list ended = {};
                session_hosts_close_all(hosts, &ended);
                struct json answer = OBJECT({TEXT("closed"), json_array(ended)});
                struct session_reply_message reply =
                    {ok_line(message.seq, checkpoint, answer)};
                send_message(message.reply, reply);
                if (message.ack) {
                    uint8_t done = 0;
                    channel_receive_for(message.ack, &done, 250000000LL);
                    channel_receiver_drop(message.ack);
                }
                for (uint32_t i = 0; i < waiting.count; i++) {
                    struct session_reply_message refused =
                        {err_line(waiting.at[i].seq, (struct slice){}, TEXT("closed"),
                                  TEXT("the session has closed"))};
                    send_message(waiting.at[i].reply, refused);
                }
                waiting.count = 0;
                cleanup_socket(socket_path, dir);
                closed = true;
                break;
            }
            if (message.error_code.length) {
                struct slice checkpoint = current_checkpoint(state);
                struct session_reply_message reply =
                    {err_line(message.seq, checkpoint, message.error_code, message.error_message)};
                send_message(message.reply, reply);
            } else {
                struct json op = {};
                struct slice parse_error = {};
                if (!json_parse(message.op_json, &op, &parse_error)) {
                    struct session_reply_message reply =
                        {err_line(message.seq, current_checkpoint(state), TEXT("malformed"),
                                  format("not a request: {}", parse_error))};
                    send_message(message.reply, reply);
                } else if (op.kind == JSON_OBJECT && json_get(&op, TEXT("wait"))) {
                    const struct json *wh = json_get(json_get(&op, TEXT("wait")), TEXT("host"));
                    bool host_wait = wh && wh->kind == JSON_STRING;
                    if (!host_wait && !state) {
                        engine_used = true;
                        struct slice engine_error = {};
                        if (!ensure_session_engine(&state, factory, app, name, dir,
                                                   &engine_error)) {
                            struct session_reply_message failed =
                                {err_line(message.seq, current_checkpoint(state), TEXT("engine"),
                                          format("the hostless engine refused the app: {}",
                                                 engine_error))};
                            send_message(message.reply, failed);
                            goto after_reply;
                        }
                    } else if (!host_wait) {
                        engine_used = true;
                    }
                    start_wait(state, hosts, message.seq, json_get(&op, TEXT("wait")), message.reply,
                               &waiting);
                    goto after_reply;
                } else {
                    struct json answer = {};
                    struct session_refused refused = {};
                    struct slice host_checkpoint = {};
                    bool handled = session_hosts_handle(hosts, &op, &answer, &refused,
                                                        &host_checkpoint);
                    if (handled) {
                        struct slice target = {};
                        bool targeted = session_hosts_target(&op, &target);
                        struct slice checkpoint = targeted || host_checkpoint.length
                                                      ? host_checkpoint
                                                      : current_checkpoint(state);
                        bool ok = !refused.refused;
                        struct session_reply_message reply =
                            {ok ? ok_line(message.seq, checkpoint, answer)
                                : err_line(message.seq, checkpoint, refused.code,
                                           refused.message)};
                        send_message(message.reply, reply);
                    } else {
                        if (!state) {
                            engine_used = true;
                            struct slice engine_error = {};
                            if (!ensure_session_engine(&state, factory, app, name, dir,
                                                       &engine_error)) {
                                struct session_reply_message failed =
                                    {err_line(message.seq, current_checkpoint(state), TEXT("engine"),
                                              format("the hostless engine refused the app: {}",
                                                     engine_error))};
                                send_message(message.reply, failed);
                                goto after_reply;
                            }
                        } else {
                            engine_used = true;
                        }
                        bool ok = session_state_handle(state, &op, &answer, &refused);
                        struct slice checkpoint = current_checkpoint(state);
                        struct session_reply_message reply =
                            {ok ? ok_line(message.seq, checkpoint, answer)
                                : err_line(message.seq, checkpoint, refused.code, refused.message)};
                        send_message(message.reply, reply);
                    }
                }
            }
        } else if (got == CHANNEL_DISCONNECTED) {
            break;
        }
    after_reply:
        {
        if (hosts->sent != host_sent_before) {
            int64_t recheck = monotonic_ns();
            for (uint32_t i = 0; i < waiting.count; i++)
                if (waiting.at[i].host.length)
                    waiting.at[i].next_ns = recheck;
        }
        check_waiting(&waiting, state, hosts);
        }
    }
    if (hosts->held.count) {
        struct json_list ended = {};
        session_hosts_close_all(hosts, &ended);
    }
    return 0;
}
