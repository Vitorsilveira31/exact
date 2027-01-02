#include "verify_regressions.h"
#include "../compiler/base/flags.h"
#include "../compiler/selection/cli-verify.c"
#include "verify/session_verify_tests_exact_state.h"
#include "verify/session_verify_tests_support_outlet.h"
#include "verify/tests_support_app_calls.h"
#include "verify/tests_support_enum_properties.h"

#include "verify/tests_apps_call_data_src_lib.c"
#include "verify/tests_support_app_calls.c"
#include "verify/tests_support_enum_properties.c"
#include "verify/session_verify_tests_support_outlet.c"
#include "verify/session_verify_tests_exact_state.c"
#include "verify/tests_readings.c"
#include "verify/typed_failures.c"
#if EXACT_APPLE
#include "verify/tests_device.c"
#endif
#include "verify/src_authored_tests.c"
#include "verify/src_requests_tests.c"
#include "../compiler/selection/session-serve.h"
#include "verify/src_key_tests.c"
#include "verify/session_verify_src_key.c"
#include "verify/src_results_tests.c"
#include "verify/src_canonical.c"
#include "verify/src_scene_checks.c"
#include "verify/src_seed.c"
#include "verify/termination_tests.c"
#include "verify/session_verify_tests_served.c"
#include "verify/session_verify_tests_s4_protocol_validate_scene.c"
#include "verify/session_verify_tests_verify.c"
#include "verify/session_verify_tests_verify_fixtures.c"
#include "verify/session_verify_tests_verify_answers.c"
#include "verify/session_verify_tests_verify_caltrain.c"
#include "verify/session_verify_tests_verify_termination_entries.c"
#include "verify/session_verify_tests_verify_packages.c"
#include "verify/session_verify_tests_id_and_enum.c"
#include "verify/session_verify_tests_footprints_and_certify.c"
#if !defined(_WIN32)
#include "verify/session_verify_tests_cli.c"
#include "verify/session_verify_tests_cli_basic.c"
#include "verify/session_verify_tests_cli_http.c"
#include "verify/session_verify_tests_cli_state.c"
#include "verify/session_verify_tests_cli_calls.c"
#include "verify/session_verify_tests_cli_support.c"
#endif
#include "verify/session_verify_api_src_lib.c"
#include "verify/session_verify_api_tests_receipt.c"
#include "verify/session_verify_src_results.c"
#include "verify/session_verify_src_requests.c"
#include "verify/api_src_scope_tests.c"
#include "verify/src_child.c"
#include "verify/src_urls_tests.c"
#include "verify/symmetry.c"
#include "verify/tests_script_http.c"
#include "verify/tests_script_secrets.c"
#if !defined(_WIN32)
#include "verify/process_transport.c"
#endif
#include "verify/src_walk_tests.c"
#include "verify/session_verify_tests_support_program.c"
#include "verify/tests_release.c"

#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>

static bool verify_regressions_linear_constant_is_not_certified(void) {
    static const char source[] =
        "component Counter:\n"
        "  state x: number = 0\n"
        "  always \"x stays nonpositive\"\n"
        "    expect x <= 0\n"
        "  action set\n"
        "    x = 5\n"
        "  view:\n"
        "    text \"counter\"\n";
    struct ast_file file = {};
    struct syntax_error syntax = {};
    if (!parser_parse_source(slice_of(source), 0, &file, &syntax)
        || !file.components.count || !file.components.at[0].properties.count)
        return false;

    struct property_cert_linear_verdict verdict =
        properties_cert_linear_certify_property(&file.components.at[0],
                                                &file.components.at[0].properties.at[0],
                                                (struct slice_list){});
    // Rust's checked linear validator must not accept this false postcondition. In particular,
    // the counterexample x = 5 must not be turned into a Farkas contradiction by the producer.
    return verdict.kind == PROPERTY_CERT_LINEAR_UNKNOWN;
}

