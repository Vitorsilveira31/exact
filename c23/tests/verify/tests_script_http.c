// session/verify/tests/script_http.rs
//
// These cases require a C Verify CLI build that executes app.ts. Keep them out of the
// default test set until that runtime is present; a missing runtime is not a passing result.
#if defined(EXACT_C_VERIFY_APP_TS_RUNTIME)

#include "../../compiler/selection/cli-verify.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static const char tests_script_http_script[] =
    "import { fetch } from \"exact:http\";\n"
    "function load() {\n"
    "  try { return fetch(\"https://api.example.test/item\"); } catch { return \"caught\"; }\n"
    "}\n"
    "export { load };\n";

static const char tests_script_http_contract_prefix[] =
    "component App:\n"
    "  mutation saved as shape string\n"
    "  mutation reply as shape string\n"
    "  action save:\n"
    "    send saved = load()\n"
    "  action start:\n"
    "    send reply = load()\n"
    "  view:\n"
    "    column:\n"
    "      button \"Save\" press=save testId=\"save\"\n"
    "      button \"Read\" press=start testId=\"read\"\n";

static bool tests_script_http_write_file(const char *root, const char *name,
                                         struct slice contents) {
    struct slice path = format("{}/{}", slice_of(root), slice_of(name));
    FILE *file = fopen(slice_c(path), "wb");
    if (!file)
        return false;
    bool wrote = fwrite(contents.at, 1, contents.length, file) == contents.length;
    return fclose(file) == 0 && wrote;
}

static bool tests_script_http_requests(const char *script, struct slice views,
                                       struct json *claim) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-script-http-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;

    struct slice contract =
        format("{}{}", slice_of(tests_script_http_contract_prefix), views);
    bool fixture_ok =
        tests_script_http_write_file(root, "app.contract", contract)
        && tests_script_http_write_file(
            root, "app.ts",
            format("export const grants = \"net.fetch https://api.example.test\\nfs.read app:/tmp\";\n{}",
                   slice_of(script)));
    bool cli_ok = false;
    if (fixture_ok) {
        struct cli_session_params params = {
            .cwd = slice_of(root),
            .args = OBJECT({TEXT("depth"), json_u64(2)}),
        };
        struct cli_outcome outcome = cli_verify_run(&params);
        const struct json *claims = json_get(&outcome.result, TEXT("claims"));
        if (claims && claims->kind == JSON_ARRAY) {
            for (uint32_t i = 0; i < claims->array.count; i++) {
                const struct json *fact = json_get(&claims->array.at[i], TEXT("fact"));
                if (fact && fact->kind == JSON_STRING && slice_is(fact->string, "requests")) {
                    *claim = claims->array.at[i];
                    cli_ok = true;
                    break;
                }
            }
        }
    }

    struct slice contract_path = format("{}/app.contract", slice_of(root));
    struct slice script_path = format("{}/app.ts", slice_of(root));
    bool removed_contract = unlink(slice_c(contract_path)) == 0;
    bool removed_script = unlink(slice_c(script_path)) == 0;
    bool removed_root = rmdir(root) == 0;
    return fixture_ok && cli_ok && removed_contract && removed_script && removed_root;
}

static bool tests_script_http_a_waiting_send_needs_failure_view(void) {
    struct slice saved =
        TEXT("      if failed(saved):\n        text \"Could not save\" testId=\"save-failed\"\n");
    struct json shown = {};
    struct slice both_views =
        format("{}      if failed(reply):\n"
               "        text \"Could not read\" testId=\"read-failed\"\n",
               saved);
    if (!tests_script_http_requests(tests_script_http_script, both_views, &shown))
        return false;
    const struct json *shown_verdict = json_get(&shown, TEXT("verdict"));
    if (!shown_verdict || shown_verdict->kind != JSON_STRING
        || !slice_is(shown_verdict->string, "held"))
        return false;

    struct json missing = {};
    if (!tests_script_http_requests(tests_script_http_script, saved, &missing))
        return false;
    const struct json *missing_verdict = json_get(&missing, TEXT("verdict"));
    if (!missing_verdict || missing_verdict->kind != JSON_STRING
        || !slice_is(missing_verdict->string, "unknown"))
        return false;

    static const char post[] =
        "import { fetch } from \"exact:http\";\n"
        "export function load() {\n"
        "  try { return fetch(\"https://api.example.test/item\", \"POST\", \"payload\"); }\n"
        "  catch { return \"caught\"; }\n"
        "}\n";
    struct json missing_post = {};
    if (!tests_script_http_requests(post, saved, &missing_post)
        || !json_equal(json_member(&missing_post, TEXT("verdict")), json_text(TEXT("unknown"))))
        return false;

    static const char upload[] =
        "import { fetch } from \"exact:http\";\n"
        "function load() {\n"
        "  try { return fetch(\"https://api.example.test/item\", "
        "{ method: \"PUT\", exactBodyFrom: \"app:/tmp/a\" }).status + \"\"; }\n"
        "  catch { return \"caught\"; }\n"
        "}\n"
        "export { load };\n";
    struct json missing_upload = {};
    return tests_script_http_requests(upload, saved, &missing_upload)
           && (missing_verdict = json_get(&missing_upload, TEXT("verdict")))
           && missing_verdict->kind == JSON_STRING
           && slice_is(missing_verdict->string, "unknown");
}

static bool tests_script_http_a_hidden_failure_replays(void) {
    struct slice saved =
        TEXT("      if failed(saved):\n        text \"Could not save\" testId=\"save-failed\"\n");
    struct slice hidden_view =
        format("{}      if failed(reply):\n"
               "        if !pending(saved):\n"
               "          text \"Could not read\" testId=\"read-failed\"\n",
               saved);
    struct json hidden = {};
    if (!tests_script_http_requests(tests_script_http_script, hidden_view, &hidden))
        return false;

    const struct json *verdict = json_get(&hidden, TEXT("verdict"));
    const struct json *counterexample = json_get(&hidden, TEXT("counterexample"));
    const struct json *inputs =
        counterexample ? json_get(counterexample, TEXT("inputs")) : nullptr;
    if (!verdict || verdict->kind != JSON_STRING || !slice_is(verdict->string, "false")
        || !inputs)
        return false;
    struct slice input_text = json_print(*inputs);
    return slice_contains(input_text, TEXT("press save"))
           && slice_contains(input_text, TEXT("press read"));
}

bool verify_test_tests_script_http(void) {
    return tests_script_http_a_waiting_send_needs_failure_view()
           && tests_script_http_a_hidden_failure_replays();
}

#endif
