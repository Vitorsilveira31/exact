// session/verify/tests/release.rs
#include "tests_release.h"
#include "session_verify_tests_support_program.h"

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

static void tests_release_kill(pid_t pid) {
    (void)kill(pid, SIGKILL);
    while (waitpid(pid, nullptr, 0) < 0 && errno == EINTR) {
    }
}

static bool tests_release_wait(pid_t pid, int64_t deadline) {
    while (clock_monotonic() < deadline) {
        int raw;
        pid_t waited = waitpid(pid, &raw, WNOHANG);
        if (waited == pid)
            return WIFEXITED(raw) && WEXITSTATUS(raw) == 0 && clock_monotonic() < deadline;
        if (waited < 0 && errno != EINTR)
            return false;
        nanosleep(&(struct timespec){.tv_nsec = 10000000}, nullptr);
    }
    tests_release_kill(pid);
    return false;
}

static const char tests_release_long_app[] =
    "component App:\n"
    "  state count = 3\n"
    "  derive work = range(110).map(i => range(110).map(j => (i * j + count) % 7).filter(n => "
    "n > 3).length)\n"
    "  action add(n: number):\n"
    "    count = (count + n) % 1000\n"
    "  view:\n"
    "    main:\n"
    "      text `${sum(work)}`\n"
    "      for n in range(40) key=n:\n"
    "        button `Add ${n}` press=add(n + 1)\n";

static bool tests_release_write_app(struct slice path) {
    FILE *file = fopen(slice_c(path), "wb");
    if (!file)
        return false;
    size_t length = sizeof tests_release_long_app - 1;
    bool wrote = fwrite(tests_release_long_app, 1, length, file) == length;
    return fclose(file) == 0 && wrote;
}

static bool tests_release_start(struct slice binary, struct slice app, struct slice dir,
                                struct verify_child_process *process) {
    int ready_pipe[2] = {-1, -1};
    if (pipe(ready_pipe) != 0)
        return false;
    pid_t pid = fork();
    if (pid < 0) {
        close(ready_pipe[0]);
        close(ready_pipe[1]);
        return false;
    }
    if (pid == 0) {
        close(ready_pipe[0]);
        int nullfd = open("/dev/null", O_RDONLY);
        if (nullfd >= 0) {
            (void)dup2(nullfd, STDIN_FILENO);
            if (nullfd > STDERR_FILENO)
                close(nullfd);
        }
        (void)dup2(ready_pipe[1], STDOUT_FILENO);
        close(ready_pipe[1]);
        char *exe = slice_c(binary);
        char *app_path = slice_c(app);
        char *session_dir = slice_c(dir);
        char *const args[] = {exe, (char *)"--session", app_path, session_dir,
                              (char *)"verify", nullptr};
        execv(exe, args);
        _exit(127);
    }
    close(ready_pipe[1]);
    FILE *ready = fdopen(ready_pipe[0], "r");
    if (!ready) {
        close(ready_pipe[0]);
        tests_release_kill(pid);
        return false;
    }
    *process = (struct verify_child_process){.pid = (int32_t)pid, .ready = ready};
    return true;
}

static bool tests_release_close_during_walk(struct slice binary) {
    struct slice root = format("{}/exact-release-close-{}-{}",
                               directory_temporary(), (uint64_t)process_id(),
                               clock_monotonic());
    struct file_error io = {};
    if (!directory_make(root, &io))
        return false;
    struct slice app_file = path_join(root, TEXT("app.contract"));
    struct slice session_dir = path_join(root, TEXT("session"));
    bool ok = directory_make(session_dir, &io) && tests_release_write_app(app_file);
    struct verify_child_process process = {.pid = -1};
    struct verify_child_client client = {.fd = -1};
    struct slice error = {};
    if (ok)
        ok = tests_release_start(binary, root, session_dir, &process);
    struct slice ready = {};
    if (ok) {
        struct pollfd pipe = {.fd = fileno(process.ready), .events = POLLIN};
        ok = poll(&pipe, 1, 10000) > 0 && verify_child_process_ready(&process, &ready, &error);
        fclose(process.ready);
        process.ready = nullptr;
    }
    if (ok)
        ok = verify_child_client_connect(session_dir, &client, &error);
    if (ok) {
        struct timeval timeout = {.tv_sec = 10};
        ok = setsockopt(client.fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout) == 0;
    }
    struct slice handle = {};
    struct json request = json_object();
    if (ok)
        ok = verify_child_client_start(&client, &request, &handle, &error);

    if (ok) {
        struct verify_child_wait_result early =
            verify_child_client_wait(&client, handle, 1000);
        ok = early.kind == VERIFY_CHILD_WAIT_MISSED;
    }
    int64_t deadline = clock_monotonic() + INT64_C(10000000000);
    bool close_sent = false;
    if (client.fd >= 0) {
        if (ok)
            close_sent = verify_child_client_close(&client, &error);
        verify_child_client_disconnect(&client);
    }
    if (close_sent)
        ok = tests_release_wait(process.pid, deadline);
    else if (process.pid > 0)
        tests_release_kill(process.pid);
    struct file_error ignored = {};
    directory_remove_all(root, &ignored);
    return ok && close_sent;
}

static bool tests_release_declared_binary_precedes_session_override(struct slice release_binary) {
    const char *explicit_value = getenv("EXACT_VERIFY_TEST_BINARY");
    const char *session_value = getenv("EXACT_SESSION_BINARY");
    if (!explicit_value || !explicit_value[0] || !session_value || !session_value[0])
        return true;

    struct slice explicit_binary = slice_of(explicit_value);
    struct slice session_override = slice_of(session_value);
    if (slice_equal(explicit_binary, session_override))
        return true;
    if (!slice_equal(explicit_binary, release_binary))
        return false;

    struct slice selected = {};
    return verify_session_verify_tests_support_program_exact(session_override, &selected)
           && slice_equal(selected, release_binary)
           && !slice_equal(selected, session_override);
}

bool verify_test_session_verify_tests_release(struct slice release_binary) {
    if (!release_binary.length)
        return false;
    return tests_release_close_during_walk(release_binary)
           && tests_release_declared_binary_precedes_session_override(release_binary);
}