static bool verify_regressions_empty_orbit_does_not_append(void) {
    struct slice entity = TEXT("Item");
    struct verify_app app = {
        .symmetry.report = {.entities = &entity, .entity_count = 1},
    };
    struct verify_observed observed = {};
    struct verify_canonical_state exact = {.bytes = TEXT("core-state")};
    exact.digest = sha256(exact.bytes);
    struct slice original_bytes = exact.bytes;
    struct u8_x32 original_digest = exact.digest;
    struct verify_walk_orbit_summary summary = {.max_k = 3, .max_stored = 5};
    struct slice error = {};
    if (!verify_walk_append_orbit(&app, &observed, &exact, &summary, &error))
        return false;

    // The empty write set gives the encoder no IDs. Test the actual walk append point: both the
    // bytes and digest must remain unchanged, while the previously accumulated limits survive.
    return slice_equal(exact.bytes, original_bytes)
           && !memcmp(&exact.digest, &original_digest, sizeof original_digest)
           && summary.max_k == 3 && summary.max_stored == 5;
}

static bool verify_seed_child_panics(const struct verify_seed_panics *seed) {
    pid_t child = fork();
    if (child < 0)
        return false;
    if (child == 0) {
        struct rlimit core_limit = {0, 0};
        (void)setrlimit(RLIMIT_CORE, &core_limit);
        (void)freopen("/dev/null", "w", stderr);
        verify_seed_panics_check_refusal(seed, VERDICT_ACCEPTED);
        _exit(0);
    }
    int status = 0;
    pid_t waited;
    do {
        waited = waitpid(child, &status, 0);
    } while (waited < 0 && errno == EINTR);
    return waited == child && WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT;
}

bool verify_test_src_seed(void) {
    struct api_turn turn = {.index = 7};
    struct development_detail detail = {
        .refusal = {true, TEXT("the location table refuses the pushed URL")},
    };
    struct u64_development_detail_map_entry detail_entry = {.key = 7, .value = detail};
    struct dev_state dev = {.details = {.at = &detail_entry, .count = 1, .room = 1}};
    struct core_engine_core_engine engine = {
        .log = {.turns = {.at = &turn, .count = 1, .room = 1}},
        .inspect = {.dev = &dev},
    };
    struct verify_seed_panics seed = {};
    verify_seed_panics_init(&seed, &engine);
    if (!verify_seed_child_panics(&seed))
        return false;

    detail_entry.value.refusal = (struct slice_option){true, TEXT("a different route refusal")};
    return !verify_seed_child_panics(&seed);
}

static bool verify_regressions_children_exited(void) {
    for (unsigned attempt = 0; attempt < 40; attempt++) {
        int status = 0;
        pid_t result;
        do {
            result = waitpid(-1, &status, WNOHANG);
        } while (result > 0 || (result < 0 && errno == EINTR));
        if (result < 0 && errno == ECHILD)
            return true;
        if (result < 0)
            return false;
        struct timespec interval = {.tv_nsec = 50 * 1000 * 1000};
        nanosleep(&interval, nullptr);
    }
    return false;
}

static bool verify_regressions_restart_replay_closes_session(void) {
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice pattern = format("{}/exact-verify-regressions-XXXXXX", slice_of(tmp));
    char *root = mkdtemp((char *)pattern.at);
    if (!root)
        return false;
    struct slice app_dir = slice_of(root);
    struct slice app_file = path_join(app_dir, TEXT("app.contract"));
    FILE *file = fopen(slice_c(app_file), "wb");
    if (!file) {
        rmdir(slice_c(app_dir));
        return false;
    }
    size_t source_length = sizeof VERIFY_REGRESSIONS_RESTART_APP - 1;
    bool wrote = fwrite(VERIFY_REGRESSIONS_RESTART_APP, 1, source_length, file) == source_length;
    bool closed = fclose(file) == 0;
    if (!wrote || !closed) {
        unlink(slice_c(app_file));
        rmdir(slice_c(app_dir));
        return false;
    }

    struct cli_session_params params = {
        .cwd = app_dir,
        .args = OBJECT({TEXT("depth"), json_u64(1)}),
    };
    struct cli_outcome outcome = cli_verify_run(&params);
    struct slice response = json_print(outcome.result);
    bool receipt_ok = slice_contains(response, TEXT("single-results"))
                      && slice_contains(response, TEXT(VERIFY_REGRESSIONS_RESTART_EXPECTED));
    bool children_ok = verify_regressions_children_exited();
    unlink(slice_c(app_file));
    rmdir(slice_c(app_dir));
    return receipt_ok && children_ok;
}

