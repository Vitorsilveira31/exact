// session/verify/tests/verify.rs: hostless acceptance cases over private fixture copies.
#include "session_verify_tests_verify_fixtures.h"

#include "../../compiler/base/file.h"
#include "../../compiler/selection/verify/served.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static bool session_verify_tests_verify_fixtures_copy(struct slice from, struct slice to) {
    struct stat info = {};
    if (lstat(slice_c(from), &info) != 0 || S_ISLNK(info.st_mode))
        return false;
    if (S_ISDIR(info.st_mode)) {
        if (mkdir(slice_c(to), 0700) != 0)
            return false;
        DIR *directory = opendir(slice_c(from));
        if (!directory)
            return false;
        bool ok = true;
        struct dirent *entry;
        while ((entry = readdir(directory))) {
            if (slice_in(slice_of(entry->d_name), ".", "..", ".exact", ".exact3"))
                continue;
            ok = session_verify_tests_verify_fixtures_copy(
                     path_join(from, slice_of(entry->d_name)),
                     path_join(to, slice_of(entry->d_name)))
                 && ok;
        }
        return closedir(directory) == 0 && ok;
    }
    struct u8_list bytes = {};
    struct file_error error = {};
    if (!file_read(from, &bytes, &error))
        return false;
    FILE *file = fopen(slice_c(to), "wb");
    if (!file)
        return false;
    bool ok = fwrite(bytes.at, 1, bytes.count, file) == bytes.count;
    return fclose(file) == 0 && ok;
}

static bool session_verify_tests_verify_fixtures_remove(struct slice path) {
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
        } else if (S_ISDIR(info.st_mode)) {
            ok = session_verify_tests_verify_fixtures_remove(child) && ok;
        } else {
            ok = unlink(slice_c(child)) == 0 && ok;
        }
    }
    ok = closedir(directory) == 0 && ok;
    return rmdir(slice_c(path)) == 0 && ok;
}

static bool session_verify_tests_verify_fixtures_run(struct slice source,
                                                      const struct json *args,
                                                      struct cli_outcome *out) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-verify-fixture-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;
    struct slice fixture = path_join(slice_of(root), TEXT("app"));
    bool copied = session_verify_tests_verify_fixtures_copy(source, fixture);
    bool ran = copied && verify_run_hostless(fixture, args, out);
    return session_verify_tests_verify_fixtures_remove(slice_of(root)) && ran;
}

static bool session_verify_tests_verify_fixtures_claim(struct cli_outcome *out,
                                                        struct slice fact,
                                                        struct slice verdict,
                                                        struct slice expected) {
    struct json claims = json_member(&out->result, TEXT("claims"));
    if (claims.kind != JSON_ARRAY)
        return false;
    bool found = false;
    EACH (claim, claims.array) {
        struct json name = json_member(claim, TEXT("fact"));
        if (name.kind != JSON_STRING || !slice_equal(name.string, fact))
            continue;
        if (found)
            return false;
        found = true;
        struct json actual = json_member(claim, TEXT("verdict"));
        struct slice rendered = json_print(*claim);
        if (actual.kind != JSON_STRING || !slice_equal(actual.string, verdict)
            || (expected.length && !slice_contains(rendered, expected))) {
            print_error(format("expected {} {} containing {:?}: {}\n", fact, verdict, expected, rendered));
            return false;
        }
    }
    return found;
}

static const struct json *session_verify_tests_verify_fixtures_find(
    const struct cli_outcome *out, struct slice fact) {
    const struct json *claims = json_get(&out->result, TEXT("claims"));
    if (!claims || claims->kind != JSON_ARRAY)
        return nullptr;
    const struct json *found = nullptr;
    for (uint32_t i = 0; i < claims->array.count; i++) {
        const struct json *name = json_get(&claims->array.at[i], TEXT("fact"));
        if (name && name->kind == JSON_STRING && slice_equal(name->string, fact)) {
            if (found)
                return nullptr;
            found = &claims->array.at[i];
        }
    }
    return found;
}

static bool session_verify_tests_verify_fixtures_walk_cases(void) {
    struct cli_outcome out = {};
    struct json defaults = json_object();
    if (!session_verify_tests_verify_fixtures_run(TEXT("apps/notes"), &defaults, &out)
        || !session_verify_tests_verify_fixtures_claim(
            &out, TEXT("reachability"), TEXT("held"), TEXT("notfound"))
        || !session_verify_tests_verify_fixtures_claim(
            &out, TEXT("controls"), TEXT("held"), TEXT("")))
        return false;

    struct json shallow = OBJECT({TEXT("states"), json_u64(1)}, {TEXT("depth"), json_u64(0)});
    if (!session_verify_tests_verify_fixtures_run(TEXT("apps/notes"), &shallow, &out)
        || !session_verify_tests_verify_fixtures_claim(
            &out, TEXT("reachability"), TEXT("unknown"), TEXT("limit of 1")))
        return false;

    struct json bounded = OBJECT({TEXT("depth"), json_u64(2)});
    if (!session_verify_tests_verify_fixtures_run(
            TEXT("apps/web-fixture/routes"), &bounded, &out)
        || !session_verify_tests_verify_fixtures_claim(
            &out, TEXT("reachability"), TEXT("held"), TEXT("item")))
        return false;
    if (!session_verify_tests_verify_fixtures_claim(
            &out, TEXT("controls"), TEXT("held"), TEXT("tested")))
        return false;

    struct json path_merge = OBJECT(
        {TEXT("depth"), json_u64(2)}, {TEXT("merge"), json_text(TEXT("path"))});
    if (!session_verify_tests_verify_fixtures_run(TEXT("apps/notes"), &path_merge, &out))
        return false;
    const struct json *controls =
        session_verify_tests_verify_fixtures_find(&out, TEXT("controls"));
    const struct json *evidence = controls ? json_get(controls, TEXT("evidence")) : nullptr;
    const struct json *kind = evidence ? json_get(evidence, TEXT("kind")) : nullptr;
    if (!kind || kind->kind != JSON_STRING || !slice_is(kind->string, "exhaustive"))
        return false;
    struct json cut_merge = OBJECT(
        {TEXT("depth"), json_u64(2)}, {TEXT("merge"), json_text(TEXT("path"))},
        {TEXT("states"), json_u64(2)});
    if (!session_verify_tests_verify_fixtures_run(TEXT("apps/notes"), &cut_merge, &out))
        return false;
    controls = session_verify_tests_verify_fixtures_find(&out, TEXT("controls"));
    evidence = controls ? json_get(controls, TEXT("evidence")) : nullptr;
    kind = evidence ? json_get(evidence, TEXT("kind")) : nullptr;
    const struct json *walk = evidence ? json_get(evidence, TEXT("walk")) : nullptr;
    const struct json *cut = walk ? json_get(walk, TEXT("cut")) : nullptr;
    return kind && kind->kind == JSON_STRING && slice_is(kind->string, "tested")
           && cut && cut->kind == JSON_UNSIGNED && cut->whole > 0;
}

