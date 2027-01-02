// session/verify/tests/footprints_and_certify.rs
#include "../../compiler/selection/verify/properties-cert-footprint.h"
#include "../../compiler/selection/verify/properties-cert-linear-producer.h"
#include "../../compiler/selection/cli-verify.h"
#include "../../compiler/driver/driver.h"
#include <stdbool.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static bool session_verify_tests_footprints_and_certify_frames(void) {
    static const char source[] =
        "component Probe:\n"
        "  state probeSlot = 0\n"
        "  state userSlot = 0\n"
        "  task poll mount:\n"
        "    every(1000, tick)\n"
        "  action helper:\n"
        "    probeSlot = probeSlot + 1\n"
        "  action tick:\n"
        "    helper()\n"
        "  action userTap:\n"
        "    userSlot = userSlot + 1\n"
        "  after clock \"probe only writes probeSlot\":\n"
        "    only writes probeSlot\n"
        "  view:\n"
        "    button press=userTap testId=\"tap\":\n"
        "      text `${probeSlot}`\n";
    struct ast_file file = {};
    struct expanded expanded = {};
    struct syntax_error syntax = {};
    if (!parser_parse_source(slice_of(source), 0, &file, &syntax)
        || !inline_expand(&file, &expanded, &syntax))
        return false;

    struct property_program_footprints footprints = {};
    if (!properties_cert_compute_footprints(&file, &expanded, &footprints))
        return false;
    struct slice_list allowed = {};
    PUSH(&allowed, TEXT("probeSlot"));
    struct property_only_writes_result clean = properties_cert_check_only_writes(
        &footprints, (struct property_kind){.kind = PROPERTY_KIND_CLOCK}, (struct slice){},
        allowed);
    if (!clean.checked || clean.writes.count != 1
        || !slice_is(clean.writes.at[0], "probeSlot") || !clean.visited)
        return false;

    struct slice seeded = slice_replace(slice_of(source), TEXT("  action helper:\n"),
                                        TEXT("  action helper:\n    userSlot = 99\n"));
    struct ast_file bad_file = {};
    struct expanded bad_expanded = {};
    if (!parser_parse_source(seeded, 0, &bad_file, &syntax)
        || !inline_expand(&bad_file, &bad_expanded, &syntax)
        || !properties_cert_compute_footprints(&bad_file, &bad_expanded, &footprints))
        return false;
    struct property_only_writes_result bad = properties_cert_check_only_writes(
        &footprints, (struct property_kind){.kind = PROPERTY_KIND_CLOCK}, (struct slice){},
        allowed);
    return !bad.checked && slice_is(bad.offending_slot, "userSlot")
           && slice_contains(bad.reason, TEXT("helper"));
}

static bool session_verify_tests_footprints_and_certify_linear(void) {
    static const char source[] =
        "component StepCounter:\n"
        "  state count: number = 0\n"
        "  always \"count stays in range\":\n"
        "    expect count >= 0 && count <= 100\n"
        "  action increment:\n"
        "    if count < 100:\n"
        "      count = count + 1\n"
        "  view:\n"
        "    text \"counter\"\n";
    struct ast_file file = {};
    struct expanded expanded = {};
    struct syntax_error syntax = {};
    if (!parser_parse_source(slice_of(source), 0, &file, &syntax)
        || !inline_expand(&file, &expanded, &syntax) || !file.components.count
        || !file.components.at[0].properties.count)
        return false;

    struct property_cert_linear_session session = properties_cert_linear_session_new();
    struct property_cert_linear_verdict first = properties_cert_linear_certify(
        &session, &file.components.at[0], &file.components.at[0].properties.at[0],
        (struct slice_list){});
    if (first.kind != PROPERTY_CERT_LINEAR_CHECKED || !first.certificates.count)
        return false;
    for (uint32_t i = 0; i < first.certificates.count; i++) {
        struct property_certificate corrupt = first.certificates.at[i];
        corrupt.ir_digest = (struct slice){};
        struct property_cert_validated validated = {};
        struct slice error = {};
        if (properties_cert_validate(&corrupt, &validated, &error))
            return false;

        corrupt = first.certificates.at[i];
        if (corrupt.root.kind == PROPERTY_CERT_FARKAS) {
            if (!corrupt.root.farkas.count)
                return false;
            for (uint32_t j = 0; j < corrupt.root.farkas.count; j++)
                corrupt.root.farkas.at[j].weight = 0;
        } else if (corrupt.root.kind == PROPERTY_CERT_SAFE_ARITH) {
            if (!corrupt.root.safe_arith.checks.count)
                return false;
            corrupt.root.safe_arith.checks.at[0].out_hi = PROPERTY_CERT_SAFE_INT_MAX + 1;
        } else {
            continue;
        }
        error = (struct slice){};
        if (properties_cert_validate(&corrupt, &validated, &error))
            return false;
    }
    struct property_cert_linear_verdict cached = properties_cert_linear_certify(
        &session, &file.components.at[0], &file.components.at[0].properties.at[0],
        (struct slice_list){});
    if (cached.kind != PROPERTY_CERT_LINEAR_CHECKED || !cached.cached || cached.steps_used
        || cached.visited)
        return false;

    static const char unbounded[] =
        "component UnboundedCounter:\n"
        "  state count: number = 0\n"
        "  after \"inc\" \"strictly increases\":\n"
        "    expect count > old(count)\n"
        "  action inc:\n"
        "    count = count + 1\n"
        "  view:\n"
        "    text \"counter\"\n";
    struct ast_file unbounded_file = {};
    struct expanded unbounded_expanded = {};
    if (!parser_parse_source(slice_of(unbounded), 0, &unbounded_file, &syntax)
        || !inline_expand(&unbounded_file, &unbounded_expanded, &syntax))
        return false;
    struct property_cert_linear_verdict overflow = properties_cert_linear_certify_property(
        &unbounded_file.components.at[0], &unbounded_file.components.at[0].properties.at[0],
        (struct slice_list){});
    if (overflow.kind != PROPERTY_CERT_LINEAR_UNKNOWN
        || !slice_contains(overflow.reason, TEXT("2^53")))
        return false;

    static const char false_postcondition[] =
        "component FalseCounter:\n"
        "  state x: number = 0\n"
        "  always \"x stays nonpositive\":\n"
        "    expect x <= 0\n"
        "  action set:\n"
        "    x = 5\n"
        "  view:\n"
        "    text \"counter\"\n";
    struct ast_file false_file = {};
    struct expanded false_expanded = {};
    if (!parser_parse_source(slice_of(false_postcondition), 0, &false_file, &syntax)
        || !inline_expand(&false_file, &false_expanded, &syntax))
        return false;
    struct property_cert_linear_verdict false_verdict =
        properties_cert_linear_certify_property(
            &false_file.components.at[0], &false_file.components.at[0].properties.at[0],
            (struct slice_list){});
    return false_verdict.kind == PROPERTY_CERT_LINEAR_UNKNOWN;
}

