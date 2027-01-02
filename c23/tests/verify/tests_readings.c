// session/verify/tests/readings.rs: include after cli-verify.c for private Verify helpers.
#include "tests_readings.h"

#include "../../compiler/selection/cli-session-internal.h"
#include "../../compiler/base/file.h"
#include "../../compiler/selection/verify/served.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static double session_verify_tests_readings_median(double *values, size_t count) {
    for (size_t i = 1; i < count; i++) {
        double value = values[i];
        size_t at = i;
        while (at && values[at - 1] > value) {
            values[at] = values[at - 1];
            at--;
        }
        values[at] = value;
    }
    return count ? values[count / 2] : 0;
}

static struct json *session_verify_tests_readings_walk_json(struct json *value) {
    if (!value)
        return nullptr;
    if (value->kind == JSON_OBJECT) {
        struct json *states = json_get(value, TEXT("states"));
        struct json *events = json_get(value, TEXT("events"));
        struct json *deepest = json_get(value, TEXT("deepest"));
        struct json *elapsed = json_get(value, TEXT("elapsed_ms"));
        if (states && events && deepest && elapsed)
            return value;
        for (uint32_t i = 0; i < value->object.count; i++) {
            struct json *found =
                session_verify_tests_readings_walk_json(&value->object.at[i].value);
            if (found)
                return found;
        }
    } else if (value->kind == JSON_ARRAY) {
        for (uint32_t i = 0; i < value->array.count; i++) {
            struct json *found = session_verify_tests_readings_walk_json(&value->array.at[i]);
            if (found)
                return found;
        }
    }
    return nullptr;
}

static bool session_verify_tests_readings_u64(const struct json *value, struct slice key,
                                              uint64_t *out) {
    return json_is_u64(json_get(value, key), out);
}

static uint64_t session_verify_tests_readings_root_count(const struct json *walk) {
    struct json *roots = json_get(walk, TEXT("roots"));
    return roots && roots->kind == JSON_ARRAY ? roots->array.count : 0;
}

static struct cli_outcome session_verify_tests_readings_verify(struct slice app, uint32_t depth,
                                                               uint64_t states) {
    struct json args = json_object();
    if (depth)
        json_set(&args, TEXT("depth"), json_u64(depth));
    if (states)
        json_set(&args, TEXT("states"), json_u64(states));
    struct cli_outcome outcome = {};
    if (!verify_run_hostless(app, &args, &outcome))
        return (struct cli_outcome){};
    return outcome;
}

static struct slice session_verify_tests_readings_app(struct slice name) {
    return path_join(TEXT("."), name);
}

static bool session_verify_tests_readings_prepare(struct slice app, struct verify_app *prepared,
                                                  struct slice *error) {
    return verify_prepare(app, nullptr, false, prepared, error);
}

static bool session_verify_tests_readings_engine(struct verify_app *prepared,
                                                 struct core_engine_core_engine **engine,
                                                 struct verify_collection_engine **collection,
                                                 struct slice *error) {
    return verify_make_engine(prepared, engine, collection, error);
}

static bool session_verify_tests_readings_open(struct core_engine_core_engine *engine,
                                               struct verify_collection_engine *collection,
                                               struct slice url, struct slice *error) {
    if (collection) {
        if (!verify_collection_engine_open(collection, url, error))
            return false;
        return verify_collection_engine_pump(collection, error);
    }
    struct slice opened = {};
    struct model_refusal refusal = {};
    if (core_engine_core_engine_open(engine, url, &opened, &refusal))
        return true;
    *error = format("{}: {}", refusal.detail, refusal.fix);
    return false;
}

static bool session_verify_tests_readings_input(struct core_engine_core_engine *engine,
                                                struct verify_collection_engine *collection,
                                                struct api_event event, struct slice *error) {
    enum verdict verdict = core_engine_core_engine_post(engine, event);
    if (verdict == VERDICT_QUEUED)
        verdict = core_engine_core_engine_run(engine);
    if (verdict != VERDICT_ACCEPTED) {
        *error = format("input was not accepted: {}", session_verdict_debug(verdict));
        return false;
    }
    return !collection || verify_collection_engine_pump(collection, error);
}

