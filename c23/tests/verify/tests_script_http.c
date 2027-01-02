#include "../../compiler/selection/verify/served.h"
#include "../../compiler/base/file.h"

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
        struct json args = OBJECT({TEXT("depth"), json_u64(2)});
        struct cli_outcome outcome = {};
        verify_run_hostless(slice_of(root), &args, &outcome);
        const struct json *claims = json_get(&outcome.result, TEXT("claims"));
        if (!claims)
            print_error(format("script HTTP: {}\n", json_print(json_array(outcome.findings))));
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

    struct file_error error = {};
    return directory_remove_all(slice_of(root), &error) && fixture_ok && cli_ok;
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
        "{ method: \"PUT\", [\"exactBody\" + String.fromCharCode(70) + \"rom\"]: \"app:/tmp/a\" }).status + \"\"; }\n"
        "  catch { return \"caught\"; }\n"
        "}\n"
        "export { load };\n";
    const struct slice files[] = {
        TEXT("\"app:/tmp/a\""),
        TEXT("{path:\"app:/tmp/a\", start:2, end:7}"),
    };
    for (size_t i = 0; i < sizeof files / sizeof files[0]; i++) {
        struct slice script = slice_replace(slice_of(upload), TEXT("\"app:/tmp/a\""), files[i]);
        struct json missing_upload = {};
        if (!tests_script_http_requests(slice_c(script), saved, &missing_upload)
            || !json_equal(json_member(&missing_upload, TEXT("verdict")), json_text(TEXT("unknown"))))
            return false;
    }
    return true;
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
