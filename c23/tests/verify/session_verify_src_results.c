// session/verify/src/results.rs
#include "session_verify_src_results.h"

static bool session_verify_src_results_sample_values(void) {
    struct types_row rows[] = {
        {.kind = TYPE_KIND_NUMBER},
        {.kind = TYPE_KIND_BOOL},
        {.kind = TYPE_KIND_STRING},
        {.kind = TYPE_KIND_UNIT},
        {.kind = TYPE_KIND_OPTION},
        {.kind = TYPE_KIND_LIST, .elem = {.some = true, .value = 0}},
    };
    struct plan plan = {
        .types = {.at = rows, .count = sizeof rows / sizeof rows[0]},
    };
    static const struct {
        uint32_t type;
        bool earlier;
        const char *expected;
    } cases[] = {
        {0, true, "1"},
        {0, false, "2"},
        {1, true, "true"},
        {1, false, "false"},
        {2, true, "\"Earlier reply\""},
        {2, false, "\"Later reply\""},
        {3, true, "null"},
        {4, false, "null"},
        {5, true, "[1]"},
        {5, false, "[2]"},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        uint32_t remaining = 128;
        struct json value = {};
        if (!verify_single_sample_value(&plan, cases[i].type, cases[i].earlier, &remaining,
                                        &value)
            || !slice_is(json_print(value), cases[i].expected))
            return false;
    }
    uint32_t remaining = 1;
    struct json value = {};
    return !verify_single_sample_value(&plan, 5, true, &remaining, &value);
}

bool verify_test_session_verify_src_results(void) {
    return session_verify_src_results_sample_values();
}
