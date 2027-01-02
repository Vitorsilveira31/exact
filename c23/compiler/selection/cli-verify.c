// cli/src/ops/verify.rs, session/verify/src/{lib,walk,key,facts,served}.rs,
// session/verify/api/src/lib.rs; report slices live in the session arena.
#include "cli-verify.h"
#include "check.h"
#include "check-hosts.h"
#include "cli-table.h"
#include "verify-world.h"
#include "cli-session-internal.h"
#include "session-startup.h"
#include "verify/urls.h"
#include "session-state.h"
#include "contract-test.h"
#include "manifest.h"
#include "contract-test-calls.h"
#include "../driver/driver.h"
#include "../driver/forma-params.h"
#include "../core-plan/admit.h"
#include "../base/file.h"
#include "../base/outside.h"
#include "../core-engine/development-design.h"
#include "../core-engine/development-scene.h"
#include "../core-engine/development-state.h"
#include "../core-engine/development-scroll.h"
#include "../core-engine/development-verify.h"
#include "../core-engine/verify-engine-state.h"
#include "../model/verdict.h"
#include "../lower/lower.h"
#include "../plan/plan.h"
#include "../diag/diag.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdatomic.h>
#include <string.h>
#include <unistd.h>

struct scene_metrics contract_test_measure(void *, const struct text_measure_request *request);

static bool verify_replay_positional(struct slice value) {
    if (value.length > 1 && value.at[0] == '-')
        return false;
    const struct cli_table *table = cli_table();
    EACH (host, table->hosts)
        if (slice_equal(*host, value))
            return false;
    return true;
}

static bool verify_replay_argv(struct slice input, struct slice_list *argv) {
    if (memchr(input.at, 0, input.length))
        return false;
    if (slice_is(input, "back")) {
        PUSH(argv, TEXT("exact"));
        PUSH(argv, TEXT("back"));
        return true;
    }
    uint32_t split = slice_find(input, TEXT(" "), 0);
    if (split == NONE)
        return false;
    struct slice op = slice_to(input, split);
    struct slice arg = slice_range(input, split + 1, input.length);
    if (slice_is(op, "open") || slice_is(op, "press")) {
        if (!verify_replay_positional(arg)
            || (slice_is(op, "press") && slice_starts(arg, TEXT("node "))))
            return false;
        PUSH(argv, TEXT("exact"));
        PUSH(argv, op);
        PUSH(argv, arg);
        return true;
    }
    if (slice_is(op, "clock")) {
        struct slice delta = {};
        double ms;
        if (!slice_strip_prefix(arg, TEXT("+"), &delta) || !slice_f64(delta, &ms)
            || !isfinite(ms) || ms < 0)
            return false;
        PUSH(argv, TEXT("exact"));
        PUSH(argv, op);
        PUSH(argv, arg);
        return true;
    }
    if (!slice_is(op, "type"))
        return false;

    for (uint32_t i = 0; i + 1 < arg.length; i++) {
        if (arg.at[i] != ' ' || arg.at[i + 1] != '"')
            continue;
        struct slice target = slice_to(arg, i);
        struct json text = {};
        struct slice error = {};
        if (!json_parse(slice_range(arg, i + 1, arg.length), &text, &error)
            || text.kind != JSON_STRING)
            continue;
        if (!verify_replay_positional(target) || memchr(text.string.at, 0, text.string.length))
            return false;
        PUSH(argv, TEXT("exact"));
        PUSH(argv, op);
        PUSH(argv, target);
        PUSH(argv, format("--text={}", text.string));
        return true;
    }
    return false;
}

static const struct slice VERIFY_UIKIT_MODEL =
    TEXT("hostless UIKit model at 390 x 844 with monospace text. The walk omits text selection. The portable preview refused this plan");

static bool verify_replay_is_uikit(const struct json *result) {
    const struct json *world = json_get(result, TEXT("world"));
    if (!world || world->kind != JSON_ARRAY)
        return false;
    EACH (model, world->array)
        if (model->kind == JSON_STRING && slice_equal(model->string, VERIFY_UIKIT_MODEL))
            return true;
    return false;
}

static void verify_replay_next_claims(struct cli_outcome *out, const struct json *claims) {
    if (!claims || claims->kind != JSON_ARRAY)
        return;
    EACH (claim, claims->array) {
        const struct json *verdict = json_get(claim, TEXT("verdict"));
        if (!verdict || verdict->kind != JSON_STRING || !slice_is(verdict->string, "false"))
            continue;
        const struct json *counterexample = json_get(claim, TEXT("counterexample"));
        const struct json *inputs = counterexample ? json_get(counterexample, TEXT("inputs")) : nullptr;
        if (!inputs || inputs->kind != JSON_ARRAY)
            continue;
        uint32_t start = out->next.count;
        struct slice fact = cli_session_member_text(claim, TEXT("fact"));
        struct slice why =
            format("replays the {} counterexample from launch, in a session with no other journal",
                   fact);
        EACH (input, inputs->array) {
            struct slice_list argv = {};
            if (input->kind != JSON_STRING || !verify_replay_argv(input->string, &argv)) {
                out->next.count = start;
                break;
            }
            PUSH(&out->next, ((struct cli_next){argv, why, APPLICABILITY_NONE}));
        }
    }
}

