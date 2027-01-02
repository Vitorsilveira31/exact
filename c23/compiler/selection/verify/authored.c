// session/verify/src/authored.rs; run observations and temporary collections use the session arena.
#include "authored.h"

bool verify_authored_read(struct slice app, const struct plan *plan, const struct source_map *map,
                          struct ast_file *file, struct slice *streams, bool *present,
                          struct slice *error) {
    return contract_test_verify_load(app, plan, map, file, streams, present, error);
}

static struct json authored_unknown(const struct test_decl *test, struct slice obligation) {
    struct json claim = json_object();
    json_set(&claim, TEXT("assumes"), json_texts((struct slice_list){}));
    json_set(&claim, TEXT("detail"), json_text(TEXT("authored test unconfirmed")));
    json_set(&claim, TEXT("fact"), json_text(test->name));
    json_set(&claim, TEXT("obligation"), json_text(obligation));
    json_set(&claim, TEXT("verdict"), json_text(TEXT("unknown")));
    return claim;
}

static bool authored_same_run(const struct contract_test_result *first,
                              const struct contract_test_result *again) {
    if (!again->checkpoint.length || first->inputs.count != again->inputs.count
        || first->handler_actions.count != first->inputs.count
        || first->skipped_actions.count != first->inputs.count
        || first->handler_actions.count != again->handler_actions.count
        || first->skipped_actions.count != again->skipped_actions.count
        || first->failures.count != again->failures.count
        || first->assertions.count != again->assertions.count
        || !slice_equal(first->unknown, again->unknown))
        return false;
    for (uint32_t i = 0; i < first->inputs.count; i++)
        if (!slice_equal(first->inputs.at[i], again->inputs.at[i])
            || !slice_equal(first->handler_actions.at[i], again->handler_actions.at[i])
            || first->skipped_actions.at[i] != again->skipped_actions.at[i])
            return false;
    for (uint32_t i = 0; i < first->failures.count; i++)
        if (!slice_equal(first->failures.at[i].second, again->failures.at[i].second))
            return false;
    for (uint32_t i = 0; i < first->assertions.count; i++)
        if (!slice_equal(first->assertions.at[i].second, again->assertions.at[i].second))
            return false;
    return true;
}

static bool authored_checks_requests(const struct test_decl *test) {
    EACH (step, test->steps)
        if (step->kind == TEST_STEPS_STEP_EXPECT_REQUEST
            || step->kind == TEST_STEPS_STEP_EXPECT_NO_REQUESTS
            || step->kind == TEST_STEPS_STEP_EXPECT_FETCH)
            return true;
    return false;
}

static bool authored_needs_handler(struct slice input) {
    return slice_starts(input, TEXT("press "))
           || slice_starts(input, TEXT("type "))
           || slice_starts(input, TEXT("key "))
           || slice_starts(input, TEXT("enter "));
}

static struct slice authored_missing_handler(const struct contract_test_result *result) {
    if (result->handler_actions.count != result->inputs.count
        || result->skipped_actions.count != result->inputs.count)
        return TEXT("the test did not record input handler details");
    for (uint32_t i = 0; i < result->inputs.count; i++)
        if (authored_needs_handler(result->inputs.at[i]) && !result->skipped_actions.at[i]
            && !result->handler_actions.at[i].length)
            return format("{} did not run its input handler", result->inputs.at[i]);
    return (struct slice){};
}

static struct json authored_evidence(const struct contract_test_result *result,
                                     struct slice root, uint64_t elapsed_ms) {
    uint64_t depth = result->inputs.count ? result->inputs.count - 1 : 0;
    struct json walk = json_object();
    json_set(&walk, TEXT("budget"), json_u64(result->inputs.count));
    json_set(&walk, TEXT("cut"), json_u64(0));
    json_set(&walk, TEXT("deepest"), json_u64(depth));
    json_set(&walk, TEXT("depth"), json_u64(depth));
    json_set(&walk, TEXT("elapsed_ms"), json_u64(elapsed_ms));
    json_set(&walk, TEXT("events"), json_u64(depth));
    json_set(&walk, TEXT("fixed"), json_texts(result->inputs));
    json_set(&walk, TEXT("merge"), json_text(TEXT("path")));
    struct slice_list roots = {};
    PUSH(&roots, root);
    json_set(&walk, TEXT("roots"), json_texts(roots));
    json_set(&walk, TEXT("states"), json_u64(result->inputs.count));
    json_set(&walk, TEXT("varied"), json_texts((struct slice_list){}));
    struct json evidence = json_object();
    json_set(&evidence, TEXT("kind"), json_text(TEXT("tested")));
    json_set(&evidence, TEXT("walk"), walk);
    return evidence;
}

