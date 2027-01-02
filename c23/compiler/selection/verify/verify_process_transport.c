// POSIX transport for engine/carrier/src/process.rs and session/verify/src/world.rs.
#define _POSIX_C_SOURCE 200809L
#include "verify_process_transport.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#include "../../base/common.h"

extern char **environ;

#define MARK "exact-carrier "
#define MARK_SIZE (sizeof(MARK) - 1u)
#define ERROR_SIZE 256u

struct verify_process_transport {
    pid_t pid;
    int input;
    int output;
    bool reaped;
    void *cancel_context;
    bool (*cancelled)(void *);
    uint8_t *line;
    size_t line_count;
    size_t line_room;
    uint8_t *reply;
    size_t reply_room;
    char error[ERROR_SIZE];
};

static const char *fail(struct verify_process_transport *p, const char *what) {
    if (p != NULL) {
        int saved = errno;
        (void)snprintf(p->error, sizeof p->error, "%s: %s", what, strerror(saved));
        return p->error;
    }
    return what;
}

static void report_spawn_error(const char **out, const char *message) {
    if (out != NULL) *out = strdup(message);
}

static bool grow(uint8_t **bytes, size_t *room, size_t need) {
    if (need <= *room) return true;
    size_t next = *room ? *room : 256;
    while (next < need) {
        if (next > SIZE_MAX / 2) return false;
        next *= 2;
    }
    uint8_t *replacement = realloc(*bytes, next);
    if (replacement == NULL) return false;
    *bytes = replacement;
    *room = next;
    return true;
}

static bool append(uint8_t **bytes, size_t *count, size_t *room,
                   const uint8_t *part, size_t length) {
    if (length > SIZE_MAX - *count || !grow(bytes, room, *count + length)) return false;
    memcpy(*bytes + *count, part, length);
    *count += length;
    return true;
}

static uint64_t monotonic_ms(void);

static bool put_string(uint8_t **out, size_t *count, size_t *room,
                       const uint8_t *text, size_t length) {
    static const char hex[] = "0123456789abcdef";
    const uint8_t quote = '"';
    if (!append(out, count, room, &quote, 1)) return false;
    for (size_t i = 0; i < length; ++i) {
        uint8_t c = text[i];
        if (c == '"' || c == '\\') {
            uint8_t pair[2] = {'\\', c};
            if (!append(out, count, room, pair, 2)) return false;
        } else if (c < 0x20) {
            uint8_t escaped[6] = {'\\', 'u', '0', '0', (uint8_t)hex[c >> 4], (uint8_t)hex[c & 15]};
            if (!append(out, count, room, escaped, sizeof escaped)) return false;
        } else if (!append(out, count, room, &c, 1)) {
            return false;
        }
    }
    return append(out, count, room, &quote, 1);
}

static bool request_line(struct verify_process_transport *p, uint64_t key,
                         const uint8_t *source, size_t source_count,
                         const uint8_t *args, size_t args_count) {
    p->line_count = 0;
    char number[32];
    int digits = snprintf(number, sizeof number, "%llu", (unsigned long long)key);
    if (digits < 0 || (size_t)digits >= sizeof number) return false;
    static const uint8_t head[] = "{\"key\":";
    static const uint8_t source_key[] = ",\"source\":";
    static const uint8_t args_key[] = ",\"args\":[";
    static const uint8_t close[] = "]}\n";
    if (!append(&p->line, &p->line_count, &p->line_room, head, sizeof head - 1) ||
        !append(&p->line, &p->line_count, &p->line_room, (const uint8_t *)number, (size_t)digits) ||
        !append(&p->line, &p->line_count, &p->line_room, source_key, sizeof source_key - 1) ||
        !put_string(&p->line, &p->line_count, &p->line_room, source, source_count) ||
        !append(&p->line, &p->line_count, &p->line_room, args_key, sizeof args_key - 1)) return false;
    for (size_t i = 0; i < args_count; ++i) {
        char byte[sizeof(",255")];
        int n = snprintf(byte, sizeof byte, "%s%u", i ? "," : "", (unsigned)args[i]);
        if (n < 0 || (size_t)n >= sizeof byte ||
            !append(&p->line, &p->line_count, &p->line_room, (const uint8_t *)byte, (size_t)n)) return false;
    }
    return append(&p->line, &p->line_count, &p->line_room, close, sizeof close - 1);
}

void verify_process_transport_set_cancel(struct verify_process_transport *p, void *context,
                                         bool (*cancelled)(void *)) {
    p->cancel_context = context;
    p->cancelled = cancelled;
}

static bool ready_until(struct verify_process_transport *p, int fd, short events, uint64_t deadline) {
    struct pollfd watch = {.fd = fd, .events = events};
    for (;;) {
        if (p->cancelled && p->cancelled(p->cancel_context)) {
            errno = ECANCELED;
            return false;
        }
        uint64_t now = monotonic_ms();
        if (now >= deadline) {
            errno = ETIMEDOUT;
            return false;
        }
        uint64_t limit = p->cancelled ? 50 : INT32_MAX;
        int ready = poll(&watch, 1, (int)(deadline - now > limit ? limit : deadline - now));
        if (ready > 0)
            return true;
        if (ready < 0 && errno != EINTR)
            return false;
    }
}

