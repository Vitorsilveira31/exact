// Source: session/verify/tests/support/enum_properties.rs.
#include "tests_support_enum_properties.h"
#include "../../compiler/selection/session-serve.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static bool tests_support_enum_properties_write(struct slice path, struct slice contents) {
    FILE *file = fopen(slice_c(path), "wb");
    if (!file)
        return false;
    bool wrote = fwrite(contents.at, 1, contents.length, file) == contents.length;
    return fclose(file) == 0 && wrote;
}

static const struct json *tests_support_enum_properties_find(
    const struct json *properties, struct slice name) {
    if (!properties || properties->kind != JSON_ARRAY)
        return nullptr;
    EACH (property, properties->array) {
        const struct json *fact = json_get(property, TEXT("fact"));
        if (fact && fact->kind == JSON_STRING && slice_equal(fact->string, name))
            return property;
    }
    return nullptr;
}

bool verify_test_tests_support_enum_properties(void) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern =
        format("{}/exact-enum-properties-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;

    struct slice app = slice_of(root);
    struct slice app_file = path_join(app, TEXT("app.contract"));
    struct slice test_file = path_join(app, TEXT("app.test.contract"));
    static const struct slice source = TEXT(
        "enum Mode = Light | Dark\n"
        "enum Pick = Nothing | One(id: number)\n"
        "\n"
        "component App:\n"
        "  state mode = Mode.Light\n"
        "  state pick = Pick.Nothing\n"
        "  derive dark = mode == Mode.Dark\n"
        "  action toggle:\n"
        "    mode = mode == Mode.Light ? Mode.Dark : Mode.Light\n"
        "  action choose:\n"
        "    pick = Pick.One(1)\n"
        "  view:\n"
        "    column:\n"
        "      text dark ? \"dark\" : \"light\" testId=\"msg\"\n"
        "      button \"Toggle\" press=toggle testId=\"toggle\"\n"
        "      button \"Choose\" press=choose testId=\"choose\"\n");
    static const struct slice properties_source = TEXT(
        "always \"never dark\":\n"
        "  expect mode != Mode.Dark\n"
        "\n"
        "always \"always light\":\n"
        "  expect mode == Mode.Light\n"
        "\n"
        "always \"the derive is never true\":\n"
        "  expect !dark\n"
        "\n"
        "always \"light or dark\":\n"
        "  expect mode == Mode.Light || mode == Mode.Dark\n"
        "\n"
        "always \"nothing or not\":\n"
        "  expect pick == Pick.Nothing || pick != Pick.Nothing\n"
        "\n"
        "after \"toggle\" \"toggle changes the mode\":\n"
        "  expect mode != old(mode)\n");

    bool ok = tests_support_enum_properties_write(app_file, source)
              && tests_support_enum_properties_write(test_file, properties_source);
    struct cli_outcome outcome = {};
    if (ok) {
        struct cli_session_params params = {
            .cwd = app,
            .args = OBJECT({TEXT("depth"), json_u64(3)}),
        };
        outcome = verify_fixture_run(&params);
        ok = outcome.result.kind == JSON_OBJECT;
        if (!ok)
            print_error(format("enum-property verify: {}\n", json_print(json_array(outcome.findings))));
    }

    const struct json *properties =
        ok ? json_get(&outcome.result, TEXT("properties")) : nullptr;
    static const struct slice unknown_names[] = {
        TEXT("never dark"), TEXT("always light"), TEXT("the derive is never true"),
        TEXT("light or dark"), TEXT("nothing or not"),
    };
    for (uint32_t i = 0; ok && i < sizeof unknown_names / sizeof unknown_names[0]; i++) {
        const struct json *claim =
            tests_support_enum_properties_find(properties, unknown_names[i]);
        const struct json *verdict = claim ? json_get(claim, TEXT("verdict")) : nullptr;
        const struct json *obligation = claim ? json_get(claim, TEXT("obligation")) : nullptr;
        ok = verdict && verdict->kind == JSON_STRING
             && slice_equal(verdict->string, TEXT("unknown"))
             && obligation && obligation->kind == JSON_STRING
             && slice_contains(obligation->string, TEXT("an enum value"));
        if (!ok) {
            struct slice printed = claim ? json_print(*claim) : TEXT("<claim missing>");
            fprintf(stderr, "enum property `%.*s` did not remain unknown: %.*s\n",
                    (int)unknown_names[i].length, unknown_names[i].at,
                    (int)printed.length, printed.at);
        }
    }
    if (ok) {
        const struct json *claim =
            tests_support_enum_properties_find(properties, TEXT("toggle changes the mode"));
        const struct json *verdict = claim ? json_get(claim, TEXT("verdict")) : nullptr;
        ok = verdict && verdict->kind == JSON_STRING
             && slice_equal(verdict->string, TEXT("held"));
        if (!ok) {
            struct slice printed = claim ? json_print(*claim) : TEXT("<claim missing>");
            fprintf(stderr, "enum property `toggle changes the mode` was not held: %.*s\n",
                    (int)printed.length, printed.at);
        }
    }

    unlink(slice_c(test_file));
    unlink(slice_c(app_file));
    rmdir(slice_c(app));
    return ok;
}