static bool session_verify_tests_readings_find(struct core_engine_core_engine *engine,
                                               struct slice test_id, uint32_t *node,
                                               struct slice *error) {
    struct api_question question = {.kind = API_QUESTION_FIND, .find = {.test_id = test_id}};
    struct answered answered = {};
    enum verdict verdict = VERDICT_ACCEPTED;
    if (!core_engine_core_engine_sync(engine, question, &answered, &verdict)
        || answered.kind != ANSWERED_NODE || !answered.node.some) {
        *error = format("no node has test id `{}`", test_id);
        return false;
    }
    *node = answered.node.value;
    return true;
}

static void session_verify_tests_readings_engine_drop(struct core_engine_core_engine *engine) {
    if (engine)
        core_engine_core_engine_drop(engine);
}

void session_verify_tests_readings_walk(void) {
    static const char *const names[] = {
        "apps/hello", "apps/notes", "apps/web-fixture/routes", "apps/caltrain",
    };
    for (size_t app_index = 0; app_index < sizeof names / sizeof names[0]; app_index++) {
        struct slice name = slice_of((char *)names[app_index]);
        struct slice app = session_verify_tests_readings_app(name);
        struct arena *arena = arena_begin();
        int64_t walk_started = clock_monotonic();
        struct cli_outcome outcome = session_verify_tests_readings_verify(app, 0, 0);
        double total = (double)(clock_monotonic() - walk_started) / 1000000.0;
        struct json *walk = session_verify_tests_readings_walk_json(&outcome.result);
        if (!walk) {
            printf("%s: no walk evidence; %.*s\n", names[app_index],
                   (int)outcome.text.length, outcome.text.at ? outcome.text.at : "");
            arena_end(arena);
            continue;
        }

        struct slice error = {};
        struct verify_app prepared = {};
        int64_t compile_started = clock_monotonic();
        if (!session_verify_tests_readings_prepare(app, &prepared, &error)) {
            printf("%s: prepare refused: %.*s\n", names[app_index], (int)error.length,
                   error.at ? error.at : "");
            arena_end(arena);
            continue;
        }
        double compile_ms = (double)(clock_monotonic() - compile_started) / 1000000.0;
        double built[9] = {}, each[9] = {}, opened[9] = {}, pressed[9] = {};
        bool complete = true;
        for (size_t run = 0; run < 9; run++) {
            struct arena *iteration = arena_begin();
            struct core_engine_core_engine *engine = nullptr;
            struct verify_collection_engine *collection = nullptr;
            int64_t start = clock_monotonic();
            if (!session_verify_tests_readings_engine(&prepared, &engine, &collection, &error)) {
                arena_end(iteration);
                complete = false;
                break;
            }
            built[run] = (double)(clock_monotonic() - start) / 1000000.0;

            start = clock_monotonic();
            if (!session_verify_tests_readings_open(engine, collection, TEXT("/"), &error)) {
                session_verify_tests_readings_engine_drop(engine);
                arena_end(iteration);
                complete = false;
                break;
            }
            opened[run] = (double)(clock_monotonic() - start) / 1000000.0;

            start = clock_monotonic();
            struct api_event back = {.kind = API_EVENT_BACK};
            if (!session_verify_tests_readings_input(engine, collection, back, &error)) {
                session_verify_tests_readings_engine_drop(engine);
                arena_end(iteration);
                complete = false;
                break;
            }
            pressed[run] = (double)(clock_monotonic() - start) / 1000000.0;
            session_verify_tests_readings_engine_drop(engine);

            start = clock_monotonic();
            struct arena *compile_iteration = arena_begin();
            struct verify_app each_prepared = {};
            struct core_engine_core_engine *each_engine = nullptr;
            struct verify_collection_engine *each_collection = nullptr;
            if (!session_verify_tests_readings_prepare(app, &each_prepared, &error)
                || !session_verify_tests_readings_engine(&each_prepared, &each_engine,
                                                         &each_collection, &error)) {
                session_verify_tests_readings_engine_drop(each_engine);
                arena_end(compile_iteration);
                arena_end(iteration);
                complete = false;
                break;
            }
            each[run] = (double)(clock_monotonic() - start) / 1000000.0;
            session_verify_tests_readings_engine_drop(each_engine);
            arena_end(compile_iteration);
            arena_end(iteration);
        }
        uint64_t states = 0, events = 0, deepest = 0, depth = 0, cut = 0, elapsed = 0;
        (void)session_verify_tests_readings_u64(walk, TEXT("states"), &states);
        (void)session_verify_tests_readings_u64(walk, TEXT("events"), &events);
        (void)session_verify_tests_readings_u64(walk, TEXT("deepest"), &deepest);
        (void)session_verify_tests_readings_u64(walk, TEXT("depth"), &depth);
        (void)session_verify_tests_readings_u64(walk, TEXT("cut"), &cut);
        (void)session_verify_tests_readings_u64(walk, TEXT("elapsed_ms"), &elapsed);
        if (complete) {
            printf("%s: %llu states, %llu inputs, depth %llu of %llu, %llu cut, %llu ms walk, "
                   "%.2f ms total, %.1f states/s, %.2f ms a fork; compiled once %.2f ms; "
                   "engine built %.2f ms (compiling each time %.2f ms), open %.2f ms, "
                   "one input %.2f ms\n",
                   names[app_index], (unsigned long long)states, (unsigned long long)events,
                   (unsigned long long)deepest, (unsigned long long)depth,
                   (unsigned long long)cut, (unsigned long long)elapsed, total,
                   states * 1000.0 / (elapsed ? (double)elapsed : 1.0),
                   elapsed / (double)(events + session_verify_tests_readings_root_count(walk)),
                   compile_ms,
                   session_verify_tests_readings_median(built, 9),
                   session_verify_tests_readings_median(each, 9),
                   session_verify_tests_readings_median(opened, 9),
                   session_verify_tests_readings_median(pressed, 9));
        } else {
            printf("%s: internal engine reading refused: %.*s\n", names[app_index],
                   (int)error.length, error.at ? error.at : "");
        }
        arena_end(arena);
    }
}

