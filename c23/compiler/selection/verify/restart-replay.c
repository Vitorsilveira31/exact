// session/verify/src/replay.rs; stale reply delivery after a fresh-session restart.
#include "restart-replay.h"
#include "../cli-session-internal.h"

#include <errno.h>
#include <dirent.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static bool restart_call(struct session_client *client, struct json op, struct slice variant,
                         struct json *payload, struct slice *error) {
    struct json diagnostic = {};
    if (!cli_session_call_variant(client, op, variant, payload, &diagnostic)) {
        *error = format("session {} failed: {}", variant, json_print(diagnostic));
        return false;
    }
    return true;
}

static bool restart_open(struct session_client *client, struct slice url, uint64_t ticket,
                         struct slice target, struct capability_info *capability,
                         struct slice *error) {
    struct json opened = {};
    if (!restart_call(client, OBJECT({TEXT("open"), json_text(url)}), TEXT("opened"), &opened,
                      error))
        return false;
    if (!json_get(&opened, TEXT("Ok"))) {
        *error = format("opening {} was refused: {}", url, json_print(opened));
        return false;
    }
    struct json work = {};
    if (!restart_call(client, json_text(TEXT("take_work")), TEXT("work"), &work, error))
        return false;
    if (work.kind != JSON_ARRAY) {
        *error = TEXT("the session did not return its released work");
        return false;
    }
    EACH (item, work.array) {
        uint64_t actual_ticket = 0;
        const struct json *actual_target = json_get(item, TEXT("target"));
        const struct json *cap = json_get(item, TEXT("capability"));
        if (!cli_session_member_u64(cap, TEXT("ticket"), &actual_ticket))
            continue;
        if (actual_ticket != ticket || !actual_target || actual_target->kind != JSON_STRING
            || !slice_equal(actual_target->string, target))
            continue;
        const struct json *wire_capability = json_get(item, TEXT("capability"));
        struct slice decode_error = {};
        if (!session_json_capability_read(wire_capability, capability, &decode_error)) {
            *error = format("the session returned an invalid capability: {}", decode_error);
            return false;
        }
        return true;
    }
    *error = format("opening {} did not release ticket {} for {}", url, ticket, target);
    return false;
}

static bool restart_screen(struct session_client *client, struct json *screen,
                           struct slice *error) {
    struct json answer = {};
    if (!restart_call(client, json_text(TEXT("screen")), TEXT("screen"), &answer, error))
        return false;
    const struct json *ok = json_get(&answer, TEXT("Ok"));
    if (!ok) {
        *error = format("the session could not read its screen: {}", json_print(answer));
        return false;
    }
    *screen = *ok;
    return true;
}

static bool restart_temp_root(struct slice *root, struct slice *error) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-verify-restart-XXXXXX", slice_of(tmp));
    char *made = mkdtemp((char *)pattern.at);
    if (!made) {
        *error = format("could not create a private replay directory: {}", strerror(errno));
        return false;
    }
    *root = slice_of(made);
    return true;
}

// Remove only the unique root created above. lstat keeps a file in that tree from redirecting
// cleanup through a symlink.
static void restart_remove_tree(struct slice path) {
    DIR *dir = opendir(slice_c(path));
    if (!dir) {
        rmdir(slice_c(path));
        return;
    }
    struct dirent *entry = nullptr;
    while ((entry = readdir(dir))) {
        if (slice_is(slice_of(entry->d_name), ".") || slice_is(slice_of(entry->d_name), ".."))
            continue;
        struct slice child = path_join(path, slice_of(entry->d_name));
        struct stat info = {};
        if (lstat(slice_c(child), &info) != 0)
            continue;
        if (S_ISDIR(info.st_mode))
            restart_remove_tree(child);
        else
            unlink(slice_c(child));
    }
    closedir(dir);
    rmdir(slice_c(path));
}

