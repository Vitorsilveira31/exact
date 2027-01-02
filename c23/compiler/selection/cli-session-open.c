// session/src/cli.rs open: start or attach to the resident session and open a URL.
#include "cli-session-internal.h"
#include "../base/file.h"
#include "../base/outside.h"
#include <fcntl.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

bool cli_session_start_process(struct slice app, struct slice dir, struct slice host,
                               struct json *diagnostic) {
    struct file_error io = {};
    struct slice exe = {};
    if (!program_path(&exe, &io)) {
        *diagnostic = cli_session_internal_diag(io.text);
        return false;
    }
    int pipefd[2] = {-1, -1};
    if (pipe(pipefd) != 0) {
        *diagnostic = cli_session_internal_diag(file_error_last().text);
        return false;
    }
    pid_t child = fork();
    if (child < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        *diagnostic = cli_session_internal_diag(file_error_last().text);
        return false;
    }
    if (child == 0) {
        setpgid(0, 0);
        int nullfd = open("/dev/null", O_RDWR);
        if (nullfd >= 0) {
            dup2(nullfd, STDIN_FILENO);
            dup2(nullfd, STDERR_FILENO);
            if (nullfd > STDERR_FILENO)
                close(nullfd);
        }
        dup2(pipefd[1], STDOUT_FILENO);
        close(pipefd[0]);
        close(pipefd[1]);
        char *exe_c = slice_c(exe);
        char *app_c = slice_c(app);
        char *dir_c = slice_c(dir);
        char *argv[7];
        int at = 0;
        argv[at++] = exe_c;
        argv[at++] = (char *)"--session";
        argv[at++] = app_c;
        argv[at++] = dir_c;
        if (host.length) {
            struct slice base = host;
            uint32_t hash = slice_find(host, TEXT("#"), 0);
            if (hash != NONE)
                base.length = hash;
            if (slice_in(base, "web", "ios", "verify", "verify-replay"))
                argv[at++] = slice_c(base);
        }
        argv[at] = nullptr;
        execv(exe_c, argv);
        _exit(127);
    }
    close(pipefd[1]);
    FILE *from = fdopen(pipefd[0], "r");
    struct builder output = {};
    if (from) {
        char *line = nullptr;
        size_t room = 0;
        bool first = true;
        ssize_t got = 0;
        while ((got = getline(&line, &room, from)) > 0) {
            if (first) {
                first = false;
                struct slice trimmed = slice_trim((struct slice){line, (uint32_t)got});
                if (slice_is(trimmed, "ready") || slice_is(trimmed, "attached")) {
                    free(line);
                    fclose(from);
                    return true;
                }
                put(&output, trimmed);
            } else {
                put(&output, (struct slice){line, (uint32_t)got});
            }
        }
        free(line);
        fclose(from);
    }
    waitpid(child, nullptr, 0);
    struct slice why = slice_trim(built(&output));
    *diagnostic = cli_session_explained(&SESSION_NO_APP, format("the session did not start: {}", why));
    return false;
}

static bool settle_effects(struct session_client *client, uint64_t from, struct cli_outcome *out,
                           struct json *after, struct json *diagnostic) {
    return cli_session_settle(client, from, false, 0, out, after, diagnostic);
}

static struct cli_outcome wait_for_handle(struct session_client *client, struct slice handle,
                                          struct json *diagnostic) {
    struct json inner = json_object();
    json_set(&inner, TEXT("handle"), json_text(handle));
    json_set(&inner, TEXT("within_ms"), json_u64(86400000));
    struct json wrapped = json_object();
    json_set(&wrapped, TEXT("wait_handle"), inner);
    struct json payload = {};
    struct cli_outcome outcome = {};
    if (!cli_session_call_variant(client, wrapped, TEXT("open_done"), &payload, diagnostic))
        return cli_session_outcome_or_refused(client, false, outcome, *diagnostic);
    const struct json *result = json_get(&payload, TEXT("result"));
    const struct json *findings = json_get(&payload, TEXT("findings"));
    bool refused = (!result || result->kind == JSON_NULL)
                   && findings && findings->kind == JSON_ARRAY && findings->array.count;
    if (refused)
        outcome.result = OBJECT({TEXT("checkpoint"), json_text(client->checkpoint)});
    else
        outcome.result = result ? *result : json_null();
    if (findings && findings->kind == JSON_ARRAY)
        outcome.findings = findings->array;
    outcome.text = cli_session_member_text(&payload, TEXT("text"));
    return outcome;
}