void cli_verify_replay_next(struct cli_outcome *out) {
    if (out->result.kind != JSON_OBJECT || verify_replay_is_uikit(&out->result))
        return;
    verify_replay_next_claims(out, json_get(&out->result, TEXT("claims")));
    verify_replay_next_claims(out, json_get(&out->result, TEXT("properties")));
}

enum : uint32_t {
    VERIFY_COVERAGE_SIZE = 16,
};

static const struct slice VERIFY_COVERAGE_NAMES[VERIFY_COVERAGE_SIZE] = {
    TEXT("actions"), TEXT("derives"), TEXT("render bindings"), TEXT("render regions"),
    TEXT("render keys"), TEXT("handlers"), TEXT("arguments"), TEXT("timer expressions"),
    TEXT("timer delays"), TEXT("sequence expressions"), TEXT("surface arguments"),
    TEXT("route guards"), TEXT("state initializers"), TEXT("page expressions"),
    TEXT("resources"), TEXT("function bodies"),
};

#include "verify/scene_checks.c"
#include "verify/walk.inc"
#include "verify/world.c"
#define json_reader verify_json_text_reader
#include "verify/replay.c"
#undef json_reader
#include "cli-verify-receipt.inc"
#include "verify/urls-adapter.inc"
#include "verify/facts.c"
#include "verify/facts_replay.inc"
#include "verify/properties-walk.inc"
#include "verify/lib.c"
#include "verify/served.c"

static struct json verify_no_app_diag(struct slice message) {
    struct json diagnostic = cli_diagnostic_new(&SESSION_NO_APP, message);
    json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
    json_set(&diagnostic, TEXT("expected"), json_text(TEXT("an app directory")));
    cli_diagnostic_add_fix(
        &diagnostic,
        cli_fix_command(format("Read the rule for {}", SESSION_NO_APP.name),
                        APPLICABILITY_NONE,
                        TEXTS(TEXT("exact"), TEXT("explain"), SESSION_NO_APP.name)));
    return diagnostic;
}

