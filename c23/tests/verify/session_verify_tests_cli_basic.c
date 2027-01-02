// session/verify/tests/cli.rs: app admission, host requirements, and counterexamples.
#include "session_verify_tests_cli.h"
#include "session_verify_tests_cli_support.h"

#include <stdlib.h>
#include <unistd.h>

static bool session_verify_tests_cli_basic_drop(struct session_verify_tests_cli_app app,
                                                bool result) {
    return app.live && session_verify_tests_cli_remove(app.path) && result;
}

static bool session_verify_tests_cli_basic_hello_receipt(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../apps/hello"));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 1);
    struct json verdict = json_member(&receipt.result, TEXT("verdict"));
    bool ok = !receipt.findings.count && session_verify_tests_cli_is(&verdict, TEXT("verified (hostless): 7 held, 0 false, 0 unknown"));
    return session_verify_tests_cli_basic_drop(app, ok);
}

static bool session_verify_tests_cli_basic_selection_walk(void) {
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_copy(TEXT("../session/verify/tests/apps/selection"));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 2);
    const struct json *claim = session_verify_tests_cli_claim(&receipt, TEXT("no-runtime-error"));
    struct json verdict = claim ? json_member(claim, TEXT("verdict")) : json_null();
    struct json evidence = claim ? json_member(claim, TEXT("evidence")) : json_null();
    struct json walk = json_member(&evidence, TEXT("walk"));
    struct json states = json_member(&walk, TEXT("states"));
    bool ok = session_verify_tests_cli_is(&verdict, TEXT("held"))
              && states.kind == JSON_UNSIGNED && states.whole == 2;
    return session_verify_tests_cli_basic_drop(app, ok);
}

static bool session_verify_tests_cli_basic_unknown_style(void) {
    static const char source[] =
        "component App:\n"
        "  view:\n"
        "    text \"Notes\" break-inside=\"avoid\"\n";
    static const char manifest[] =
        "{\"app\":{\"id\":\"org.example.press\",\"name\":\"Press\"},\"host\":{\"web\":{}}}";
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_new(slice_of(source), (struct slice){}, slice_of(manifest));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 1);
    struct json id = receipt.findings.count
                         ? json_member(&receipt.findings.at[0], TEXT("id"))
                         : json_null();
    struct json result_claims = json_member(&receipt.result, TEXT("claims"));
    bool ok = receipt.findings.count && slice_is(id.string, "verify.incomplete")
              && result_claims.kind == JSON_NULL;
    return session_verify_tests_cli_basic_drop(app, ok);
}

static bool session_verify_tests_cli_basic_host_requirement(void) {
    static const char source[] =
        "component App:\n"
        "  state opened = false\n"
        "  action visit:\n"
        "    opened = true\n"
        "  view:\n"
        "    column:\n"
        "      if opened:\n"
        "        text \"Diary\" testId=\"page\"\n"
        "      else:\n"
        "        button \"Open diary\" press=visit testId=\"open\" -exact-press-haptic=\"selection\"\n";
    static const char test[] =
        "test \"open the diary\":\n"
        "  tap \"open\"\n"
        "  expect text \"page\" == \"Diary\"\n";
    static const char manifest[] =
        "{\"app\":{\"id\":\"org.example.press\",\"name\":\"Press\"},\"host\":{\"ios\":{}}}";
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_new(slice_of(source), slice_of(test), slice_of(manifest));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 2);
    const struct json *claim = session_verify_tests_cli_claim(&receipt, TEXT("no-runtime-error"));
    struct json verdict = claim ? json_member(claim, TEXT("verdict")) : json_null();
    bool ok = session_verify_tests_cli_is(&verdict, TEXT("held"))
              && !receipt.findings.count;
    return session_verify_tests_cli_basic_drop(app, ok);
}

static bool session_verify_tests_cli_basic_false_control(void) {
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
    const struct json *claim = session_verify_tests_cli_claim(&receipt, TEXT("controls"));
    struct json verdict = claim ? json_member(claim, TEXT("verdict")) : json_null();
    struct json counterexample = claim ? json_member(claim, TEXT("counterexample")) : json_null();
    struct json inputs = json_member(&counterexample, TEXT("inputs"));
    bool ok = session_verify_tests_cli_is(&verdict, TEXT("false"))
              && inputs.kind == JSON_ARRAY && inputs.array.count == 2
              && slice_is(inputs.array.at[0].string, "open /")
              && slice_is(inputs.array.at[1].string, "press clear");
    return session_verify_tests_cli_basic_drop(app, ok);
}

static bool session_verify_tests_cli_basic_video_controls_walk(void) {
    static const char source[] =
        "component Clip:\n"
        "  state ready = true\n"
        "  action visit:\n"
        "    copyText(\"Clip\")\n"
        "    openURL(\"https://example.org/clip\")\n"
        "    ready = false\n"
        "  view:\n"
        "    column:\n"
        "      video src=\"https://example.org/clip.mp4\" controls=ready width=240 height=120\n"
        "      if ready:\n"
        "        button \"Visit\" press=visit testId=\"visit\"\n"
        "      else:\n"
        "        text \"Done\" testId=\"status\"\n";
    static const char test[] =
        "test \"visit the clip\":\n"
        "  tap \"visit\"\n"
        "  expect text \"status\" == \"Done\"\n";
    static const char manifest[] =
        "{\"app\":{\"id\":\"org.example.clip\",\"name\":\"Clip\"},\"grants\":[\"clipboard.write\"]}";
    struct session_verify_tests_cli_app app =
        session_verify_tests_cli_app_new(slice_of(source), slice_of(test), slice_of(manifest));
    if (!app.live)
        return false;
    struct cli_outcome receipt = session_verify_tests_cli_run(app.path, 2);
    const struct json *walked =
        session_verify_tests_cli_claim(&receipt, TEXT("no-runtime-error"));
    struct json verdict = walked ? json_member(walked, TEXT("verdict")) : json_null();
    struct json evidence = walked ? json_member(walked, TEXT("evidence")) : json_null();
    struct json walk = json_member(&evidence, TEXT("walk"));
    struct json states = json_member(&walk, TEXT("states"));
    bool ok = session_verify_tests_cli_is(&verdict, TEXT("held"))
              && states.kind == JSON_UNSIGNED && states.whole == 2;
    return session_verify_tests_cli_basic_drop(app, ok);
}

static bool session_verify_tests_cli_basic_no_app_is_refused_by_name(void) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/private/var/folders/lv/yb0mhhc97tscxysvkpf58r580000gn/T";
    struct slice pattern = format("{}/exact-verify-cli-no-app-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;
    struct cli_outcome outcome = session_verify_tests_cli_run(slice_of(root), 0);
    struct json id = outcome.findings.count
                         ? json_member(&outcome.findings.at[0], TEXT("id"))
                         : json_null();
    bool refused = outcome.findings.count == 1
                   && id.kind == JSON_STRING && slice_is(id.string, "session.no-app");
    return rmdir(root) == 0 && refused;
}

bool verify_test_session_verify_tests_cli_basic(void) {
    return session_verify_tests_cli_basic_hello_receipt()
           && session_verify_tests_cli_basic_selection_walk()
           && session_verify_tests_cli_basic_unknown_style()
           && session_verify_tests_cli_basic_host_requirement()
           && session_verify_tests_cli_basic_false_control()
           && session_verify_tests_cli_basic_video_controls_walk()
           && session_verify_tests_cli_basic_no_app_is_refused_by_name();
}
