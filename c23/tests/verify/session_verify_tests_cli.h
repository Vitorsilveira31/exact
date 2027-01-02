#ifndef EXACT_C23_TESTS_VERIFY_SESSION_VERIFY_TESTS_CLI_H
#define EXACT_C23_TESTS_VERIFY_SESSION_VERIFY_TESTS_CLI_H

#include <stdbool.h>
#include <stdio.h>

static inline bool verify_cli_check(const char *name, bool passed) {
    if (!passed)
        fprintf(stderr, "session CLI: %s failed\n", name);
    return passed;
}

#define VERIFY_CLI_CASE(group, name) \
    verify_cli_check(#group "/" #name, session_verify_tests_cli_##group##_##name())

bool verify_test_session_verify_tests_cli(void);
bool verify_test_session_verify_tests_cli_basic(void);
bool verify_test_session_verify_tests_cli_http(void);
bool verify_test_session_verify_tests_cli_state(void);
bool verify_test_session_verify_tests_cli_calls(void);

#endif
