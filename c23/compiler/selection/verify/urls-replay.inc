// session/verify/src/replay.rs through the local session client.
// The independent server record is checked before the verifier's key is accepted.
#include "../cli-session-internal.h"
#include "../session-wire.h"
#include "record-input.h"
#include "urls-observation.h"
#include "../../base/file.h"
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static bool verify_url_replay_call(struct session_client *client, struct json op,
                                   struct slice variant, struct json *payload,
                                   struct slice *error) {
    struct json diagnostic = {};
    if (!cli_session_call_variant(client, op, variant, payload, &diagnostic)) {
        *error = format("fresh URL replay session {}: {}", variant, json_print(diagnostic));
        return false;
    }
    return true;
}

static bool verify_url_replay_event(const struct verify_input *input, struct api_event *event,
                                    struct slice *error) {
    *event = (struct api_event){};
    switch (input->kind) {
    case VINPUT_PRESS:
        event->kind = API_EVENT_PRESS;
        event->press.node = input->node;
        return true;
    case VINPUT_SCROLL:
        event->kind = API_EVENT_SCROLL;
        event->scroll.node = input->node;
        event->scroll.motion.kind = SCROLL_MOTION_END;
        return true;
    case VINPUT_BACK:
        event->kind = API_EVENT_BACK;
        return true;
    case VINPUT_TIMER:
        if (!isfinite(input->by_ms)) {
            *error = TEXT("fresh URL replay cannot send a non-finite clock step");
            return false;
        }
        event->kind = API_EVENT_CLOCK;
        event->clock.by_ms = (struct f64_option){true, input->by_ms};
        return true;
    case VINPUT_OPEN:
        *error = TEXT("open is dispatched with the session's open operation, not input");
        return false;
    }
    *error = TEXT("fresh URL replay has an unknown walk input kind");
    return false;
}

static bool verify_url_replay_send(struct session_client *client,
                                   const struct verify_input *input, struct slice *error) {
    struct json answer = {};
    if (input->kind == VINPUT_OPEN) {
        if (!verify_url_replay_call(client, OBJECT({TEXT("open"), json_text(input->url)}),
                                    TEXT("opened"), &answer, error))
            return false;
        if (!json_get(&answer, TEXT("Ok"))) {
            *error = format("fresh session refused open {}: {}", input->url, json_print(answer));
            return false;
        }
        return true;
    }
    struct api_event event = {};
    if (!verify_url_replay_event(input, &event, error))
        return false;
    if (!verify_url_replay_call(client,
                                OBJECT({TEXT("input"), session_json_event(&event)}),
                                TEXT("verdict"), &answer, error))
        return false;
    struct slice name = cli_session_member_text(&answer, TEXT("verdict"));
    enum verdict verdict = VERDICT_ENDED;
    if (!name.length || !session_verdict_read(name, &verdict)) {
        *error = format("fresh session returned no recognized input verdict: {}",
                        json_print(answer));
        return false;
    }
    if (verdict != VERDICT_ACCEPTED) {
        *error = format("fresh session did not accept {}: {}", verify_input_text(input), name);
        return false;
    }
    return true;
}

static bool verify_url_replay_event_node_matches(const struct json *turn,
                                                 const struct verify_input *input) {
    const struct json *cause = json_get(turn, TEXT("cause"));
    const struct json *event = cause ? json_get(cause, TEXT("Event")) : nullptr;
    const struct json *body = nullptr;
    if (!event || event->kind != JSON_OBJECT || event->object.count != 1)
        return false;
    if (input->kind == VINPUT_PRESS) {
        body = json_get(event, TEXT("Press"));
        if (!body)
            body = json_get(event, TEXT("MousePress"));
    } else if (input->kind == VINPUT_SCROLL) {
        body = json_get(event, TEXT("Scroll"));
    }
    uint64_t node = 0;
    return body && cli_session_member_u64(body, TEXT("node"), &node) && node == input->node;
}

