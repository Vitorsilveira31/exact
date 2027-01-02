// session/verify/tests/device.rs
#include "tests_device.h"

#if EXACT_APPLE

// Paths are relative to the Exact checkout root supplied by the Apple test host.
static const struct tests_device_fixture tests_device_fixtures[] = {
    [TESTS_DEVICE_ROUTED] = {TEXT("apps/web-fixture/routes"), 2, false},
    [TESTS_DEVICE_HELLO] = {TEXT("apps/hello"), 6, false},
    [TESTS_DEVICE_NOTES] = {TEXT("apps/notes"), 6, false},
    [TESTS_DEVICE_EDGE] = {TEXT("session/verify/tests/apps/edge"), 6, false},
    [TESTS_DEVICE_ROUTED_DEPTH_12] = {TEXT("apps/web-fixture/routes"), 12, true},
};

// The host owns execution and supplies real receipts; this code starts no host.
bool tests_device_fixture_get(enum tests_device_fixture_kind kind, bool include_hourly,
                              struct tests_device_fixture *out) {
    if (!out || kind > TESTS_DEVICE_ROUTED_DEPTH_12)
        return false;
    const struct tests_device_fixture fixture = tests_device_fixtures[kind];
    if (fixture.hourly && !include_hourly)
        return false;
    *out = fixture;
    return true;
}

static const struct verify_api_claim *tests_device_no_runtime_claim(
    const struct verify_api_receipt *receipt) {
    if (!receipt)
        return nullptr;
    for (uint32_t i = 0; i < receipt->claim_count; i++) {
        const struct verify_api_claim *claim = &receipt->claims[i];
        if (!claim->authored && claim->fact == VERIFY_API_NO_RUNTIME_ERROR)
            return claim;
    }
    return nullptr;
}

// Keep the refusal count and first refused path together, like the Rust walk summary.
// The remaining detail is host-specific and is not part of the compared result.
static bool tests_device_refusal_summary(struct slice detail, struct slice *out) {
    struct slice marker = TEXT("were refused by name, first `");
    for (uint32_t i = 0; i + marker.length <= detail.length; i++) {
        if (memcmp(detail.at + i, marker.at, marker.length))
            continue;
        uint32_t start = i;
        while (start >= 2 && !(detail.at[start - 2] == ';' && detail.at[start - 1] == ' '))
            start--;
        if (start < 2)
            return false;
        start -= 2;
        uint32_t end = i + marker.length;
        while (end < detail.length && detail.at[end] != '`')
            end++;
        if (end == detail.length)
            return false;
        end++;
        if (end >= detail.length || detail.at[end] != ':')
            return false;
        *out = (struct slice){.at = detail.at + start, .length = end - start};
        return true;
    }
    *out = (struct slice){};
    return true;
}

// A caller runs the fixture through both real engines, then passes their receipts here.
bool verify_test_tests_device_compare(enum tests_device_fixture_kind kind,
                                      bool include_hourly,
                                      const struct verify_api_receipt *development,
                                      const struct verify_api_receipt *device) {
    struct tests_device_fixture fixture;
    if (!tests_device_fixture_get(kind, include_hourly, &fixture))
        return false;
    const struct verify_api_claim *dev_claim = tests_device_no_runtime_claim(development);
    const struct verify_api_claim *host_claim = tests_device_no_runtime_claim(device);
    if (!dev_claim || !host_claim
        || dev_claim->outcome.verdict != VERIFY_API_HELD
        || host_claim->outcome.verdict != VERIFY_API_HELD)
        return false;

    enum verify_api_evidence_kind dev_evidence = dev_claim->outcome.evidence.kind;
    enum verify_api_evidence_kind host_evidence = host_claim->outcome.evidence.kind;
    if ((dev_evidence != VERIFY_API_EXHAUSTIVE && dev_evidence != VERIFY_API_TESTED)
        || (host_evidence != VERIFY_API_EXHAUSTIVE && host_evidence != VERIFY_API_TESTED))
        return false;

    const struct verify_api_walked *dev_walk = &dev_claim->outcome.evidence.walk;
    const struct verify_api_walked *host_walk = &host_claim->outcome.evidence.walk;
    struct slice dev_refusal, host_refusal;
    if (!tests_device_refusal_summary(dev_claim->detail, &dev_refusal)
        || !tests_device_refusal_summary(host_claim->detail, &host_refusal))
        return false;

    return dev_walk->states == host_walk->states
           && dev_walk->events == host_walk->events
           && slice_equal(dev_refusal, host_refusal)
           && fixture.depth == dev_walk->depth
           && fixture.depth == host_walk->depth
           && slice_equal(development->app, fixture.app)
           && slice_equal(device->app, fixture.app);
}

#endif
