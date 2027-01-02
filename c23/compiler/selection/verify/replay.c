// Source-to-source port of session/verify/src/replay.rs.
// Include after walk.inc in the verifier translation unit; replay runs through a real session.
#include "child.h"
#include "replay_observe.h"
#include "replay_observe.c"
#include "urls-observation.h"
#include "record-input.h"
#include "../cli-session-internal.h"
#include <stdlib.h>
#include <unistd.h>

// These session helpers are defined by urls-replay.inc, included later in cli-verify.c.
static bool verify_url_replay_history(struct session_client *client,
                                      const struct verify_input_list *path,
                                      struct slice *checkpoint, struct slice_list *inputs,
                                      struct slice *error);
static struct slice verify_url_replay_temp_root(struct slice *error);
static void verify_url_replay_remove_root(struct slice root);

struct verify_replay_result {
    struct verify_drive_result drive;
    struct slice_list inputs;
};

static bool verify_replay_session_observe(struct session_client *client, struct verify_app *app,
                                          struct verify_observed *out, struct slice *error) {
    struct verify_url_session_observation observed = {};
    if (!verify_url_session_observe(client, app, &observed, error))
        return false;
    *out = (struct verify_observed){.url = observed.url, .key = observed.key};
    return true;
}

static void verify_replay_disconnect(struct session_client *client) {
    if (client->in) {
        fclose(client->in);
        client->in = nullptr;
    }
    if (client->fd > 0) {
        close(client->fd);
        client->fd = -1;
    }
}

static bool verify_replay_close(struct session_client *client, struct slice *error) {
    struct json closed = {};
    struct json diagnostic = {};
    if (!cli_session_call_variant(client, json_text(TEXT("close")), TEXT("closed"), &closed,
                                  &diagnostic)) {
        *error = format("fresh replay session close failed: {}", json_print(diagnostic));
        return false;
    }
    return true;
}

static bool verify_replay_answer(const struct verify_world *world, const struct verify_work *call,
                                  struct api_reply *reply, bool *withheld) {
    *withheld = false;
    if (verify_world_account_get(world, call->url, reply))
        return true;
    const struct verify_world_cache_entry *entry = verify_world_cached(
        world, call->url, call->body_bytes, call->target, verify_world_reads_target(world));
    if (!entry)
        return false;
    *withheld = !entry->has_reply;
    if (entry->has_reply)
        *reply = entry->reply;
    return true;
}

static bool verify_replay_settle(struct session_client *client, const struct verify_world *world,
                                 struct verify_replay_hold *hold, struct slice *error) {
    for (uint32_t round = 0; round < VERIFY_WORLD_ROUNDS; round++) {
        struct json work = {};
        struct replay_observe_data batch = {};
        if (!replay_observe_call(client, json_text(TEXT("take_work")), TEXT("work"), &work, error)
            || !replay_observe_work(&batch, &work, error))
            return false;
        // Injection holds the whole release batch, including siblings before the chosen call.
        if (hold) {
            for (uint32_t i = 0; i < batch.work.count; i++) {
                const struct verify_work *call = &batch.work.at[i];
                if (slice_is(call->method, "call") && call->ticket == hold->ticket) {
                    hold->work = &work.array.at[i];
                    return true;
                }
            }
        }
        bool answered = false;
        for (uint32_t i = 0; i < batch.work.count; i++) {
            const struct verify_work *call = &batch.work.at[i];
            if (!slice_is(call->method, "call"))
                continue;
            struct api_reply reply = {};
            bool withheld = false;
            if (!world || !verify_replay_answer(world, call, &reply, &withheld)) {
                *error = format("the walk kept no answer for app call `{}`", call->url);
                return false;
            }
            if (withheld)
                continue;
            const struct json *capability = json_get(&work.array.at[i], TEXT("capability"));
            struct json delivery = OBJECT({TEXT("capability"), *capability},
                                          {TEXT("reply"), session_json_reply(&reply)});
            struct json result = {};
            if (!replay_observe_call(client, OBJECT({TEXT("answer"), delivery}),
                                     TEXT("verdict"), &result, error))
                return false;
            enum verdict verdict = VERDICT_ENDED;
            if (result.kind != JSON_STRING || !session_verdict_read(result.string, &verdict)
                || (!verdict_delivered(verdict) && verdict != VERDICT_CANCELLED)) {
                *error = format("fresh session refused app call {}: {}", call->ticket,
                                json_print(result));
                return false;
            }
            answered = true;
        }
        if (!answered) {
            struct json diagnostic = {};
            if (cli_session_wait_test_data(client, &diagnostic))
                return true;
            *error = json_print(diagnostic);
            return false;
        }
    }
    *error = format("the app's calls did not settle within {} rounds", VERIFY_WORLD_ROUNDS);
    return false;
}

