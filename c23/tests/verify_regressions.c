#include "verify_regressions.h"
#include "../compiler/base/flags.h"
#include "../compiler/selection/cli-verify.c"
#include "verify/session_verify_tests_exact_state.h"
#include "verify/session_verify_tests_support_outlet.h"
#include "verify/tests_support_app_calls.h"
#include "verify/tests_support_enum_properties.h"

static bool verify_regressions_children_exited(void);

static bool verify_fixture_close(struct slice app) {
    struct session_client client = {};
    if (!cli_session_connect_at(app, TEXT("close"), &client))
        return true;
    struct slice error = {};
    bool closed = verify_replay_close(&client, &error);
    verify_replay_disconnect(&client);
    if (!closed)
        print_error(format("closing fixture session: {}\n", error));
    return closed;
}

static struct cli_outcome verify_fixture_run(const struct cli_session_params *params) {
    struct slice state = path_join(params->cwd, TEXT(".exact"));
    if (path_exists(state)) {
        print_error(format("fixture already has session state: {}\n", state));
        return (struct cli_outcome){};
    }
    struct cli_outcome outcome = cli_verify_run(params);
    if (!verify_fixture_close(params->cwd) || !verify_regressions_children_exited())
        return (struct cli_outcome){};
    struct file_error error = {};
    if (path_exists(state) && !directory_remove_all(state, &error)) {
        print_error(format("removing fixture state: {}\n", error.text));
        return (struct cli_outcome){};
    }
    return outcome;
}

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
#include "../compiler/selection/verify/authored.c"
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
    struct cli_outcome outcome = verify_fixture_run(&params);
    struct slice response = json_print(outcome.result);
    bool receipt_ok = slice_contains(response, TEXT("single-results"))
                      && slice_contains(response, TEXT(VERIFY_REGRESSIONS_RESTART_EXPECTED));
    unlink(slice_c(app_file));
    rmdir(slice_c(app_dir));
    return receipt_ok;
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
    if (argc >= 4 && slice_is(slice_of(argv[1]), "--session")) {
        struct slice mode = argc >= 5 ? slice_of(argv[4]) : (struct slice){};
        if (slice_is(mode, "verify-replay"))
            return session_serve_replay(slice_of(argv[2]), slice_of(argv[3]));
        return session_serve_main(slice_of(argv[2]), slice_of(argv[3]),
                                  slice_in(mode, "web", "verify", "ios"));
    }
    int manual = verify_regressions_manual(argc, argv);
    if (manual >= 0)
        return manual;

    bool list = argc == 2 && !strcmp(argv[1], "--list-groups");
    const char *group = argc == 3 && !strcmp(argv[1], "--group") ? argv[2] : nullptr;
    if (argc != 1 && !group && !list) {
        fputs("usage: verify_regressions [--group <name>] | --list-groups | "
              "--manual <name> | --session <args...>\n",
              stderr);
        return 2;
    }
    static const struct {
        const char *name;
        bool (*run)(void);
        const char *failure;
    } checks[] = {
        {"regressions", verify_regressions_linear_constant_is_not_certified, "linear constant regression failed"},
        {"regressions", verify_regressions_empty_orbit_does_not_append, "empty-orbit append regression failed"},
        {"authored", verify_test_session_verify_src_authored_tests, "authored-source regression failed"},
        {"verify", verify_test_session_verify_tests_verify, "hostless Verify receipt regression failed"},
        {"verify", verify_test_session_verify_tests_verify_fixtures, "hostless Verify fixture regressions failed"},
        {"verify", verify_test_session_verify_tests_verify_answers, "hostless Verify answers regression failed"},
        {"verify", verify_test_session_verify_tests_verify_termination_entries, "Verify termination-entry regressions failed"},
        {"verify", verify_test_session_verify_tests_verify_packages, "Verify package regressions failed"},
        {"verify", verify_test_session_verify_tests_verify_caltrain, "Caltrain partial-double regression failed"},
        {"requests", verify_test_src_requests_tests, "request failure regressions failed"},
        {"source", verify_test_src_key_tests, "source-key regression failed"},
        {"session", verify_test_session_verify_src_key, "session source-key regression failed"},
        {"source", verify_test_scene_checks, "scene-check regression failed"},
        {"source", verify_test_src_seed, "restored-panic seed regression failed"},
        {"source", verify_test_session_verify_src_results_tests, "results arrival regression failed"},
        {"source", verify_test_termination_tests, "termination recompile regression failed"},
        {"session", verify_test_session_verify_tests_served, "resident-session regressions failed"},
        {"session", verify_test_session_verify_tests_s4_protocol_validate_scene, "S4 protocol/scene regressions failed"},
        {"source", verify_test_session_verify_src_results, "source-results regression failed"},
        {"requests", verify_test_session_verify_src_requests, "session source-requests regression failed"},
        {"requests", verify_test_api_src_scope_tests, "API scope regression failed"},
        {"verify", verify_test_session_verify_api_src_lib, "Verify API library regression failed"},
        {"verify", verify_test_session_verify_api_tests_receipt, "Verify API receipt regression failed"},
        {"session", verify_test_src_child, "child-session regression failed"},
        {"source", verify_test_src_urls_tests, "source URL regression failed"},
        {"symmetry", verify_test_symmetry, "symmetry regression failed"},
#if !defined(_WIN32)
        {"session-cli", verify_regressions_session_cli, "session CLI regressions failed"},
#endif
        {"scripts", verify_test_tests_script_http, "script HTTP regression failed"},
        {"scripts", verify_test_tests_script_secrets, "script secrets regression failed"},
        {"footprints-and-certify", verify_test_session_verify_tests_footprints_and_certify, "footprints/certification regressions failed"},
        {"footprints-and-certify", verify_test_session_verify_tests_footprints_and_certify_q7_measurement, "Q7 producer measurement failed"},
        {"regressions", verify_test_session_verify_tests_exact_state, "exact-state regressions failed"},
        {"support", verify_test_tests_support_enum_properties, "enum-properties regression failed"},
        {"support", verify_test_session_verify_tests_support_outlet, "outlet support regression failed"},
        {"walk", verify_test_src_walk_timer, "walk timer regression failed"},
        {"walk", verify_test_src_walk_seeded_timer, "seeded walk timer regression failed"},
        {"walk", verify_test_src_walk_stateful_provider, "stateful-provider walk regression failed"},
        {"walk", verify_test_src_walk_seeded_stateful_provider, "seeded stateful-provider walk regression failed"},
        {"walk", verify_test_src_walk_after_components, "post-component walk regression failed"},
        {"walk", verify_test_src_walk_always_components, "always-component walk regression failed"},
        {"walk", verify_test_src_walk_cancelled, "cancelled walk regression failed"},
        {"regressions", verify_test_session_verify_tests_id_and_enum, "ID/enum regressions failed"},
#if !defined(_WIN32)
        {"process", verify_test_process_transport_args_json, "process transport regression failed"},
#endif
    };
    if (list) {
        for (size_t i = 0; i < sizeof checks / sizeof checks[0]; i++) {
            size_t j = 0;
            while (j < i && strcmp(checks[j].name, checks[i].name))
                j++;
            if (j == i)
                puts(checks[i].name);
        }
        puts("release");
        return 0;
    }

    struct arena *arena = arena_begin();
    bool ok = true, ran = false;
    for (size_t i = 0; i < sizeof checks / sizeof checks[0]; i++) {
        if (group && strcmp(group, checks[i].name))
            continue;
        ran = true;
        if (!checks[i].run()) {
            fputs(checks[i].failure, stderr);
            fputc('\n', stderr);
            ok = false;
        }
    }
    if (!group || !strcmp(group, "release")) {
        ran = true;
        const char *verify_binary = getenv("EXACT_VERIFY_TEST_BINARY");
        const char *session_binary = getenv("EXACT_SESSION_BINARY");
        if (!verify_binary || !*verify_binary || !session_binary || !*session_binary
            || !strcmp(verify_binary, session_binary))
            fputs("SKIP release binary-precedence: requires distinct "
                  "EXACT_VERIFY_TEST_BINARY and EXACT_SESSION_BINARY\n",
                  stderr);
        struct slice binary = {};
        if (!verify_session_verify_tests_support_program_exact(slice_of(argv[0]), &binary)
            || !verify_test_session_verify_tests_release(binary)) {
            fputs("release close or binary-precedence regression failed\n", stderr);
            ok = false;
        }
    }
    if ((!group || !strcmp(group, "session")) && !verify_regressions_restart_replay_closes_session()) {
        fputs("restart-replay close regression failed\n", stderr);
        ok = false;
    }
    arena_end(arena);
    if (!ran) {
        fprintf(stderr, "unknown group: %s\n", group);
        return 2;
    }
    return ok ? 0 : 1;
}
