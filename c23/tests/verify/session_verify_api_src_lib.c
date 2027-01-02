// session/verify/api/src/lib.rs
#include "session_verify_api_src_lib.h"

static struct verify_api_walked verify_session_verify_api_src_lib_walked(void) {
    struct slice_list roots = {};
    PUSH(&roots, TEXT("/"));
    return (struct verify_api_walked){
        .roots = roots,
        .depth = 8,
        .budget = 100,
        .states = 2,
        .deepest = 1,
        .events = 2,
        .cut = 0,
        .merge = VERIFY_API_MERGE_PATH,
        .elapsed_ms = 1,
    };
}

static void verify_session_verify_api_src_lib_all_held(struct verify_api_claim claims[7]) {
    struct verify_api_evidence evidence =
        verify_api_walked_evidence(verify_session_verify_api_src_lib_walked());
    for (uint32_t i = 0; i < 7; i++)
        claims[i] = verify_api_held((enum verify_api_fact)i, evidence, TEXT("checked"),
                                    (struct slice_list){});
}

bool verify_test_session_verify_api_src_lib(void) {
    static const struct {
        enum verify_api_execution execution;
        enum verify_api_coverage coverage;
        struct slice prefix;
    } cases[] = {
        {VERIFY_API_ZERO_DEFECTS, VERIFY_API_COMPLETE, TEXT("verified ")},
        {VERIFY_API_ZERO_DEFECTS, VERIFY_API_INCOMPLETE, TEXT("incomplete ")},
        {VERIFY_API_FAILED, VERIFY_API_COMPLETE, TEXT("not verified ")},
        {VERIFY_API_FAILED, VERIFY_API_INCOMPLETE, TEXT("not verified, incomplete ")},
    };

    for (uint32_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        struct verify_api_claim claims[7] = {};
        verify_session_verify_api_src_lib_all_held(claims);

        if (cases[i].execution == VERIFY_API_FAILED) {
            struct verify_api_evidence evidence =
                verify_api_walked_evidence(verify_session_verify_api_src_lib_walked());
            struct slice_list inputs = {};
            PUSH(&inputs, TEXT("press a"));
            struct verify_api_replayed counterexample = {
                .inputs = inputs,
                .checkpoint = TEXT("cp1"),
            };
            claims[0] = verify_api_refuted(VERIFY_API_NO_RUNTIME_ERROR, evidence,
                                           counterexample, TEXT("checked"),
                                           (struct slice_list){});
        }
        if (cases[i].coverage == VERIFY_API_INCOMPLETE) {
            uint32_t index = cases[i].execution == VERIFY_API_FAILED ? 1 : 0;
            struct slice reason = cases[i].execution == VERIFY_API_FAILED
                                      ? TEXT("unbounded loop")
                                      : TEXT("fold runtime absent");
            claims[index] = verify_api_unknown_claim((enum verify_api_fact)index, reason,
                                                     TEXT("checked"));
        }

        struct verify_api_validation result = verify_api_receipt_make(
            TEXT("app"), VERIFY_API_HOSTLESS, (struct slice_list){}, claims, 7,
            nullptr, 0, nullptr, 0);
        struct slice remainder = {};
        bool prefix_matches =
            slice_strip_prefix(result.ok ? result.receipt.verdict : (struct slice){},
                               cases[i].prefix, &remainder);
        if (!result.ok || result.receipt.execution != cases[i].execution
            || result.receipt.coverage != cases[i].coverage
            || (result.receipt.execution == VERIFY_API_ZERO_DEFECTS
                && result.receipt.coverage == VERIFY_API_COMPLETE)
                   != slice_equal(cases[i].prefix, TEXT("verified "))
            || !prefix_matches)
            return false;
        if (slice_equal(cases[i].prefix, TEXT("incomplete "))
            && slice_contains(result.receipt.verdict, TEXT("verified")))
            return false;
    }
    return true;
}
