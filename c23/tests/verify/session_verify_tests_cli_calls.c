// session/verify/tests/cli.rs: CLI envelope, replay, and handle behavior.
#include "session_verify_tests_cli.h"
#include "session_verify_tests_cli_support.h"

static bool session_verify_tests_cli_calls_drop(struct session_verify_tests_cli_app app,
                                                bool result) {
    return app.live && session_verify_tests_cli_remove(app.path) && result;
}

static bool session_verify_tests_cli_calls_false_claim_has_replay_commands(void) {
    static const char source[] =
        "component App:\n"
        "  state cleared = false\n"
        "  action clear:\n"
        "    cleared = true\n"
        "  view:\n"
        "    if cleared:\n"
        "      text \"Cleared\" testId=\"status\"\n"
        "    else:\n"
        "      button \"Clear\" press=clear testId=\"clear\" user-select=\"none\"\n";
    static const char manifest[] =
        "{\"app\":{\"id\":\"org.example.selection\",\"name\":\"Selection\"},\"host\":{\"macos\":{}}}";
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_new(slice_of(source), (struct slice){}, slice_of(manifest));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 1);
    struct json claim = json_null();
    const struct json *found = session_verify_tests_cli_claim(&receipt, TEXT("controls"));
    if (found)
        claim = *found;
    struct json witness = json_member(&claim, TEXT("counterexample"));
    struct json inputs = json_member(&witness, TEXT("inputs"));
    struct json next = json_get(&receipt.result, TEXT("next"));
    bool replay = inputs.kind == JSON_ARRAY && inputs.array.count == 2
                  && slice_is(inputs.array.at[0].string, "open /")
                  && slice_is(inputs.array.at[1].string, "press clear");
    bool explain = false;
    if (next && next->kind == JSON_ARRAY) {
        for (uint32_t i = 0; i < next->array.count; i++) {
            struct json argv = json_member(&next->array.at[i], TEXT("argv"));
            if (argv.kind == JSON_ARRAY && argv.array.count >= 3
                && slice_is(argv.array.at[1].string, "explain")
                && slice_is(argv.array.at[2].string, "verify.false"))
                explain = true;
        }
    }
    return session_verify_tests_cli_calls_drop(app, replay && explain);
}

static bool session_verify_tests_cli_calls_source_is_unchanged(void) {
    static const char source[] =
        "component App:\n"
        "  state opened = false\n"
        "  action open:\n"
        "    opened = true\n"
        "  view:\n"
        "    text \"ready\"\n";
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_new(slice_of(source), (struct slice){}, (struct slice){});
    if (!app.live)
        return false;
    struct slice path = path_join(app.path, TEXT("app.contract"));
    struct slice before = {};
    struct file_error error = {};
    bool read_before = file_read_text(path, &before, &error);
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 1);
    struct slice after = {};
    bool read_after = file_read_text(path, &after, &error);
    bool unchanged = read_before && read_after && slice_equal(before, after)
                     && !receipt.findings.count;
    return session_verify_tests_cli_calls_drop(app, unchanged);
}

static bool session_verify_tests_cli_calls_failure_witness_has_replay_script(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/request-outcomes"));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 1);
    const struct json *claim = session_verify_tests_cli_claim(&receipt, TEXT("requests"));
    struct json counterexample = claim ? json_member(claim, TEXT("counterexample")) : json_null();
    struct json script = json_member(&counterexample, TEXT("test_contract"));
    bool ok = session_verify_tests_cli_contains(&script, TEXT("fail fetch"))
              && session_verify_tests_cli_contains(&script, TEXT("second-failure"));
    return session_verify_tests_cli_calls_drop(app, ok);
}

