// session/verify/src/failure_replay.rs over the fresh session client.

#include "../cli-session-internal.h"
#include "../session-wire.h"
#include <dirent.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

struct verify_failure_session_evidence {
    struct slice checkpoint;
    struct slice_list inputs;
    struct json screen;
    struct json record;
    bool witness_present;
};

static bool failure_session_call(struct session_client *client, struct json op,
                                 struct slice variant, struct json *payload,
                                 struct slice *error) {
    struct json diagnostic = {};
    if (!cli_session_call_variant(client, op, variant, payload, &diagnostic)) {
        *error = format("session {} failed: {}", variant, json_print(diagnostic));
        return false;
    }
    return true;
}

static bool failure_session_open(struct session_client *client, struct slice url,
                                 struct slice *error) {
    struct json opened = {};
    if (!failure_session_call(client, OBJECT({TEXT("open"), json_text(url)}),
                              TEXT("opened"), &opened, error))
        return false;
    if (!json_get(&opened, TEXT("Ok"))) {
        *error = format("opening {} was refused: {}", url, json_print(opened));
        return false;
    }
    return true;
}

static bool failure_session_input(struct session_client *client,
                                  const struct verify_input *input, struct slice *error) {
    struct api_event event = {};
    switch (input->kind) {
    case VINPUT_PRESS:
        event.kind = API_EVENT_PRESS;
        event.press.node = input->node;
        break;
    case VINPUT_SCROLL:
        event.kind = API_EVENT_SCROLL;
        event.scroll.node = input->node;
        event.scroll.motion.kind = SCROLL_MOTION_END;
        break;
    case VINPUT_BACK:
        event.kind = API_EVENT_BACK;
        break;
    case VINPUT_TIMER:
        event.kind = API_EVENT_CLOCK;
        event.clock.by_ms = (struct f64_option){true, input->by_ms};
        break;
    case VINPUT_OPEN:
        *error = TEXT("open was dispatched as an input event");
        return false;
    }

    struct json diagnostic = {}, progress = {};
    if (!cli_session_call_progress(client, &progress, &diagnostic)) {
        *error = format("session progress failed: {}", json_print(diagnostic));
        return false;
    }
    uint64_t from = 0;
    if (!cli_session_member_u64(&progress, TEXT("next_turn"), &from)) {
        *error = TEXT("session progress omitted next_turn");
        return false;
    }
    struct json posted = {};
    if (!failure_session_call(client,
                              OBJECT({TEXT("input"), session_json_event(&event)}),
                              TEXT("verdict"), &posted, error))
        return false;
    struct slice verdict_name = cli_session_member_text(&posted, TEXT("verdict"));
    enum verdict verdict = VERDICT_ENDED;
    if (!verdict_name.length || !session_verdict_read(verdict_name, &verdict)) {
        *error = format("Input returned no recognized verdict: {}", json_print(posted));
        return false;
    }
    if (verdict != VERDICT_ACCEPTED) {
        *error = format("Input {} was {}", verify_input_text(input),
                        slice_of(session_verdict_name(verdict)));
        return false;
    }
    struct cli_outcome outcome = {};
    struct json after = {};
    if (!cli_session_settle(client, from, false, 0, &outcome, &after, &diagnostic)) {
        *error = format("settling {} failed: {}", verify_input_text(input),
                        json_print(diagnostic));
        return false;
    }
    return true;
}

static bool failure_session_bytes_equal(const struct json *wire,
                                        const struct u8_list *expected) {
    if (!wire || wire->kind != JSON_ARRAY || wire->array.count != expected->count)
        return false;
    for (uint32_t i = 0; i < expected->count; i++) {
        uint64_t byte = 0;
        if (wire->array.at[i].kind != JSON_UNSIGNED
            || (byte = wire->array.at[i].whole) != expected->at[i])
            return false;
    }
    return true;
}

static bool failure_session_headers_equal(const struct json *wire,
                                          const struct slice_slice_pair_list *expected) {
    if (!wire || wire->kind != JSON_ARRAY || wire->array.count != expected->count)
        return false;
    for (uint32_t i = 0; i < expected->count; i++) {
        const struct json *pair = &wire->array.at[i];
        if (pair->kind != JSON_ARRAY || pair->array.count != 2
            || pair->array.at[0].kind != JSON_STRING || pair->array.at[1].kind != JSON_STRING
            || !slice_equal(pair->array.at[0].string, expected->at[i].first)
            || !slice_equal(pair->array.at[1].string, expected->at[i].second))
            return false;
    }
    return true;
}

