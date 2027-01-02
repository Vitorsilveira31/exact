// session/verify/tests/served.rs
#include "session_verify_tests_served.h"

#include "../../compiler/selection/verify/child_session.h"
#include "../../compiler/selection/verify/verify_worker.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

struct served_fixture {
    struct verify_child_process process;
    struct verify_child_client client;
    struct slice root, dir, app;
};

static bool served_test_write_all(int fd, struct slice bytes) {
    uint32_t written = 0;
    while (written < bytes.length) {
        ssize_t n = write(fd, bytes.at + written, bytes.length - written);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return false;
        written += (uint32_t)n;
    }
    return true;
}

// The test client uses only the public session JSON envelope; the production child-session
// helpers intentionally expose only start_verify/wait_handle, not ordinary resident operations.
static bool served_test_call(struct verify_child_client *client, struct json op,
                             struct json *answer, struct slice *checkpoint) {
    client->seq++;
    struct json request = OBJECT({TEXT("seq"), json_u64(client->seq)}, {TEXT("op"), op});
    if (!served_test_write_all(client->fd, format("{}\n", json_print(request))))
        return false;

    char *line = nullptr;
    size_t room = 0;
    ssize_t count;
    do {
        count = getline(&line, &room, client->input);
    } while (count < 0 && errno == EINTR);
    if (count <= 0) {
        free(line);
        return false;
    }
    struct json reply = {};
    struct slice parse_error = {};
    bool parsed = json_parse((struct slice){line, (uint32_t)count}, &reply, &parse_error);
    free(line);
    if (!parsed)
        return false;
    uint64_t seq = 0;
    const struct json *seq_json = json_get(&reply, TEXT("seq"));
    const struct json *result = json_get(&reply, TEXT("result"));
    const struct json *ok = result ? json_get(result, TEXT("Ok")) : nullptr;
    const struct json *cp = json_get(&reply, TEXT("checkpoint"));
    if (!seq_json || !json_is_u64(seq_json, &seq) || seq != client->seq || !ok
        || !cp || cp->kind != JSON_STRING)
        return false;
    *answer = *ok;
    *checkpoint = cp->string;
    return true;
}

static bool served_test_checkpoint(struct verify_child_client *client, struct slice *checkpoint) {
    struct json answer = {};
    return served_test_call(client, json_text(TEXT("url")), &answer, checkpoint)
           && json_get(&answer, TEXT("url")) != nullptr;
}

static bool served_test_turn_count(struct verify_child_client *client, uint32_t *count) {
    struct json answer = {};
    struct slice ignored = {};
    if (!served_test_call(client, OBJECT({TEXT("turns"), json_u64(0)}), &answer, &ignored))
        return false;
    const struct json *turns = json_get(&answer, TEXT("turns"));
    if (!turns || turns->kind != JSON_ARRAY)
        return false;
    *count = turns->array.count;
    return true;
}

static bool served_test_prepare_session(struct served_fixture *fixture, const char *label) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-verify-served-{}-XXXXXX", slice_of(tmp),
                                  slice_of(label));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;
    fixture->root = slice_of(root);
    fixture->dir = path_join(fixture->root, TEXT("session"));
    fixture->app = path_join(slice_of("."), TEXT("apps/web-fixture/routes"));
    if (mkdir(slice_c(fixture->dir), 0700) != 0)
        return false;
    struct slice error = {};
    struct json settings = json_object();
    struct slice journal = path_join(fixture->root, TEXT("journal"));
    if (!verify_child_process_start(fixture->app, fixture->dir, journal, &settings,
                                    &fixture->process, &error))
        return false;
    struct slice ready = {};
    if (!verify_child_process_ready(&fixture->process, &ready, &error)
        || !verify_child_client_connect(fixture->dir, &fixture->client, &error))
        return false;
    return true;
}

static bool served_test_open(struct verify_child_client *client, struct slice url) {
    struct json answer = {};
    struct slice checkpoint = {};
    if (!served_test_call(client, OBJECT({TEXT("open"), json_text(url)}), &answer, &checkpoint))
        return false;
    const struct json *opened = json_get(&answer, TEXT("opened"));
    const struct json *ok = opened ? json_get(opened, TEXT("Ok")) : nullptr;
    return ok && ok->kind == JSON_STRING && slice_equal(ok->string, url);
}

static bool served_test_press_increment(struct verify_child_client *client) {
    struct json answer = {};
    struct slice checkpoint = {};
    struct json question =
        OBJECT({TEXT("Find"), OBJECT({TEXT("test_id"), json_text(TEXT("increment"))})});
    if (!served_test_call(client, OBJECT({TEXT("sync"), question}), &answer, &checkpoint))
        return false;
    const struct json *answered = json_get(&answer, TEXT("answered"));
    const struct json *node = answered ? json_get(answered, TEXT("Node")) : nullptr;
    uint64_t node_id = 0;
    if (!node || !json_is_u64(node, &node_id) || node_id > UINT32_MAX)
        return false;
    struct json event = OBJECT({TEXT("Press"), OBJECT({TEXT("node"), json_u64(node_id)})});
    if (!served_test_call(client, OBJECT({TEXT("input"), event}), &answer, &checkpoint))
        return false;
    struct json verdict = json_member(&answer, TEXT("verdict"));
    return verdict.kind == JSON_STRING && slice_is(verdict.string, "Accepted");
}