bool verify_restart_replay(struct slice app, struct slice older_url, struct slice newer_url,
                           struct slice target, uint64_t ticket, struct api_reply reply,
                           struct verify_restart_outcome *out) {
    *out = (struct verify_restart_outcome){};
    struct slice root = {}, error = {};
    if (!restart_temp_root(&root, &error)) {
        out->error = error;
        return false;
    }
    struct slice dir = cli_session_dir(root, &error);
    if (!dir.length) {
        out->error = format("could not locate the fresh session directory: {}", error);
        restart_remove_tree(root);
        return false;
    }
    struct json diagnostic = {};
    if (!cli_session_start_process(app, dir, TEXT("verify-replay"), &diagnostic)) {
        out->error = format("could not start a fresh verification session: {}",
                            json_print(diagnostic));
        restart_remove_tree(root);
        return false;
    }
    struct session_client client = {};
    if (!cli_session_connect_at(root, TEXT("verify"), &client)) {
        out->error = TEXT("could not connect to the fresh verification session");
        restart_remove_tree(root);
        return false;
    }
    bool ok = false;
    struct json ignored = {};
    struct capability_info older = {};
    struct capability_info newer = {};
    if (!restart_call(&client, json_text(TEXT("outstanding")), TEXT("work"), &ignored, &error))
        goto done;
    struct slice start = client.checkpoint;
    if (!start.length) {
        error = TEXT("the fresh session did not expose its initial checkpoint");
        goto done;
    }
    if (!restart_open(&client, older_url, ticket, target, &older, &error))
        goto done;
    struct json reopened = {};
    if (!restart_call(&client, OBJECT({TEXT("reopen"), json_text(start)}), TEXT("url"),
                      &reopened, &error))
        goto done;
    if (!restart_open(&client, newer_url, ticket, target, &newer, &error))
        goto done;
    if (older.session != newer.session || older.ticket != newer.ticket) {
        error = TEXT("the restore did not preserve the old ticket in the same session");
        goto done;
    }
    struct json before = {}, after = {};
    if (!restart_screen(&client, &before, &error))
        goto done;
    struct json answer = OBJECT(
        {TEXT("answer"),
         OBJECT({TEXT("capability"), session_json_capability(older)},
                {TEXT("reply"), session_json_reply(&reply)})});
    struct json delivered = {}, answer_diagnostic = {};
    if (!cli_session_call_answer(&client, answer, &delivered, &answer_diagnostic)) {
        error = format("Answer refused the restored completion: {}", json_print(answer_diagnostic));
        goto done;
    }
    if (!restart_screen(&client, &after, &error))
        goto done;
    const struct json *verdict_json = json_get(&delivered, TEXT("verdict"));
    enum verdict verdict = VERDICT_APP_REFUSED;
    if (!verdict_json || verdict_json->kind != JSON_STRING
        || !session_verdict_read(verdict_json->string, &verdict)) {
        error = format("Answer returned no recognized verdict: {}", json_print(delivered));
        goto done;
    }
    if (verdict_delivered(verdict)) {
        out->violation = format(
            "a retired reply changed the visible state after restore from {} to {}: {}",
            older_url, newer_url, json_equal(before, after) ? TEXT("screen unchanged")
                                                              : TEXT("screen changed"));
    } else if (verdict != VERDICT_STALE_GENERATION || !json_equal(before, after)) {
        error = format("the restore replay did not settle as an unchanged StaleGeneration refusal: {}",
                       json_print(delivered));
        goto done;
    }
    ok = true;
done:
    if (client.fd > 0) {
        struct json closed = {};
        struct slice close_error = {};
        if (!restart_call(&client, json_text(TEXT("close")), TEXT("closed"), &closed,
                          &close_error)) {
            if (error.length)
                error = format("{}; could not close the fresh verification session: {}", error,
                               close_error);
            else
                error = format("could not close the fresh verification session: {}", close_error);
            ok = false;
        }
    }
    if (client.in)
        fclose(client.in);
    if (client.fd > 0)
        close(client.fd);
    restart_remove_tree(root);
    if (!ok)
        out->error = error;
    return ok;
}