static bool failure_session_work_matches(const struct json *work,
                                         const struct verify_candidate *candidate,
                                         struct capability_info *capability) {
    uint64_t ticket = 0;
    const struct json *wire_capability = json_get(work, TEXT("capability"));
    const struct json *target = json_get(work, TEXT("target"));
    const struct json *method = json_get(work, TEXT("method"));
    const struct json *url = json_get(work, TEXT("url"));
    const struct json *body = json_get(work, TEXT("body"));
    const struct json *headers = json_get(work, TEXT("headers"));
    const struct json *forced = json_get(work, TEXT("forced"));
    if (!cli_session_member_u64(wire_capability, TEXT("ticket"), &ticket)
        || ticket != candidate->work.ticket || !target || target->kind != JSON_STRING
        || !slice_equal(target->string, candidate->work.target) || !method
        || method->kind != JSON_STRING || !slice_equal(method->string, candidate->work.method)
        || !url || url->kind != JSON_STRING || !slice_equal(url->string, candidate->work.url)
        || !forced || forced->kind != JSON_BOOL || forced->boolean != candidate->work.forced
        || !failure_session_bytes_equal(body, &candidate->work.body_bytes)
        || !failure_session_headers_equal(headers, &candidate->work.headers))
        return false;
    struct slice error = {};
    if (!session_json_capability_read(wire_capability, capability, &error))
        return false;
    return true;
}

static bool failure_session_take_capability(struct session_client *client,
                                            const struct verify_candidate *candidate,
                                            struct capability_info *capability,
                                            bool *mismatch,
                                            struct slice *error) {
    *mismatch = false;
    if (candidate->call) {
        *error = TEXT("the session client does not expose app-call capabilities for Answer");
        return false;
    }
    struct json payload = {};
    if (!failure_session_call(client, json_text(TEXT("take_work")), TEXT("work"),
                              &payload, error))
        return false;
    if (payload.kind != JSON_ARRAY) {
        *error = TEXT("the session did not return its released work");
        return false;
    }
    EACH (work, payload.array)
        if (failure_session_work_matches(work, candidate, capability))
            return true;
    *error = format("the fresh session did not release the same ticket {} work",
                    candidate->work.ticket);
    *mismatch = true;
    return false;
}

static bool failure_session_screen(struct session_client *client, struct json *screen,
                                   struct slice *error) {
    struct json answer = {};
    if (!failure_session_call(client, json_text(TEXT("screen")), TEXT("screen"),
                              &answer, error))
        return false;
    const struct json *ok = json_get(&answer, TEXT("Ok"));
    if (!ok || ok->kind != JSON_ARRAY) {
        *error = format("the session could not read its screen: {}", json_print(answer));
        return false;
    }
    *screen = *ok;
    return true;
}

static bool failure_session_witness_present(struct session_client *client,
                                            struct slice witness, bool *present,
                                            struct slice *error) {
    struct json find = OBJECT({TEXT("Find"), OBJECT({TEXT("test_id"), json_text(witness)})});
    struct json answer = {};
    if (!failure_session_call(client, OBJECT({TEXT("sync"), find}), TEXT("answered"),
                              &answer, error))
        return false;
    const struct json *node = json_get(&answer, TEXT("Node"));
    if (!node) {
        *error = format("the session returned no Node answer for witness {:?}",
                        witness);
        return false;
    }
    *present = node->kind != JSON_NULL;
    return true;
}

static bool failure_session_record(struct session_client *client, struct json *record,
                                   struct slice *error) {
    struct json range = OBJECT({TEXT("Since"), json_null()});
    struct json answer = {};
    if (!failure_session_call(client, OBJECT({TEXT("record"), range}), TEXT("record"),
                              &answer, error))
        return false;
    if (answer.kind != JSON_ARRAY) {
        *error = format("the session did not return its record: {}", json_print(answer));
        return false;
    }
    *record = answer;
    return true;
}

