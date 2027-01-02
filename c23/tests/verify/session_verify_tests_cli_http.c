// session/verify/tests/cli.rs: request fixtures, replay witnesses, and response checks.
#include "session_verify_tests_cli.h"
#include "session_verify_tests_cli_support.h"

static bool session_verify_tests_cli_http_drop(struct session_verify_tests_cli_app app,
                                               bool result) {
    return app.live && session_verify_tests_cli_remove(app.path) && result;
}

static bool session_verify_tests_cli_http_failure_view(void) {
    struct session_verify_tests_cli_app hidden =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/request-hidden"));
    struct session_verify_tests_cli_app shown =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/request-shown"));
    if (!hidden.live || !shown.live) {
        if (hidden.live)
            session_verify_tests_cli_remove(hidden.path);
        if (shown.live)
            session_verify_tests_cli_remove(shown.path);
        return false;
    }
    struct cli_outcome bad = session_verify_tests_cli_run(hidden.path, 0);
    struct cli_outcome good = session_verify_tests_cli_run(shown.path, 0);
    const struct json *bad_claim = session_verify_tests_cli_claim(&bad, TEXT("requests"));
    const struct json *good_claim = session_verify_tests_cli_claim(&good, TEXT("requests"));
    struct json bad_verdict = bad_claim ? json_member(bad_claim, TEXT("verdict")) : json_null();
    struct json good_verdict = good_claim ? json_member(good_claim, TEXT("verdict")) : json_null();
    struct json witness = bad_claim ? json_member(bad_claim, TEXT("counterexample")) : json_null();
    struct json test = json_member(&witness, TEXT("test_contract"));
    bool ok = session_verify_tests_cli_is(&bad_verdict, TEXT("false"))
              && session_verify_tests_cli_is(&good_verdict, TEXT("held"))
              && session_verify_tests_cli_contains(&test, TEXT("fail fetch"))
              && session_verify_tests_cli_contains(&test, TEXT("expect tree has"));
    return session_verify_tests_cli_http_drop(hidden, ok)
           && session_verify_tests_cli_http_drop(shown, true);
}

static bool session_verify_tests_cli_http_outcome_fixture(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/request-outcomes"));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 1);
    const struct json *claim = session_verify_tests_cli_claim(&receipt, TEXT("requests"));
    struct json verdict = claim ? json_member(claim, TEXT("verdict")) : json_null();
    struct json witness = claim ? json_member(claim, TEXT("counterexample")) : json_null();
    struct json script = json_member(&witness, TEXT("test_contract"));
    bool ok = session_verify_tests_cli_is(&verdict, TEXT("false"))
              && session_verify_tests_cli_contains(&script, TEXT("second-failure"));
    return session_verify_tests_cli_http_drop(app, ok);
}

static bool session_verify_tests_cli_http_post_body_survives_answer(void) {
    static const char source[] =
        "type Note = { title: string }\n"
        "source save(title: string) -> Note:\n"
        "  url \"https://notes.example/notes\"\n"
        "  method \"POST\"\n"
        "  body json\n"
        "component App:\n"
        "  mutation saved as shape Note\n"
        "  action submit:\n"
        "    send saved = save(\"Draft\")\n"
        "  view:\n"
        "    button \"Save\" press=submit testId=\"save\"\n";
    static const char tests[] =
        "answer fetch \"https://notes.example/notes\" method POST with 200 {\"title\":\"Saved\"}\n"
        "test \"request body\"\n"
        "  before data\n"
        "  tap \"save\"\n"
        "  expect request POST \"https://notes.example/notes\" {\"title\":\"Draft\"}\n"
        "test \"response body\"\n"
        "  before data\n"
        "  tap \"save\"\n"
        "  expect request POST \"https://notes.example/notes\" {\"title\":\"Saved\"}\n";
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_new(slice_of(source), slice_of(tests), (struct slice){});
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 2);
    const struct json *properties = json_get(&receipt.result, TEXT("properties"));
    bool ok = properties && properties->kind == JSON_ARRAY && properties->array.count == 2;
    if (ok) {
        struct json held = json_member(&properties->array.at[0], TEXT("verdict"));
        struct json failed = json_member(&properties->array.at[1], TEXT("verdict"));
        ok = session_verify_tests_cli_is(&held, TEXT("held"))
             && session_verify_tests_cli_is(&failed, TEXT("false"));
    }
    return session_verify_tests_cli_http_drop(app, ok);
}

