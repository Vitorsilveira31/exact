// session/verify/src/served.rs: serve a walk and convert its receipt findings.
//
// Include after verify/lib.c in the verifier translation unit. The walk,
// receipt, and diagnostic IDs are private to that unit. The session worker
// owns child isolation and applies request settings through the child envp.
#include "served.h"

static struct slice served_claim_text(const struct json *claim, struct slice key) {
    const struct json *value = claim ? json_get(claim, key) : nullptr;
    return value && value->kind == JSON_STRING ? value->string : (struct slice){};
}

static struct json served_explained(const struct id *id, struct slice message) {
    struct json finding = cli_diagnostic_new(id, message);
    cli_diagnostic_add_fix(
        &finding,
        cli_fix_command(format("Read the rule for {}", id->name), APPLICABILITY_NONE,
                        TEXTS(TEXT("exact"), TEXT("explain"), id->name)));
    return finding;
}

static uint64_t served_claim_findings(const struct json *claims, struct cli_outcome *out,
                                      struct slice_list *unknown) {
    if (!claims || claims->kind != JSON_ARRAY)
        return 0;
    uint64_t unknown_count = 0;
    EACH (claim, claims->array) {
        struct slice verdict = served_claim_text(claim, TEXT("verdict"));
        if (slice_equal(verdict, TEXT("unknown"))) {
            unknown_count++;
            struct slice fact = served_claim_text(claim, TEXT("fact"));
            const struct json *obligation_json = json_get(claim, TEXT("obligation"));
            struct slice obligation = obligation_json && obligation_json->kind == JSON_STRING
                                          ? obligation_json->string
                                          : TEXT("open obligation");
            uint32_t first_line = slice_find(obligation, TEXT("\n"), 0);
            struct slice first = first_line == NONE ? obligation : slice_to(obligation, first_line);
            uint64_t lines = obligation.length ? 1 : 0;
            for (uint32_t i = 0; i < obligation.length; i++)
                if (obligation.at[i] == '\n' && i + 1 < obligation.length)
                    lines++;
            uint64_t more = lines > 0 ? lines - 1 : 0;
            PUSH(unknown, more
                             ? format("{}: {} ({} more)", fact, first, more)
                             : format("{}: {}", fact, obligation));
            continue;
        }
        if (!slice_equal(verdict, TEXT("false")))
            continue;

        struct slice fact = served_claim_text(claim, TEXT("fact"));
        struct slice detail = served_claim_text(claim, TEXT("detail"));
        const struct json *counterexample = json_get(claim, TEXT("counterexample"));
        const struct json *inputs =
            counterexample ? json_get(counterexample, TEXT("inputs")) : nullptr;
        struct slice_list path = {};
        if (inputs && inputs->kind == JSON_ARRAY)
            EACH (input, inputs->array)
                if (input->kind == JSON_STRING)
                    PUSH(&path, input->string);
        struct slice checkpoint =
            served_claim_text(counterexample, TEXT("checkpoint"));
        struct json finding = served_explained(
            &VERIFY_FALSE,
            format("{} does not hold: {}", fact, detail));
        json_set(&finding, TEXT("lost"),
                 json_text(TEXT("The app is not verified, hostless.")));
        json_set(&finding, TEXT("actual"),
                 json_text(format("{} -> checkpoint {}", verify_join_slices(&path, TEXT("; ")),
                                  checkpoint)));
        PUSH(&out->findings, finding);
    }
    return unknown_count;
}

static void served_receipt_findings(struct cli_outcome *out) {
    const struct json *claims = json_get(&out->result, TEXT("claims"));
    const struct json *properties = json_get(&out->result, TEXT("properties"));
    struct slice_list unknown = {};
    uint64_t unknown_count = served_claim_findings(claims, out, &unknown);
    unknown_count += served_claim_findings(properties, out, &unknown);

    struct slice coverage = served_claim_text(&out->result, TEXT("coverage"));
    if (!slice_equal(coverage, TEXT("incomplete")))
        return;

    struct json finding = served_explained(
        &VERIFY_INCOMPLETE,
        format("verification coverage is incomplete ({} unknown)", unknown_count));
    json_set(&finding, TEXT("lost"),
             json_text(TEXT("The app is not verified until all open obligations are decided.")));
    json_set(&finding, TEXT("actual"), json_text(verify_join_slices(&unknown, TEXT("; "))));
    PUSH(&out->findings, finding);
}

bool verify_run_hostless_cancellable_with_options(
    struct slice app, const struct json *args, const struct verify_run_options *options,
    struct cli_outcome *out, void *token) {
    *out = (struct cli_outcome){};
    struct verify_app cancellation = {.token = token};
    if (verify_cancelled(&cancellation))
        return true;

    *out = verify_lib_run_with_prepared(app, args, token, options, nullptr);
    if (verify_cancelled(&cancellation)) {
        *out = (struct cli_outcome){};
        return true;
    }
    if (out->result.kind == JSON_OBJECT)
        served_receipt_findings(out);
    return true;
}

bool verify_run_hostless_cancellable(struct slice app, const struct json *args,
                                     struct cli_outcome *out, void *token) {
    return verify_run_hostless_cancellable_with_options(app, args, nullptr, out, token);
}

bool verify_run_hostless(struct slice app, const struct json *args,
                         struct cli_outcome *out) {
    return verify_run_hostless_cancellable(app, args, out, nullptr);
}
