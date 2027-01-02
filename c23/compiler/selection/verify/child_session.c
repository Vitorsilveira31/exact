// session/verify/src/child.rs over session-connection and the exact C23 executable.
#include "child_session.h"
#include "../session-connection.h"
#include "../../base/outside.h"
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <sys/un.h>
#include <unistd.h>

extern char **environ;

static int child_setting_index(const struct json *settings, struct slice key) {
    if (!settings || settings->kind != JSON_OBJECT)
        return -1;
    for (uint32_t i = 0; i < settings->object.count; i++)
        if (slice_equal(settings->object.at[i].key, key))
            return (int)i;
    return -1;
}

static char **child_environment(const struct json *settings, struct slice journal_path) {
    uint32_t setting_count =
        settings && settings->kind == JSON_OBJECT ? settings->object.count : 0;
    bool *used = allocate((setting_count ? setting_count : 1) * sizeof *used);
    for (uint32_t i = 0; i < setting_count; i++)
        used[i] = false;
    struct slice_list entries = {};
    for (char **entry = environ; entry && *entry; entry++) {
        struct slice raw = slice_of(*entry);
        uint32_t equals = slice_find(raw, TEXT("="), 0);
        if (equals == NONE)
            continue;
        struct slice key = slice_to(raw, equals);
        if (slice_is(key, "EXACT_VERIFY_JOURNAL"))
            continue;
        int index = child_setting_index(settings, key);
        if (index < 0) {
            PUSH(&entries, raw);
            continue;
        }
        used[index] = true;
        const struct json *value = &settings->object.at[index].value;
        if (value->kind == JSON_STRING)
            PUSH(&entries, format("{}={}", key, value->string));
    }
    for (uint32_t i = 0; i < setting_count; i++) {
        const struct slice_json_map_entry *setting = &settings->object.at[i];
        if (!used[i] && setting->value.kind == JSON_STRING
            && !slice_is(setting->key, "EXACT_VERIFY_JOURNAL"))
            PUSH(&entries, format("{}={}", setting->key, setting->value.string));
    }
    PUSH(&entries, format("EXACT_VERIFY_JOURNAL={}", journal_path));
    char **envp = allocate((size_t)(entries.count + 1) * sizeof *envp);
    for (uint32_t i = 0; i < entries.count; i++)
        envp[i] = slice_c(entries.at[i]);
    envp[entries.count] = nullptr;
    return envp;
}

static bool child_write_all(int fd, struct slice bytes) {
    uint32_t sent = 0;
    while (sent < bytes.length) {
        int flags = 0;
#ifdef MSG_NOSIGNAL
        flags |= MSG_NOSIGNAL;
#endif
        ssize_t wrote = send(fd, bytes.at + sent, bytes.length - sent, flags);
        if (wrote < 0 && errno == EINTR)
            continue;
        if (wrote <= 0)
            return false;
        sent += (uint32_t)wrote;
    }
    return true;
}

static bool child_read_reply(struct verify_child_client *client, struct json *reply,
                             struct slice *error) {
    char *line = nullptr;
    size_t room = 0;
    ssize_t got;
    do {
        got = getline(&line, &room, client->input);
    } while (got < 0 && errno == EINTR);
    if (got <= 0) {
        free(line);
        *error = TEXT("the child's session transport closed");
        return false;
    }
    struct slice parse_error = {};
    if (!json_parse((struct slice){line, (uint32_t)got}, reply, &parse_error)) {
        *error = format("the child's session sent invalid JSON: {}", parse_error);
        free(line);
        return false;
    }
    free(line);
    uint64_t seq = 0;
    const struct json *number = json_get(reply, TEXT("seq"));
    if (!number || !json_is_u64(number, &seq) || seq != client->seq) {
        *error = format("the child's session replied out of order to request {}", client->seq);
        return false;
    }
    return true;
}

static bool child_client_call(struct verify_child_client *client, struct json op,
                              struct json *answer, struct slice *code, struct slice *error) {
    client->seq++;
    struct json request = OBJECT({TEXT("seq"), json_u64(client->seq)}, {TEXT("op"), op});
    if (!child_write_all(client->fd, format("{}\n", json_print(request)))) {
        *error = TEXT("could not write to the child's session");
        return false;
    }
    struct json reply = {};
    if (!child_read_reply(client, &reply, error))
        return false;
    const struct json *result = json_get(&reply, TEXT("result"));
    const struct json *ok = result ? json_get(result, TEXT("Ok")) : nullptr;
    if (ok) {
        *answer = *ok;
        *code = (struct slice){};
        return true;
    }
    const struct json *refused = result ? json_get(result, TEXT("Err")) : nullptr;
    const struct json *code_json = refused ? json_get(refused, TEXT("code")) : nullptr;
    const struct json *message = refused ? json_get(refused, TEXT("message")) : nullptr;
    *code = code_json && code_json->kind == JSON_STRING ? code_json->string : TEXT("closed");
    *error = message && message->kind == JSON_STRING ? message->string : TEXT("the child's session refused the request");
    return false;
}

