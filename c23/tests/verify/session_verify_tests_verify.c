#include "session_verify_tests_verify.h"

#include "../../compiler/selection/cli-session.h"
#include "../../compiler/selection/cli-verify.h"
#include "session_verify_tests_support_program.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static bool session_verify_tests_verify_remove_tree(struct slice path) {
    DIR *directory = opendir(slice_c(path));
    if (!directory)
        return unlink(slice_c(path)) == 0 || rmdir(slice_c(path)) == 0;

    bool ok = true;
    struct dirent *entry;
    while ((entry = readdir(directory))) {
        if (slice_is(slice_of(entry->d_name), ".") || slice_is(slice_of(entry->d_name), ".."))
            continue;
        struct slice child = path_join(path, slice_of(entry->d_name));
        struct stat info = {};
        if (lstat(slice_c(child), &info) != 0) {
            ok = false;
            continue;
        }
        if (S_ISDIR(info.st_mode))
            ok = session_verify_tests_verify_remove_tree(child) && ok;
        else
            ok = unlink(slice_c(child)) == 0 && ok;
    }
    ok = closedir(directory) == 0 && ok;
    return rmdir(slice_c(path)) == 0 && ok;
}

static bool session_verify_tests_verify_write(struct slice path, struct slice content) {
    FILE *file = fopen(slice_c(path), "wb");
    if (!file)
        return false;
    bool wrote = fwrite(content.at, 1, content.length, file) == content.length;
    return fclose(file) == 0 && wrote;
}

static bool session_verify_tests_verify_all_facts(void) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/private/var/folders/lv/yb0mhhc97tscxysvkpf58r580000gn/T";
    struct slice pattern = format("{}/exact-verify-suite-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;

    struct slice app = slice_of(root);
    struct slice source = TEXT("component App:\n"
                               "  view:\n"
                               "    text \"ready\"\n");
    struct slice file = path_join(app, TEXT("app.contract"));
    bool ok = session_verify_tests_verify_write(file, source);
    struct cli_session_params params = {.cwd = app, .args = OBJECT({TEXT("depth"), json_u64(0)})};
    struct cli_outcome outcome = {};
    if (ok)
        outcome = verify_fixture_run(&params);
    if (!ok || outcome.findings.count || outcome.result.kind != JSON_OBJECT) {
        session_verify_tests_verify_remove_tree(app);
        return false;
    }

    struct json scope = json_member(&outcome.result, TEXT("scope"));
    struct json claims = json_member(&outcome.result, TEXT("claims"));
    static const char *facts[] = {
        "no-runtime-error", "termination", "urls", "reachability",
        "controls", "requests", "single-results",
    };
    ok = slice_is(scope.string, "hostless") && claims.kind == JSON_ARRAY
         && claims.array.count == sizeof facts / sizeof facts[0];
    for (uint32_t i = 0; ok && i < claims.array.count; i++) {
        struct json fact = json_member(&claims.array.at[i], TEXT("fact"));
        ok = fact.kind == JSON_STRING && slice_is(fact.string, facts[i]);
    }
    struct json verdict = json_member(&outcome.result, TEXT("verdict"));
    ok = ok && verdict.kind == JSON_STRING
         && slice_contains(verdict.string, TEXT("(hostless):"));
    struct slice serialized = json_print(outcome.result);
    struct json document = {};
    struct slice parse_error = {};
    const struct json *parsed = verify_session_verify_tests_support_program_envelope(
        &document, serialized, TEXT("0"), (struct slice){}, &parse_error);
    ok = ok && parsed != nullptr;
    return session_verify_tests_verify_remove_tree(app) && ok;
}

bool verify_test_session_verify_tests_verify(void) {
    return session_verify_tests_verify_all_facts();
}
