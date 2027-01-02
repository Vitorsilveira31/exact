// session/verify/tests/verify.rs: package scope and native calls with no answer.
#include "session_verify_tests_verify_packages.h"

#include "../../compiler/base/file.h"
#include "../../compiler/selection/verify/served.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static bool session_verify_tests_verify_packages_write(struct slice path, struct slice text) {
    struct file_error error = {};
    return file_write_text(path, text, &error);
}

static bool session_verify_tests_verify_packages_has_world(const struct cli_outcome *out,
                                                            struct slice text) {
    struct json world = json_member(&out->result, TEXT("world"));
    if (world.kind != JSON_ARRAY)
        return false;
    EACH (line, world.array)
        if (line->kind == JSON_STRING && slice_contains(line->string, text))
            return true;
    return false;
}

static bool session_verify_tests_verify_packages_claim_is(const struct cli_outcome *out,
                                                          struct slice fact,
                                                          struct slice verdict) {
    const struct json *claims = json_get(&out->result, TEXT("claims"));
    if (!claims || claims->kind != JSON_ARRAY)
        return false;
    const struct json *found = nullptr;
    for (uint32_t i = 0; i < claims->array.count; i++) {
        const struct json *claim = &claims->array.at[i];
        const struct json *name = json_get(claim, TEXT("fact"));
        if (name && name->kind == JSON_STRING && slice_equal(name->string, fact)) {
            if (found)
                return false;
            found = claim;
        }
    }
    const struct json *actual = found ? json_get(found, TEXT("verdict")) : nullptr;
    return actual && actual->kind == JSON_STRING && slice_equal(actual->string, verdict);
}

static bool session_verify_tests_verify_packages_cleanup(struct slice root) {
    static const char *files[] = {
        "app.contract", "app.json", "app.test.contract", "package.json",
        "modules/desk/module.contract", "node_modules/meter/package.json",
        "node_modules/meter/exact.json",
    };
    bool ok = true;
    for (uint32_t i = 0; i < sizeof files / sizeof files[0]; i++) {
        struct slice path = path_join(root, slice_of(files[i]));
        if (path_is_file(path))
            ok = file_remove(path, nullptr) && ok;
    }
    static const char *dirs[] = {
        "modules/desk", "modules", "node_modules/meter", "node_modules",
    };
    for (uint32_t i = 0; i < sizeof dirs / sizeof dirs[0]; i++) {
        struct slice path = path_join(root, slice_of(dirs[i]));
        if (path_is_directory(path))
            ok = directory_remove(path, nullptr) && ok;
    }
    return directory_remove(root, nullptr) && ok;
}

static bool session_verify_tests_verify_packages_open(struct slice *app) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-verify-package-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;
    *app = slice_of(root);
    struct file_error error = {};
    return directory_make_all(path_join(*app, TEXT("modules/desk")), &error)
           && directory_make_all(path_join(*app, TEXT("node_modules/meter")), &error);
}

static bool session_verify_tests_verify_packages_no_result_call(void) {
    struct slice app = {};
    if (!session_verify_tests_verify_packages_open(&app))
        return false;
    static const struct slice manifest =
        TEXT("{\"app\":{\"id\":\"test.notify\",\"name\":\"Notify\"},"
             "\"packages\":[\"@exact/notifications\"]}");
    static const struct slice source =
        TEXT("use cancelLocal from \"@exact/notifications\"\n"
             "component App:\n"
             "  state asked = false\n"
             "  action press:\n"
             "    asked = true\n"
             "    cancelLocal(id=\"a\")\n"
             "  view:\n"
             "    column:\n"
             "      button \"Ask\" press=press testId=\"ask\"\n"
             "      if asked:\n"
             "        text \"Asked\"\n");
    bool wrote = session_verify_tests_verify_packages_write(
                     path_join(app, TEXT("app.json")), manifest)
                 && session_verify_tests_verify_packages_write(
                     path_join(app, TEXT("app.contract")), source)
                 && session_verify_tests_verify_packages_write(
                     path_join(app, TEXT("app.test.contract")),
                     TEXT("test \"reply\":\n"
                          "  answer call \"cancelLocal\" with null\n"
                          "  tap \"Ask\"\n"));
    struct json args = OBJECT({TEXT("depth"), json_u64(2)});
    struct cli_outcome out = {};
    bool ran = wrote && verify_run_hostless(app, &args, &out);
    bool checked = ran && out.findings.count == 0
                   && json_get(&out.result, TEXT("claims")) != nullptr;
    struct json claims = json_member(&out.result, TEXT("claims"));
    bool requests = false;
    if (claims.kind == JSON_ARRAY)
        EACH (claim, claims.array) {
            struct json fact = json_member(claim, TEXT("fact"));
            struct json verdict = json_member(claim, TEXT("verdict"));
            struct slice text = json_print(*claim);
            if (fact.kind == JSON_STRING && slice_is(fact.string, "requests"))
                requests = verdict.kind == JSON_STRING && slice_is(verdict.string, "held")
                           && slice_contains(text, TEXT("no app can show as failed"));
        }
    return session_verify_tests_verify_packages_cleanup(app) && checked && requests;
}