static bool session_verify_tests_footprints_and_certify_requires(void) {
    static const char guarded[] =
        "component HelperOk:\n"
        "  state count = 0\n"
        "  action helper:\n"
        "    requires count < 10\n"
        "    count = count + 1\n"
        "  action safeStep:\n"
        "    if count < 10:\n"
        "      helper()\n"
        "  view:\n"
        "    text \"counter\"\n";
    struct ast_file file = {};
    struct syntax_error syntax = {};
    if (!parser_parse_source(slice_of(guarded), 0, &file, &syntax)
        || file.components.count == 0 || file.components.at[0].actions.count < 1)
        return false;
    const struct ast_component *component = &file.components.at[0];
    const struct ast_action *helper = &component->actions.at[0];
    if (!properties_cert_linear_requires_discharged(component, helper))
        return false;

    static const char unguarded[] =
        "component HelperBad:\n"
        "  state count = 0\n"
        "  action helper:\n"
        "    requires count < 10\n"
        "    count = count + 1\n"
        "  action unsafeStep:\n"
        "    helper()\n"
        "  view:\n"
        "    text \"counter\"\n";
    struct ast_file bad_file = {};
    if (!parser_parse_source(slice_of(unguarded), 0, &bad_file, &syntax)
        || !bad_file.components.count || !bad_file.components.at[0].actions.count)
        return false;
    return !properties_cert_linear_requires_discharged(
        &bad_file.components.at[0], &bad_file.components.at[0].actions.at[0]);
}

static bool session_verify_tests_footprints_and_certify_locality(void) {
    static const char source[] =
        "component CounterA:\n"
        "  state a = 0\n"
        "  action incA:\n"
        "    a = a < 3 ? a + 1 : 0\n"
        "  always \"a bounded\":\n"
        "    expect a >= 0 && a <= 3\n"
        "  view:\n"
        "    text \"a\"\n"
        "\n"
        "component CounterB:\n"
        "  state b = 0\n"
        "  action incB:\n"
        "    b = b < 3 ? b + 1 : 0\n"
        "  always \"b bounded\":\n"
        "    expect b >= 0 && b <= 3\n"
        "  view:\n"
        "    text \"b\"\n"
        "\n"
        "component App:\n"
        "  view:\n"
        "    column:\n"
        "      CounterA()\n"
        "      CounterB()\n";
    struct ast_file file = {};
    struct expanded expanded = {};
    struct syntax_error syntax = {};
    if (!parser_parse_source(slice_of(source), 0, &file, &syntax)
        || !inline_expand(&file, &expanded, &syntax)
        || file.components.count < 2 || !file.components.at[0].properties.count)
        return false;

    struct property_program_footprints footprints = {};
    if (!properties_cert_compute_footprints(&file, &expanded, &footprints))
        return false;
    struct slice_list local_reads = {};
    properties_cert_expr_read_slots(&file.components.at[0],
                                    &file.components.at[0].properties.at[0].lines.at[0].form.expr,
                                    &local_reads);
    struct property_locality local = properties_cert_check_locality(&footprints, local_reads);
    if (local.kind != PROPERTY_LOCALITY_COMPONENT || !slice_is(local.component, "CounterA"))
        return false;
    struct slice_list joint_reads = {};
    PUSH(&joint_reads, TEXT("a"));
    PUSH(&joint_reads, TEXT("b"));
    struct property_locality joint = properties_cert_check_locality(&footprints, joint_reads);
    return joint.kind == PROPERTY_LOCALITY_WHOLE_PROGRAM;
}

static bool session_verify_tests_footprints_and_certify_legacy_forms(void) {
    static const char source[] =
        "component Legacy:\n"
        "  state ready = false\n"
        "  state x: number = 0\n"
        "  state opt: option<number> = none\n"
        "  always \"ready latch\":\n"
        "    expect state ready stays true\n"
        "  always \"signed zero latch\":\n"
        "    expect state x stays 0\n"
        "  always \"option membership\":\n"
        "    expect state opt in none some\n"
        "  after \"step\" \"generalized\":\n"
        "    expect x > old(x)\n"
        "  view:\n"
        "    text \"legacy\"\n";
    struct ast_file file = {};
    struct syntax_error syntax = {};
    if (!parser_parse_source(slice_of(source), 0, &file, &syntax)
        || !file.components.count || file.components.at[0].properties.count != 4)
        return false;
    const struct property_decl *properties = file.components.at[0].properties.at;
    if (properties[0].lines.at[0].form.kind != PROPERTY_FORM_HOLD
        || properties[0].lines.at[0].form.hold.test.kind != PROPERTY_TEST_STAYS
        || properties[1].lines.at[0].form.kind != PROPERTY_FORM_HOLD
        || properties[1].lines.at[0].form.hold.test.kind != PROPERTY_TEST_STAYS
        || properties[1].lines.at[0].form.hold.test.stays.kind != PROPERTY_VALUE_NUMBER
        || properties[1].lines.at[0].form.hold.test.stays.number != 0.0
        || signbit(properties[1].lines.at[0].form.hold.test.stays.number)
        || properties[2].lines.at[0].form.kind != PROPERTY_FORM_HOLD
        || properties[2].lines.at[0].form.hold.test.kind != PROPERTY_TEST_IN
        || properties[3].lines.at[0].form.kind != PROPERTY_FORM_EXPR)
        return false;

    static const char bad_old[] =
        "component BadOld:\n"
        "  state count = 0\n"
        "  always \"old forbidden\":\n"
        "    expect count == old(count)\n"
        "  view:\n"
        "    text \"bad\"\n";
    struct ast_file rejected = {};
    return !parser_parse_source(slice_of(bad_old), 0, &rejected, &syntax)
           && slice_is(syntax.id, "syntax-property-old");
}