void session_verify_tests_readings_depth(void) {
    static const uint32_t depths[] = {1, 2, 3, 4, 5, 6, 8, 10, 12};
    struct slice app = session_verify_tests_readings_app(TEXT("apps/web-fixture/routes"));
    for (size_t depth_index = 0; depth_index < sizeof depths / sizeof depths[0]; depth_index++) {
        struct arena *arena = arena_begin();
        struct slice error = {};
        struct verify_app prepared = {};
        if (!session_verify_tests_readings_prepare(app, &prepared, &error)) {
            printf("depth %u: prepare refused: %.*s\n", depths[depth_index],
                   (int)error.length, error.at ? error.at : "");
            arena_end(arena);
            continue;
        }
        double replays[9] = {};
        bool complete = true;
        for (size_t run = 0; run < 9; run++) {
            struct arena *iteration = arena_begin();
            int64_t start = clock_monotonic();
            struct core_engine_core_engine *engine = nullptr;
            struct verify_collection_engine *collection = nullptr;
            if (!session_verify_tests_readings_engine(&prepared, &engine, &collection, &error)
                || !session_verify_tests_readings_open(engine, collection,
                                                       TEXT("/items/1"), &error)) {
                session_verify_tests_readings_engine_drop(engine);
                arena_end(iteration);
                complete = false;
                break;
            }
            uint32_t node = 0;
            if (!session_verify_tests_readings_find(engine, TEXT("increment"), &node, &error)) {
                session_verify_tests_readings_engine_drop(engine);
                arena_end(iteration);
                complete = false;
                break;
            }
            for (uint32_t press = 0; press < depths[depth_index]; press++) {
                struct api_event input = {.kind = API_EVENT_PRESS, .press = {.node = node}};
                if (!session_verify_tests_readings_input(engine, collection, input, &error)) {
                    complete = false;
                    break;
                }
            }
            replays[run] = (double)(clock_monotonic() - start) / 1000000.0;
            session_verify_tests_readings_engine_drop(engine);
            arena_end(iteration);
            if (!complete)
                break;
        }
        struct cli_outcome outcome =
            session_verify_tests_readings_verify(app, depths[depth_index], 100000);
        struct json *walk = session_verify_tests_readings_walk_json(&outcome.result);
        if (!walk) {
            printf("depth %u: no walk evidence; %.*s\n", depths[depth_index],
                   (int)outcome.text.length, outcome.text.at ? outcome.text.at : "");
            arena_end(arena);
            continue;
        }
        uint64_t states = 0, events = 0, elapsed = 0;
        (void)session_verify_tests_readings_u64(walk, TEXT("states"), &states);
        (void)session_verify_tests_readings_u64(walk, TEXT("events"), &events);
        (void)session_verify_tests_readings_u64(walk, TEXT("elapsed_ms"), &elapsed);
        if (complete) {
            printf("depth %u: %llu states, %llu inputs, %llu ms walk, %.2f ms a fork; "
                   "one engine replay to depth %u %.3f ms\n",
                   depths[depth_index], (unsigned long long)states,
                   (unsigned long long)events, (unsigned long long)elapsed,
                   elapsed / (double)(events + session_verify_tests_readings_root_count(walk)),
                   depths[depth_index],
                   session_verify_tests_readings_median(replays, 9));
        } else {
            printf("depth %u: internal replay refused: %.*s\n", depths[depth_index],
                   (int)error.length, error.at ? error.at : "");
        }
        arena_end(arena);
    }
}