static bool verify_url_replay_cause_matches(const struct json *turn,
                                            const struct verify_input *input,
                                            struct slice *error) {
    const struct json *recorded = json_get(turn, TEXT("input"));
    if (recorded) {
        struct slice kind = {};
        const struct json *body = nullptr;
        if (recorded->kind == JSON_STRING) {
            kind = recorded->string;
        } else if (recorded->kind == JSON_OBJECT && recorded->object.count == 1) {
            kind = recorded->object.at[0].key;
            body = &recorded->object.at[0].value;
        }
        if (!kind.length) {
            *error = TEXT("session record has an untyped input");
            return false;
        }
        if (input->kind == VINPUT_OPEN) {
            const struct json *url = body && body->kind == JSON_OBJECT
                                         ? json_get(body, TEXT("url"))
                                         : body;
            if (slice_is(kind, "open") && url && url->kind == JSON_STRING
                && slice_equal(url->string, input->url))
                return true;
        } else if (input->kind == VINPUT_BACK && slice_is(kind, "back")) {
            return true;
        } else if (input->kind == VINPUT_TIMER && slice_is(kind, "clock")) {
            const struct json *by_ms =
                body && body->kind == JSON_OBJECT ? json_get(body, TEXT("by_ms")) : nullptr;
            double recorded_ms = 0;
            if (by_ms && by_ms->kind == JSON_DOUBLE
                && by_ms->number == input->by_ms)
                return true;
            if (by_ms && by_ms->kind == JSON_UNSIGNED
                && (double)by_ms->whole == input->by_ms)
                return true;
            if (by_ms && by_ms->kind == JSON_SIGNED
                && (double)by_ms->negative == input->by_ms)
                return true;
            if (by_ms && by_ms->kind == JSON_STRING
                && slice_f64(by_ms->string, &recorded_ms) && recorded_ms == input->by_ms)
                return true;
            *error = TEXT("session Record.input clock is absent or differs from requested by_ms");
            return false;
        } else if (input->kind == VINPUT_PRESS && slice_is(kind, "press")) {
            const struct json *target = body && body->kind == JSON_OBJECT
                                            ? json_get(body, TEXT("target"))
                                            : body;
            struct slice expected = format("node {}", (uint64_t)input->node);
            if (target && target->kind == JSON_STRING
                && (slice_equal(target->string, expected)
                    || verify_url_replay_event_node_matches(turn, input)))
                return true;
        } else if (input->kind == VINPUT_SCROLL && slice_is(kind, "scroll")) {
            const struct json *target = body && body->kind == JSON_OBJECT
                                            ? json_get(body, TEXT("target"))
                                            : body;
            struct slice expected = format("node {}", (uint64_t)input->node);
            if (target && target->kind == JSON_STRING
                && (slice_equal(target->string, expected)
                    || verify_url_replay_event_node_matches(turn, input)))
                return true;
        }
        *error = format("typed session record input differs from requested {}",
                        verify_input_text(input));
        return false;
    }
    const struct json *cause = json_get(turn, TEXT("cause"));
    const struct json *open = cause ? json_get(cause, TEXT("Open")) : nullptr;
    const struct json *event = cause ? json_get(cause, TEXT("Event")) : nullptr;
    if (input->kind == VINPUT_OPEN) {
        if (open && open->kind == JSON_STRING && slice_equal(open->string, input->url))
            return true;
        *error = format("session record did not contain requested open {}", input->url);
        return false;
    }
    if (input->kind == VINPUT_TIMER) {
        *error = TEXT("session record has no Recorded.input clock by_ms; ClockFired does not identify the requested delta");
        return false;
    }
    if (open || !event) {
        *error = format("session record did not contain requested event {}", verify_input_text(input));
        return false;
    }
    struct api_event expected = {};
    if (!verify_url_replay_event(input, &expected, error))
        return false;
    struct json wanted = session_json_event(&expected);
    if (expected.kind != API_EVENT_SCROLL) {
        if (json_equal(*event, wanted))
            return true;
        *error = format("session event differs from requested {}", verify_input_text(input));
        return false;
    }
    const struct json *got_scroll = json_get(event, TEXT("Scroll"));
    const struct json *want_scroll = json_get(&wanted, TEXT("Scroll"));
    uint64_t got_node = 0, want_node = 0;
    const struct json *got_motion = got_scroll ? json_get(got_scroll, TEXT("motion")) : nullptr;
    const struct json *want_motion = want_scroll ? json_get(want_scroll, TEXT("motion")) : nullptr;
    if (got_scroll && want_scroll
        && cli_session_member_u64(got_scroll, TEXT("node"), &got_node)
        && cli_session_member_u64(want_scroll, TEXT("node"), &want_node)
        && got_node == want_node && json_equal(*got_motion, *want_motion))
        return true;
    *error = format("session scroll record differs from requested {}", verify_input_text(input));
    return false;
}

