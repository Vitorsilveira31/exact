#include "session_verify_tests_support_outlet.h"

#include "../../compiler/selection/cli-verify.c"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static bool session_verify_tests_support_outlet_write(struct slice path, struct slice contents) {
    FILE *file = fopen(slice_c(path), "wb");
    if (!file)
        return false;
    bool wrote = fwrite(contents.at, 1, contents.length, file) == contents.length;
    return fclose(file) == 0 && wrote;
}

static struct cli_outcome session_verify_tests_support_outlet_run(struct slice app_dir) {
    struct cli_session_params params = {
        .cwd = app_dir,
        .args = OBJECT({TEXT("depth"), json_u64(1)}),
    };
    return cli_verify_run(&params);
}

static const struct json *session_verify_tests_support_outlet_fact(const struct json *result) {
    const struct json *claims = json_get(result, TEXT("claims"));
    if (!claims || claims->kind != JSON_ARRAY)
        return nullptr;
    for (uint32_t i = 0; i < claims->array.count; i++) {
        const struct json *fact = json_get(&claims->array.at[i], TEXT("fact"));
        if (fact && fact->kind == JSON_STRING && slice_is(fact->string, "termination"))
            return &claims->array.at[i];
    }
    return nullptr;
}

bool verify_test_session_verify_tests_support_outlet(void) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/private/var/folders/lv/yb0mhhc97tscxysvkpf58r580000gn/T/opencode";
    struct slice pattern = format("{}/exact-verify-outlet-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;

    struct slice app_dir = slice_of(root);
    struct slice app_file = path_join(app_dir, TEXT("app.contract"));
    static const char initial[] =
        "routes nav:\n"
        "  home \"/\" Home\n"
        "  item \"/item/:id\" Item\n"
        "component App:\n"
        "  view:\n"
        "    column:\n"
        "      outlet\n"
        "component Home:\n"
        "  view:\n"
        "    column:\n"
        "      h1 \"Home\"\n"
        "      a \"One\" href=\"/item/1\"\n"
        "component Item(id: string):\n"
        "  view:\n"
        "    column:\n"
        "      h1 `Item ${id}`\n"
        "      a \"Home\" href=\"/\"\n";
    static const char unbounded[] =
        "routes nav:\n"
        "  home \"/\" Home\n"
        "  item \"/item/:id\" Item\n"
        "component App:\n"
        "  view:\n"
        "    column:\n"
        "      for v in stack(nav) key=v.id:\n"
        "        text v.name\n"
        "      outlet\n"
        "component Home:\n"
        "  view:\n"
        "    column:\n"
        "      h1 \"Home\"\n"
        "      a \"One\" href=\"/item/1\"\n"
        "component Item(id: string):\n"
        "  view:\n"
        "    column:\n"
        "      h1 `Item ${id}`\n"
        "      a \"Home\" href=\"/\"\n";

    bool ok = session_verify_tests_support_outlet_write(
        app_file, (struct slice){(uint8_t *)initial, sizeof initial - 1});
    struct cli_outcome first = ok ? session_verify_tests_support_outlet_run(app_dir)
                                  : (struct cli_outcome){};
    const struct json *claim = session_verify_tests_support_outlet_fact(&first.result);
    const struct json *reason = claim ? json_get(claim, TEXT("reason")) : nullptr;
    const struct json *verdict = json_get(&first.result, TEXT("verdict"));
    ok = ok && claim && json_get(claim, TEXT("verdict"))
         && slice_is(json_get(claim, TEXT("verdict"))->string, "not-proven")
         && reason && reason->kind == JSON_STRING
         && slice_contains(reason->string, TEXT("keeps every visit"))
         && !first.findings.count
         && verdict && verdict->kind == JSON_STRING
         && slice_is(verdict->string,
                     "verified (hostless): 6 held, 0 false, 0 unknown, 1 not proven");

    if (ok)
        ok = session_verify_tests_support_outlet_write(
            app_file, (struct slice){(uint8_t *)unbounded, sizeof unbounded - 1});
    struct cli_outcome second = ok ? session_verify_tests_support_outlet_run(app_dir)
                                   : (struct cli_outcome){};
    claim = session_verify_tests_support_outlet_fact(&second.result);
    ok = ok && claim && json_get(claim, TEXT("verdict"))
         && slice_is(json_get(claim, TEXT("verdict"))->string, "unknown")
         && second.findings.count > 0;

    unlink(slice_c(app_file));
    rmdir(slice_c(app_dir));
    return ok;
}
