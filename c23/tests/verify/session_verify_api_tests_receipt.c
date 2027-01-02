#include "session_verify_api_tests_receipt.h"
#include "../../compiler/selection/verify/api/lib.h"

static struct verify_api_walked session_verify_api_tests_receipt_walk(
    uint64_t cut, enum verify_api_merge merge) {
    struct slice_list roots = {};
    PUSH(&roots, TEXT("/"));
    return (struct verify_api_walked){
        .roots = roots,
        .depth = 2,
        .budget = 10,
        .states = 3,
        .deepest = 2,
        .events = 4,
        .cut = cut,
        .merge = merge,
        .elapsed_ms = 1,
    };
}

static struct verify_api_claim
session_verify_api_tests_receipt_unknown(enum verify_api_fact fact) {
    return verify_api_unknown_claim(fact, TEXT("an obligation"), TEXT(""));
}

static void session_verify_api_tests_receipt_unknown_all(struct verify_api_claim claims[7],
                                                          uint32_t first, uint32_t end) {
    for (uint32_t i = first; i < end; i++)
        claims[i] = session_verify_api_tests_receipt_unknown((enum verify_api_fact)i);
}

static bool session_verify_api_tests_receipt_exhaustive_evidence(void) {
    struct verify_api_walked walk =
        session_verify_api_tests_receipt_walk(0, VERIFY_API_MERGE_PATH);
    return verify_api_walk_evidence(&walk) == VERIFY_API_EXHAUSTIVE;
}

static bool session_verify_api_tests_receipt_cut_or_merged_evidence(void) {
    struct verify_api_walked walk =
        session_verify_api_tests_receipt_walk(1, VERIFY_API_MERGE_PATH);
    if (verify_api_walk_evidence(&walk) != VERIFY_API_TESTED)
        return false;
    walk = session_verify_api_tests_receipt_walk(0, VERIFY_API_MERGE_KEY);
    if (verify_api_walk_evidence(&walk) != VERIFY_API_TESTED)
        return false;
    walk = session_verify_api_tests_receipt_walk(0, VERIFY_API_MERGE_EXACT_STATE);
    if (verify_api_walk_evidence(&walk) != VERIFY_API_EXHAUSTIVE)
        return false;
    walk.cut = 1;
    if (verify_api_walk_evidence(&walk) != VERIFY_API_TESTED)
        return false;
    walk = session_verify_api_tests_receipt_walk(0, VERIFY_API_MERGE_EXACT_STATE);
    PUSH(&walk.exact_degraded, TEXT("opaque: seeded"));
    return verify_api_walk_evidence(&walk) == VERIFY_API_TESTED;
}

static bool session_verify_api_tests_receipt_counterexample_replay(void) {
    struct slice_list first_inputs = {}, same_inputs = {}, other_inputs = {};
    PUSH(&first_inputs, TEXT("open /"));
    PUSH(&same_inputs, TEXT("open /"));
    PUSH(&other_inputs, TEXT("open /"));
    struct verify_api_replayed replayed = {};
    struct slice error = {};
    if (!verify_api_replayed_observed(&first_inputs, TEXT("1.00"), same_inputs,
                                      TEXT("1.00"), TEXT("checkpoint"), &replayed, &error))
        return false;
    if (verify_api_replayed_observed(&first_inputs, TEXT("1.00"), other_inputs,
                                     TEXT("1.01"), TEXT("checkpoint"), &replayed, &error))
        return false;
    PUSH(&other_inputs, TEXT("extra input"));
    return !verify_api_replayed_observed(&first_inputs, TEXT("1.00"), other_inputs,
                                         TEXT("1.00"), TEXT("checkpoint"), &replayed, &error);
}

