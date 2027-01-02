#include "../../compiler/selection/verify/served.h"
#include "../../compiler/selection/script-module.h"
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

static bool tests_script_thrown_codes(void) {
    static const struct {
        const char *name, *code;
    } cases[] = {
        {"syncCoded", "XX000"}, {"asyncCoded", "23505"}, {"rejectedCoded", "game.invalid-input"},
        {"max64", "CCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCCC"},
        {"plain", nullptr}, {"emptyCode", nullptr}, {"spaceCode", nullptr}, {"ctrlCode", nullptr},
        {"numCode", nullptr}, {"overlong65", nullptr}, {"overlong500", nullptr},
        {"getterCode", nullptr}, {"ownReturnGetterCode", nullptr}, {"protoGetterCode", nullptr},
        {"protoDataCode", "PDATA1"}, {"hostDenial", nullptr}, {"appDenial", "CAP_DENIED"},
        {"shadowed", nullptr}, {"controls", nullptr},
    };
    struct slice path = path_join(root_checkout(), TEXT("js/ibex/src/tests.rs"));
    struct slice source, exports;
    struct file_error io = {};
    if (!file_read_text(path, &source, &io)
        || !authored_rust_fixture(source, TEXT("fn application_thrown_error_code_is_preserved_and_bounded("),
                                  &exports))
        return false;
    struct builder script = {};
    put(&script, TEXT("import { fetch } from 'exact:http';\n"
                      "export const grants = 'net.fetch https://api.example.test';\n"));
    put(&script, exports);
    put(&script, TEXT("\nfunction hostDenial() { return fetch('https://other.example.test'); }\n"
                      "function appDenial() { throw Object.freeze(Object.assign(tagged('my error', 'CAP_DENIED'),\n"
                      "  {cap: 'net.fetch', reason: 'outside_grant'})); }\n"
                      "function shadowed() {\n"
                      "  const e = new ProtoDataError('shadowed');\n"
                      "  Object.defineProperty(e, 'code', {get() { return 'OWN'; }});\n"
                      "  throw e;\n"
                      "}\n"
                      "function controls() { throw new Error('a\\t\\r\\nb\\u2028\\u2029\\x7f'); }\n"
                      "const functions = {"));
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++)
        put_format(&script, "{},", slice_of(cases[i].name));
    put(&script, TEXT("};\nexport function check(kind: string): string | Promise<string> { return functions[kind](); }\n"));
    struct slice app = session_verify_src_authored_tests_temp();
    if (!app.length)
        return false;
    struct verify_app prepared = {};
    struct script_module module = {};
    struct slice error = {};
    bool ok = tests_script_secrets_write(path_join(app, TEXT("app.ts")), built(&script))
        && tests_script_secrets_write(path_join(app, TEXT("app.contract")),
            TEXT("component App:\n"
                 "  mutation result as shape string\n"
                 "  action start:\n"
                 "    send result = check(\"plain\")\n"
                 "  view:\n"
                 "    button \"Start\" press=start testId=\"start\"\n"))
        && verify_prepare(app, nullptr, false, &prepared, &error)
        && script_module_compile(&module, app, prepared.plan, &error);
    for (size_t i = 0; ok && i < sizeof cases / sizeof cases[0]; i++) {
        struct slice name = slice_of(cases[i].name);
        struct plan_value args = plan_value_list(LIST_OF(struct plan_value_list, plan_value_str(name)));
        struct api_reply reply = {};
        bool answered = false;
        ok = script_module_call(&module, TEXT("check"), true, nullptr, plan_value_to_bytes(&args),
                                &reply, &answered, &error)
             && answered && reply.kind == API_REPLY_CALLED && !reply.called.ok
             && reply.called.error.kind == API_CALL_FAILURE_KIND_UNAVAILABLE;
        if (ok) {
            const struct api_call_failure *failure = &reply.called.error;
            ok = failure->source_code.some == (cases[i].code != nullptr)
                 && slice_is(api_call_failure_failure_code(failure), cases[i].code ? cases[i].code : "error");
            if (slice_is(name, "controls"))
                ok &= slice_contains(failure->message, TEXT("a\\t\\r\\nb\\u{2028}\\u{2029}\\u{7f}"));
            if (slice_is(name, "hostDenial"))
                ok &= slice_contains(failure->message, TEXT("capability denied"));
        }
        if (!ok) {
            if (answered && reply.kind == API_REPLY_CALLED && !reply.called.ok)
                error = reply.called.error.message;
            print_error(format("script failure code for {}: {}\n", name, error));
        }
    }
    return directory_remove_all(app, &io) && ok;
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
           && tests_script_secrets_case(denials, TEXT("no typed refusal"), TEXT("refused"))
           && tests_script_thrown_codes();
}