static bool session_verify_tests_footprints_and_certify_write(
    struct slice path, struct slice contents) {
    FILE *file = fopen(slice_c(path), "wb");
    if (!file)
        return false;
    bool wrote = fwrite(contents.at, 1, contents.length, file) == contents.length;
    return fclose(file) == 0 && wrote;
}

static bool session_verify_tests_footprints_and_certify_e2e(void) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-verify-footprint-certify-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;
    struct slice app = slice_of(root);
    struct slice app_path = path_join(app, TEXT("app.contract"));
    struct slice sidecar_path = path_join(app, TEXT("app.test.contract"));
    static const char counter[] =
        "component StepCounter:\n"
        "  state count: number = 0\n"
        "  always \"count stays in [0, 10]\":\n"
        "    expect count >= 0 && count <= 10\n"
        "  action inc:\n"
        "    if count < 10:\n"
        "      count = count + 1\n"
        "  action dec:\n"
        "    if count > 0:\n"
        "      count = count - 1\n"
        "  view:\n"
        "    column:\n"
        "      button press=inc testId=\"inc\"\n"
        "        text \"Inc\"\n"
        "      button press=dec testId=\"dec\"\n"
        "        text \"Dec\"\n"
        "      text `${count}`\n";
    static const char frames[] =
        "component SidecarDemo:\n"
        "  state count: number = 0\n"
        "  state nowMs: number = 0\n"
        "  action noop:\n"
        "    let _ = count\n"
        "  action tick:\n"
        "    nowMs = nowMs + 1\n"
        "  view:\n"
        "    column:\n"
        "      button press=noop\n"
        "        text \"Noop\"\n"
        "      button press=tick\n"
        "        text \"Tick\"\n";
    static const char sidecar[] =
        "after \"noop\" \"noop writes only none\":\n"
        "  writes none\n"
        "after \"tick\" \"tick writes only nowMs\":\n"
        "  only writes nowMs\n";
    struct cli_session_params params = {
        .cwd = app,
        .args = OBJECT({TEXT("depth"), json_u64(2)}, {TEXT("states"), json_u64(32)}),
    };
    bool ok = true;
    for (unsigned i = 0; i < 2; i++) {
        if (!session_verify_tests_footprints_and_certify_write(app_path, slice_of(i ? frames : counter))
            || (i && !session_verify_tests_footprints_and_certify_write(sidecar_path, slice_of(sidecar)))) {
            ok = false;
            break;
        }
        struct cli_outcome outcome = verify_fixture_run(&params);
        struct json properties = json_member(&outcome.result, TEXT("properties"));
        if (outcome.findings.count || properties.kind != JSON_ARRAY) {
            print_error(format("certification findings: {}\n", json_print(json_array(outcome.findings))));
            ok = false;
            continue;
        }
        bool checked_counter = false, checked_tick = false, checked_noop = false;
        EACH (property, properties.array) {
            struct json fact = json_member(property, TEXT("fact"));
            struct json verdict = json_member(property, TEXT("verdict"));
            struct json evidence = json_member(property, TEXT("evidence"));
            struct json walk = json_member(&evidence, TEXT("walk"));
            struct json validator = json_member(&walk, TEXT("validator"));
            if (fact.kind != JSON_STRING || verdict.kind != JSON_STRING || validator.kind != JSON_STRING
                || !slice_is(cli_session_member_text(&evidence, TEXT("kind")), "checked")
                || !slice_is(verdict.string, "held"))
                continue;
            checked_counter |= slice_is(fact.string, "count stays in [0, 10]")
                               && slice_is(validator.string, "contract-certify-validator");
            if (slice_is(validator.string, "contract-effect-footprint-frame")) {
                checked_noop |= slice_is(fact.string, "noop writes only none");
                checked_tick |= slice_is(fact.string, "tick writes only nowMs");
            }
        }
        ok &= i ? checked_tick && checked_noop : checked_counter;
    }
    struct file_error error = {};
    return directory_remove_all(app, &error) && ok;
}