static bool session_verify_tests_verify_packages_schema_scope(void) {
    struct slice app = {};
    if (!session_verify_tests_verify_packages_open(&app))
        return false;
    static const struct slice manifest =
        TEXT("{\"app\":{\"id\":\"test.reading\",\"name\":\"Reading\"},"
             "\"packages\":[\"meter\"]}");
    static const struct slice package =
        TEXT("{\"name\":\"reading\",\"dependencies\":{\"meter\":\"1.0.0\"}}");
    static const struct slice export =
        TEXT("{\"kind\":\"interface\",\"name\":\"meter\","
             "\"shapes\":{\"Reading\":{\"label\":\"string\"}},"
             "\"names\":[{\"send\":\"inspect\",\"answers\":\"Reading\"}]}");
    static const struct slice shape_source =
        TEXT("use Reading from \"meter\"\n"
             "component App:\n"
             "  state sample: Reading = Reading(label=\"Ready\")\n"
             "  view:\n"
             "    text sample.label\n");
    bool wrote = session_verify_tests_verify_packages_write(
                     path_join(app, TEXT("app.json")), manifest)
                 && session_verify_tests_verify_packages_write(
                     path_join(app, TEXT("package.json")), package)
                 && session_verify_tests_verify_packages_write(
                     path_join(app, TEXT("node_modules/meter/package.json")),
                     TEXT("{\"name\":\"meter\",\"exports\":\"./exact.json\"}"))
                 && session_verify_tests_verify_packages_write(
                     path_join(app, TEXT("node_modules/meter/exact.json")), export)
                 && session_verify_tests_verify_packages_write(
                     path_join(app, TEXT("app.contract")), shape_source);
    struct json args = OBJECT({TEXT("depth"), json_u64(0)});
    struct cli_outcome shape = {};
    bool shape_ran = wrote && verify_run_hostless(app, &args, &shape);
    bool shape_ok = shape_ran && !shape.findings.count
                    && session_verify_tests_verify_packages_has_world(
                        &shape, TEXT("interface `meter` declares names"))
                    && !session_verify_tests_verify_packages_claim_is(
                        &shape, TEXT("protocol-coverage"), TEXT("not-proven"));

    static const struct slice call_source =
        TEXT("use Reading, inspect from \"meter\"\n"
             "component App:\n"
             "  mutation result as shape Reading\n"
             "  action read:\n"
             "    send result = inspect()\n"
             "  view:\n"
             "    button \"Read\" press=read\n");
    bool replaced = session_verify_tests_verify_packages_write(
        path_join(app, TEXT("app.contract")), call_source);
    struct cli_outcome call = {};
    bool call_ran = replaced && verify_run_hostless(app, &args, &call);
    struct slice refusal = json_print(json_array(call.findings));
    bool call_ok = call_ran && slice_contains(refusal, TEXT("call to `inspect` from `meter`"));
    return session_verify_tests_verify_packages_cleanup(app) && shape_ok && call_ok;
}

static bool session_verify_tests_verify_packages_component_scope(void) {
    struct slice app = {};
    if (!session_verify_tests_verify_packages_open(&app))
        return false;
    static const struct slice manifest =
        TEXT("{\"app\":{\"id\":\"test.desk\",\"name\":\"Desk\"},"
             "\"packages\":[\"local/desk\"]}");
    static const struct slice module =
        TEXT("module:\n"
             "  async ask() -> string\n"
             "  view desk-gauge:\n"
             "    prop level: number\n");
    static const struct slice used =
        TEXT("use desk-gauge as desk-dial from \"local/desk\"\n"
             "component App:\n"
             "  view:\n"
             "    desk-dial level=2 width=100 height=100\n");
    static const struct slice unused =
        TEXT("component App:\n"
             "  view:\n"
             "    text \"Ready\"\n");
    bool wrote = session_verify_tests_verify_packages_write(
                     path_join(app, TEXT("app.json")), manifest)
                 && session_verify_tests_verify_packages_write(
                     path_join(app, TEXT("modules/desk/module.contract")), module)
                 && session_verify_tests_verify_packages_write(
                     path_join(app, TEXT("app.contract")), used);
    struct json args = OBJECT({TEXT("depth"), json_u64(0)});
    struct cli_outcome used_out = {};
    bool used_ran = wrote && verify_run_hostless(app, &args, &used_out);
    bool used_ok = used_ran && !used_out.findings.count
                   && session_verify_tests_verify_packages_has_world(
                       &used_out, TEXT("not modeled: native module `local/desk`"));
    bool rewrote = session_verify_tests_verify_packages_write(
        path_join(app, TEXT("app.contract")), unused);
    struct cli_outcome unused_out = {};
    bool unused_ran = rewrote && verify_run_hostless(app, &args, &unused_out);
    bool unused_ok = unused_ran && !unused_out.findings.count
                     && session_verify_tests_verify_packages_has_world(
                         &unused_out, TEXT("interface `local/desk` declares names"))
                     && !session_verify_tests_verify_packages_has_world(
                         &unused_out, TEXT("not modeled: native module `local/desk`"));
    return session_verify_tests_verify_packages_cleanup(app) && used_ok && unused_ok;
}

bool verify_test_session_verify_tests_verify_packages(void) {
    bool no_result = session_verify_tests_verify_packages_no_result_call();
    bool schema = session_verify_tests_verify_packages_schema_scope();
    bool component = session_verify_tests_verify_packages_component_scope();
    if (!no_result)
        fputs("verify packages: no-result call case failed\n", stderr);
    if (!schema)
        fputs("verify packages: schema scope case failed\n", stderr);
    if (!component)
        fputs("verify packages: component scope case failed\n", stderr);
    return no_result && schema && component;
}