static bool served_test_finish_session(struct served_fixture *fixture) {
    struct slice ignored = {};
    if (fixture->client.fd < 0 && fixture->process.pid >= 0)
        (void)verify_child_client_connect(fixture->dir, &fixture->client, &ignored);
    bool closed = fixture->client.fd >= 0 && verify_child_client_close(&fixture->client, &ignored);
    verify_child_client_disconnect(&fixture->client);
    int32_t status = -1;
    bool exited = fixture->process.pid >= 0
                  && verify_child_process_wait(&fixture->process, &status, &ignored) && status == 0;
    struct file_error error = {};
    bool removed = !fixture->root.length || directory_remove_all(fixture->root, &error);
    return closed && exited && removed;
}

static bool served_test_receipt(struct verify_child_client *client) {
    struct json request = OBJECT({TEXT("depth"), json_u64(1)});
    struct slice handle = {}, error = {};
    if (!verify_child_client_start(client, &request, &handle, &error))
        return false;
    struct verify_child_wait_result waited = verify_child_client_wait(client, handle, 60000);
    struct cli_outcome outcome = {};
    if (waited.kind != VERIFY_CHILD_WAIT_DONE
        || !verify_child_open_verdict(&waited.verdict, &outcome, &error))
        return false;
    const struct json *coverage = json_get(&outcome.result, TEXT("coverage"));
    const struct json *claims = json_get(&outcome.result, TEXT("claims"));
    const struct json *properties = json_get(&outcome.result, TEXT("properties"));
    bool ok = coverage && coverage->kind == JSON_STRING
           && slice_equal(coverage->string, TEXT("incomplete"))
           && claims && claims->kind == JSON_ARRAY
           && properties && properties->kind == JSON_ARRAY
           && slice_starts(
               outcome.text,
               TEXT("verify routes: incomplete (hostless): 6 held, 0 false, 1 unknown"));
    if (!ok)
        print_error(format("served receipt: {} / {}\n", outcome.text, json_print(json_array(outcome.findings))));
    return ok;
}

struct served_test_callback {
    struct slice app, dir;
    bool moved;
};

// Test-only injected verifier: it changes the resident through its real session socket, then
// runs the production hostless worker. No production fault switch or mutation branch is used.
static bool served_test_mutating_callback(struct served_test_callback *callback,
                                          struct cli_outcome *outcome) {
    struct verify_child_client resident = {.fd = -1};
    struct slice error = {};
    if (!verify_child_client_connect(callback->dir, &resident, &error))
        return false;
    bool opened = served_test_open(&resident, TEXT("/about"));
    verify_child_client_disconnect(&resident);
    if (!opened)
        return false;
    callback->moved = true;
    struct json request = OBJECT({TEXT("depth"), json_u64(1)});
    return verify_worker_run(callback->app, &request, nullptr, nullptr, outcome, &error);
}

static bool served_test_walk_leaves_session(struct served_fixture *fixture,
                                            struct served_test_callback *callback,
                                            struct slice *error) {
    struct slice before = {};
    uint32_t turns_before = 0;
    if (!served_test_checkpoint(&fixture->client, &before)
        || !served_test_turn_count(&fixture->client, &turns_before)) {
        *error = TEXT("could not read the resident session before the walk");
        return false;
    }

    struct cli_outcome receipt = {};
    if (!served_test_mutating_callback(callback, &receipt) || !callback->moved) {
        *error = TEXT("the injected verifier did not complete");
        return false;
    }

    struct slice after = {};
    uint32_t turns_after = 0;
    if (!served_test_checkpoint(&fixture->client, &after)
        || !served_test_turn_count(&fixture->client, &turns_after)) {
        *error = TEXT("could not read the resident session after the walk");
        return false;
    }
    if (slice_equal(before, after) && turns_before == turns_after)
        return true;
    *error = format("the walk moved the session from {} ({} turns) to {} ({} turns)",
                    before, turns_before, after, turns_after);
    return false;
}

static bool served_test_mutation_is_refused(struct served_fixture *fixture) {
    if (!served_test_open(&fixture->client, TEXT("/items/1"))
        || !served_test_press_increment(&fixture->client))
        return false;
    struct served_test_callback callback = {.app = fixture->app, .dir = fixture->dir};
    struct slice error = {};
    bool accepted = served_test_walk_leaves_session(fixture, &callback, &error);
    return !accepted && callback.moved
           && slice_contains(error, TEXT("the walk moved the session"));
}

bool verify_test_session_verify_tests_served(void) {
    struct served_fixture real = {.process.pid = -1, .client.fd = -1};
    if (!served_test_prepare_session(&real, "real")) {
        served_test_finish_session(&real);
        return false;
    }
    bool started = served_test_open(&real.client, TEXT("/items/1"))
                   && served_test_press_increment(&real.client);
    struct slice before = {}, after = {};
    uint32_t turns_before = 0, turns_after = 0;
    bool unchanged = started && served_test_checkpoint(&real.client, &before)
                     && served_test_turn_count(&real.client, &turns_before)
                     && served_test_receipt(&real.client)
                     && served_test_checkpoint(&real.client, &after)
                     && served_test_turn_count(&real.client, &turns_after)
                     && slice_equal(before, after) && turns_before == turns_after;
    if (!served_test_finish_session(&real) || !unchanged)
        return false;

    struct served_fixture seeded = {.process.pid = -1, .client.fd = -1};
    if (!served_test_prepare_session(&seeded, "seeded")) {
        served_test_finish_session(&seeded);
        return false;
    }
    bool refused = served_test_mutation_is_refused(&seeded);
    return served_test_finish_session(&seeded) && refused;
}