static bool session_verify_tests_footprints_and_certify_e2e_false_replay(void) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-verify-joint-certify-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;
    struct slice app = slice_of(root);
    struct slice app_path = path_join(app, TEXT("app.contract"));
    static const char source[] =
        "component App:\n"
        "  state a: number = 0\n"
        "  state b: number = 0\n"
        "  always \"forbid (0, 1)\":\n"
        "    expect !(a == 0 && b == 1)\n"
        "  action bumpB:\n"
        "    b = b + 1\n"
        "  view:\n"
        "    column:\n"
        "      button press=bumpB testId=\"bump-b\"\n"
        "        text \"Bump B\"\n"
        "      text `${a}-${b}` testId=\"pair\"\n";
    bool ok = session_verify_tests_footprints_and_certify_write(app_path, slice_of(source));
    struct cli_session_params params = {
        .cwd = app,
        .args = OBJECT({TEXT("depth"), json_u64(1)}, {TEXT("states"), json_u64(32)}),
    };
    struct cli_outcome outcome = {};
    if (ok)
        outcome = verify_fixture_run(&params);
    struct json properties = json_member(&outcome.result, TEXT("properties"));
    bool replayed_false = false;
    if (properties.kind == JSON_ARRAY) {
        EACH (property, properties.array) {
            struct json fact = json_member(property, TEXT("fact"));
            struct json verdict = json_member(property, TEXT("verdict"));
            struct json witness = json_member(property, TEXT("counterexample"));
            struct json inputs = json_member(&witness, TEXT("inputs"));
            struct json checkpoint = json_member(&witness, TEXT("checkpoint"));
            replayed_false |= fact.kind == JSON_STRING && verdict.kind == JSON_STRING
                              && slice_contains(fact.string, TEXT("forbid (0, 1)"))
                              && slice_is(verdict.string, "false")
                              && witness.kind == JSON_OBJECT && inputs.kind == JSON_ARRAY
                              && inputs.array.count > 0 && checkpoint.kind == JSON_STRING;
        }
    }
    bool cleaned = unlink(slice_c(app_path)) == 0 && rmdir(slice_c(app)) == 0;
    return ok && replayed_false && cleaned;
}

static bool session_verify_tests_footprints_and_certify_typecheck_refusal(void) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-verify-certify-typecheck-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;
    struct slice app = slice_of(root);
    struct slice app_path = path_join(app, TEXT("app.contract"));
    static const char source[] =
        "component BadProperty:\n"
        "  state x = 0\n"
        "  always \"unknown slot\":\n"
        "    expect nonexistent > 0\n"
        "  view:\n"
        "    text `${x}`\n";
    bool wrote = session_verify_tests_footprints_and_certify_write(app_path, slice_of(source));
    struct cli_outcome outcome = {};
    if (wrote) {
        struct cli_session_params params = {.cwd = app, .args = json_object()};
        outcome = verify_fixture_run(&params);
    }
    bool refused = wrote && outcome.findings.count != 0;
    bool cleaned = unlink(slice_c(app_path)) == 0 && rmdir(slice_c(app)) == 0;
    return refused && cleaned;
}

static bool session_verify_tests_footprints_and_certify_negative_controls(void) {
    struct arena *arena = arena_begin();
    bool ok = true;
    static const struct {
        const char *expression;
        const char *reason;
    } unsupported[] = {
        {"a * b >= 0", "nonlinear"},
        {"a / 2 >= 0", "division"},
        {"sin(a) <= 1", "sin"},
        {"sum(xs) >= 0", "sum"},
    };
    for (size_t i = 0; ok && i < sizeof unsupported / sizeof unsupported[0]; i++) {
        struct slice source = format(
            "component BadOp:\n"
            "  state a: number = 1\n"
            "  state b: number = 2\n"
            "  always \"unsupported\":\n"
            "    expect {}\n"
            "  view:\n"
            "    text \"bad\"\n",
            slice_of(unsupported[i].expression));
        struct ast_file file = {};
        struct syntax_error syntax = {};
        if (!parser_parse_source(source, 0, &file, &syntax)
            || !file.components.count || !file.components.at[0].properties.count) {
            fprintf(stderr, "unsupported-operation case failed to parse: `%s`\n",
                    unsupported[i].expression);
            ok = false;
            break;
        }
        struct property_cert_linear_verdict verdict = properties_cert_linear_certify_property(
            &file.components.at[0], &file.components.at[0].properties.at[0],
            (struct slice_list){});
        ok = verdict.kind == PROPERTY_CERT_LINEAR_UNKNOWN
             && slice_contains(verdict.reason, slice_of(unsupported[i].reason));
        if (!ok)
            fprintf(stderr, "unsupported-operation case `%s` did not report `%s`\n",
                    unsupported[i].expression, unsupported[i].reason);
    }

    static const char *capture_predicates[] = {"capture_x <= capture_x",
                                               "capture_x == capture_x"};
    for (size_t i = 0; ok && i < sizeof capture_predicates / sizeof capture_predicates[0]; i++) {
        struct slice capture = format(
            "component CaptureCheck:\n"
            "  state out: number = 0\n"
            "  after \"run\" \"capture reflexivity\":\n"
            "    expect {}\n"
            "  action run(capture_x: number):\n"
            "    out = 1\n"
            "  view:\n"
            "    text `${{out}}`\n",
            slice_of(capture_predicates[i]));
        struct ast_file capture_file = {};
        struct syntax_error syntax = {};
        if (!parser_parse_source(capture, 0, &capture_file, &syntax)
            || !capture_file.components.count
            || !capture_file.components.at[0].properties.count) {
            fprintf(stderr, "capture negative control parse failed for `%s`\n",
                    capture_predicates[i]);
            ok = false;
            break;
        }
        struct slice_list captures = {};
        PUSH(&captures, TEXT("capture_x"));
        struct property_cert_linear_verdict verdict = properties_cert_linear_certify_property(
            &capture_file.components.at[0], &capture_file.components.at[0].properties.at[0],
            captures);
        ok = verdict.kind == PROPERTY_CERT_LINEAR_UNKNOWN
             && (slice_contains(verdict.reason, TEXT("finiteness"))
                 || slice_contains(verdict.reason, TEXT("NaN")));
        if (!ok)
            fprintf(stderr, "capture negative control failed for `%s`: %.*s\n",
                    capture_predicates[i], (int)verdict.reason.length, verdict.reason.at);
    }
    arena_end(arena);
    return ok;
}