static bool session_verify_tests_cli_calls_fact_order_is_stable(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/image-routes"));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 1);
    const struct json *claims = json_get(&receipt.result, TEXT("claims"));
    if (!claims)
        claims = json_get(&receipt.result, TEXT("properties"));
    static const char *expected[] = {
        "no-runtime-error", "termination", "urls", "reachability",
        "controls", "requests", "single-results",
    };
    bool ok = claims && claims->kind == JSON_ARRAY
              && claims->array.count == sizeof expected / sizeof expected[0];
    for (uint32_t i = 0; ok && i < claims->array.count; i++) {
        struct json name = json_member(&claims->array.at[i], TEXT("fact"));
        ok = name.kind == JSON_STRING && slice_is(name.string, expected[i]);
    }
    return session_verify_tests_cli_calls_drop(app, ok);
}

static bool session_verify_tests_cli_calls_zero_depth_is_incomplete(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/url-round-trip"));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 0);
    struct json coverage = json_member(&receipt.result, TEXT("coverage"));
    struct json verdict = json_member(&receipt.result, TEXT("verdict"));
    bool ok = slice_is(coverage.string, "incomplete")
              && session_verify_tests_cli_contains(&verdict, TEXT("unknown"));
    return session_verify_tests_cli_calls_drop(app, ok);
}

static bool session_verify_tests_cli_calls_handle_is_returned(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../apps/hello"));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run_handle(app.path, 0);
    struct json handle = json_member(&receipt.result, TEXT("handle"));
    struct json id = json_member(&handle, TEXT("handle"));
    bool ok = !receipt.findings.count && id.kind == JSON_STRING && id.string.length;
    struct slice_list args = {};
    PUSH(&args, TEXT("wait"));
    PUSH(&args, id.string);
    PUSH(&args, TEXT("--within"));
    PUSH(&args, TEXT("60000"));
    PUSH(&args, TEXT("--json"));
    struct cli_outcome waited = ok ? session_verify_tests_cli_command(app.path, args)
                                   : (struct cli_outcome){};
    struct json verdict = json_member(&waited.result, TEXT("verdict"));
    ok = ok && !waited.findings.count
         && session_verify_tests_cli_contains(&verdict, TEXT("verified (hostless):"));
    struct slice_list close_args = {};
    PUSH(&close_args, TEXT("close"));
    PUSH(&close_args, TEXT("--json"));
    (void)session_verify_tests_cli_command(app.path, close_args);
    return session_verify_tests_cli_calls_drop(app, ok);
}

static bool session_verify_tests_cli_calls_nonportable_counterexample_has_only_explanation(void) {
    static const char source[] =
        "component App:\n"
        "  state cleared = false\n"
        "  action clear:\n"
        "    cleared = true\n"
        "  view:\n"
        "    if cleared:\n"
        "      text \"Cleared\" testId=\"status\"\n"
        "    else:\n"
        "      button \"Clear\" press=clear testId=\"clear\" -exact-press-haptic=\"selection\"\n";
    static const char manifest[] =
        "{\"app\":{\"id\":\"org.example.press\",\"name\":\"Press\"},\"host\":{\"ios\":{}}}";
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_new(slice_of(source), (struct slice){}, slice_of(manifest));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 1);
    const struct json *claim = session_verify_tests_cli_claim(&receipt, TEXT("controls"));
    struct json verdict = claim ? json_member(claim, TEXT("verdict")) : json_null();
    bool only_explanation = receipt.next.count == 1;
    if (only_explanation) {
        struct cli_next *next = &receipt.next.at[0];
        only_explanation = next->argv.count == 3
                           && slice_is(next->argv.at[1], "explain")
                           && slice_is(next->argv.at[2], "verify.false");
    }
    return session_verify_tests_cli_calls_drop(
        app, session_verify_tests_cli_is(&verdict, TEXT("false")) && only_explanation);
}

static bool session_verify_tests_cli_calls_result_keeps_verdict_and_execution(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../apps/hello"));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 1);
    struct json verdict = json_member(&receipt.result, TEXT("verdict"));
    struct json execution = json_member(&receipt.result, TEXT("execution"));
    struct json coverage = json_member(&receipt.result, TEXT("coverage"));
    bool ok = session_verify_tests_cli_contains(&verdict, TEXT("7 held"))
              && slice_is(execution.string, "zero-defects")
              && slice_is(coverage.string, "complete");
    return session_verify_tests_cli_calls_drop(app, ok);
}