static bool verify_url_replay_history(struct session_client *client,
                                      const struct verify_input_list *path,
                                      struct slice *checkpoint, struct slice_list *inputs,
                                      struct slice *error) {
    struct slice reached = client->checkpoint;
    if (!reached.length) {
        *error = TEXT("fresh session returned no checkpoint before its replay record");
        return false;
    }
    struct json record = {};
    struct json range = OBJECT({TEXT("Since"), json_null()});
    if (!verify_url_replay_call(client, OBJECT({TEXT("record"), range}), TEXT("record"),
                                &record, error))
        return false;
    if (record.kind != JSON_ARRAY) {
        *error = format("fresh session returned no typed record: {}", json_print(record));
        return false;
    }
    uint32_t at = 0;
    for (uint32_t i = 0; i < record.array.count; i++) {
        const struct json *turn = &record.array.at[i];
        const struct json *recorded = json_get(turn, TEXT("input"));
        struct slice text = {};
        if (!verify_record_input_text(recorded, &text)) {
            *error = TEXT("fresh session record omitted a displayable Recorded.input");
            return false;
        }
        if (slice_starts(text, TEXT("deliver")))
            continue;
        if (at >= path->count) {
            *error = TEXT("fresh session record contains an extra non-delivery input");
            return false;
        }
        if (!verify_url_replay_cause_matches(turn, &path->at[at], error))
            return false;
        PUSH(inputs, text);
        at++;
    }
    if (at != path->count) {
        *error = format("fresh session recorded {} replay inputs for {} requested inputs",
                        (uint64_t)at, (uint64_t)path->count);
        return false;
    }
    if (!client->checkpoint.length) {
        *error = TEXT("fresh session returned no checkpoint after the replay record");
        return false;
    }
    *checkpoint = reached;
    return true;
}

static struct slice verify_url_replay_temp_root(struct slice *error) {
    const char *base = getenv("TMPDIR");
    if (!base || !base[0])
        base = "/private/var/folders/lv/yb0mhhc97tscxysvkpf58r580000gn/T/opencode";
    struct slice pattern = format("{}/exact-verify-urls-XXXXXX", slice_of(base));
    char *made = mkdtemp((char *)pattern.at);
    if (!made) {
        *error = format("cannot create fresh URL replay directory: {}", strerror(errno));
        return (struct slice){};
    }
    return slice_of(made);
}

static void verify_url_replay_remove_root(struct slice root) {
    // The session process owns its socket directory; close it before removing this unique tree.
    struct file_error ignored = {};
    (void)directory_remove_all(root, &ignored);
}

static bool verify_url_replay_fresh_session(struct verify_app *app,
                                            const struct verify_input_list *path,
                                            struct u64_option *actual_key,
                                            struct slice *checkpoint, struct slice *error) {
    *actual_key = (struct u64_option){};
    struct slice root = verify_url_replay_temp_root(error);
    if (!root.length)
        return false;
    struct slice dir = cli_session_dir(root, error);
    if (!dir.length) {
        verify_url_replay_remove_root(root);
        return false;
    }
    struct json diagnostic = {};
    if (!cli_session_start_process(app->app, dir, TEXT("verify"), &diagnostic)) {
        *error = format("cannot start independent URL replay session: {}", json_print(diagnostic));
        verify_url_replay_remove_root(root);
        return false;
    }
    struct session_client client = {};
    if (!cli_session_connect_at(root, TEXT("verify"), &client)) {
        *error = TEXT("cannot connect to independent URL replay session");
        verify_url_replay_remove_root(root);
        return false;
    }
    bool ok = true;
    for (uint32_t i = 0; i < path->count; i++) {
        if (!verify_url_replay_send(&client, &path->at[i], error)) {
            ok = false;
            break;
        }
    }
    struct slice_list recorded_inputs = {};
    if (ok)
        ok = verify_url_replay_history(&client, path, checkpoint, &recorded_inputs, error);
    if (ok) {
        struct verify_url_session_observation observed = {};
        ok = verify_url_session_observe(&client, app, &observed, error);
        if (ok && !observed.url.length) {
            *error = TEXT("independent session observation returned no URL");
            ok = false;
        }
        if (ok)
            *actual_key = (struct u64_option){true, observed.key};
    }
    struct json closed = {};
    struct slice close_error = {};
    if (!verify_url_replay_call(&client, json_text(TEXT("close")), TEXT("closed"),
                                &closed, &close_error) && ok) {
        *error = format("cannot close independent URL replay session: {}", close_error);
        ok = false;
    }
    if (client.in)
        fclose(client.in);
    if (client.fd > 0)
        close(client.fd);
    verify_url_replay_remove_root(root);
    return ok;
}

static bool verify_url_replay_independently(struct verify_url_adapter *adapter,
                                            const struct verify_input_list *path,
                                            uint64_t expected_key,
                                            struct u64_option *actual_key,
                                            struct slice *actual_inputs,
                                            struct slice *checkpoint,
                                            struct slice *error) {
    if (!path->count) {
        *error = TEXT("fresh session replay has no inputs");
        return false;
    }
    if (!verify_url_replay_fresh_session(adapter->app, path, actual_key, checkpoint, error))
        return false;
    *actual_inputs = verify_url_adapter_pack(path);
    if (!actual_key->some) {
        *error = TEXT("independent session observation returned no walk key");
        return false;
    }
    if (actual_key->value != expected_key) {
        *error = TEXT("fresh session replay reached a different walk key");
        return true;
    }
    return true;
}