static bool session_verify_tests_readings_send(struct session_client *client, struct json op,
                                               struct slice variant) {
    struct json payload = {}, diagnostic = {};
    if (cli_session_call_variant(client, op, variant, &payload, &diagnostic))
        return true;
    struct slice message = cli_session_member_text(&diagnostic, TEXT("message"));
    fprintf(stderr, "reading session operation refused: %.*s\n", (int)message.length,
            message.at ? message.at : "");
    return false;
}

static struct json *session_verify_tests_readings_node(struct json *value) {
    if (!value)
        return nullptr;
    if (value->kind == JSON_OBJECT) {
        struct json *node = json_get(value, TEXT("Node"));
        if (!node)
            node = json_get(value, TEXT("node"));
        if (node && (node->kind == JSON_UNSIGNED || node->kind == JSON_SIGNED))
            return node;
        for (uint32_t i = 0; i < value->object.count; i++) {
            struct json *found =
                session_verify_tests_readings_node(&value->object.at[i].value);
            if (found)
                return found;
        }
    } else if (value->kind == JSON_ARRAY) {
        for (uint32_t i = 0; i < value->array.count; i++) {
            struct json *found = session_verify_tests_readings_node(&value->array.at[i]);
            if (found)
                return found;
        }
    }
    return nullptr;
}

static pid_t session_verify_tests_readings_spawn(const char *binary, struct slice app,
                                                 struct slice dir, int *output) {
    int pipefd[2];
    if (pipe(pipefd) != 0)
        return -1;
    pid_t child = fork();
    if (child < 0) {
        close(pipefd[0]);
        close(pipefd[1]);
        return -1;
    }
    if (child == 0) {
        close(pipefd[0]);
        if (dup2(pipefd[1], STDOUT_FILENO) < 0)
            _exit(126);
        close(pipefd[1]);
        char *app_c = slice_c(app);
        char *dir_c = slice_c(dir);
        char *const argv[] = {(char *)binary, (char *)"--session", app_c, dir_c, nullptr};
        execvp(binary, argv);
        _exit(127);
    }
    close(pipefd[1]);
    *output = pipefd[0];
    return child;
}

static bool session_verify_tests_readings_write(int fd, const char *bytes, size_t length) {
    while (length) {
        ssize_t written = write(fd, bytes, length);
        if (written < 0 && errno == EINTR)
            continue;
        if (written <= 0)
            return false;
        bytes += written;
        length -= (size_t)written;
    }
    return true;
}

static void session_verify_tests_readings_stop(struct session_client *client, FILE *ready,
                                               pid_t child, bool send_close, int *status_out) {
    bool closed = client && send_close
                  && session_verify_tests_readings_send(client, json_text(TEXT("close")),
                                                        TEXT("closed"));
    if (client && client->in) {
        fclose(client->in);
        client->in = nullptr;
    }
    if (client && client->fd > 0) {
        close(client->fd);
        client->fd = -1;
    }
    if (ready)
        fclose(ready);
    if (child > 0) {
        if (!closed)
            (void)kill(child, SIGTERM);
        int status = 0;
        pid_t waited;
        do {
            waited = waitpid(child, &status, 0);
        } while (waited < 0 && errno == EINTR);
        if (status_out)
            *status_out = waited == child ? status : -1;
    }
}

