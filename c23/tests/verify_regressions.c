#include "verify_regressions.h"

#include "../compiler/selection/cli-verify.c"
#include "../compiler/selection/session-serve.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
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

int main(int argc, char **argv) {
    if (argc >= 4 && slice_is(slice_of(argv[1]), "--session"))
        return session_serve_main(slice_of(argv[2]), slice_of(argv[3]), true);

    struct arena *arena = arena_begin();
    bool ok = verify_regressions_linear_constant_is_not_certified();
    if (!ok)
        fputs("linear constant regression failed\n", stderr);
    if (ok && !(ok = verify_regressions_empty_orbit_does_not_append()))
        fputs("empty-orbit append regression failed\n", stderr);
    if (ok && !(ok = verify_regressions_restart_replay_closes_session()))
        fputs("restart-replay close regression failed\n", stderr);
    arena_end(arena);
    return ok ? 0 : 1;
}