#if !defined(_WIN32)
static bool verify_regressions_session_cli(void) {
    char repository_root[4096];
    if (!getcwd(repository_root, sizeof repository_root) || chdir("c23") != 0)
        return false;
    bool ok = verify_test_session_verify_tests_cli();
    bool restored = chdir(repository_root) == 0;
    return ok && restored;
}
#endif

static int verify_regressions_manual(int argc, char **argv) {
    // Rust-ignored suites and readings run only when explicitly selected here.
    if (argc != 3 || !slice_is(slice_of(argv[1]), "--manual"))
        return -1;
    struct slice choice = slice_of(argv[2]);
    if (slice_is(choice, "app-calls"))
        return verify_test_tests_support_app_calls() ? 0 : 1;
    if (slice_is(choice, "typed-failures"))
        return verify_test_tests_support_typed_failures() ? 0 : 1;
    if (slice_is(choice, "readings-walk")) {
        session_verify_tests_readings_walk();
        return 0;
    }
    if (slice_is(choice, "readings-depth")) {
        session_verify_tests_readings_depth();
        return 0;
    }
    if (slice_is(choice, "readings-binary")) {
        session_verify_tests_readings_binary();
        return 0;
    }
    if (slice_is(choice, "readings-scenes")) {
        session_verify_tests_readings_scenes();
        return 0;
    }
    return 2;
}