void session_verify_tests_readings_binary(void) {
    struct slice_option binary = environment(TEXT("EXACT_SESSION_BINARY"));
    if (!binary.some || !binary.value.length) {
        fputs("set EXACT_SESSION_BINARY to the combined exact binary to read\n", stderr);
        return;
    }
    struct slice app = session_verify_tests_readings_app(TEXT("apps/web-fixture/routes"));
    double starts[5] = {};
    double turns[2000] = {};
    size_t turn_count = 0;
    for (uint32_t run = 0; run < 5; run++) {
        struct arena *arena = arena_begin();
        struct slice error = {};
        struct slice dir = cli_session_dir(app, &error);
        if (!dir.length) {
            fprintf(stderr, "could not locate session directory: %.*s\n", (int)error.length,
                    error.at ? error.at : "");
            arena_end(arena);
            return;
        }
        int output = -1;
        int64_t start = clock_monotonic();
        pid_t child = session_verify_tests_readings_spawn(slice_c(binary.value), app, dir, &output);
        if (child < 0) {
            perror("start session binary");
            arena_end(arena);
            return;
        }
        FILE *ready = fdopen(output, "r");
        char line[64] = {};
        if (!ready || !fgets(line, sizeof line, ready) || strcmp(line, "ready\n")) {
            fprintf(stderr, "session binary did not say ready: %s\n", line);
            if (ready)
                fclose(ready);
            else
                close(output);
            (void)kill(child, SIGTERM);
            while (waitpid(child, nullptr, 0) < 0 && errno == EINTR) {}
            arena_end(arena);
            return;
        }
        struct session_client client = {};
        if (!cli_session_connect_at(app, TEXT("verify"), &client)) {
            fputs("could not connect to session binary\n", stderr);
            session_verify_tests_readings_stop(nullptr, ready, child, false, nullptr);
            arena_end(arena);
            return;
        }
        if (!session_verify_tests_readings_send(
                &client, OBJECT({TEXT("open"), json_text(TEXT("/items/1"))}),
                TEXT("opened"))) {
            session_verify_tests_readings_stop(&client, ready, child, false, nullptr);
            arena_end(arena);
            return;
        }
        starts[run] = (double)(clock_monotonic() - start) / 1000000.0;
        struct json find =
            OBJECT({TEXT("Find"), OBJECT({TEXT("test_id"), json_text(TEXT("increment"))})});
        struct json answer = {}, diagnostic = {};
        if (!cli_session_call_variant(
                &client, OBJECT({TEXT("sync"), find}), TEXT("answered"), &answer, &diagnostic)) {
            fputs("session has no increment control\n", stderr);
            session_verify_tests_readings_stop(&client, ready, child, false, nullptr);
            arena_end(arena);
            return;
        }
        struct json *node = session_verify_tests_readings_node(&answer);
        uint64_t node_id = 0;
        if (!node || !json_is_u64(node, &node_id)) {
            fputs("session returned no increment node id\n", stderr);
            session_verify_tests_readings_stop(&client, ready, child, false, nullptr);
            arena_end(arena);
            return;
        }
        for (uint32_t turn = 0; turn < 400; turn++) {
            int64_t turn_start = clock_monotonic();
            bool ok = session_verify_tests_readings_send(
                &client,
                OBJECT({TEXT("input"),
                        OBJECT({TEXT("Press"), OBJECT({TEXT("node"), json_u64(node_id)})})}),
                TEXT("verdict"));
            turns[turn_count++] = (double)(clock_monotonic() - turn_start) / 1000000.0;
            if (!ok) {
                session_verify_tests_readings_stop(&client, ready, child, false, nullptr);
                arena_end(arena);
                return;
            }
        }
        int status = 0;
        session_verify_tests_readings_stop(&client, ready, child, true, &status);
        if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
            fprintf(stderr, "session binary exited with status %d\n", status);
            arena_end(arena);
            return;
        }
        arena_end(arena);
    }

    struct arena *arena = arena_begin();
    const char *tmp = getenv("TMPDIR");
    if (!tmp || !tmp[0])
        tmp = "/tmp";
    struct slice path = format("%s/exact-reading-%ld.journal", tmp, (long)getpid());
    int fd = open(slice_c(path), O_CREAT | O_TRUNC | O_WRONLY, 0600);
    if (fd < 0) {
        perror("create reading journal");
        arena_end(arena);
        return;
    }
    int64_t journal_start = clock_monotonic();
    bool journal_ok = true;
    for (uint32_t i = 0; i < 10000; i++) {
        char line[96] = {};
        int length = snprintf(line, sizeof line, "fork open /items/1; press node %u; back\n", i);
        if (length < 0 || (size_t)length >= sizeof line
            || !session_verify_tests_readings_write(fd, line, (size_t)length)
            || !session_verify_tests_readings_write(fd, "done\n", sizeof("done\n") - 1)) {
            journal_ok = false;
            break;
        }
    }
    if (close(fd) != 0 || !journal_ok) {
        perror("write reading journal");
        (void)unlink(slice_c(path));
        arena_end(arena);
        return;
    }
    double journal = (double)(clock_monotonic() - journal_start) / 1000000.0 / 10000.0;
    (void)unlink(slice_c(path));
    printf("%.*s: start to ready and open %.2f ms median of 5; a turn %.3f ms median of 2,000; "
           "two journal appends %.4f ms each\n",
           (int)binary.value.length, binary.value.at,
           session_verify_tests_readings_median(starts, 5),
           session_verify_tests_readings_median(turns, turn_count), journal);
    arena_end(arena);
}