static bool session_verify_api_tests_receipt_fact_inventory(void) {
    struct verify_api_evidence evidence = verify_api_checked(TEXT("validator"));
    struct verify_api_claim all[7] = {};
    for (uint32_t i = 0; i < 7; i++)
        all[i] = verify_api_held((enum verify_api_fact)i, evidence, TEXT(""),
                                 (struct slice_list){});
    struct verify_api_validation valid = verify_api_receipt_make(
        TEXT("app"), VERIFY_API_HOSTLESS, (struct slice_list){}, all, 7,
        nullptr, 0, nullptr, 0);
    if (!valid.ok)
        return false;
    struct verify_api_validation missing = verify_api_receipt_make(
        TEXT("app"), VERIFY_API_HOSTLESS, (struct slice_list){}, all + 1, 6,
        nullptr, 0, nullptr, 0);
    if (missing.ok || !slice_contains(missing.error, TEXT("0 claims of `no-runtime-error`")))
        return false;
    struct verify_api_claim twice[8] = {};
    for (uint32_t i = 0; i < 7; i++)
        twice[i] = all[i];
    twice[7] = all[VERIFY_API_CONTROLS];
    struct verify_api_validation duplicate = verify_api_receipt_make(
        TEXT("app"), VERIFY_API_HOSTLESS, (struct slice_list){}, twice, 8,
        nullptr, 0, nullptr, 0);
    return !duplicate.ok && slice_contains(duplicate.error, TEXT("2 claims of `controls`"));
}

static bool session_verify_api_tests_receipt_false_claim(void) {
    struct verify_api_walked walk =
        session_verify_api_tests_receipt_walk(0, VERIFY_API_MERGE_KEY);
    struct verify_api_evidence evidence = verify_api_walked_evidence(walk);
    struct slice_list inputs = {};
    PUSH(&inputs, TEXT("open /"));
    struct verify_api_replayed replayed = {
        .inputs = inputs,
        .checkpoint = TEXT("1.00"),
    };
    struct verify_api_claim claims[7] = {};
    session_verify_api_tests_receipt_unknown_all(claims, 0, 4);
    claims[VERIFY_API_CONTROLS] = verify_api_refuted(
        VERIFY_API_CONTROLS, evidence, replayed, TEXT("x"), (struct slice_list){});
    session_verify_api_tests_receipt_unknown_all(claims, 5, 7);
    struct verify_api_validation result = verify_api_receipt_make(
        TEXT("app"), VERIFY_API_HOSTLESS, (struct slice_list){}, claims, 7,
        nullptr, 0, nullptr, 0);
    if (!result.ok || result.receipt.execution != VERIFY_API_FAILED
        || result.receipt.coverage != VERIFY_API_INCOMPLETE
        || !slice_equal(result.receipt.verdict,
                        TEXT("not verified, incomplete (hostless): 0 held, 1 false, 6 unknown")))
        return false;
    return slice_contains(verify_api_receipt_text(&result.receipt),
                          TEXT("controls: false, tested ("));
}

static bool session_verify_api_tests_receipt_execution_coverage(void) {
    struct verify_api_evidence evidence = verify_api_walked_evidence(
        session_verify_api_tests_receipt_walk(0, VERIFY_API_MERGE_PATH));
    struct verify_api_claim held[7] = {};
    for (uint32_t i = 0; i < 7; i++)
        held[i] = verify_api_held((enum verify_api_fact)i, evidence, TEXT(""),
                                  (struct slice_list){});
    struct verify_api_validation complete = verify_api_receipt_make(
        TEXT("app"), VERIFY_API_HOSTLESS, (struct slice_list){}, held, 7,
        nullptr, 0, nullptr, 0);
    if (!complete.ok || complete.receipt.execution != VERIFY_API_ZERO_DEFECTS
        || complete.receipt.coverage != VERIFY_API_COMPLETE
        || !slice_equal(complete.receipt.verdict,
                        TEXT("verified (hostless): 7 held, 0 false, 0 unknown")))
        return false;

    struct verify_api_claim with_unknown[7] = {};
    for (uint32_t i = 0; i < 7; i++)
        with_unknown[i] = held[i];
    with_unknown[0] = session_verify_api_tests_receipt_unknown(VERIFY_API_NO_RUNTIME_ERROR);
    struct verify_api_validation incomplete = verify_api_receipt_make(
        TEXT("app"), VERIFY_API_HOSTLESS, (struct slice_list){}, with_unknown, 7,
        nullptr, 0, nullptr, 0);
    if (!incomplete.ok || incomplete.receipt.execution != VERIFY_API_ZERO_DEFECTS
        || incomplete.receipt.coverage != VERIFY_API_INCOMPLETE
        || !slice_equal(incomplete.receipt.verdict,
                        TEXT("incomplete (hostless): 6 held, 0 false, 1 unknown")))
        return false;

    struct slice_list inputs = {};
    PUSH(&inputs, TEXT("open /"));
    struct verify_api_replayed replayed = {.inputs = inputs, .checkpoint = TEXT("1.00")};
    held[0] = verify_api_refuted(VERIFY_API_NO_RUNTIME_ERROR, evidence, replayed,
                                TEXT("bug"), (struct slice_list){});
    struct verify_api_validation failed = verify_api_receipt_make(
        TEXT("app"), VERIFY_API_HOSTLESS, (struct slice_list){}, held, 7,
        nullptr, 0, nullptr, 0);
    return failed.ok && failed.receipt.execution == VERIFY_API_FAILED
           && failed.receipt.coverage == VERIFY_API_COMPLETE
           && slice_equal(failed.receipt.verdict,
                          TEXT("not verified (hostless): 6 held, 1 false, 0 unknown"));
}