bool verify_child_process_start(struct slice app, struct slice session_dir,
                                struct slice journal_path,
                                const struct json *settings,
                                struct verify_child_process *out, struct slice *error) {
    *out = (struct verify_child_process){.pid = -1};
    struct file_error io = {};
    struct slice exe = {};
    if (!program_path(&exe, &io)) {
        *error = format("this process's binary: {}", io.text);
        return false;
    }
    struct slice stderr_path = path_join(session_dir, TEXT("stderr"));
    int32_t stderr_file = -1;
    if (!file_open(stderr_path,
                   (struct file_options){.write = true, .create = true, .truncate = true},
                   &stderr_file, &io)) {
        *error = io.text;
        return false;
    }
    char *exe_c = slice_c(exe);
    char *app_c = slice_c(app);
    char *dir_c = slice_c(session_dir);
    char *argv[] = {exe_c, (char *)"--session", app_c, dir_c, (char *)"verify", nullptr};
    char **envp = child_environment(settings, journal_path);
    int ready_pipe[2] = {-1, -1};
    if (pipe(ready_pipe) != 0) {
        *error = file_error_last().text;
        file_close(stderr_file);
        return false;
    }
    pid_t pid = fork();
    if (pid < 0) {
        *error = file_error_last().text;
        close(ready_pipe[0]);
        close(ready_pipe[1]);
        file_close(stderr_file);
        return false;
    }
    if (pid == 0) {
        close(ready_pipe[0]);
        int32_t nullfd = open("/dev/null", O_RDONLY);
        if (nullfd >= 0) {
            dup2(nullfd, STDIN_FILENO);
            if (nullfd > STDERR_FILENO)
                close(nullfd);
        }
        dup2(ready_pipe[1], STDOUT_FILENO);
        dup2(stderr_file, STDERR_FILENO);
        close(ready_pipe[1]);
        file_close(stderr_file);
        execve(exe_c, argv, envp);
        _exit(127);
    }
    close(ready_pipe[1]);
    file_close(stderr_file);
    FILE *ready = fdopen(ready_pipe[0], "r");
    if (!ready) {
        *error = file_error_last().text;
        close(ready_pipe[0]);
        (void)waitpid(pid, nullptr, 0);
        return false;
    }
    *out = (struct verify_child_process){(int32_t)pid, ready, stderr_path};
    return true;
}

bool verify_child_process_ready(struct verify_child_process *process, struct slice *line,
                                struct slice *error) {
    char *buffer = nullptr;
    size_t room = 0;
    ssize_t got;
    do {
        got = getline(&buffer, &room, process->ready);
    } while (got < 0 && errno == EINTR);
    if (got < 0) {
        *error = TEXT("the child session ended before it said ready");
        free(buffer);
        return false;
    }
    *line = slice_copy(slice_trim((struct slice){buffer, (uint32_t)got}));
    free(buffer);
    return slice_is(*line, "ready");
}

bool verify_child_process_wait(struct verify_child_process *process, int32_t *status,
                               struct slice *error) {
    if (process->ready) {
        fclose(process->ready);
        process->ready = nullptr;
    }
    int raw = 0;
    pid_t waited;
    do {
        waited = waitpid((pid_t)process->pid, &raw, 0);
    } while (waited < 0 && errno == EINTR);
    if (waited < 0) {
        *error = file_error_last().text;
        return false;
    }
    process->pid = -1;
    if (WIFEXITED(raw))
        *status = WEXITSTATUS(raw);
    else if (WIFSIGNALED(raw))
        *status = -WTERMSIG(raw);
    else
        *status = -1;
    return true;
}

bool verify_child_process_stderr(const struct verify_child_process *process,
                                 struct slice *out) {
    struct file_error ignored = {};
    return file_read_text(process->stderr_path, out, &ignored);
}

