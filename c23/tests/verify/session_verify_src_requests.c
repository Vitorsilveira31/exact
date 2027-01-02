#include "session_verify_src_requests.h"

#include "../../compiler/selection/cli-verify.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static bool session_verify_src_requests_write(struct slice path, struct slice source) {
    FILE *file = fopen(slice_c(path), "wb");
    if (!file)
        return false;
    bool wrote = fwrite(source.at, 1, source.length, file) == source.length;
    return fclose(file) == 0 && wrote;
}

bool verify_test_session_verify_src_requests(void) {
    char pattern[] =
        "/private/var/folders/lv/yb0mhhc97tscxysvkpf58r580000gn/T/opencode/"
        "verify-requests-XXXXXX";
    char *root = mkdtemp(pattern);
    if (!root)
        return false;

    struct slice app = slice_of(root);
    struct slice source = TEXT(
        "type Item = {\n"
        "  title: string,\n"
        "}\n"
        "source load() -> Item:\n"
        "  url \"https://fixture.example/item\"\n"
        "component Requests:\n"
        "  resource item = load() as shape Item else empty()\n"
        "  view:\n"
        "    column:\n"
        "      if failed(item):\n"
        "        text \"Failed\" testId=\"failure\"\n");
    struct slice file = path_join(app, TEXT("app.contract"));
    bool ok = session_verify_src_requests_write(file, source);
    if (ok) {
        struct cli_session_params params = {.cwd = app, .args = json_object()};
        struct cli_outcome outcome = verify_fixture_run(&params);
        const struct json *claims = json_get(&outcome.result, TEXT("claims"));
        bool found = false;
        if (claims && claims->kind == JSON_ARRAY)
            for (uint32_t i = 0; i < claims->array.count; i++) {
                const struct json *claim = &claims->array.at[i];
                const struct json *fact = json_get(claim, TEXT("fact"));
                const struct json *verdict = json_get(claim, TEXT("verdict"));
                const struct json *detail = json_get(claim, TEXT("detail"));
                if (fact && fact->kind == JSON_STRING
                    && slice_is(fact->string, "requests")) {
                    found = verdict && verdict->kind == JSON_STRING
                            && slice_is(verdict->string, "held")
                            && detail && detail->kind == JSON_STRING
                            && slice_contains(
                                detail->string,
                                TEXT("5 failure outcomes delivered for 1 live HTTP releases"));
                    break;
                }
            }
        ok = outcome.findings.count == 0 && found;
    }
    unlink(slice_c(file));
    rmdir(root);
    return ok;
}
