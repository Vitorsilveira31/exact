#ifndef EXACT_C23_TESTS_VERIFY_TESTS_RELEASE_H
#define EXACT_C23_TESTS_VERIFY_TESTS_RELEASE_H

#include "../../compiler/selection/verify/child_session.h"

// The panic case requires the Rust release binary and its configured test seed; C has no equivalent
// test-only injector, and this test must not add a production seed. Binary precedence is checked
// only when both EXACT_VERIFY_TEST_BINARY and a distinct EXACT_SESSION_BINARY are configured.
// Cargo's declared-tool map itself has no C harness equivalent.
bool verify_test_session_verify_tests_release(struct slice release_binary);

#endif