struct cli_outcome cli_session_open_verb(const struct cli_session_params *params) {
    bool live = cli_session_argv_flag(params, TEXT("live"));
    bool handle_flag = cli_session_argv_flag(params, TEXT("handle"));
    if (live && !(params->has_host && slice_is(params->host, "ios")))
        return cli_session_conflicting(TEXT("Use `exact open ios / --live` or omit --live for a replayable session."));
    if (handle_flag && !params->has_host)
        return cli_session_conflicting(TEXT("--handle needs a named host, such as web or ios"));
    if (!path_is_file(path_join(params->cwd, TEXT("app.contract")))) {
        struct json no_app =
            cli_session_explained(&SESSION_NO_APP, TEXT("no app.contract in the current directory"));
        json_set(&no_app, TEXT("expected"), json_text(TEXT("an app directory")));
        return cli_session_refused_one(no_app);
    }
    struct slice error = {};
    struct slice dir = cli_session_dir(params->cwd, &error);
    if (!dir.length)
        return cli_session_refused_one(cli_session_internal_diag(error));
    struct session_client client = {};
    struct json diagnostic = {};
    if (!cli_session_connect_at(params->cwd, params->op->verb, &client)) {
        struct slice host = params->has_host ? params->host : (struct slice){};
        if (!cli_session_start_process(params->cwd, dir, host, &diagnostic))
            return cli_session_refused_one(diagnostic);
        if (!cli_session_connect_at(params->cwd, params->op->verb, &client))
            return cli_session_refused_one(cli_session_not_running_diag());
    }
    struct cli_outcome outcome = {};
    if (params->has_host) {
        struct json fields = json_object();
        json_set(&fields, TEXT("host"), json_text(params->host));
        json_set(&fields, TEXT("url"), json_text(params->target));
        struct json op = json_object();
        json_set(&op, live ? TEXT("start_live_open") : TEXT("start_open"), fields);
        struct json handle = {};
        if (!cli_session_call_variant(&client, op, TEXT("handle"), &handle, &diagnostic))
            return cli_session_outcome_or_refused(&client, false, outcome, diagnostic);
        if (handle_flag) {
            struct builder text = {};
            uint64_t elapsed = 0;
            cli_session_member_u64(&handle, TEXT("stage_elapsed_ms"), &elapsed);
            put_format(&text, "{}: {} {} {} ({} ms)\n", cli_session_member_text(&handle, TEXT("handle")),
                       cli_session_member_text(&handle, TEXT("kind")), cli_session_member_text(&handle, TEXT("host")),
                       cli_session_member_text(&handle, TEXT("stage")), elapsed);
            struct json result = json_object();
            json_set(&result, TEXT("checkpoint"), json_text(client.checkpoint));
            json_set(&result, TEXT("handle"), handle);
            return cli_outcome_new(result, built(&text));
        }
        return wait_for_handle(&client, cli_session_member_text(&handle, TEXT("handle")), &diagnostic);
    }
    struct json progress = {};
    if (!cli_session_call_progress(&client, &progress, &diagnostic))
        return cli_session_outcome_or_refused(&client, false, outcome, diagnostic);
    uint64_t from = 0;
    cli_session_member_u64(&progress, TEXT("next_turn"), &from);
    struct json open = json_object();
    json_set(&open, TEXT("open"), json_text(params->target));
    struct json payload = {};
    if (!cli_session_call_variant(&client, open, TEXT("opened"), &payload, &diagnostic))
        return cli_session_outcome_or_refused(&client, false, outcome, diagnostic);
    const struct json *err = cli_session_variant_payload(&payload, TEXT("Err"));
    if (err) {
        struct slice reason = cli_session_member_text(err, TEXT("reason"));
        struct slice detail = cli_session_member_text(err, TEXT("detail"));
        struct slice fix = cli_session_member_text(err, TEXT("fix"));
        diagnostic = cli_session_explained(&SESSION_REFUSED,
                               format("the engine refused the URL: {:?}: {}", reason, detail));
        json_set(&diagnostic, TEXT("actual"), json_text(fix));
        return cli_session_outcome_or_refused(&client, false, outcome, diagnostic);
    }
    struct json after = {};
    bool ok = settle_effects(&client, from, &outcome, &after, &diagnostic);
    return cli_session_outcome_or_refused(&client, ok, outcome, diagnostic);
}

