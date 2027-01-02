// Included after cli-verify.c in verify_regressions.c so this test can exercise its private
// preparation and prepared-run boundaries without exporting them to production callers.
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static const char termination_tests_source[] =
    "component Bounds:\n"
    "  state size = 257\n"
    "  state items: number[] = [1, 2]\n"
    "  state result = 0\n"
    "  action compute:\n"
    "    result = range(size).map(x => range(size).map(y => x + y).length).length\n"
    "  view:\n"
    "    column:\n"
    "      text `${result}` testId=\"result\"\n"
    "      for item, i in items key=i:\n"
    "        text item.toString()\n"
    "      button press=compute testId=\"compute\":\n"
    "        text \"Compute\"\n";

static bool termination_tests_write(struct slice path, struct slice source) {
    FILE *file = fopen(slice_c(path), "wb");
    if (!file)
        return false;
    bool wrote = fwrite(source.at, 1, source.length, file) == source.length;
    return fclose(file) == 0 && wrote;
}

static struct cli_outcome termination_tests_run_prepared(struct verify_app *prepared) {
    struct json args = OBJECT({TEXT("depth"), json_u64(0)});
    return verify_lib_run_prepared(prepared, &args, nullptr);
}

static const struct json *termination_tests_claim(const struct cli_outcome *outcome,
                                                  struct slice fact) {
    const struct json *claims = json_get(&outcome->result, TEXT("claims"));
    if (!claims || claims->kind != JSON_ARRAY)
        return nullptr;
    for (uint32_t i = 0; i < claims->array.count; i++) {
        const struct json *name = json_get(&claims->array.at[i], TEXT("fact"));
        if (name && name->kind == JSON_STRING && slice_equal(name->string, fact))
            return &claims->array.at[i];
    }
    return nullptr;
}

static bool termination_tests_unknown_over_bound(const struct cli_outcome *outcome) {
    const struct json *claim = termination_tests_claim(outcome, TEXT("termination"));
    if (!claim)
        return false;
    const struct json *verdict = json_get(claim, TEXT("verdict"));
    const struct json *obligation = json_get(claim, TEXT("obligation"));
    const struct json *detail = json_get(claim, TEXT("detail"));
    return verdict && verdict->kind == JSON_STRING
           && slice_equal(verdict->string, TEXT("unknown"))
           && obligation && obligation->kind == JSON_STRING
           && slice_contains(obligation->string, TEXT("main entry `app`"))
           && slice_contains(obligation->string, TEXT("app.contract"))
           && slice_contains(obligation->string, TEXT("Cannot place termination warnings"))
           && detail && detail->kind == JSON_STRING
           && slice_contains(detail->string, TEXT("1 main"))
           && slice_contains(detail->string, TEXT("actions 1/1"));
}

static bool termination_tests_other_claims_equal(const struct cli_outcome *left,
                                                 const struct cli_outcome *right) {
    const struct json *claims = json_get(&left->result, TEXT("claims"));
    if (!claims || claims->kind != JSON_ARRAY)
        return false;
    for (uint32_t i = 0; i < claims->array.count; i++) {
        const struct json *name = json_get(&claims->array.at[i], TEXT("fact"));
        if (!name || name->kind != JSON_STRING || slice_equal(name->string, TEXT("termination")))
            continue;
        const struct json *other = termination_tests_claim(right, name->string);
        if (!other)
            return false;
        struct json a = json_clone(claims->array.at[i]);
        struct json b = json_clone(*other);
        struct json *evidence_a = json_get(&a, TEXT("evidence"));
        struct json *evidence_b = json_get(&b, TEXT("evidence"));
        if (evidence_a && evidence_b) {
            struct json *walk_a = json_get(evidence_a, TEXT("walk"));
            struct json *walk_b = json_get(evidence_b, TEXT("walk"));
            if (walk_a)
                json_set(walk_a, TEXT("elapsed_ms"), json_null());
            if (walk_b)
                json_set(walk_b, TEXT("elapsed_ms"), json_null());
        }
        if (!slice_equal(json_print(a), json_print(b)))
            return false;
    }
    return true;
}

bool verify_test_termination_tests(void) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-verify-termination-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;

    struct slice app = slice_of(root);
    struct slice path = path_join(app, TEXT("app.contract"));
    struct slice source = slice_of(termination_tests_source);
    bool ok = termination_tests_write(path, source);
    struct verify_app prepared = {};
    struct slice error = {};
    if (ok)
        ok = verify_prepare(app, nullptr, false, &prepared, &error);

    struct cli_outcome control = {};
    if (ok) {
        control = termination_tests_run_prepared(&prepared);
        const struct json *claim = termination_tests_claim(&control, TEXT("termination"));
        struct json obligation = claim ? json_member(claim, TEXT("obligation")) : json_null();
        ok = obligation.kind == JSON_STRING
             && slice_contains(obligation.string, TEXT("app.contract:"))
             && !slice_contains(obligation.string, TEXT("Cannot place termination warnings"));
    }

    struct slice invalid_source = slice_replace(source, TEXT("state size = 257"),
                                                TEXT("state size ="));
    if (ok)
        ok = !slice_equal(source, invalid_source) && termination_tests_write(path, invalid_source);
    if (ok) {
        struct cli_outcome invalid = termination_tests_run_prepared(&prepared);
        ok = termination_tests_unknown_over_bound(&invalid)
             && termination_tests_other_claims_equal(&control, &invalid);
    }

    struct slice changed_plan = slice_replace(source, TEXT("state size = 257"),
                                              TEXT("state size = 258"));
    if (ok)
        ok = !slice_equal(source, changed_plan) && termination_tests_write(path, changed_plan);
    if (ok) {
        struct cli_outcome changed = termination_tests_run_prepared(&prepared);
        ok = termination_tests_unknown_over_bound(&changed)
             && termination_tests_other_claims_equal(&control, &changed);
    }

    unlink(slice_c(path));
    rmdir(root);
    return ok;
}