static bool session_verify_tests_footprints_and_certify_boolean_negation_case(
    const char *initial, const char *expression, bool should_hold) {
    struct arena *arena = arena_begin();
    struct slice source = format(
        "component BoolCase:\n"
        "  state flag = {}\n"
        "  always \"boolean polarity\":\n"
        "    expect {}\n"
        "  view:\n"
        "    text \"boolean\"\n",
        slice_of(initial), slice_of(expression));
    struct ast_file file = {};
    struct syntax_error syntax = {};
    if (!parser_parse_source(source, 0, &file, &syntax)
        || !file.components.count || !file.components.at[0].properties.count) {
        arena_end(arena);
        return false;
    }
    struct property_cert_linear_verdict verdict = properties_cert_linear_certify_property(
        &file.components.at[0], &file.components.at[0].properties.at[0], (struct slice_list){});
    bool ok = should_hold ? verdict.kind == PROPERTY_CERT_LINEAR_CHECKED
                          : verdict.kind == PROPERTY_CERT_LINEAR_UNKNOWN;
    if (ok && should_hold) {
        ok = verdict.certificates.count != 0;
        for (uint32_t i = 0; ok && i < verdict.certificates.count; i++) {
            struct property_cert_validated validated = {};
            struct slice error = {};
            ok = properties_cert_validate(&verdict.certificates.at[i], &validated, &error);
        }
    }
    arena_end(arena);
    return ok;
}

static bool session_verify_tests_footprints_and_certify_boolean_negation(void) {
    // Constants and variable polarity all go through the production linear producer and
    // independent certificate validator. Mismatched polarity is a fail-closed control.
    return session_verify_tests_footprints_and_certify_boolean_negation_case(
               "false", "!false", true)
           && session_verify_tests_footprints_and_certify_boolean_negation_case(
               "true", "!true", false)
           && session_verify_tests_footprints_and_certify_boolean_negation_case(
               "true", "!!flag", true)
           && session_verify_tests_footprints_and_certify_boolean_negation_case(
               "false", "!flag", true)
           && session_verify_tests_footprints_and_certify_boolean_negation_case(
               "false", "!!flag", false)
           && session_verify_tests_footprints_and_certify_boolean_negation_case(
               "true", "!flag", false);
}

static bool session_verify_tests_footprints_and_certify_boolean_comparison_case(
    const char *expression, bool should_hold) {
    struct arena *arena = arena_begin();
    struct slice source = format(
        "component BooleanComparison:\n"
        "  always \"constant comparison\":\n"
        "    expect {}\n"
        "  view:\n"
        "    text \"boolean\"\n",
        slice_of(expression));
    struct ast_file file = {};
    struct syntax_error syntax = {};
    if (!parser_parse_source(source, 0, &file, &syntax)
        || !file.components.count || !file.components.at[0].properties.count) {
        arena_end(arena);
        return false;
    }
    struct property_cert_linear_verdict verdict = properties_cert_linear_certify_property(
        &file.components.at[0], &file.components.at[0].properties.at[0], (struct slice_list){});
    bool ok = should_hold ? verdict.kind == PROPERTY_CERT_LINEAR_CHECKED
                          : verdict.kind == PROPERTY_CERT_LINEAR_UNKNOWN;
    for (uint32_t i = 0; ok && should_hold && i < verdict.certificates.count; i++) {
        struct property_cert_validated validated = {};
        struct slice error = {};
        ok = properties_cert_validate(&verdict.certificates.at[i], &validated, &error);
    }
    arena_end(arena);
    return ok && (!should_hold || verdict.certificates.count != 0);
}

static bool session_verify_tests_footprints_and_certify_boolean_constant_comparisons(void) {
    static const struct {
        const char *expression;
        bool should_hold;
    } cases[] = {
        {"true == true", true},
        {"false == false", true},
        {"true != false", true},
        {"false != true", true},
        {"true == false", false},
        {"false == true", false},
        {"true != true", false},
        {"false != false", false},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++)
        if (!session_verify_tests_footprints_and_certify_boolean_comparison_case(
                cases[i].expression, cases[i].should_hold))
            return false;

    // A true branch must not leave a stale `$t = true` fact for a false constant equality.
    struct arena *arena = arena_begin();
    static const char false_after_true_branch[] =
        "component BooleanBranch:\n"
        "  state flag = false\n"
        "  always \"flag remains false\":\n"
        "    expect flag == false\n"
        "  action set:\n"
        "    if true:\n"
        "      flag = true\n"
        "  view:\n"
        "    text \"boolean\"\n";
    struct ast_file file = {};
    struct syntax_error syntax = {};
    bool ok = parser_parse_source(slice_of(false_after_true_branch), 0, &file, &syntax)
              && file.components.count && file.components.at[0].properties.count;
    if (ok) {
        struct property_cert_linear_verdict verdict = properties_cert_linear_certify_property(
            &file.components.at[0], &file.components.at[0].properties.at[0],
            (struct slice_list){});
        ok = verdict.kind == PROPERTY_CERT_LINEAR_UNKNOWN;
    }
    arena_end(arena);
    return ok;
}

static bool session_verify_tests_footprints_and_certify_prestate_parameter_collision_case(
    const char *action, bool should_hold) {
    struct arena *arena = arena_begin();
    struct slice source = format(
        "component ParameterCollision:\n"
        "  state x: number = 0\n"
        "  after \"set\" \"x does not decrease\":\n"
        "    expect x <= old(x)\n"
        "  action set{}:\n"
        "    x = {}\n"
        "  view:\n"
        "    text `${{x}}`\n",
        slice_of(action), slice_of(action[0] == '(' ? "pre_x" : "x"));
    struct ast_file file = {};
    struct syntax_error syntax = {};
    if (!parser_parse_source(source, 0, &file, &syntax)
        || !file.components.count || !file.components.at[0].properties.count) {
        arena_end(arena);
        return false;
    }
    struct property_cert_linear_verdict verdict = properties_cert_linear_certify_property(
        &file.components.at[0], &file.components.at[0].properties.at[0], (struct slice_list){});
    bool ok = should_hold ? verdict.kind == PROPERTY_CERT_LINEAR_CHECKED
                          : verdict.kind == PROPERTY_CERT_LINEAR_UNKNOWN;
    for (uint32_t i = 0; ok && should_hold && i < verdict.certificates.count; i++) {
        struct property_cert_validated validated = {};
        struct slice error = {};
        ok = properties_cert_validate(&verdict.certificates.at[i], &validated, &error);
    }
    arena_end(arena);
    return ok && (!should_hold || verdict.certificates.count != 0);
}