static bool failure_session_input_text(const struct json *input, struct slice *text) {
    if (input && input->kind == JSON_STRING) {
        *text = input->string;
        return true;
    }
    if (!input || input->kind != JSON_OBJECT || input->object.count != 1)
        return false;
    struct slice kind = input->object.at[0].key;
    const struct json *body = &input->object.at[0].value;
    if (slice_is(kind, "back")) {
        *text = TEXT("back");
        return true;
    }
    if (slice_is(kind, "open")) {
        const struct json *url = json_get(body, TEXT("url"));
        if (url && url->kind == JSON_STRING) {
            *text = format("open {}", url->string);
            return true;
        }
        return false;
    }
    if (slice_is(kind, "press") || slice_is(kind, "scroll")) {
        const struct json *target = json_get(body, TEXT("target"));
        if (!target || target->kind != JSON_STRING)
            return false;
        if (slice_is(kind, "press")) {
            *text = format("press {}", target->string);
            return true;
        }
        const struct json *offset = json_get(body, TEXT("offset"));
        struct slice position = offset && offset->kind == JSON_STRING
                                    ? offset->string
                                    : TEXT("refused");
        *text = format("scroll {} to {}", target->string, position);
        return true;
    }
    if (slice_is(kind, "clock")) {
        const struct json *by_ms = json_get(body, TEXT("by_ms"));
        struct slice delta = by_ms && by_ms->kind == JSON_STRING ? by_ms->string : TEXT("settle");
        *text = format("clock +{}", delta);
        return true;
    }
    if (slice_is(kind, "deliver")) {
        uint64_t ticket = 0;
        const struct json *reply = json_get(body, TEXT("reply"));
        if (!cli_session_member_u64(body, TEXT("ticket"), &ticket)
            || !reply || reply->kind != JSON_STRING)
            return false;
        *text = format("deliver {} {}", ticket, reply->string);
        return true;
    }
    return false;
}

static bool failure_session_record_inputs(const struct json *record, struct slice_list *inputs,
                                          struct slice *error) {
    if (!record || record->kind != JSON_ARRAY) {
        *error = TEXT("the fresh session record is not an input array");
        return false;
    }
    EACH (entry, record->array) {
        const struct json *input = json_get(entry, TEXT("input"));
        struct slice text = {};
        if (!failure_session_input_text(input, &text)) {
            *error = TEXT("the fresh session record omitted a typed input");
            return false;
        }
        PUSH(inputs, text);
    }
    if (!inputs->count) {
        *error = TEXT("the fresh session record contained no recorded inputs");
        return false;
    }
    return true;
}

static bool failure_session_temp_root(struct slice *root, struct slice *error) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-verify-failure-XXXXXX", slice_of(tmp));
    char *made = mkdtemp((char *)pattern.at);
    if (!made) {
        *error = format("could not create a private failure-replay directory: {}",
                        strerror(errno));
        return false;
    }
    *root = slice_of(made);
    return true;
}

static void failure_session_remove_tree(struct slice path) {
    DIR *dir = opendir(slice_c(path));
    if (!dir) {
        rmdir(slice_c(path));
        return;
    }
    struct dirent *entry = nullptr;
    while ((entry = readdir(dir))) {
        if (slice_is(slice_of(entry->d_name), ".")
            || slice_is(slice_of(entry->d_name), ".."))
            continue;
        struct slice child = path_join(path, slice_of(entry->d_name));
        struct stat info = {};
        if (lstat(slice_c(child), &info) != 0)
            continue;
        if (S_ISDIR(info.st_mode))
            failure_session_remove_tree(child);
        else
            unlink(slice_c(child));
    }
    closedir(dir);
    rmdir(slice_c(path));
}