static bool session_verify_tests_cli_http_results_once_and_stale_restore(void) {
    struct session_verify_tests_cli_app once =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/results-once"));
    struct session_verify_tests_cli_app stale =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/results-stale"));
    if (!once.live || !stale.live) {
        if (once.live)
            session_verify_tests_cli_remove(once.path);
        if (stale.live)
            session_verify_tests_cli_remove(stale.path);
        return false;
    }
    struct cli_outcome first = session_verify_tests_cli_run(once.path, 1);
    struct cli_outcome restored = session_verify_tests_cli_run(stale.path, 1);
    const struct json *one = session_verify_tests_cli_claim(&first, TEXT("single-results"));
    const struct json *two = session_verify_tests_cli_claim(&restored, TEXT("single-results"));
    struct json first_verdict = one ? json_member(one, TEXT("verdict")) : json_null();
    struct json stale_verdict = two ? json_member(two, TEXT("verdict")) : json_null();
    struct json detail = two ? json_member(two, TEXT("detail")) : json_null();
    bool ok = session_verify_tests_cli_is(&first_verdict, TEXT("held"))
              && session_verify_tests_cli_is(&stale_verdict, TEXT("held"))
              && session_verify_tests_cli_contains(&detail, TEXT("StaleGeneration"));
    return session_verify_tests_cli_http_drop(once, ok)
           && session_verify_tests_cli_http_drop(stale, true);
}

static bool session_verify_tests_cli_http_answered_get_replays_mismatch(void) {
    static const char source[] =
        "source loadItem() -> string:\n"
        "  url \"https://fixture.invalid/item\"\n"
        "component App:\n"
        "  resource item = loadItem() as shape string else empty()\n"
        "  view:\n"
        "    text item testId=\"title\"\n";
    static const char tests[] =
        "test \"fixture\"\n"
        "  answer fetch \"https://fixture.invalid/item\" with 200 \"\\\"ok\\\"\"\n"
        "  clock data\n"
        "  expect request GET \"https://fixture.invalid/item\"\n"
        "  expect no requests\n"
        "  expect text \"title\" == \"ok\"\n"
        "  expect no failures\n";
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_new(slice_of(source), slice_of(tests), (struct slice){});
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 2);
    const struct json *fixture = session_verify_tests_cli_claim(&receipt, TEXT("requests"));
    struct json verdict = fixture ? json_member(fixture, TEXT("verdict")) : json_null();
    bool ok = session_verify_tests_cli_is(&verdict, TEXT("unknown"));
    return session_verify_tests_cli_http_drop(app, ok);
}

static bool session_verify_tests_cli_http_headers_are_request_scoped(void) {
    static const char source[] =
        "type Receipt = { saved: bool }\n"
        "source save(value: string) -> Receipt:\n"
        "  url \"https://example.org/items\"\n"
        "  method \"POST\"\n"
        "  header \"Authorization\" \"Bearer synthetic-test-value\"\n"
        "  body json\n"
        "source load() -> Receipt:\n"
        "  url \"https://example.org/other\"\n"
        "component App:\n"
        "  resource other = load() as shape Receipt else empty()\n"
        "  mutation saved as shape Receipt\n"
        "  action store:\n"
        "    send saved = save(\"Tea\")\n"
        "  view:\n"
        "    button \"Save\" press=store testId=\"save\"\n";
    static const char tests[] =
        "test \"Save\":\n"
        "  expect request GET \"https://example.org/other\"\n"
        "  answer fetch \"https://example.org/items\" with 200 {\"saved\":true}\n"
        "  tap \"save\"\n"
        "  expect fetch \"https://example.org/items\" has header \"aUtHoRiZaTiOn\"\n"
        "  expect request POST \"https://example.org/items\" {\"value\":\"Tea\"}\n"
        "test \"GET does not carry POST authorization\":\n"
        "  before data\n"
        "  expect fetch \"https://example.org/other\" has header \"Authorization\"\n";
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_new(slice_of(source), slice_of(tests), (struct slice){});
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 0);
    const struct json *props = json_get(&receipt.result, TEXT("properties"));
    bool ok = props && props->kind == JSON_ARRAY && props->array.count == 2;
    if (ok) {
        struct json held = json_member(&props->array.at[0], TEXT("verdict"));
        struct json failed = json_member(&props->array.at[1], TEXT("verdict"));
        ok = session_verify_tests_cli_is(&held, TEXT("held"))
             && session_verify_tests_cli_is(&failed, TEXT("false"));
    }
    return session_verify_tests_cli_http_drop(app, ok);
}