static bool session_verify_tests_footprints_and_certify_prestate_parameter_collision(void) {
    // A no-argument self-assignment preserves the pre-state and is certifiable. A parameter
    // named `pre_x` is independent input; sharing the prover's synthesized pre-state symbol
    // must not make this potentially increasing assignment certifiable.
    return session_verify_tests_footprints_and_certify_prestate_parameter_collision_case(
               "", true)
           && session_verify_tests_footprints_and_certify_prestate_parameter_collision_case(
               "(pre_x: number)", false);
}

static bool session_verify_tests_footprints_and_certify_prestate_integrality(void) {
    static const char source[] =
        "component FractionalWriter:\n"
        "  state x: number = 0\n"
        "  after \"check\" \"x is outside the integer gap\":\n"
        "    expect x <= 0 || x >= 1\n"
        "  action setFraction:\n"
        "    x = 0.5\n"
        "  action check:\n"
        "    x = x\n"
        "  view:\n"
        "    text `${x}`\n";
    struct arena *arena = arena_begin();
    struct ast_file file = {};
    struct syntax_error syntax = {};
    bool parsed = parser_parse_source(slice_of(source), 0, &file, &syntax)
                  && file.components.count && file.components.at[0].properties.count;
    struct property_cert_linear_verdict verdict = parsed
        ? properties_cert_linear_certify_property(
              &file.components.at[0], &file.components.at[0].properties.at[0], (struct slice_list){})
        : (struct property_cert_linear_verdict){.kind = PROPERTY_CERT_LINEAR_CHECKED};
    arena_end(arena);
    return parsed && verdict.kind == PROPERTY_CERT_LINEAR_UNKNOWN;
}

static bool session_verify_tests_footprints_and_certify_symbolic_comparisons(void) {
    static const struct {
        const char *initializer;
        const char *write;
        const char *goal;
        enum property_cert_linear_verdict_kind expected;
        const char *reason;
    } cases[] = {
        {"value: number = 0", "0 / 0", "value == value",
         PROPERTY_CERT_LINEAR_UNKNOWN, "could not certify"},
        {"value = 0", "0 / 0", "value == value",
         PROPERTY_CERT_LINEAR_UNKNOWN, "could not certify"},
        {"value: string = \"same\"", "\"different\"", "value < value",
         PROPERTY_CERT_LINEAR_UNKNOWN, "ordered symbolic comparison"},
        {"value: string = \"same\"", "\"different\"", "value == value",
         PROPERTY_CERT_LINEAR_CHECKED, ""},
    };
    struct arena *arena = arena_begin();
    bool ok = true;
    for (size_t i = 0; ok && i < sizeof cases / sizeof cases[0]; i++) {
        struct slice source = format(
            "component SymbolicComparison:\n"
            "  state {}\n"
            "  after \"check\" \"symbolic comparison\":\n"
            "    expect {}\n"
            "  action write:\n"
            "    value = {}\n"
            "  action check:\n"
            "    value = value\n"
            "  view:\n"
            "    text \"comparison\"\n",
            slice_of(cases[i].initializer), slice_of(cases[i].goal), slice_of(cases[i].write));
        struct ast_file file = {};
        struct syntax_error syntax = {};
        if (!parser_parse_source(source, 0, &file, &syntax)
            || !file.components.count || !file.components.at[0].properties.count) {
            ok = false;
            break;
        }
        struct ast_component *component = &file.components.at[0];
        struct property_decl *property = &component->properties.at[0];
        if (component->actions.count != 2 || property->lines.count != 1) {
            ok = false;
            break;
        }
        struct property_cert_linear_verdict verdict =
            properties_cert_linear_certify_property(component, property, (struct slice_list){});
        ok = verdict.kind == cases[i].expected;
        if (ok && cases[i].reason[0])
            ok = slice_contains(verdict.reason, slice_of(cases[i].reason));
        if (ok && verdict.kind == PROPERTY_CERT_LINEAR_CHECKED)
            ok = verdict.certificates.count != 0;
        for (uint32_t j = 0; ok && j < verdict.certificates.count; j++) {
            struct property_cert_validated validated = {};
            struct slice error = {};
            ok = properties_cert_validate(&verdict.certificates.at[j], &validated, &error);
        }
    }
    arena_end(arena);
    return ok;
}

static struct slice session_verify_tests_footprints_and_certify_repeated_expectations(
    struct slice name, uint32_t count) {
    struct builder expectations = {};
    for (uint32_t i = 0; i < count; i++)
        put_format(&expectations, "    expect count >= 0 && count <= {}\n", 100 + i);
    return format(
        "component {}:\n"
        "  state count: number = 0\n"
        "  always \"bounded\":\n"
        "{}"
        "  action inc:\n"
        "    if count < 100:\n"
        "      count = count + 1\n"
        "  view:\n"
        "    text \"counter\"\n",
        name, built(&expectations));
}