static bool session_verify_tests_verify_fixtures_scene_cases(void) {
    struct cli_outcome out = {};
    struct json defaults = json_object();
    if (!session_verify_tests_verify_fixtures_run(
            TEXT("session/verify/tests/apps/image-routes"), &defaults, &out)
        || !session_verify_tests_verify_fixtures_claim(
            &out, TEXT("reachability"), TEXT("held"), TEXT("details")))
        return false;
    if (!session_verify_tests_verify_fixtures_run(
            TEXT("session/verify/tests/apps/edge"), &defaults, &out)
        || !session_verify_tests_verify_fixtures_claim(
            &out, TEXT("no-runtime-error"), TEXT("held"), TEXT("tested")))
        return false;
    return session_verify_tests_verify_fixtures_run(
               TEXT("session/verify/tests/apps/unread-scene"), &defaults, &out)
           && session_verify_tests_verify_fixtures_claim(
               &out, TEXT("controls"), TEXT("unknown"),
               TEXT("unsupported colour for background-color"))
           && session_verify_tests_verify_fixtures_claim(
               &out, TEXT("reachability"), TEXT("unknown"),
               TEXT("unsupported colour for background-color"));
}

static bool session_verify_tests_verify_fixtures_termination(void) {
    struct cli_outcome out = {};
    struct json defaults = json_object();
    return session_verify_tests_verify_fixtures_run(
               TEXT("session/verify/tests/apps/termination-within-bound"), &defaults, &out)
           && session_verify_tests_verify_fixtures_claim(
               &out, TEXT("termination"), TEXT("held"), TEXT("main"));
}

static bool session_verify_tests_verify_fixtures_receipt(void) {
    struct cli_outcome out = {};
    struct json defaults = json_object();
    if (!session_verify_tests_verify_fixtures_run(
            TEXT("session/verify/tests/apps/unnamed"), &defaults, &out)
        || !session_verify_tests_verify_fixtures_claim(
            &out, TEXT("controls"), TEXT("false"), TEXT("press clear")))
        return false;
    struct json claims = json_member(&out.result, TEXT("claims"));
    if (!json_equal(json_member(&out.result, TEXT("scope")), json_text(TEXT("hostless")))
        || claims.kind != JSON_ARRAY || claims.array.count != 7)
        return false;
    struct json controls = json_member(&claims.array.at[4], TEXT("evidence"));
    struct json termination = json_member(&claims.array.at[1], TEXT("evidence"));
    struct json validation = json_member(&termination, TEXT("walk"));
    if (!json_equal(json_member(&claims.array.at[0], TEXT("verdict")), json_text(TEXT("held")))
        || !json_equal(json_member(&claims.array.at[4], TEXT("fact")), json_text(TEXT("controls")))
        || !json_equal(json_member(&controls, TEXT("kind")), json_text(TEXT("tested")))
        || !json_equal(json_member(&claims.array.at[1], TEXT("fact")), json_text(TEXT("termination")))
        || !json_equal(json_member(&claims.array.at[1], TEXT("verdict")), json_text(TEXT("held")))
        || !json_equal(json_member(&termination, TEXT("kind")), json_text(TEXT("checked")))
        || !json_equal(json_member(&validation, TEXT("validator")), json_text(TEXT("contract-termination"))))
        return false;
    if (!session_verify_tests_verify_fixtures_run(
            TEXT("session/verify/tests/apps/catchall"), &defaults, &out))
        return false;
    return session_verify_tests_verify_fixtures_claim(
        &out, TEXT("reachability"), TEXT("held"), TEXT(""));
}

bool verify_test_session_verify_tests_verify_fixtures(void) {
    bool ok = true;
    if (!session_verify_tests_verify_fixtures_walk_cases()) {
        fputs("verify fixtures: walk cases failed\n", stderr);
        ok = false;
    }
    if (!session_verify_tests_verify_fixtures_scene_cases()) {
        fputs("verify fixtures: scene cases failed\n", stderr);
        ok = false;
    }
    if (!session_verify_tests_verify_fixtures_termination()) {
        fputs("verify fixtures: termination case failed\n", stderr);
        ok = false;
    }
    if (!session_verify_tests_verify_fixtures_receipt()) {
        fputs("verify fixtures: receipt cases failed\n", stderr);
        ok = false;
    }
    return ok;
}
