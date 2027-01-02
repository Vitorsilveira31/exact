#include "../../compiler/selection/verify/api/lib.h"

static bool api_src_scope_tests_missing_android_host(void) {
    struct verify_api_receipt receipt = verify_api_host_unavailable(
        TEXT("apps/notes"), VERIFY_API_ANDROID,
        TEXT("no booted Android emulator or attached ADB device"));
    return receipt.scope == VERIFY_API_ANDROID
           && receipt.execution == VERIFY_API_ZERO_DEFECTS
           && receipt.coverage == VERIFY_API_INCOMPLETE
           && slice_starts(receipt.verdict, TEXT("incomplete (android):"));
}

static bool api_src_scope_tests_warm_changed_scope(void) {
    struct slice_list roots = {}, varied = {}, fixed = {};
    PUSH(&roots, TEXT("/"));
    PUSH(&varied, TEXT("changed-states"));
    PUSH(&fixed, TEXT("default-prefs"));
    struct verify_api_walked walk = {
        .roots = roots,
        .depth = 4,
        .budget = 100,
        .states = 5,
        .deepest = 2,
        .events = 5,
        .cut = 0,
        .merge = VERIFY_API_MERGE_PATH,
        .varied = varied,
        .fixed = fixed,
        .elapsed_ms = 120,
    };
    struct verify_api_evidence evidence = verify_api_walked_evidence(walk);
    struct verify_api_claim claims[7] = {};
    for (uint32_t i = 0; i < 7; i++)
        claims[i] = verify_api_held((enum verify_api_fact)i, evidence, TEXT("ok"),
                                    (struct slice_list){});

    struct verify_api_deferred deferred[] = {
        {
            .scope = VERIFY_API_IOS,
            .check = TEXT("simulator-accessibility"),
            .reason = TEXT("deferred to exact verify --mobile"),
        },
        {
            .scope = VERIFY_API_ANDROID,
            .check = TEXT("talkback-accessibility"),
            .reason = TEXT("deferred to exact verify --mobile"),
        },
    };
    struct slice_list world = {};
    PUSH(&world, TEXT("changed-only"));
    struct verify_api_validation built = verify_api_receipt_make(
        TEXT("apps/shop"), VERIFY_API_WEB, world, claims, 7, nullptr, 0, deferred, 2);
    if (!built.ok)
        return false;
    struct verify_api_receipt receipt = built.receipt;
    return receipt.execution == VERIFY_API_ZERO_DEFECTS
           && receipt.coverage == VERIFY_API_COMPLETE
           && receipt.deferred_count == 2
           && slice_starts(receipt.verdict, TEXT("verified (web):"));
}

static bool api_src_scope_tests_game_lane(void) {
    struct verify_api_deferred deferred[] = {
        {
            .scope = VERIFY_API_GAME,
            .check = TEXT("physical-device-frame-pacing"),
            .reason = TEXT("async hourly device lane"),
        },
    };
    struct verify_api_game_arch_leg ok_legs[] = {
        {
            .arch = TEXT("aarch64-apple-darwin"),
            .digest = {.some = true, .value = TEXT("0xdeadbeef")},
        },
        {
            .arch = TEXT("x86_64-apple-darwin"),
            .digest = {.some = true, .value = TEXT("0xdeadbeef")},
        },
        {
            .arch = TEXT("wasm32-unknown-unknown"),
            .digest = {.some = true, .value = TEXT("0xdeadbeef")},
        },
    };
    struct verify_api_receipt ok = verify_api_for_game_lane(
        TEXT("apps/chronobounce"), TEXT("0xdeadbeef"), ok_legs, 3, deferred, 1);
    if (ok.execution != VERIFY_API_ZERO_DEFECTS || ok.coverage != VERIFY_API_COMPLETE
        || ok.scope != VERIFY_API_GAME || ok.deferred_count != 1)
        return false;

    struct verify_api_game_arch_leg missing_legs[] = {
        {
            .arch = TEXT("aarch64-apple-darwin"),
            .digest = {.some = true, .value = TEXT("0xdeadbeef")},
        },
        {
            .arch = TEXT("wasm32-unknown-unknown"),
            .reason = {.some = true, .value = TEXT("wasm target not built")},
        },
    };
    struct verify_api_receipt missing = verify_api_for_game_lane(
        TEXT("apps/plant-life"), TEXT("0xdeadbeef"), missing_legs, 2, nullptr, 0);
    if (missing.coverage != VERIFY_API_INCOMPLETE
        || missing.execution != VERIFY_API_ZERO_DEFECTS)
        return false;

    struct verify_api_game_arch_leg diverged_legs[] = {
        {
            .arch = TEXT("aarch64-apple-darwin"),
            .digest = {.some = true, .value = TEXT("0xdeadbeef")},
        },
        {
            .arch = TEXT("x86_64-apple-darwin"),
            .digest = {.some = true, .value = TEXT("0xbadc0ffe")},
        },
    };
    struct verify_api_receipt diverged = verify_api_for_game_lane(
        TEXT("apps/plant-life"), TEXT("0xdeadbeef"), diverged_legs, 2, nullptr, 0);
    return diverged.execution == VERIFY_API_FAILED
           && diverged.coverage == VERIFY_API_COMPLETE;
}

bool verify_test_api_src_scope_tests(void) {
    return api_src_scope_tests_missing_android_host()
           && api_src_scope_tests_warm_changed_scope()
           && api_src_scope_tests_game_lane();
}