static struct json *session_verify_tests_readings_claim(struct json *value, struct slice fact) {
    if (!value)
        return nullptr;
    if (value->kind == JSON_OBJECT) {
        struct json *name = json_get(value, TEXT("fact"));
        if (name && name->kind == JSON_STRING && slice_equal(name->string, fact))
            return value;
        for (uint32_t i = 0; i < value->object.count; i++) {
            struct json *found =
                session_verify_tests_readings_claim(&value->object.at[i].value, fact);
            if (found)
                return found;
        }
    } else if (value->kind == JSON_ARRAY) {
        for (uint32_t i = 0; i < value->array.count; i++) {
            struct json *found =
                session_verify_tests_readings_claim(&value->array.at[i], fact);
            if (found)
                return found;
        }
    }
    return nullptr;
}

void session_verify_tests_readings_scenes(void) {
    static const char *const names[] = {
        "apps/hello",
        "apps/notes",
        "apps/web-fixture/routes",
        "apps/caltrain",
        "apps/duo-lab",
        "apps/web-fixture/products",
        "apps/web-fixture/feed",
        "apps/web-fixture/pages",
        "apps/web-fixture/events",
        "session/tests/scroll",
        "session/verify/tests/apps/edge",
    };
    for (size_t i = 0; i < sizeof names / sizeof names[0]; i++) {
        struct arena *arena = arena_begin();
        struct slice name = slice_of((char *)names[i]);
        struct cli_outcome outcome =
            session_verify_tests_readings_verify(session_verify_tests_readings_app(name), 0, 0);
        struct json *walk = session_verify_tests_readings_walk_json(&outcome.result);
        printf("%s: ", names[i]);
        if (!walk) {
            printf("no receipt: %.*s\n", (int)outcome.text.length,
                   outcome.text.at ? outcome.text.at : "");
        } else {
            uint64_t states = 0, deepest = 0, depth = 0, cut = 0;
            (void)session_verify_tests_readings_u64(walk, TEXT("states"), &states);
            (void)session_verify_tests_readings_u64(walk, TEXT("deepest"), &deepest);
            (void)session_verify_tests_readings_u64(walk, TEXT("depth"), &depth);
            (void)session_verify_tests_readings_u64(walk, TEXT("cut"), &cut);
            printf("%llu states, deepest %llu of %llu, %llu cut\n",
                   (unsigned long long)states, (unsigned long long)deepest,
                   (unsigned long long)depth, (unsigned long long)cut);
            struct json *controls =
                session_verify_tests_readings_claim(&outcome.result, TEXT("controls"));
            struct json *reachability =
                session_verify_tests_readings_claim(&outcome.result, TEXT("reachability"));
            printf("  %.*s\n  %.*s\n",
                   controls ? (int)json_print(*controls).length : 0,
                   controls ? json_print(*controls).at : "",
                   reachability ? (int)json_print(*reachability).length : 0,
                   reachability ? json_print(*reachability).at : "");
        }
        arena_end(arena);
    }
}
