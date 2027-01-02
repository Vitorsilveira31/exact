// session/verify/src/urls.rs; URLs counterexamples remain unknown until replay confirms them.
#include "urls.h"

void verify_url_checks_init(struct verify_url_checks *checks) {
    *checks = (struct verify_url_checks){};
}

static bool url_ops_complete(const struct verify_url_engine_ops *ops) {
    return ops && ops->make && ops->open && ops->url && ops->state && ops->decode_router
           && ops->drop;
}

bool verify_url_checks_check(struct verify_url_checks *checks, const struct plan *plan,
                             struct slice observed_url, uint64_t state_key,
                             struct slice replay_inputs, void *live_engine, void *context,
                             const struct verify_url_engine_ops *ops) {
    checks->reached++;
    if (!plan) {
        if (!checks->gap.length)
            checks->gap = TEXT("URL check has no compiled plan");
        return false;
    }
    if (!url_ops_complete(ops)) {
        if (!checks->gap.length)
            checks->gap = TEXT("URL cold-open callbacks are incomplete");
        return false;
    }
    if (plan->router.some && plan->router.value >= plan->slots.count) {
        if (!checks->gap.length)
            checks->gap = TEXT("the plan router slot is outside the plan");
        return false;
    }
    struct slice error = {};
    void *cold_engine = nullptr;
    if (!ops->make(context, &cold_engine, &error)) {
        if (!checks->gap.length)
            checks->gap = format("cannot make a fresh engine: {}", error);
        return false;
    }
    if (!cold_engine) {
        if (!checks->gap.length)
            checks->gap = TEXT("fresh URL engine creation returned no engine");
        return false;
    }
    bool opened = ops->open(context, cold_engine, observed_url, &error);
    struct slice cold_url = {};
    if (opened)
        opened = ops->url(context, cold_engine, &cold_url, &error);
    if (!plan->router.some) {
        ops->drop(context, cold_engine);
        if (!opened) {
            if (!checks->gap.length)
                checks->gap = format("at {}: cold URL open failed: {}", observed_url, error);
            return false;
        }
        if (!slice_equal(observed_url, cold_url)) {
            if (!checks->gap.length)
                checks->gap = format("at {}: undeclared route reopened at {}", observed_url,
                                     cold_url);
            return false;
        }
        checks->checked++;
        return true;
    }
    struct slice slot = plan_str(plan, plan->slots.at[plan->router.value].name);
    const struct plan *live_plan = nullptr, *cold_plan = nullptr;
    const struct plan_value *live_value = nullptr, *cold_value = nullptr;
    if (opened)
        opened = ops->state(context, live_engine, slot, &live_plan, &live_value, &error);
    if (opened)
        opened = ops->state(context, cold_engine, slot, &cold_plan, &cold_value, &error);
    if (opened && (!live_plan || !cold_plan || !live_value || !cold_value)) {
        error = TEXT("committed router state returned an empty plan or value");
        opened = false;
    }
    struct router decoded_live = {}, decoded_cold = {};
    if (opened)
        opened = ops->decode_router(context, live_plan, live_value, &decoded_live, &error);
    if (opened)
        opened = ops->decode_router(context, cold_plan, cold_value, &decoded_cold, &error);
    if (!opened) {
        ops->drop(context, cold_engine);
        if (!checks->gap.length)
            checks->gap = format("at {}: cold URL state is unreadable: {}", observed_url, error);
        return false;
    }
    struct verify_url_location live = {}, cold = {};
    bool locations = verify_url_location_make(plan, &decoded_live, observed_url, &live, &error)
                     && verify_url_location_make(plan, &decoded_cold, cold_url, &cold, &error);
    ops->drop(context, cold_engine);
    if (!locations) {
        if (!checks->gap.length)
            checks->gap = format("at {}: {}", observed_url, error);
        return false;
    }
    checks->checked++;
    if (verify_url_location_equal(&live, &cold))
        return true;
    struct verify_url_difference difference = {};
    if (!verify_url_location_difference(&live, &cold, slot, &difference)) {
        if (!checks->gap.length)
            checks->gap = format("at {}: URL mismatch has no Contract assertion", observed_url);
        return false;
    }
    if (!checks->first_detail.length) {
        checks->first_inputs = replay_inputs;
        checks->first_key = state_key;
        checks->first_assertion_path = difference.assertion_path;
        checks->first_expected = difference.expected;
        checks->first_detail =
            format("opening {} cold changes the declared URL state", observed_url);
    }
    return true;
}

struct verify_url_claim verify_url_checks_claim(const struct verify_url_checks *checks) {
    struct verify_url_claim claim = {
        .kind = VERIFY_URL_UNKNOWN,
        .reached = checks->reached,
        .checked = checks->checked,
    };
    if (checks->first_detail.length) {
        claim.detail = checks->first_detail;
        claim.assertion_path = checks->first_assertion_path;
        claim.expected = checks->first_expected;
        claim.state_key = checks->first_key;
        claim.replay_inputs = checks->first_inputs;
        return claim;
    }
    if (!checks->reached) {
        claim.detail = TEXT("no reached states");
        return claim;
    }
    if (checks->gap.length || checks->checked != checks->reached) {
        claim.detail = checks->gap.length ? checks->gap : TEXT("not every reached state was checked");
        return claim;
    }
    claim.kind = VERIFY_URL_HELD;
    claim.detail = format("all {} reached states agree with a cold open on declared URL state",
                          (uint64_t)checks->reached);
    return claim;
}

void verify_url_checks_gap(struct verify_url_checks *checks, struct slice reason) {
    checks->reached++;
    if (!checks->gap.length)
        checks->gap = reason;
}

struct verify_url_claim verify_url_claim_replay(
    const struct verify_url_claim *claim, void *context,
    bool (*replay)(void *, struct slice, uint64_t, struct u64_option *, struct slice *,
                   struct slice *, struct slice *),
    bool (*contract_test)(void *, struct slice, struct slice, struct slice, struct slice *,
                          struct slice *, bool *, struct slice *)) {
    struct verify_url_claim result = *claim;
    if (claim->kind != VERIFY_URL_UNKNOWN || !claim->detail.length)
        return result;
    if (!replay || !contract_test) {
        result.kind = VERIFY_URL_UNKNOWN;
        result.detail = TEXT("URL counterexample replay callbacks are unavailable");
        return result;
    }
    struct slice replay_inputs = {}, checkpoint = {}, error = {};
    struct u64_option actual_key = {};
    if (!replay(context, claim->replay_inputs, claim->state_key, &actual_key, &replay_inputs,
                &checkpoint, &error)) {
        result.detail = format("URL counterexample replay failed: {}", error);
        return result;
    }
    if (!actual_key.some || actual_key.value != claim->state_key) {
        result.detail = TEXT("URL counterexample replay reached a different walk key");
        return result;
    }
    if (!checkpoint.length || !replay_inputs.length) {
        result.detail = TEXT("URL counterexample replay returned no checkpoint or input record");
        return result;
    }
    struct slice test_inputs = {}, test_checkpoint = {};
    bool assertion_held = false;
    if (!contract_test(context, replay_inputs, claim->assertion_path, claim->expected,
                       &test_inputs, &test_checkpoint, &assertion_held, &error)) {
        result.detail = format("URL Contract test replay failed: {}", error);
        return result;
    }
    if (assertion_held) {
        result.detail = TEXT("the generated URL assertion held during Contract test replay");
        return result;
    }
    result.kind = VERIFY_URL_REFUTED;
    result.replay_inputs = test_inputs;
    result.replay_checkpoint = test_checkpoint.length ? test_checkpoint : checkpoint;
    return result;
}
