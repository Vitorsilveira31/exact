// session/verify/tests/cli.rs
#include "session_verify_tests_cli.h"

bool verify_test_session_verify_tests_cli(void) {
    bool ok = verify_test_session_verify_tests_cli_basic();
    ok &= verify_test_session_verify_tests_cli_http();
    ok &= verify_test_session_verify_tests_cli_state();
    ok &= verify_test_session_verify_tests_cli_calls();
    return ok;
}