static bool verify_setting_name(struct slice name) {
    if (!name.length || name.at[0] < 'A' || name.at[0] > 'Z')
        return false;
    for (uint32_t i = 1; i < name.length; i++) {
        char c = name.at[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'))
            return false;
    }
    return true;
}

static struct json verify_cli_settings(struct slice app) {
    struct u8_list bytes = {};
    struct file_error io = {};
    if (!file_read(path_join(app, TEXT("app.json")), &bytes, &io))
        return json_object();
    struct json manifest = {};
    struct slice error = {};
    if (!json_parse(text_of_bytes(bytes), &manifest, &error))
        return json_object();
    const struct json *declared = json_get(&manifest, TEXT("env"));
    if (!declared)
        return json_object();
    if (declared->kind != JSON_ARRAY)
        return json_object();
    struct json settings = json_object();
    for (uint32_t i = 0; i < declared->array.count; i++) {
        const struct json *entry = &declared->array.at[i];
        const struct json *name_json =
            entry->kind == JSON_OBJECT ? json_get(entry, TEXT("name")) : entry;
        if (!name_json || name_json->kind != JSON_STRING
            || !verify_setting_name(name_json->string))
            return json_object();
        struct slice_option value = environment(name_json->string);
        json_set(&settings, name_json->string,
                 value.some ? json_text(value.value) : json_null());
    }
    return settings;
}

static struct json verify_cli_request(const struct cli_session_params *params,
                                      struct slice app) {
    struct json request =
        params->args.kind == JSON_OBJECT ? json_clone(params->args) : json_object();
    struct slice_option offline = environment(TEXT("EXACT_TEST_OFFLINE_IMAGES"));
    json_set(&request, TEXT("offline_images"),
             json_bool(offline.some && slice_is(offline.value, "1")));
    json_set(&request, TEXT("settings"), verify_cli_settings(app));
    return request;
}

static struct cli_outcome verify_cli_handle_outcome(const struct session_client *client,
                                                    const struct json *handle) {
    struct slice id = cli_session_member_text(handle, TEXT("handle"));
    struct slice kind = cli_session_member_text(handle, TEXT("kind"));
    struct slice host = cli_session_member_text(handle, TEXT("host"));
    struct slice stage = cli_session_member_text(handle, TEXT("stage"));
    uint64_t elapsed = 0;
    (void)cli_session_member_u64(handle, TEXT("stage_elapsed_ms"), &elapsed);
    struct cli_outcome out = cli_outcome_new(
        OBJECT({TEXT("checkpoint"), json_text(client->checkpoint)},
               {TEXT("handle"), *handle}),
        format("{}: {} {} {} ({} ms)\n", id, kind, host, stage, elapsed));
    return out;
}

static bool verify_cli_wait_missed(const struct json *diagnostic) {
    const struct json *id = json_get(diagnostic, TEXT("id"));
    return id && id->kind == JSON_STRING && slice_equal(id->string, SESSION_WAIT_MISSED.name);
}

static struct cli_outcome verify_cli_wait_result(struct session_client *client,
                                                 const struct json *done) {
    const struct json *result = json_get(done, TEXT("result"));
    const struct json *findings = json_get(done, TEXT("findings"));
    struct cli_outcome out = {};
    if ((!result || result->kind == JSON_NULL) && findings && findings->kind == JSON_ARRAY
        && findings->array.count)
        out.result = OBJECT({TEXT("checkpoint"), json_text(client->checkpoint)});
    else
        out.result = result ? *result : json_null();
    const struct json *text = json_get(done, TEXT("text"));
    if (text && text->kind == JSON_STRING)
        out.text = text->string;
    if (findings && findings->kind == JSON_ARRAY)
        out.findings = findings->array;
    return out;
}

static struct cli_outcome verify_preflight(struct slice app) {
    struct slice path = path_join(app, TEXT("app.contract"));
    struct slice_list hosts = check_configured_hosts(path);
    if (!hosts.count)
        return (struct cli_outcome){};

    struct slice source = {};
    struct file_error io = {};
    if (!file_read_text(path, &source, &io)) {
        struct json_list findings = {};
        PUSH(&findings, cli_diagnostic_new(&CHECK_FINDING, format("{}: {}", path, io.text)));
        return cli_outcome_refused(findings);
    }

    struct json_list findings = {};
    int status = check_one_host((struct slice){}, path, source, false, &findings);
    check_configured(hosts, path, source, &findings, &status);
    return cli_verdict_of(&findings, false) == CLI_VERDICT_PASS ? (struct cli_outcome){}
                                                               : cli_outcome_refused(findings);
}

struct cli_outcome cli_verify_run(const struct cli_session_params *params) {
    struct slice app = params->cwd;
    if (params->has_target) {
        app = path_join(params->cwd, params->target);
        if (!path_is_file(path_join(app, TEXT("app.contract")))) {
            struct json_list findings = {};
            PUSH(&findings,
                 verify_no_app_diag(format("no app.contract in `{}`", params->target)));
            return cli_outcome_refused(findings);
        }
    } else if (!path_is_file(path_join(app, TEXT("app.contract")))) {
        struct json_list findings = {};
        PUSH(&findings, verify_no_app_diag(TEXT("no app.contract in the current directory")));
        return cli_outcome_refused(findings);
    }
    struct cli_outcome preflight = verify_preflight(app);
    if (preflight.findings.count)
        return preflight;
    struct slice error = {};
    struct slice dir = cli_session_dir(app, &error);
    if (!dir.length)
        return cli_session_refused_one(cli_session_internal_diag(error));
    struct json diagnostic = {};
    struct session_client client = {};
    if (!cli_session_connect_at(app, TEXT("verify"), &client)) {
        if (!cli_session_start_process(app, dir, TEXT("verify"), &diagnostic))
            return cli_session_refused_one(diagnostic);
        if (!cli_session_connect_at(app, TEXT("verify"), &client))
            return cli_session_refused_one(cli_session_not_running_diag());
    }

    struct json request = verify_cli_request(params, app);
    struct json handle = {};
    if (!cli_session_call_variant(
            &client, OBJECT({TEXT("start_verify"), request}), TEXT("handle"), &handle,
            &diagnostic)) {
        struct cli_outcome refused = cli_session_refused_one(diagnostic);
        if (client.in)
            fclose(client.in);
        if (client.fd > 0)
            close(client.fd);
        return refused;
    }

    struct cli_outcome out = {};
    if (cli_session_argv_flag(params, TEXT("handle"))) {
        out = verify_cli_handle_outcome(&client, &handle);
    } else {
        struct slice id = cli_session_member_text(&handle, TEXT("handle"));
        int64_t started = clock_monotonic();
        for (;;) {
            struct json fields =
                OBJECT({TEXT("handle"), json_text(id)}, {TEXT("within_ms"), json_u64(5000)});
            struct json done = {};
            if (cli_session_call_variant(
                    &client, OBJECT({TEXT("wait_handle"), fields}), TEXT("open_done"), &done,
                    &diagnostic)) {
                out = verify_cli_wait_result(&client, &done);
                break;
            }
            if (!verify_cli_wait_missed(&diagnostic)) {
                out = cli_session_refused_one(diagnostic);
                break;
            }
            uint64_t seconds = (uint64_t)(clock_monotonic() - started) / 1000000000ULL;
            fprintf(stderr, "exact verify: %.*s still running (%llu s)\n",
                    (int)id.length, id.at, (unsigned long long)seconds);
        }
    }
    if (client.in)
        fclose(client.in);
    if (client.fd > 0)
        close(client.fd);
    cli_verify_replay_next(&out);
    if (params->has_target)
        EACH (next, out.next)
            next->why = format("{}, from `{}`", next->why, params->target);
    return out;
}
