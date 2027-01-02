// Regression case for session/verify/tests/script_secrets.rs.
// Requires a hostless TypeScript compiler and Script runtime; the current C23
// Verify provider refuses app.ts until that runtime is available.
#include "../../compiler/selection/cli-verify.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static bool tests_script_secrets_write(struct slice path, struct slice contents) {
    FILE *file = fopen(slice_c(path), "wb");
    if (!file)
        return false;
    bool wrote = fwrite(contents.at, 1, contents.length, file) == contents.length;
    bool closed = fclose(file) == 0;
    return wrote && closed;
}

static bool tests_script_secrets_property(const struct json *receipt) {
    struct json properties = json_member(receipt, TEXT("properties"));
    if (properties.kind != JSON_ARRAY || properties.array.count == 0)
        return false;
    struct json property = properties.array.at[0];
    struct json fact = json_member(&property, TEXT("fact"));
    struct json verdict = json_member(&property, TEXT("verdict"));
    return fact.kind == JSON_STRING
           && slice_is(fact.string, "nothing is read as empty")
           && verdict.kind == JSON_STRING && slice_is(verdict.string, "false");
}

bool verify_test_tests_script_secrets(void) {
    static const char script[] =
        "import { read, write } from \"exact:secrets\";\n"
        "export const grants = \"secret.keep totp.entries\";\n"
        "async function add() {\n"
        "  const kept = await read(\"totp.entries\");\n"
        "  await write(\"totp.entries\", \"[]\");\n"
        "  return kept === null ? \"empty\" : \"kept\";\n"
        "}\n"
        "export { add };\n";
    static const char app[] =
        "component App:\n"
        "  state shown = \"\"\n"
        "  mutation reply as shape string then land\n"
        "  action land:\n"
        "    shown = reply ?? \"\"\n"
        "  action start:\n"
        "    send reply = add()\n"
        "  view:\n"
        "    column:\n"
        "      button \"Add\" press=start testId=\"add\"\n"
        "      if failed(reply):\n"
        "        text \"Could not keep\" testId=\"failed\"\n"
        "  always \"nothing is read as empty\":\n"
        "    expect shown != \"empty\"\n";
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-script-secrets-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;

    struct slice dir = slice_of(root);
    struct slice contract_path = path_join(dir, TEXT("app.contract"));
    struct slice script_path = path_join(dir, TEXT("app.ts"));
    bool wrote = tests_script_secrets_write(contract_path, slice_of(app))
                 && tests_script_secrets_write(script_path, slice_of(script));
    bool passed = false;
    if (wrote) {
        struct cli_session_params params = {
            .cwd = dir,
            .args = OBJECT({TEXT("depth"), json_u64(2)}),
        };
        struct cli_outcome outcome = verify_fixture_run(&params);
        passed = tests_script_secrets_property(&outcome.result);
    }

    unlink(slice_c(script_path));
    unlink(slice_c(contract_path));
    rmdir(slice_c(dir));
    return passed;
}
