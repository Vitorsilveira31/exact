#include "../../compiler/selection/verify/served.h"
#include "../../compiler/base/file.h"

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

static bool tests_script_secrets_property(const struct json *receipt, struct slice name) {
    struct json properties = json_member(receipt, TEXT("properties"));
    if (properties.kind != JSON_ARRAY || properties.array.count == 0)
        return false;
    struct json property = properties.array.at[0];
    struct json fact = json_member(&property, TEXT("fact"));
    struct json verdict = json_member(&property, TEXT("verdict"));
    return fact.kind == JSON_STRING
           && slice_equal(fact.string, name)
           && verdict.kind == JSON_STRING && slice_is(verdict.string, "false");
}

static bool tests_script_secrets_case(const char *script, struct slice name, struct slice result) {
    struct slice app = format(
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
        "  always \"{}\":\n"
        "    expect shown != \"{}\"\n", name, result);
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
    bool wrote = tests_script_secrets_write(contract_path, app)
                 && tests_script_secrets_write(script_path, slice_of(script));
    struct json args = OBJECT({TEXT("depth"), json_u64(2)});
    struct cli_outcome outcome = {};
    bool passed = wrote && verify_run_hostless(dir, &args, &outcome)
                  && tests_script_secrets_property(&outcome.result, name);
    if (!passed)
        print_error(format("script secrets: {} / {}\n", json_print(json_member(&outcome.result, TEXT("properties"))),
                           json_print(json_array(outcome.findings))));
    struct file_error error = {};
    return directory_remove_all(dir, &error) && passed;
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
    static const char protected_calls[] =
        "import { read, write, remove } from \"exact:secrets\";\n"
        "export const grants = \"secret.keep totp.entries user-presence\";\n"
        "export async function add() {\n"
        "  for (const operation of [read, write, remove]) {\n"
        "    try { await operation('totp.entries', '[]'); return 'unguarded'; }\n"
        "    catch (e) { if (e.code !== 'PresenceRequired') return 'wrong error'; }\n"
        "  }\n"
        "  return 'protected';\n"
        "}\n";
    static const char denials[] =
        "import { read } from \"exact:secrets\";\n"
        "import { fetch } from \"exact:http\";\n"
        "export const grants = \"secret.keep totp.entries\\nnet.fetch https://api.example.test\";\n"
        "export async function add() {\n"
        "  function denied(e, cap) {\n"
        "    return e instanceof TypeError && Object.isFrozen(e) && e.code === 'CAP_DENIED'\n"
        "        && e.reason === 'outside_grant' && e.cap === cap;\n"
        "  }\n"
        "  const name = ['other', 'entries'].join('.');\n"
        "  try { await read(name); return 'allowed'; }\n"
        "  catch (e) { if (!denied(e, 'secret.keep')) return 'wrong secret denial'; }\n"
        "  try { fetch('https://other.example.test/'); return 'allowed'; }\n"
        "  catch (e) { if (!denied(e, 'net.fetch')) return 'wrong network denial'; }\n"
        "  for (const url of ['https://name@api.example.test/', 'https://:pass@api.example.test/', 'ftp://api.example.test/']) {\n"
        "    try { fetch(url); return 'allowed'; }\n"
        "    catch (e) { if (!(e instanceof TypeError) || e.code) return 'wrong URL error'; }\n"
        "  }\n"
        "  for (const headers of [{hOsT:'a'}, {'bad name':'v'}, {x:'a\\rb'}]) {\n"
        "    try { fetch('https://api.example.test/', {headers}); return 'allowed'; }\n"
        "    catch (e) { if (!(e instanceof TypeError) || e.code) return 'wrong header error'; }\n"
        "  }\n"
        "  return 'refused';\n"
        "}\n";
    return tests_script_secrets_case(script, TEXT("nothing is read as empty"), TEXT("empty"))
           && tests_script_secrets_case(protected_calls, TEXT("no operation needs presence"),
                                        TEXT("protected"))
           && tests_script_secrets_case(denials, TEXT("no typed refusal"), TEXT("refused"));
}