static bool write_all_until(struct verify_process_transport *p, uint64_t deadline) {
    const uint8_t *bytes = p->line;
    size_t count = p->line_count;
    sigset_t block, previous, pending;
    sigemptyset(&block);
    sigaddset(&block, SIGPIPE);
    if (pthread_sigmask(SIG_BLOCK, &block, &previous) != 0) return false;
    bool already_pending = sigpending(&pending) == 0 && sigismember(&pending, SIGPIPE);
    bool ok = true;
    while (count) {
        if (!ready_until(p, p->input, POLLOUT, deadline)) {
            ok = false;
            break;
        }
        ssize_t n = write(p->input, bytes, count);
        if (n > 0) {
            bytes += (size_t)n;
            count -= (size_t)n;
        } else if (n < 0 && (errno == EINTR || errno == EAGAIN)) {
            continue;
        } else {
            ok = false;
            break;
        }
    }
    int saved = errno;
    if (!already_pending && !ok && saved == EPIPE) {
        sigset_t pending;
        if (sigpending(&pending) == 0 && sigismember(&pending, SIGPIPE)) {
            int signal_number = 0;
            (void)sigwait(&block, &signal_number);
        }
    }
    (void)pthread_sigmask(SIG_SETMASK, &previous, NULL);
    errno = saved;
    return ok;
}

struct verify_process_transport *verify_process_transport_spawn(
    const char *executable, const char *const *arguments, size_t argument_count,
    const char **error) {
    if (error) *error = NULL;
    if (executable == NULL || executable[0] == '\0' || argument_count > (SIZE_MAX / sizeof(char *)) - 2) {
        report_spawn_error(error, "invalid exact-carrier executable or argument count");
        return NULL;
    }
    struct verify_process_transport *p = calloc(1, sizeof *p);
    if (p == NULL) {
        report_spawn_error(error, "allocate carrier process: out of memory");
        return NULL;
    }
    p->input = p->output = -1;
    int to_child[2] = {-1, -1}, from_child[2] = {-1, -1};
    if (pipe(to_child) < 0 || pipe(from_child) < 0) {
        if (error) report_spawn_error(error, fail(p, "create carrier pipes"));
        goto failed;
    }
    int input_flags = fcntl(to_child[1], F_GETFL);
    if (input_flags < 0 || fcntl(to_child[1], F_SETFL, input_flags | O_NONBLOCK) < 0) {
        if (error) report_spawn_error(error, fail(p, "configure carrier input pipe"));
        goto failed;
    }
    (void)fcntl(to_child[1], F_SETFD, FD_CLOEXEC);
    (void)fcntl(from_child[0], F_SETFD, FD_CLOEXEC);

    char **argv = calloc(argument_count + 2, sizeof *argv);
    if (argv == NULL) {
        report_spawn_error(error, "allocate carrier argv: out of memory");
        goto failed;
    }
    argv[0] = (char *)executable;
    for (size_t i = 0; i < argument_count; ++i) argv[i + 1] = (char *)arguments[i];

    posix_spawn_file_actions_t actions;
    int rc = posix_spawn_file_actions_init(&actions);
    bool actions_ready = rc == 0;
    if (rc == 0) rc = posix_spawn_file_actions_adddup2(&actions, to_child[0], STDIN_FILENO);
    if (rc == 0) rc = posix_spawn_file_actions_adddup2(&actions, from_child[1], STDOUT_FILENO);
    if (rc == 0) rc = posix_spawn_file_actions_addclose(&actions, to_child[1]);
    if (rc == 0) rc = posix_spawn_file_actions_addclose(&actions, from_child[0]);
    if (rc == 0 && to_child[0] != STDIN_FILENO)
        rc = posix_spawn_file_actions_addclose(&actions, to_child[0]);
    if (rc == 0 && from_child[1] != STDOUT_FILENO)
        rc = posix_spawn_file_actions_addclose(&actions, from_child[1]);
    if (rc == 0) rc = posix_spawn(&p->pid, executable, &actions, NULL, argv, environ);
    if (actions_ready) (void)posix_spawn_file_actions_destroy(&actions);
    free(argv);
    if (rc != 0) {
        errno = rc;
        if (error) report_spawn_error(error, fail(p, "the carrier did not start"));
        goto failed;
    }
    close(to_child[0]); to_child[0] = -1;
    close(from_child[1]); from_child[1] = -1;
    p->input = to_child[1]; to_child[1] = -1;
    p->output = from_child[0]; from_child[0] = -1;
    return p;

failed:
    for (size_t i = 0; i < 2; ++i) {
        if (to_child[i] >= 0) close(to_child[i]);
        if (from_child[i] >= 0) close(from_child[i]);
    }
    free(p->line);
    free(p->reply);
    free(p);
    return NULL;
}