int main(int argc, char **argv) {
    if (argc >= 4 && slice_is(slice_of(argv[1]), "--session"))
        return session_serve_main(slice_of(argv[2]), slice_of(argv[3]), true);
    int manual = verify_regressions_manual(argc, argv);
    if (manual >= 0)
        return manual;

    struct arena *arena = arena_begin();
    bool ok = verify_regressions_linear_constant_is_not_certified();
    if (!ok)
        fputs("linear constant regression failed\n", stderr);
    if (ok && !(ok = verify_regressions_empty_orbit_does_not_append()))
        fputs("empty-orbit append regression failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_src_authored_tests()))
        fputs("authored-source regression failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_tests_verify()))
        fputs("hostless Verify receipt regression failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_tests_verify_fixtures()))
        fputs("hostless Verify fixture regressions failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_tests_verify_answers()))
        fputs("hostless Verify answers regression failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_tests_verify_termination_entries()))
        fputs("Verify termination-entry regressions failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_tests_verify_packages()))
        fputs("Verify package regressions failed\n", stderr);
    // Caltrain's carrier is a boundary double; it covers hostless receipt/projection behavior,
    // not the app's real native package or external service behavior.
    if (ok && !(ok = verify_test_session_verify_tests_verify_caltrain()))
        fputs("Caltrain partial-double regression failed\n", stderr);
    if (ok && !(ok = verify_test_src_requests_tests()))
        fputs("request failure regressions failed\n", stderr);
    if (ok && !(ok = verify_test_src_key_tests()))
        fputs("source-key regression failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_src_key()))
        fputs("session source-key regression failed\n", stderr);
    if (ok && !(ok = verify_test_scene_checks()))
        fputs("scene-check regression failed\n", stderr);
    if (ok && !(ok = verify_test_src_seed()))
        fputs("restored-panic seed regression failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_src_results_tests()))
        fputs("results arrival regression failed\n", stderr);
    if (ok && !(ok = verify_test_termination_tests()))
        fputs("termination recompile regression failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_tests_served()))
        fputs("resident-session regressions failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_tests_s4_protocol_validate_scene()))
        fputs("S4 protocol/scene regressions failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_src_results()))
        fputs("source-results regression failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_src_requests()))
        fputs("session source-requests regression failed\n", stderr);
    if (ok && !(ok = verify_test_api_src_scope_tests()))
        fputs("API scope regression failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_api_src_lib()))
        fputs("Verify API library regression failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_api_tests_receipt()))
        fputs("Verify API receipt regression failed\n", stderr);
    if (ok && !(ok = verify_test_src_child()))
        fputs("child-session regression failed\n", stderr);
    if (ok && !(ok = verify_test_src_urls_tests()))
        fputs("source URL regression failed\n", stderr);
    if (ok && !(ok = verify_test_symmetry()))
        fputs("symmetry regression failed\n", stderr);
#if !defined(_WIN32)
    if (ok && !(ok = verify_regressions_session_cli()))
        fputs("session CLI no-app regression failed\n", stderr);
#endif
    if (ok && !(ok = verify_test_tests_script_http()))
        fputs("script HTTP regression failed\n", stderr);
    if (ok && !(ok = verify_test_tests_script_secrets()))
        fputs("script secrets regression failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_tests_footprints_and_certify()))
        fputs("footprints/certification regressions failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_tests_footprints_and_certify_q7_measurement()))
        fputs("Q7 producer measurement failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_tests_exact_state()))
        fputs("exact-state regressions failed\n", stderr);
    if (ok && !(ok = verify_test_tests_support_enum_properties()))
        fputs("enum-properties regression failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_tests_support_outlet()))
        fputs("outlet support regression failed\n", stderr);
    if (ok && !(ok = verify_test_src_walk_timer()))
        fputs("walk timer regression failed\n", stderr);
    if (ok && !(ok = verify_test_src_walk_seeded_timer()))
        fputs("seeded walk timer regression failed\n", stderr);
    if (ok && !(ok = verify_test_src_walk_stateful_provider()))
        fputs("stateful-provider walk regression failed\n", stderr);
    if (ok && !(ok = verify_test_src_walk_seeded_stateful_provider()))
        fputs("seeded stateful-provider walk regression failed\n", stderr);
    if (ok && !(ok = verify_test_src_walk_after_components()))
        fputs("post-component walk regression failed\n", stderr);
    if (ok && !(ok = verify_test_src_walk_always_components()))
        fputs("always-component walk regression failed\n", stderr);
    if (ok && !(ok = verify_test_src_walk_cancelled()))
        fputs("cancelled walk regression failed\n", stderr);
    if (ok && !(ok = verify_test_session_verify_tests_id_and_enum()))
        fputs("ID/enum regressions failed\n", stderr);
#if !defined(_WIN32)
    if (ok && !(ok = verify_test_process_transport_args_json()))
        fputs("process transport regression failed\n", stderr);
#endif
    if (ok) {
        const char *verify_binary = getenv("EXACT_VERIFY_TEST_BINARY");
        const char *session_binary = getenv("EXACT_SESSION_BINARY");
        if (verify_binary && verify_binary[0] && session_binary && session_binary[0]
            && strcmp(verify_binary, session_binary) != 0) {
            if (!(ok = verify_test_session_verify_tests_release(slice_of(argv[0]))))
                fputs("release close or binary-precedence regression failed\n", stderr);
        } else {
            fputs("SKIP release binary-precedence: requires distinct "
                  "EXACT_VERIFY_TEST_BINARY and EXACT_SESSION_BINARY\n",
                  stderr);
            if (!(ok = verify_test_session_verify_tests_release(slice_of(argv[0]))))
                fputs("release-close regression failed\n", stderr);
        }
    }
    if (ok && !(ok = verify_regressions_restart_replay_closes_session()))
        fputs("restart-replay close regression failed\n", stderr);
    arena_end(arena);
    return ok ? 0 : 1;
}
