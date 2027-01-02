#include "../../compiler/selection/verify/urls.h"

#include <string.h>

struct src_urls_tests_context {
    uint32_t makes;
    uint32_t opens;
    uint32_t reads;
    uint32_t drops;
    bool extra_open;
};

static bool src_urls_tests_make(void *context, void **engine, struct slice *error) {
    struct src_urls_tests_context *counts = context;
    counts->makes++;
    *engine = context;
    *error = (struct slice){};
    return true;
}

static bool src_urls_tests_open(void *context, void *engine, struct slice url,
                                struct slice *error) {
    struct src_urls_tests_context *counts = context;
    if (engine != context || !slice_equal(url, TEXT("/"))) {
        *error = TEXT("unexpected fresh URL open");
        return false;
    }
    counts->opens++;
    if (counts->extra_open)
        counts->opens++;
    *error = (struct slice){};
    return true;
}

static bool src_urls_tests_url(void *context, void *engine, struct slice *url,
                               struct slice *error) {
    if (engine != context) {
        *error = TEXT("unexpected fresh URL engine");
        return false;
    }
    *url = TEXT("/");
    *error = (struct slice){};
    return true;
}

static bool src_urls_tests_state(void *context, void *engine, struct slice slot,
                                 const struct plan **value_plan,
                                 const struct plan_value **value, struct slice *error) {
    struct src_urls_tests_context *counts = context;
    (void)engine;
    (void)slot;
    (void)value_plan;
    (void)value;
    (void)error;
    counts->reads++;
    return false;
}

static bool src_urls_tests_decode(void *context, const struct plan *plan,
                                  const struct plan_value *value, struct router *router,
                                  struct slice *error) {
    (void)context;
    (void)plan;
    (void)value;
    (void)router;
    (void)error;
    return false;
}

static void src_urls_tests_drop(void *context, void *engine) {
    struct src_urls_tests_context *counts = context;
    if (engine == context)
        counts->drops++;
}

static bool src_urls_tests_law(bool extra_open) {
    static const struct verify_url_engine_ops ops = {
        .make = src_urls_tests_make,
        .open = src_urls_tests_open,
        .url = src_urls_tests_url,
        .state = src_urls_tests_state,
        .decode_router = src_urls_tests_decode,
        .drop = src_urls_tests_drop,
    };
    const struct plan plan = {};

    for (uint32_t budget = 1; budget <= 8; budget *= 8) {
        struct src_urls_tests_context counts = {.extra_open = extra_open};
        struct verify_url_checks checks = {};
        verify_url_checks_init(&checks);
        for (uint32_t state = 0; state < budget; state++) {
            if (!verify_url_checks_check(&checks, &plan, TEXT("/"), state + 1,
                                         TEXT("open /"), &counts, &counts, &ops))
                return false;
        }
        struct verify_url_claim claim = verify_url_checks_claim(&checks);
        uint32_t expected_opens = extra_open ? 2 * budget : budget;
        bool law_holds = counts.opens == budget;
        if (counts.makes != budget || counts.opens != expected_opens
            || counts.drops != budget || counts.reads || checks.reached != budget
            || checks.checked != budget || claim.kind != VERIFY_URL_HELD
            || law_holds == extra_open)
            return false;
    }
    return true;
}

bool verify_test_src_urls_tests(void) {
    // The ordinary boundary double sees exactly one cold open per reached state.
    if (!src_urls_tests_law(false))
        return false;
    // Inject a second open at the URL operation boundary; the law's count must expose it at both
    // walk sizes, without adding a production seed or hook.
    return src_urls_tests_law(true);
}