static bool session_verify_tests_footprints_and_certify_w10(void) {
    struct arena *arena = arena_begin();
    struct slice small_source =
        session_verify_tests_footprints_and_certify_repeated_expectations(TEXT("Small"), 8);
    struct slice large_source =
        session_verify_tests_footprints_and_certify_repeated_expectations(TEXT("Large"), 64);
    struct ast_file small_file = {}, large_file = {};
    struct syntax_error syntax = {};
    struct expanded small_expanded = {}, large_expanded = {};
    bool ok = parser_parse_source(small_source, 0, &small_file, &syntax)
              && inline_expand(&small_file, &small_expanded, &syntax)
              && parser_parse_source(large_source, 0, &large_file, &syntax)
              && inline_expand(&large_file, &large_expanded, &syntax);
    if (!ok || !small_file.components.count || !large_file.components.count
        || !small_file.components.at[0].properties.count
        || !large_file.components.at[0].properties.count) {
        arena_end(arena);
        return false;
    }
    struct property_cert_linear_session session = properties_cert_linear_session_new();
    struct property_cert_linear_verdict small = properties_cert_linear_certify(
        &session, &small_file.components.at[0], &small_file.components.at[0].properties.at[0],
        (struct slice_list){});
    struct property_cert_linear_verdict large = properties_cert_linear_certify(
        &session, &large_file.components.at[0], &large_file.components.at[0].properties.at[0],
        (struct slice_list){});
    ok = small.kind == PROPERTY_CERT_LINEAR_CHECKED
         && large.kind == PROPERTY_CERT_LINEAR_CHECKED
         && large.visited <= small.visited * 10 + 64;
    struct property_cert_linear_verdict cached = properties_cert_linear_certify(
        &session, &small_file.components.at[0], &small_file.components.at[0].properties.at[0],
        (struct slice_list){});
    ok = ok && cached.kind == PROPERTY_CERT_LINEAR_CHECKED && cached.cached
         && cached.steps_used == 0 && cached.visited == 0;
    arena_end(arena);
    return ok;
}

static bool session_verify_tests_footprints_and_certify_q7_measurement(void) {
    // Match the Q7 pre-certifier classification over the four real app ASTs.
    static const struct {
        const char *app;
        const char *property;
        bool walk_exhausted;
    } population[] = {
        {"hello", "always \"hello boots\":\n  expect true\n", true},
        {"notes", "always \"draft valid\":\n  expect isOpen || !isOpen\n", true},
        {"notes", "always \"openId requires note\":\n  expect !isOpen || top(nav).name == \"note\"\n", true},
        {"notes", "after \"edit\" \"edit writes only draft\":\n  only writes draft\n", false},
        {"notes", "after \"home\" \"home writes only nav\":\n  only writes nav\n", false},
        {"notes", "after \"edit\" \"edit preserves isOpen\":\n  expect isOpen == old(isOpen)\n", false},
        {"caltrain", "after \"chooseScheme\" \"chooseScheme writes none\":\n  writes none\n", false},
        {"caltrain", "after clock \"clock writes only alertStarted following nowMs\":\n  only writes alertStarted following nowMs\n", false},
        {"caltrain", "always \"trainDelay non-negative\":\n  expect trainDelay >= 0\n", false},
        {"caltrain", "always \"deckLoads non-negative\":\n  expect deckLoads >= 0\n", false},
        {"caltrain", "always \"nowMs at least seededEpoch\":\n  expect nowMs >= seededEpoch\n", false},
        {"caltrain", "after \"toggleDeck\" \"toggleDeck flips deck\":\n  expect deck == !old(deck)\n", false},
        {"caltrain", "after \"focusSearch\" \"focusSearch sets true\":\n  expect searchFocused == true\n", false},
        {"caltrain", "after \"blurSearch\" \"blurSearch sets false\":\n  expect searchFocused == false\n", false},
        {"caltrain", "after \"endTracking\" \"endTracking clears delay\":\n  expect trainDelay == 0 || trackedId == \"\"\n", false},
        {"caltrain", "always \"canFollow implies empty trackedId\":\n  expect !canFollow || trackedId == \"\"\n", false},
        {"navigation-forms", "after \"toggle\" \"toggle writes only preference\":\n  only writes preference\n", false},
        {"navigation-forms", "after \"toggle\" \"toggle flips preference\":\n  expect preference == !old(preference)\n", false},
        {"navigation-forms", "always \"saveOf non-negative\":\n  expect saveOf >= 0\n", false},
        {"navigation-forms", "after \"resetItems\" \"resetItems zeroes saveOf\":\n  expect saveOf == 0\n", false},
        {"navigation-forms", "after \"editTitle\" \"editTitle preserves saveOf\":\n  expect saveOf == old(saveOf)\n", false},
        {"navigation-forms", "after \"editQuantity\" \"editQuantity preserves preference\":\n  expect preference == old(preference)\n", false},
        {"navigation-forms", "always \"canSave implies valid amount\":\n  expect !canSave || amount >= 0\n", false},
    };
    struct arena *arena = arena_begin();
    size_t checked = 0, exhaustive = 0, unknown = 0;
    const size_t false_count = 0;
    struct {
        struct slice name;
        struct ast_file file;
        struct expanded expanded;
        struct property_program_footprints footprints;
    } apps[4] = {};
    static const char *app_names[] = {"hello", "notes", "caltrain", "navigation-forms"};
    for (size_t i = 0; i < sizeof apps / sizeof apps[0]; i++) {
        apps[i].name = slice_of(app_names[i]);
        struct slice app_root = path_join(cli_cwd(), format("apps/{}", apps[i].name));
        struct slice entry = path_join(app_root, TEXT("app.contract"));
        struct slice source = {};
        struct file_error read_error = {};
        if (!file_read_text(entry, &source, &read_error)) {
            fprintf(stderr, "Q7 load failed for app %s: could not read app.contract\n",
                    app_names[i]);
            arena_end(arena);
            return false;
        }
        struct ast_file_sources_sources_pair loaded = {};
        struct compile_error_list load_errors = {};
        if (!sources_load(entry, source, app_root, &loaded, &load_errors)) {
            fprintf(stderr, "Q7 load failed for app %s: sources_load rejected app.contract\n",
                    app_names[i]);
            arena_end(arena);
            return false;
        }
        struct expanded_syntax_error_list_pair expansion =
            inline_expand_checked_for_verification(&loaded.first);
        if (expansion.second.count) {
            fprintf(stderr, "Q7 load failed for app %s: inline expansion reported %u errors\n",
                    app_names[i], expansion.second.count);
            arena_end(arena);
            return false;
        }
        apps[i].file = loaded.first;
        apps[i].expanded = expansion.first;
        if (!properties_cert_compute_footprints(&apps[i].file, &apps[i].expanded,
                                                &apps[i].footprints)) {
            fprintf(stderr, "Q7 footprint computation failed for app %s\n", app_names[i]);
            arena_end(arena);
            return false;
        }
    }
    for (size_t i = 0; i < sizeof population / sizeof population[0]; i++) {
        struct slice app_name = slice_of(population[i].app);
        struct ast_file *file = nullptr;
        struct property_program_footprints *footprints = nullptr;
        for (size_t j = 0; j < sizeof apps / sizeof apps[0]; j++)
            if (slice_is(apps[j].name, population[i].app)) {
                file = &apps[j].file;
                footprints = &apps[j].footprints;
                break;
            }
        if (!file || !footprints) {
            fprintf(stderr, "Q7 case %zu (%s) has no loaded app\n", i, population[i].app);
            arena_end(arena);
            return false;
        }
        struct slice component_name = slice_is(app_name, "hello") ? TEXT("Hello")
                                      : slice_is(app_name, "notes") ? TEXT("Notes")
                                      : slice_is(app_name, "caltrain") ? TEXT("Caltrain")
                                                                        : TEXT("Inventory");
        bool component_found = false;
        EACH(candidate, file->components)
            if (slice_equal(candidate->name, component_name)) component_found = true;
        if (!component_found) {
            fprintf(stderr, "Q7 case %zu (%s) component %.*s is missing\n", i,
                    population[i].app, (int)component_name.length, component_name.at);
            arena_end(arena);
            return false;
        }
        struct slice property_source = slice_of(population[i].property);
        struct ast_file property_file = {};
        struct syntax_error syntax = {};
        if (!parser_parse_source(property_source, 0, &property_file, &syntax)
            || property_file.properties.count != 1
            || !property_file.properties.at[0].lines.count) {
            fprintf(stderr, "Q7 case %zu (%s) property parse failed: %s\n", i,
                    population[i].app, population[i].property);
            arena_end(arena);
            return false;
        }
        struct property_decl property = property_file.properties.at[0];
        if (property.lines.at[0].form.kind == PROPERTY_FORM_ONLY_WRITES) {
            struct slice action = property.kind.kind == PROPERTY_KIND_AFTER ? property.kind.after
                                                                             : (struct slice){};
            struct property_only_writes_result frame = properties_cert_check_only_writes(
                footprints, property.kind, action, property.lines.at[0].form.only_writes);
            if (frame.checked)
                checked++;
            else
                unknown++;
        } else if (property.lines.at[0].form.kind == PROPERTY_FORM_EXPR
                   && population[i].walk_exhausted) {
            exhaustive++;
        } else {
            unknown++;
        }
    }
    fprintf(stderr,
            "Q7 baseline across 4 in-tree apps (N=%zu): checked=%zu, exhaustive=%zu, "
            "false=%zu, unknown=%zu\n",
            sizeof population / sizeof population[0], checked, exhaustive, false_count, unknown);
    bool measured = checked + exhaustive + unknown + false_count
                        == sizeof population / sizeof population[0]
                    && unknown > checked + false_count
                    && unknown > checked + exhaustive + false_count;
    if (!measured)
        fprintf(stderr,
                "Q7 measurement failed: expected N=%zu and unknown to exceed checked+false "
                "and checked+exhaustive+false\n",
                sizeof population / sizeof population[0]);
    arena_end(arena);
    return measured;
}