static bool verify_replay_run(struct verify_app *app, struct verify_world *world,
                              const struct verify_input_list *path, bool panics,
                              struct verify_replay_result *out,
                              struct slice *error) {
    *out = (struct verify_replay_result){};
    struct verify_child_journal journal = {};
    if (!verify_child_journal_from_env(&journal, error))
        return false;
    struct slice named = verify_path_text(path);
    const struct verify_child_reached *cached = nullptr;
    if (verify_child_replay_cached(&journal, named, panics, &cached)) {
        out->drive.ok = true;
        out->drive.observed.key = cached->key;
        out->drive.checkpoint = cached->checkpoint;
        out->inputs = cached->inputs;
        verify_child_journal_close(&journal);
        return true;
    }
    if (panics && !path->count) {
        *error = TEXT("a panic replay needs a final input to end the session");
        verify_child_journal_close(&journal);
        return false;
    }

    uint32_t prefix_count = path->count - (panics ? 1u : 0u);
    struct verify_input_list prefix = {
        .at = path->at, .count = prefix_count, .room = prefix_count};
    struct slice root = verify_url_replay_temp_root(error);
    if (!root.length) {
        verify_child_journal_close(&journal);
        return false;
    }
    struct slice dir = cli_session_dir(root, error);
    if (!dir.length) {
        verify_url_replay_remove_root(root);
        verify_child_journal_close(&journal);
        return false;
    }
    struct json diagnostic = {};
    if (!cli_session_start_process(app->app, dir, TEXT("verify-replay"), &diagnostic)) {
        *error = format("cannot start an independent replay session: {}", json_print(diagnostic));
        verify_url_replay_remove_root(root);
        verify_child_journal_close(&journal);
        return false;
    }
    struct session_client client = {};
    if (!cli_session_connect_at(root, TEXT("verify"), &client)) {
        *error = TEXT("cannot connect to the independent replay session");
        verify_url_replay_remove_root(root);
        verify_child_journal_close(&journal);
        return false;
    }

    bool ok = true;
    for (uint32_t i = 0; i < prefix.count; i++) {
        if (!verify_url_replay_send(&client, &prefix.at[i], error)
            || !verify_replay_settle(&client, world, nullptr, error)) {
            ok = false;
            break;
        }
    }
    if (ok)
        ok = verify_url_replay_history(&client, &prefix, &out->drive.checkpoint,
                                       &out->inputs, error);
    if (ok)
        ok = verify_replay_session_observe(&client, app, &out->drive.observed, error);

    bool ended = false;
    if (ok && panics) {
        PUSH(&out->inputs, verify_input_text(&path->at[prefix_count]));
        struct verify_child_reached reached = {
            .key = out->drive.observed.key,
            .checkpoint = out->drive.checkpoint,
            .inputs = out->inputs,
        };
        verify_child_replay_reached(&journal, named, &reached);
        struct slice ending_error = {};
        if (!verify_url_replay_send(&client, &path->at[prefix_count], &ending_error)) {
            struct json answer = {};
            struct json after_error = {};
            if (!cli_session_call_variant(&client, json_text(TEXT("url")), TEXT("url"), &answer,
                                          &after_error)) {
                const struct json *id = json_get(&after_error, TEXT("id"));
                if (id && id->kind == JSON_STRING
                    && slice_equal(id->string, SESSION_NOT_RUNNING.name)) {
                    ended = true;
                } else {
                    *error = format("`{}` did not end the session: {}",
                                    verify_input_text(&path->at[prefix_count]),
                                    json_print(after_error));
                    ok = false;
                }
            } else {
                *error = format("`{}` did not end the session: {}",
                                verify_input_text(&path->at[prefix_count]), ending_error);
                ok = false;
            }
        } else {
            *error = format("`{}` did not end the session",
                            verify_input_text(&path->at[prefix_count]));
            ok = false;
        }
    }
    if (ok)
        out->drive.ok = true;

    if (!ended) {
        struct slice close_error = {};
        if (!verify_replay_close(&client, &close_error) && ok) {
            *error = close_error;
            ok = false;
        }
    }
    verify_replay_disconnect(&client);
    verify_url_replay_remove_root(root);
    verify_child_journal_close(&journal);
    return ok;
}

static struct slice verify_replay_quote(struct slice text) {
    return json_print(json_text(text));
}

bool verify_replay_test_steps(const struct slice_list *inputs, struct slice_list *steps,
                              struct slice *error) {
    *steps = (struct slice_list){};
    for (uint32_t i = 0; i < inputs->count; i++) {
        struct slice input = inputs->at[i];
        uint32_t split = slice_find(input, TEXT(" "), 0);
        struct slice kind = split == NONE ? input : slice_range(input, 0, split);
        struct slice value = split == NONE ? (struct slice){}
                                           : slice_range(input, split + 1, input.length);
        if (slice_is(kind, "open")) {
            PUSH(steps, format("at {}", verify_replay_quote(value)));
        } else if (slice_is(kind, "press") && !slice_starts(value, TEXT("node "))) {
            PUSH(steps, format("tap {}", verify_replay_quote(value)));
        } else if (slice_is(kind, "enter") && !slice_starts(value, TEXT("node "))) {
            PUSH(steps, format("type {} key \"Enter\"", verify_replay_quote(value)));
        } else if (slice_is(input, "back") || slice_starts(input, TEXT("clock +"))) {
            PUSH(steps, input);
        } else {
            *error = format("Contract needs a named test step for `{}`", input);
            return false;
        }
    }
    return true;
}