static uint64_t monotonic_ms(void) {
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) return 0;
    return (uint64_t)now.tv_sec * 1000 + (uint64_t)now.tv_nsec / 1000000;
}

static bool read_line(struct verify_process_transport *p, uint64_t deadline, bool *ended) {
    p->line_count = 0;
    for (;;) {
        if (!ready_until(p, p->output, POLLIN | POLLHUP, deadline)) return false;
        uint8_t c;
        ssize_t got = read(p->output, &c, 1);
        if (got == 0) { *ended = true; return false; }
        if (got < 0 && errno == EINTR) continue;
        if (got < 0) { *ended = true; return false; }
        if (p->line_count == SIZE_MAX ||
            !append(&p->line, &p->line_count, &p->line_room, &c, 1)) {
            *ended = true;
            return false;
        }
        if (c == '\n') return true;
    }
}

static bool decode_answer(struct verify_process_transport *p, const uint8_t *bytes,
                          size_t length, uint64_t *key, size_t *reply_count) {
    struct json document = {};
    struct slice parse_error = {};
    bool valid = json_parse((struct slice){(const char *)bytes, length}, &document, &parse_error)
        && document.kind == JSON_OBJECT;
    struct json *key_value = valid ? json_get(&document, TEXT("key")) : NULL;
    struct json *reply_value = valid ? json_get(&document, TEXT("reply")) : NULL;
    valid = valid && key_value != NULL && reply_value != NULL
        && json_is_u64(key_value, key);
    if (valid) {
        struct slice reply = json_print(*reply_value);
        valid = grow(&p->reply, &p->reply_room, reply.length);
        if (valid) {
            memcpy(p->reply, reply.at, reply.length);
            *reply_count = reply.length;
        }
    }
    return valid;
}

enum verify_carrier_event verify_process_transport_ask(
    struct verify_process_transport *p, uint64_t key,
    const uint8_t *source, size_t source_count, const uint8_t *args, size_t args_count,
    uint64_t timeout_ms, void *arena, uint64_t *answered_key,
    const uint8_t **reply_json, size_t *reply_json_count, const char **error) {
    (void)arena;
    if (error) *error = NULL;
    if (p == NULL || p->input < 0 || p->output < 0) {
        if (error) *error = "the carrier's writer has stopped";
        return VERIFY_CARRIER_WRITE_FAILED;
    }
    if (!request_line(p, key, source, source_count, args, args_count)) {
        if (error) *error = "encode exact-carrier Asked JSON: out of memory";
        return VERIFY_CARRIER_WRITE_FAILED;
    }
    uint64_t start = monotonic_ms();
    uint64_t deadline = timeout_ms > UINT64_MAX - start ? UINT64_MAX : start + timeout_ms;
    if (!write_all_until(p, deadline)) {
        if (errno == ECANCELED) return VERIFY_CARRIER_CANCELLED;
        if (errno == ETIMEDOUT) {
            if (error) *error = "no answer within 30 s";
            return VERIFY_CARRIER_TIMEOUT;
        }
        if (error) *error = fail(p, "the carrier does not read");
        return VERIFY_CARRIER_WRITE_FAILED;
    }
    for (;;) {
        bool ended = false;
        if (!read_line(p, deadline, &ended)) {
            if (ended) {
                if (error) *error = "its output closed";
                return VERIFY_CARRIER_ENDED;
            }
            if (errno == ECANCELED) return VERIFY_CARRIER_CANCELLED;
            if (error) *error = "no answer within 30 s";
            return VERIFY_CARRIER_TIMEOUT;
        }
        size_t n = p->line_count;
        if (n && p->line[n - 1] == '\n') --n;
        if (n && p->line[n - 1] == '\r') --n;
        if (n < MARK_SIZE || memcmp(p->line, MARK, MARK_SIZE) != 0) continue;
        uint64_t got_key = 0; size_t reply_count = 0;
        if (!decode_answer(p, p->line + MARK_SIZE, n - MARK_SIZE, &got_key, &reply_count)) {
            if (error) *error = "it wrote an answer that does not decode";
            return VERIFY_CARRIER_ENDED;
        }
        if (got_key != key) continue;
        if (answered_key) *answered_key = got_key;
        if (reply_json) *reply_json = p->reply;
        if (reply_json_count) *reply_json_count = reply_count;
        return VERIFY_CARRIER_ANSWERED;
    }
}

void verify_process_transport_cancel(struct verify_process_transport *p) {
    if (p == NULL || p->reaped) return;
    if (p->input >= 0) { close(p->input); p->input = -1; }
    if (p->pid > 0) {
        (void)kill(p->pid, SIGKILL);
        while (waitpid(p->pid, NULL, 0) < 0 && errno == EINTR) {}
        p->reaped = true;
    }
    if (p->output >= 0) { close(p->output); p->output = -1; }
}

void verify_process_transport_drop(struct verify_process_transport *p) {
    if (p == NULL) return;
    verify_process_transport_cancel(p);
    free(p->line);
    free(p->reply);
    free(p);
}