bool verify_test_session_verify_tests_footprints_and_certify(void) {
    struct arena *arena = arena_begin();
    static const struct {
        const char *name;
        bool (*run)(void);
    } checks[] = {
        {"frames", session_verify_tests_footprints_and_certify_frames},
        {"linear", session_verify_tests_footprints_and_certify_linear},
        {"requires", session_verify_tests_footprints_and_certify_requires},
        {"locality", session_verify_tests_footprints_and_certify_locality},
        {"legacy forms", session_verify_tests_footprints_and_certify_legacy_forms},
        {"negative controls", session_verify_tests_footprints_and_certify_negative_controls},
        {"boolean negation", session_verify_tests_footprints_and_certify_boolean_negation},
        {"boolean constant comparisons",
         session_verify_tests_footprints_and_certify_boolean_constant_comparisons},
        {"prestate parameter collision",
         session_verify_tests_footprints_and_certify_prestate_parameter_collision},
        {"prestate integrality",
         session_verify_tests_footprints_and_certify_prestate_integrality},
        {"symbolic comparisons",
         session_verify_tests_footprints_and_certify_symbolic_comparisons},
        {"W10", session_verify_tests_footprints_and_certify_w10},
        {"end-to-end certification", session_verify_tests_footprints_and_certify_e2e},
        {"false replay", session_verify_tests_footprints_and_certify_e2e_false_replay},
        {"typecheck refusal",
         session_verify_tests_footprints_and_certify_typecheck_refusal},
    };
    bool ok = true;
    for (size_t i = 0; i < sizeof checks / sizeof checks[0]; i++) {
        if (!checks[i].run()) {
            fprintf(stderr, "footprints-and-certify failed: %s\n", checks[i].name);
            ok = false;
        }
    }
    arena_end(arena);
    return ok;
}

bool verify_test_session_verify_tests_footprints_and_certify_q7_measurement(void) {
    return session_verify_tests_footprints_and_certify_q7_measurement();
}