static bool session_verify_api_tests_receipt_not_proven_limit(void) {
    struct verify_api_evidence evidence = verify_api_walked_evidence(
        session_verify_api_tests_receipt_walk(0, VERIFY_API_MERGE_PATH));
    struct verify_api_claim claims[7] = {};
    for (uint32_t i = 0; i < 7; i++)
        claims[i] = verify_api_held((enum verify_api_fact)i, evidence, TEXT(""),
                                    (struct slice_list){});
    claims[VERIFY_API_NO_RUNTIME_ERROR] =
        verify_api_held(VERIFY_API_NO_RUNTIME_ERROR, evidence, TEXT(""), (struct slice_list){});
    claims[VERIFY_API_TERMINATION] =
        verify_api_not_proven(VERIFY_API_TERMINATION, TEXT("An `outlet` keeps every visit."),
                              TEXT("Bounded the rest."));
    struct verify_api_validation validation = verify_api_receipt_make(
        TEXT("app"), VERIFY_API_HOSTLESS, (struct slice_list){}, claims, 7,
        nullptr, 0, nullptr, 0);
    if (!validation.ok || !slice_equal(validation.receipt.verdict,
            TEXT("verified (hostless): 6 held, 0 false, 0 unknown, 1 not proven")))
        return false;
    struct slice text = verify_api_receipt_text(&validation.receipt);
    if (!slice_contains(text, TEXT("termination: not proven; An `outlet` keeps every visit.; Bounded the rest."))
        || validation.receipt.claims[VERIFY_API_TERMINATION].outcome.verdict != VERIFY_API_NOT_PROVEN)
        return false;

    claims[VERIFY_API_NO_RUNTIME_ERROR] =
        session_verify_api_tests_receipt_unknown(VERIFY_API_NO_RUNTIME_ERROR);
    struct verify_api_validation open = verify_api_receipt_make(
        TEXT("app"), VERIFY_API_HOSTLESS, (struct slice_list){}, claims, 7,
        nullptr, 0, nullptr, 0);
    return open.ok && !slice_equal(open.receipt.verdict,
                                    TEXT("verified (hostless): 6 held, 0 false, 0 unknown, 1 not proven"))
           && slice_equal(open.receipt.verdict,
                          TEXT("incomplete (hostless): 5 held, 0 false, 1 unknown, 1 not proven"));
}

bool verify_test_session_verify_api_tests_receipt(void) {
    return session_verify_api_tests_receipt_exhaustive_evidence()
           && session_verify_api_tests_receipt_cut_or_merged_evidence()
           && session_verify_api_tests_receipt_counterexample_replay()
           && session_verify_api_tests_receipt_fact_inventory()
           && session_verify_api_tests_receipt_false_claim()
           && session_verify_api_tests_receipt_execution_coverage()
           && session_verify_api_tests_receipt_not_proven_limit();
}
