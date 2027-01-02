#ifndef EXACT_C23_TESTS_VERIFY_TESTS_DEVICE_H
#define EXACT_C23_TESTS_VERIFY_TESTS_DEVICE_H

#include "../../compiler/base/flags.h"

#if EXACT_APPLE

#include "../../compiler/selection/verify/api/lib.h"

enum tests_device_fixture_kind : uint8_t {
    TESTS_DEVICE_ROUTED,
    TESTS_DEVICE_HELLO,
    TESTS_DEVICE_NOTES,
    TESTS_DEVICE_EDGE,
    TESTS_DEVICE_ROUTED_DEPTH_12,
};

struct tests_device_fixture {
    struct slice app;
    uint32_t depth;
    bool hourly;
};

// Apple host code supplies real Development and Host receipts; this harness creates neither.
// The hourly depth-12 fixture is available only when the caller explicitly opts in.
// The current no-argument regression runner has no receipt-injection hook; its Apple caller must
// invoke this explicitly with both receipts.
bool tests_device_fixture_get(enum tests_device_fixture_kind kind, bool include_hourly,
                              struct tests_device_fixture *out);
bool verify_test_tests_device_compare(enum tests_device_fixture_kind kind, bool include_hourly,
                                      const struct verify_api_receipt *development,
                                      const struct verify_api_receipt *device);

#endif

#endif