static struct slice authored_failure_text(const struct contract_test_result *result) {
    struct slice_list messages = {};
    EACH (failure, result->failures)
        PUSH(&messages, failure->second);
    return slice_join(messages, TEXT("; "));
}

struct json verify_authored_check(const struct test_decl *test, bool supplied_answers,
                                  struct plan *plan, struct source_map *map,
                                  const struct compiled_collection *collection,
                                  struct slice streams, const struct ast_file *file) {
    if (supplied_answers)
        return authored_unknown(test, TEXT("the walk's supplied app answers cannot start a fresh test session"));

    struct syntax_span requirement_span = {};
    struct slice requirement = contract_test_host_requirement(test, &requirement_span);
    if (requirement.length)
        return authored_unknown(test, requirement);

    int64_t started = clock_monotonic();
    struct contract_test_result first = {.report = true};
    struct syntax_span span = {};
    struct slice error = {};
    if (!contract_test_run(plan, map, collection, streams, file, test, &first, &span, &error))
        return authored_unknown(test, error.length ? error : TEXT("the authored test could not run"));

    struct slice incomplete = first.unknown;
    if (incomplete.length && !first.assertions.count)
        return authored_unknown(test, incomplete);
    if (!first.checkpoint.length)
        return authored_unknown(test, TEXT("the test has no checkpoint"));
    if (first.failures.count)
        return authored_unknown(test, authored_failure_text(&first));
    if (authored_checks_requests(test)) {
        struct slice missing = authored_missing_handler(&first);
        if (missing.length)
            return authored_unknown(test, missing);
    }
    if (!first.inputs.count)
        return authored_unknown(test, TEXT("the test did not record its launch"));

    struct slice root;
    if (!slice_strip_prefix(first.inputs.at[0], TEXT("open "), &root))
        return authored_unknown(test, TEXT("the test did not record its launch"));
    uint64_t elapsed_ms = (clock_monotonic() - started) / 1000000;
    if (!first.assertions.count) {
        struct json claim = json_object();
        json_set(&claim, TEXT("assumes"), json_texts((struct slice_list){}));
        json_set(&claim, TEXT("detail"), json_text(TEXT("the authored test passed")));
        json_set(&claim, TEXT("evidence"), authored_evidence(&first, root, elapsed_ms));
        json_set(&claim, TEXT("fact"), json_text(test->name));
        json_set(&claim, TEXT("verdict"), json_text(TEXT("held")));
        return claim;
    }

    struct contract_test_result again = {.report = true};
    span = (struct syntax_span){};
    error = (struct slice){};
    if (!contract_test_run(plan, map, collection, streams, file, test, &again, &span, &error)
        || !authored_same_run(&first, &again))
        return authored_unknown(test, TEXT("the authored test did not replay identically"));

    struct json witness = json_object();
    json_set(&witness, TEXT("inputs"), json_texts(first.inputs));
    json_set(&witness, TEXT("checkpoint"), json_text(again.checkpoint));
    struct slice_list details = {};
    EACH (assertion, first.assertions)
        PUSH(&details, assertion->second);
    if (incomplete.length)
        PUSH(&details, format("test incomplete: {}", incomplete));
    struct json claim = json_object();
    json_set(&claim, TEXT("assumes"), json_texts((struct slice_list){}));
    json_set(&claim, TEXT("counterexample"), witness);
    json_set(&claim, TEXT("detail"), json_text(slice_join(details, TEXT("; "))));
    json_set(&claim, TEXT("evidence"), authored_evidence(&first, root, elapsed_ms));
    json_set(&claim, TEXT("fact"), json_text(test->name));
    json_set(&claim, TEXT("verdict"), json_text(TEXT("false")));
    return claim;
}
