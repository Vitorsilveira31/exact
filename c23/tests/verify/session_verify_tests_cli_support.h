#ifndef EXACT_C23_TESTS_VERIFY_SESSION_VERIFY_TESTS_CLI_SUPPORT_H
#define EXACT_C23_TESTS_VERIFY_SESSION_VERIFY_TESTS_CLI_SUPPORT_H

#include "../../compiler/selection/cli-verify.h"

struct session_verify_tests_cli_app {
    struct slice path;
    bool live;
};

struct session_verify_tests_cli_app session_verify_tests_cli_app_new(
    struct slice contract, struct slice test_contract, struct slice manifest);
struct session_verify_tests_cli_app session_verify_tests_cli_app_copy(struct slice source);
struct session_verify_tests_cli_app session_verify_tests_cli_unnamed(bool ios);
bool session_verify_tests_cli_write_file(struct slice app, struct slice name,
                                         struct slice contents);
struct cli_outcome session_verify_tests_cli_command(struct slice app, struct slice_list args);
struct cli_outcome session_verify_tests_cli_run(struct slice app, uint64_t depth);
struct cli_outcome session_verify_tests_cli_run_states(struct slice app, uint64_t depth,
                                                       uint64_t states);
struct cli_outcome session_verify_tests_cli_run_handle(struct slice app, uint64_t depth);
const struct json *session_verify_tests_cli_claim(const struct cli_outcome *outcome,
                                                  struct slice fact);
bool session_verify_tests_cli_is(const struct json *value, struct slice expected);
bool session_verify_tests_cli_contains(const struct json *value, struct slice expected);
bool session_verify_tests_cli_remove(struct slice app);

#endif
