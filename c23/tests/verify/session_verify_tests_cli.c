// session/verify/tests/cli.rs
#include "session_verify_tests_cli.h"

bool verify_test_session_verify_tests_cli_basic(void);
bool verify_test_session_verify_tests_cli_http(void);
bool verify_test_session_verify_tests_cli_state(void);
bool verify_test_session_verify_tests_cli_calls(void);

bool verify_test_session_verify_tests_cli(void) {
    return verify_test_session_verify_tests_cli_basic()
           && verify_test_session_verify_tests_cli_http()
           && verify_test_session_verify_tests_cli_state()
           && verify_test_session_verify_tests_cli_calls();
}