bool verify_child_client_connect(struct slice session_dir, struct verify_child_client *out,
                                 struct slice *error) {
    *out = (struct verify_child_client){.fd = -1};
    struct slice path = session_socket_path(session_dir);
    if (path.length >= sizeof(((struct sockaddr_un *)nullptr)->sun_path)) {
        *error = TEXT("the child session socket path is too long");
        return false;
    }
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        *error = file_error_last().text;
        return false;
    }
#ifdef SO_NOSIGPIPE
    int no_sigpipe = 1;
    (void)setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &no_sigpipe, sizeof no_sigpipe);
#endif
    struct sockaddr_un address = {};
    address.sun_family = AF_UNIX;
    memcpy(address.sun_path, path.at, path.length);
    if (connect(fd, (struct sockaddr *)&address, sizeof address) != 0) {
        *error = file_error_last().text;
        close(fd);
        return false;
    }
    int duplicate = dup(fd);
    FILE *input = duplicate >= 0 ? fdopen(duplicate, "r") : nullptr;
    if (!input) {
        *error = file_error_last().text;
        if (duplicate >= 0)
            close(duplicate);
        close(fd);
        return false;
    }
    *out = (struct verify_child_client){.fd = fd, .input = input};
    return true;
}

bool verify_child_client_start(struct verify_child_client *client, const struct json *request,
                               struct slice *handle, struct slice *error) {
    struct json answer = {};
    struct slice code = {};
    struct json op = OBJECT({TEXT("start_verify"), request ? json_clone(*request) : json_object()});
    if (!child_client_call(client, op, &answer, &code, error))
        return false;
    struct json task = json_member(&answer, TEXT("handle"));
    const struct json *field = json_get(&task, TEXT("handle"));
    const struct json *kind = json_get(&task, TEXT("kind"));
    if (!field || field->kind != JSON_STRING || !field->string.length
        || !kind || kind->kind != JSON_STRING
        || !slice_is(kind->string, "verify")) {
        *error = TEXT("the child session answered start_verify with no verify handle");
        return false;
    }
    *handle = field->string;
    return true;
}

struct verify_child_wait_result verify_child_client_wait(struct verify_child_client *client,
                                                         struct slice handle,
                                                         uint64_t within_ms) {
    struct json fields = OBJECT({TEXT("handle"), json_text(handle)},
                                {TEXT("within_ms"), json_u64(within_ms)});
    struct json op = OBJECT({TEXT("wait_handle"), fields});
    struct json answer = {};
    struct slice code = {}, error = {};
    if (!child_client_call(client, op, &answer, &code, &error)) {
        return (struct verify_child_wait_result){
            .kind = slice_is(code, "missed") ? VERIFY_CHILD_WAIT_MISSED : VERIFY_CHILD_WAIT_FAILED,
            .error = error};
    }
    const struct json *done = json_get(&answer, TEXT("open_done"));
    if (!done || done->kind != JSON_OBJECT) {
        return (struct verify_child_wait_result){
            .kind = VERIFY_CHILD_WAIT_FAILED,
            .error = TEXT("the child session answered wait_handle with another variant")};
    }
    return (struct verify_child_wait_result){.kind = VERIFY_CHILD_WAIT_DONE, .verdict = *done};
}

bool verify_child_client_close(struct verify_child_client *client, struct slice *error) {
    struct json answer = {};
    struct slice code = {};
    if (!child_client_call(client, json_text(TEXT("close")), &answer, &code, error))
        return false;
    return json_get(&answer, TEXT("closed")) != nullptr;
}

bool verify_child_open_verdict(const struct json *wire, struct cli_outcome *outcome,
                               struct slice *error) {
    const struct json *result = wire ? json_get(wire, TEXT("result")) : nullptr;
    const struct json *text = wire ? json_get(wire, TEXT("text")) : nullptr;
    const struct json *findings = wire ? json_get(wire, TEXT("findings")) : nullptr;
    if (!result || !text || text->kind != JSON_STRING || !findings || findings->kind != JSON_ARRAY) {
        *error = TEXT("the child session returned an invalid open_done verdict");
        return false;
    }
    *outcome = (struct cli_outcome){
        .result = *result,
        .text = text->string,
        .findings = findings->array,
    };
    return true;
}

void verify_child_client_disconnect(struct verify_child_client *client) {
    if (client->input) {
        fclose(client->input);
        client->input = nullptr;
    }
    if (client->fd >= 0) {
        close(client->fd);
        client->fd = -1;
    }
}
