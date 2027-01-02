// session/verify/tests/verify.rs: the verifier uses its supplied app-call answer carrier.
#include "session_verify_tests_verify_answers.h"

#include "tests_apps_call_data_src_lib.h"
#include "../../compiler/selection/verify/served.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static bool session_verify_tests_verify_answers_strict_shortcut(void) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-verify-shortcut-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;
    static const struct slice source = TEXT(
        "component App:\n"
        "  state said = \"\"\n"
        "  derive label = formatShortcut(\"Mod+K\")\n"
        "  action say:\n"
        "    said = formatShortcut(\"Mod+S\")\n"
        "  view:\n"
        "    column:\n"
        "      button \"Say\" press=say\n"
        "      text label\n"
        "      text said\n");
    struct slice app = slice_of(root);
    struct slice path = path_join(app, TEXT("app.contract"));
    FILE *file = fopen(slice_c(path), "wb");
    bool wrote = file && fwrite(source.at, 1, source.length, file) == source.length;
    bool closed = file && fclose(file) == 0;
    struct verify_run_options options = {.strict_lowering = true};
    struct json args = OBJECT({TEXT("depth"), json_u64(0)});
    struct cli_outcome out = {};
    bool ran = wrote && closed && verify_run_hostless_cancellable_with_options(
        app, &args, &options, &out, nullptr);
    struct json world = json_member(&out.result, TEXT("world"));
    bool validated = ran && world.kind == JSON_ARRAY;
    bool found = false;
    if (validated)
        EACH (line, world.array)
            found = found || slice_contains(line->string, TEXT("VM lowering validated"));
    bool removed = unlink(slice_c(path)) == 0 && rmdir(root) == 0;
    return found && removed;
}

bool verify_test_session_verify_tests_verify_answers(void) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-verify-answers-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;

    static const struct slice source = TEXT(
        "type Item = {\n"
        "  title: string,\n"
        "}\n"
        "component App:\n"
        "  resource item = load(\"first\") as shape Item else empty()\n"
        "  view:\n"
        "    column:\n"
        "      text item.title\n"
        "      if failed(item):\n"
        "        text \"Load failed\" testId=\"failure\"\n");
    struct slice app = slice_of(root);
    struct slice path = path_join(app, TEXT("app.contract"));
    FILE *file = fopen(slice_c(path), "wb");
    bool wrote = file && fwrite(source.at, 1, source.length, file) == source.length;
    bool closed = file && fclose(file) == 0;
    struct cli_outcome out = {};
    struct json args = OBJECT({TEXT("depth"), json_u64(1)}, {TEXT("states"), json_u64(32)});
    struct verify_world_carrier carrier = tests_apps_call_data_src_lib_carrier();
    struct verify_run_options options = {.answers = &carrier};
    bool ran = wrote && closed && verify_run_hostless_cancellable_with_options(
        app, &args, &options, &out, nullptr);
    struct json claims = json_member(&out.result, TEXT("claims"));
    bool checked = ran && out.findings.count == 0 && claims.kind == JSON_ARRAY;
    bool found = false;
    uint32_t matches = 0;
    if (checked) {
        EACH (claim, claims.array) {
            struct json fact = json_member(claim, TEXT("fact"));
            if (fact.kind != JSON_STRING || !slice_is(fact.string, "single-results"))
                continue;
            matches++;
            struct json verdict = json_member(claim, TEXT("verdict"));
            struct slice text = json_print(*claim);
            found = verdict.kind == JSON_STRING && slice_is(verdict.string, "held")
                    && slice_contains(text, TEXT("app-call schedules"));
        }
    }
    found = found && matches == 1;
    bool removed = unlink(slice_c(path)) == 0 && rmdir(root) == 0;
    bool shortcut = session_verify_tests_verify_answers_strict_shortcut();
    if (!found)
        print_error(format("verify answers: {} / {}\n", json_print(claims),
                           json_print(json_array(out.findings))));
    if (!shortcut)
        fputs("verify answers: strict shortcut case failed\n", stderr);
    return found && removed && shortcut;
}