static struct verify_failure_replay_result
verify_failure_session_replay(struct slice app, const struct verify_candidate *candidate,
                              struct slice witness, struct api_reply reply,
                              struct verify_failure_session_evidence *evidence) {
    *evidence = (struct verify_failure_session_evidence){};
    struct slice root = {}, error = {};
    if (!failure_session_temp_root(&root, &error))
        return (struct verify_failure_replay_result){VERIFY_FAILURE_REPLAY_UNKNOWN, error};
    struct slice dir = cli_session_dir(root, &error);
    if (!dir.length) {
        failure_session_remove_tree(root);
        return (struct verify_failure_replay_result){
            VERIFY_FAILURE_REPLAY_UNKNOWN,
            format("could not locate the fresh session directory: {}", error)};
    }
    struct json diagnostic = {};
    if (!cli_session_start_process(app, dir, TEXT("verify"), &diagnostic)) {
        failure_session_remove_tree(root);
        return (struct verify_failure_replay_result){
            VERIFY_FAILURE_REPLAY_UNKNOWN,
            format("could not start a fresh verification session: {}",
                   json_print(diagnostic))};
    }
    struct session_client client = {};
    if (!cli_session_connect_at(root, TEXT("verify"), &client)) {
        failure_session_remove_tree(root);
        return (struct verify_failure_replay_result){
            VERIFY_FAILURE_REPLAY_UNKNOWN,
            TEXT("could not connect to the fresh verification session")};
    }

    struct verify_failure_replay_result result = {
        VERIFY_FAILURE_REPLAY_UNKNOWN, TEXT("the fresh session did not complete the candidate replay")};
    struct json initial = {};
    if (!failure_session_call(&client, json_text(TEXT("outstanding")), TEXT("work"),
                              &initial, &error))
        goto done;
    for (uint32_t i = 0; i < candidate->path.count; i++) {
        const struct verify_input *input = &candidate->path.at[i];
        if (input->kind == VINPUT_OPEN) {
            if (!failure_session_open(&client, input->url, &error))
                goto done;
        } else if (!failure_session_input(&client, input, &error)) {
            goto done;
        }
    }
    struct capability_info capability = {};
    bool mismatch = false;
    if (!failure_session_take_capability(&client, candidate, &capability, &mismatch, &error)) {
        if (mismatch)
            result = (struct verify_failure_replay_result){
                VERIFY_FAILURE_REPLAY_VIOLATION, error};
        goto done;
    }

    struct json delivered = {}, answer_diagnostic = {};
    struct json answer = OBJECT(
        {TEXT("answer"),
         OBJECT({TEXT("capability"), session_json_capability(capability)},
                {TEXT("reply"), session_json_reply(&reply)})});
    if (!cli_session_call_answer(&client, answer, &delivered, &answer_diagnostic)) {
        error = format("Answer refused the candidate completion: {}",
                       json_print(answer_diagnostic));
        goto done;
    }
    const struct json *verdict_json = json_get(&delivered, TEXT("verdict"));
    enum verdict verdict = VERDICT_APP_REFUSED;
    if (!verdict_json || verdict_json->kind != JSON_STRING
        || !session_verdict_read(verdict_json->string, &verdict)) {
        error = format("Answer returned no recognized verdict: {}", json_print(delivered));
        goto done;
    }
    if (!verdict_delivered(verdict)) {
        result = (struct verify_failure_replay_result){
            VERIFY_FAILURE_REPLAY_VIOLATION,
            format("the fresh session refused failure delivery as {}",
                   slice_of(session_verdict_name(verdict)))};
        goto done;
    }
    if (!failure_session_screen(&client, &evidence->screen, &error))
        goto done;
    if (!failure_session_witness_present(&client, witness, &evidence->witness_present,
                                         &error))
        goto done;
    if (evidence->witness_present) {
        result = (struct verify_failure_replay_result){
            VERIFY_FAILURE_REPLAY_VIOLATION,
            format("the failure witness {:?} was present after the injected failure", witness)};
        goto done;
    }
    if (!failure_session_record(&client, &evidence->record, &error))
        goto done;
    if (!failure_session_record_inputs(&evidence->record, &evidence->inputs, &error))
        goto done;
    evidence->checkpoint = client.checkpoint;
    if (!evidence->checkpoint.length) {
        error = TEXT("the fresh session did not expose its post-failure checkpoint");
        goto done;
    }
    result = (struct verify_failure_replay_result){VERIFY_FAILURE_REPLAYED, {}};
    result.inputs = evidence->inputs;
done:
    struct json closed = {};
    struct slice close_error = {};
    if (!failure_session_call(&client, json_text(TEXT("close")), TEXT("closed"),
                              &closed, &close_error)
        && result.status == VERIFY_FAILURE_REPLAYED) {
        result = (struct verify_failure_replay_result){
            VERIFY_FAILURE_REPLAY_UNKNOWN,
            format("could not close the fresh verification session: {}",
                   close_error)};
    }
    if (client.in)
        fclose(client.in);
    if (client.fd > 0)
        close(client.fd);
    failure_session_remove_tree(root);
    if (result.status == VERIFY_FAILURE_REPLAY_UNKNOWN && error.length)
        result.why = error;
    return result;
}