static bool session_verify_tests_cli_http_option_like_text_is_replayed(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../apps/notes"));
    if (!app.live)
        return false;
    static const char tests[] =
        "test \"observe the write\"\n"
        "  at \"/notes/1\"\n"
        "  before data\n"
        "  type \"title\" \"--text\"\n"
        "  tap \"save\"\n"
        "  expect no requests\n";
    bool written = session_verify_tests_cli_write_file(app.path, TEXT("app.test.contract"),
                                                       slice_of(tests));
    struct cli_outcome receipt = written ? session_verify_tests_cli_run(app.path, 2)
                                         : (struct cli_outcome){};
    const struct json *claim = session_verify_tests_cli_claim(&receipt, TEXT("observe the write"));
    struct json verdict = claim ? json_member(claim, TEXT("verdict")) : json_null();
    struct json next = json_get(&receipt.result, TEXT("next"));
    bool found_value = false;
    if (next && next->kind == JSON_ARRAY) {
        for (uint32_t i = 0; i < next->array.count; i++) {
            struct json argv = json_member(&next->array.at[i], TEXT("argv"));
            for (uint32_t j = 0; argv.kind == JSON_ARRAY && j < argv.array.count; j++)
                found_value = found_value
                              || (argv.array.at[j].kind == JSON_STRING
                                  && slice_is(argv.array.at[j].string, "--text=--text"));
        }
    }
    return session_verify_tests_cli_http_drop(
        app, session_verify_tests_cli_is(&verdict, TEXT("false")) && found_value);
}

static bool session_verify_tests_cli_http_fetch_counts_keep_fixture_edits_separate(void) {
    static const char tests[] =
        "test \"the batch and the count are independent\":\n"
        "  at \"/notes/1\"\n"
        "  before data\n"
        "  expect fetch \"https://notes.example/notes\" times == 2\n"
        "  expect fetch \"https://notes.example/notes/1\" method PATCH times == 0\n"
        "  type \"title\" \"Revised\"\n"
        "  tap \"save\"\n"
        "  expect fetch \"https://notes.example/notes/1\" method PATCH times == 1\n"
        "  expect request PATCH \"https://notes.example/notes/1\" {\"id\":\"1\",\"title\":\"Revised\"}\n"
        "  expect fetch \"https://notes.example/notes/1\" times == 2\n"
        "  expect no requests\n"
        "test \"a later edit cannot hide a save\":\n"
        "  at \"/notes/1\"\n"
        "  before data\n"
        "  type \"title\" \"Revised\"\n"
        "  tap \"save\"\n"
        "  type \"title\" \"Another edit\"\n"
        "  expect no requests\n"
        "  expect fetch \"https://notes.example/notes/1\" method PATCH times == 0\n";
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../apps/notes"));
    if (!app.live)
        return false;
    bool wrote = session_verify_tests_cli_write_file(app.path, TEXT("app.test.contract"),
                                                     slice_of(tests));
    struct cli_outcome receipt = wrote ? session_verify_tests_cli_run(app.path, 3)
                                       : (struct cli_outcome){};
    const struct json *first =
        session_verify_tests_cli_claim(&receipt, TEXT("the batch and the count are independent"));
    const struct json *second =
        session_verify_tests_cli_claim(&receipt, TEXT("a later edit cannot hide a save"));
    struct json first_verdict = first ? json_member(first, TEXT("verdict")) : json_null();
    struct json second_verdict = second ? json_member(second, TEXT("verdict")) : json_null();
    bool ok = session_verify_tests_cli_is(&first_verdict, TEXT("held"))
              && session_verify_tests_cli_is(&second_verdict, TEXT("held"));
    return session_verify_tests_cli_http_drop(app, ok);
}

bool verify_test_session_verify_tests_cli_http(void) {
    return session_verify_tests_cli_http_failure_view()
           && session_verify_tests_cli_http_outcome_fixture()
           && session_verify_tests_cli_http_post_body_survives_answer()
           && session_verify_tests_cli_http_results_once_and_stale_restore()
           && session_verify_tests_cli_http_answered_get_replays_mismatch()
           && session_verify_tests_cli_http_headers_are_request_scoped()
           && session_verify_tests_cli_http_option_like_text_is_replayed()
           && session_verify_tests_cli_http_fetch_counts_keep_fixture_edits_separate();
}