static bool session_verify_tests_cli_calls_unknown_fact_has_obligation(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/unread-scene"));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 1);
    const struct json *claim = session_verify_tests_cli_claim(&receipt, TEXT("controls"));
    struct json verdict = claim ? json_member(claim, TEXT("verdict")) : json_null();
    struct json obligation = claim ? json_member(claim, TEXT("obligation")) : json_null();
    bool ok = session_verify_tests_cli_is(&verdict, TEXT("unknown"))
              && obligation.kind == JSON_STRING && obligation.string.length;
    return session_verify_tests_cli_calls_drop(app, ok);
}

static bool session_verify_tests_cli_calls_independent_copies_have_distinct_sessions(void) {
    struct session_verify_tests_cli_app first =
        session_verify_tests_cli_app_copy(TEXT("../apps/hello"));
    struct session_verify_tests_cli_app second =
        session_verify_tests_cli_app_copy(TEXT("../apps/hello"));
    if (!first.live || !second.live) {
        if (first.live)
            session_verify_tests_cli_remove(first.path);
        if (second.live)
            session_verify_tests_cli_remove(second.path);
        return false;
    }
    struct cli_outcome a = session_verify_tests_cli_run(first.path, 1);
    struct cli_outcome b = session_verify_tests_cli_run(second.path, 1);
    struct json ca = json_member(&a.result, TEXT("checkpoint"));
    struct json cb = json_member(&b.result, TEXT("checkpoint"));
    bool ok = ca.kind == JSON_STRING && cb.kind == JSON_STRING
              && ca.string.length && cb.string.length
              && !slice_equal(first.path, second.path);
    return session_verify_tests_cli_calls_drop(first, ok)
           && session_verify_tests_cli_calls_drop(second, true);
}

static bool session_verify_tests_cli_calls_typescript_runtime_refuses_loudly(void) {
    static const char source[] =
        "component App:\n"
        "  view:\n"
        "    text \"Loading\" testId=\"status\"\n";
    static const char script[] = "export async function load() { return { title: \"ok\" }; }\n";
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_new(slice_of(source), (struct slice){}, (struct slice){});
    if (!app.live)
        return false;
    bool wrote = session_verify_tests_cli_write_file(app.path, TEXT("app.ts"), slice_of(script));
    struct cli_outcome receipt = wrote ? session_verify_tests_cli_run(app.path, 1)
                                       : (struct cli_outcome){};
    struct json message = receipt.findings.count
                              ? json_member(&receipt.findings.at[0], TEXT("message"))
                              : json_null();
    bool refused = receipt.findings.count == 1
                   && session_verify_tests_cli_contains(
                       &message, TEXT("C23 has no hostless .ibc compiler or Script runtime"));
    return session_verify_tests_cli_calls_drop(app, refused);
}

bool verify_test_session_verify_tests_cli_calls(void) {
    return session_verify_tests_cli_calls_false_claim_has_replay_commands()
           && session_verify_tests_cli_calls_source_is_unchanged()
           && session_verify_tests_cli_calls_failure_witness_has_replay_script()
           && session_verify_tests_cli_calls_fact_order_is_stable()
           && session_verify_tests_cli_calls_zero_depth_is_incomplete()
           && session_verify_tests_cli_calls_handle_is_returned()
           && session_verify_tests_cli_calls_nonportable_counterexample_has_only_explanation()
           && session_verify_tests_cli_calls_result_keeps_verdict_and_execution()
           && session_verify_tests_cli_calls_unknown_fact_has_obligation()
           && session_verify_tests_cli_calls_independent_copies_have_distinct_sessions()
           && session_verify_tests_cli_calls_typescript_runtime_refuses_loudly();
}
