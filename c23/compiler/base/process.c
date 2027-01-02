// The process and its surroundings: environment, directories, clocks, standard input and child processes.
// Child processes are started with fork and execvp, which search the PATH of the environment as
// `Command` does, and report a failed start through a close-on-exec pipe.
#ifndef _WIN32
#include "command.h"
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#ifdef __APPLE__
#include <crt_externs.h>
#include <mach-o/dyld.h>
#endif

// The error of an OS error number. The number is put back in `errno`, which the error text reads.
static struct file_error error_of(int code) {
    errno = code;
    return file_error_last();
}

static bool fail(int code, struct file_error *error) {
    if (error) *error = error_of(code);
    return false;
}

// Whether a name or a word holds a NUL byte, which a system call cannot take.
static bool has_nul(struct slice text) {
    return memchr(text.at, '\0', text.length) != nullptr;
}

// The error for a NUL byte in a directory or a word, as `Command::spawn` gives it.
static bool fail_nul(struct file_error *error) {
    if (error) *error = file_error_of(FILE_INVALID_INPUT, TEXT("nul byte found in provided data"));
    return false;
}

// A terminated copy of text, for a system call.
static char *terminated(struct slice text) {
    char *copy = allocate((size_t)text.length + 1);
    memcpy(copy, text.at, text.length);
    return copy;
}

struct slice_option environment(struct slice name) {
    struct slice_option result = {};
    if (has_nul(name)) return result;
    const char *value = getenv(terminated(name));
    if (!value) return result;
    result.some = true;
    result.value = slice_copy(slice_of(value));
    return result;
}

// `env::temp_dir`: TMPDIR when it is set, and /tmp otherwise.
struct slice directory_temporary(void) {
    struct slice_option set = environment(TEXT("TMPDIR"));
    return set.some ? set.value : TEXT("/tmp");
}

bool directory_current(struct slice *out, struct file_error *error) {
    size_t room = 4096;
    while (true) {
        char *buffer = allocate(room);
        if (getcwd(buffer, room)) {
            *out = slice_of(buffer);
            return true;
        }
        if (errno != ERANGE) {
            int code = errno;
            if (error) *error = error_of(code);
            return false;
        }
        room *= 2;
    }
}

bool program_path(struct slice *out, struct file_error *error) {
#ifdef __APPLE__
    uint32_t size = 0;
    _NSGetExecutablePath(nullptr, &size);
    char *buffer = allocate(size + 1);
    if (_NSGetExecutablePath(buffer, &size) != 0) {
        if (error) *error = file_error_other(TEXT("the executable path is too long"));
        return false;
    }
    *out = slice_of(buffer);
    return true;
#else
    char *buffer = allocate(4096);
    ssize_t got = readlink("/proc/self/exe", buffer, 4095);
    if (got < 0) {
        int code = errno;
        if (error) *error = error_of(code);
        return false;
    }
    *out = (struct slice){buffer, (uint32_t)got};
    return true;
#endif
}

uint32_t process_id(void) {
    return (uint32_t)getpid();
}

static int64_t clock_of(clockid_t which) {
    struct timespec now;
    clock_gettime(which, &now);
    return (int64_t)now.tv_sec * 1000000000 + now.tv_nsec;
}

int64_t clock_now(void) {
    return clock_of(CLOCK_REALTIME);
}
int64_t clock_monotonic(void) {
    return clock_of(CLOCK_MONOTONIC);
}

void pause_for(int64_t nanoseconds) {
    if (nanoseconds <= 0) return;
    struct timespec rest = {nanoseconds / 1000000000, nanoseconds % 1000000000};
    while (nanosleep(&rest, &rest) != 0 && errno == EINTR) {
    }
}

uint64_t random_u64(void) {
    uint64_t value = 0;
    struct file_error error = {};
    if (!random_fill(&value, sizeof value, &error))
        panic(error.text);
    return value;
}

// Reads standard input to its end, or to the line break when `line` is set. A line is read a byte at a time,
// so that the bytes after it stay unread for the next call; the whole input is read in blocks.
static bool read_input(bool line, struct slice *out, struct file_error *error) {
    struct u8_list bytes = {};
    while (true) {
        if (bytes.room - bytes.count < 4096) list_grow((void **)&bytes.at, &bytes.room, bytes.count, 4096, 1);
        size_t size = line ? 1 : bytes.room - bytes.count;
        ssize_t got = read(0, bytes.at + bytes.count, size);
        if (got < 0 && errno == EINTR) continue;
        if (got < 0) {
            int code = errno;
            if (error) *error = error_of(code);
            return false;
        }
        if (got == 0) break;
        bytes.count += (uint32_t)got;
        if (line && bytes.at[bytes.count - 1] == '\n') break;
    }
    *out = text_of_bytes(bytes);
    return true;
}

bool input_read_all(struct slice *out, struct file_error *error) {
    struct slice text;
    if (!read_input(false, &text, error)) return false;
    *out = text;
    return true;
}

bool input_read_line(struct slice *out, struct file_error *error) {
    struct slice text;
    if (!read_input(true, &text, error)) return false;
    *out = text;
    return true;
}

// A pipe whose ends close on exec, so that only the ends given to the child stay open there.
static bool make_pipe(int fds[2]) {
    if (pipe(fds) != 0) return false;
    fcntl(fds[0], F_SETFD, FD_CLOEXEC);
    fcntl(fds[1], F_SETFD, FD_CLOEXEC);
    return true;
}

// The descriptors of a child, by stream: the child's end of each pipe, and the parent's.
struct streams {
    int child[3];
    int parent[3];
};

// Opens the file descriptors that the child gets for one stream.
static bool open_stream(enum process_stream mode, int index, struct streams *s) {
    s->child[index] = -1;
    s->parent[index] = -1;
    if (mode == PROCESS_SHARED) return true;
    if (mode == PROCESS_DISCARDED) {
        s->child[index] = open("/dev/null", index == 0 ? O_RDONLY : O_WRONLY);
        return s->child[index] >= 0;
    }
    int fds[2];
    if (!make_pipe(fds)) return false;
    bool reader_is_child = index == 0;
    s->child[index] = reader_is_child ? fds[0] : fds[1];
    s->parent[index] = reader_is_child ? fds[1] : fds[0];
    return true;
}

static void close_if_open(int fd) {
    if (fd >= 0) close(fd);
}

// The error of a child whose directory cannot be entered. macOS's posix_spawnp reports a bare program name
// as missing; elsewhere, and for a program name with a slash, the error of chdir is reported.
static int chdir_error(const char *program) {
#ifdef __APPLE__
    if (!strchr(program, '/')) return ENOENT;
#endif
    return errno;
}

// Runs in the child after fork: the directory, the standard streams, then the program. A failure is
// written to `report` as the error number, and the child ends.
static void run_child(const char *directory, const struct streams *s, int report, char *const *argv) {
    int code = 0;
    if (directory && chdir(directory) != 0) code = chdir_error(argv[0]);
    for (int i = 0; i < 3 && code == 0; i++) {
        if (s->child[i] >= 0 && dup2(s->child[i], i) < 0) code = errno;
    }
    if (code == 0) {
        signal(SIGPIPE, SIG_DFL);
        execvp(argv[0], argv);
        code = errno;
    }
    write(report, &code, sizeof code);
    _exit(127);
}

// The arguments as a terminated array of terminated strings.
static char *const *argument_vector(struct slice_list words) {
    char **argv = allocate(sizeof(char *) * (words.count + 1));
    for (uint32_t i = 0; i < words.count; i++) {
        char *word = allocate(words.at[i].length + 1);
        memcpy(word, words.at[i].at, words.at[i].length);
        argv[i] = word;
    }
    return argv;
}

// The output of a captured stream, as it arrives; the file is read while the input is written.
struct capture {
    int fd;
    struct u8_list bytes;
};

// Moves the input to the child, and the captured output back, until every stream is finished.
static bool exchange(const struct streams *s, struct slice input, bool has_input,
                     struct capture captures[2], void *token, bool (*cancelled)(void *)) {
    uint32_t written = 0;
    bool input_open = has_input && s->parent[0] >= 0;
    if (!has_input) close_if_open(s->parent[0]);
    while (true) {
        struct pollfd fds[3];
        uint32_t count = 0;
        int indexes[3];
        if (input_open) {
            fds[count] = (struct pollfd){s->parent[0], POLLOUT, 0};
            indexes[count++] = 0;
        }
        for (int i = 0; i < 2; i++) {
            if (captures[i].fd < 0) continue;
            fds[count] = (struct pollfd){captures[i].fd, POLLIN, 0};
            indexes[count++] = i + 1;
        }
        if (count == 0) return true;
        if (cancelled && cancelled(token)) {
            if (input_open) close(s->parent[0]);
            errno = ECANCELED;
            return false;
        }
        if (poll(fds, count, cancelled ? 50 : -1) < 0) {
            if (errno == EINTR) continue;
            if (input_open) close(s->parent[0]);
            return false;
        }
        for (uint32_t k = 0; k < count; k++) {
            if (!fds[k].revents) continue;
            if (indexes[k] == 0) {
                ssize_t put_now = write(s->parent[0], input.at + written, input.length - written);
                if (put_now > 0)
                    written += (uint32_t)put_now;
                else if (put_now < 0 && (errno == EAGAIN || errno == EINTR))
                    continue;
                else
                    written = input.length; // the child has closed its end: the rest is not wanted
                if (written >= input.length) {
                    close(s->parent[0]);
                    input_open = false;
                }
                continue;
            }
            struct capture *c = &captures[indexes[k] - 1];
            uint8_t chunk[4096];
            ssize_t got = read(c->fd, chunk, sizeof chunk);
            if (got < 0 && errno == EINTR) continue;
            if (got <= 0) {
                close(c->fd);
                c->fd = -1;
                continue;
            }
            if (c->bytes.room - c->bytes.count < (uint32_t)got)
                list_grow((void **)&c->bytes.at, &c->bytes.room, c->bytes.count, (uint32_t)got, 1);
            memcpy(c->bytes.at + c->bytes.count, chunk, (size_t)got);
            c->bytes.count += (uint32_t)got;
        }
    }
}

// Reads the child's report of a failed start: its error number, or none when the program started.
static int read_report(int fd) {
    int code = 0;
    ssize_t got;
    do
        got = read(fd, &code, sizeof code);
    while (got < 0 && errno == EINTR);
    close(fd);
    return got == (ssize_t)sizeof code ? code : 0;
}

// Runs a program and waits for its end. The standard streams that are captured are read at the same
// time as the input is written, so no pipe fills up and blocks.
bool process_run_cancellable(const struct process *process, struct process_result *out,
                             struct file_error *error, void *token, bool (*cancelled)(void *)) {
    *out = (struct process_result){};
    if (cancelled && cancelled(token)) return fail(ECANCELED, error);
    if (process->words.count == 0) return fail(ENOENT, error);
    if (has_nul(process->directory)) return fail_nul(error);
    for (uint32_t i = 0; i < process->words.count; i++)
        if (has_nul(process->words.at[i])) return fail_nul(error);
    struct streams s;
    int report[2];
    bool has_input = process->input.some;
    if (!open_stream(has_input ? PROCESS_CAPTURED : PROCESS_SHARED, 0, &s)) return fail(errno, error);
    if (!open_stream(process->output, 1, &s) || !open_stream(process->errors, 2, &s) || !make_pipe(report))
        return fail(errno, error);
    // A write to a full pipe must not wait: the output is read in the same loop.
    if (has_input) fcntl(s.parent[0], F_SETFL, fcntl(s.parent[0], F_GETFL) | O_NONBLOCK);
    char *const *argv = argument_vector(process->words);
    const char *directory = process->directory.length ? terminated(process->directory) : nullptr;
    struct sigaction ignore = {}, previous_pipe;
    ignore.sa_handler = SIG_IGN;
    if (has_input) sigaction(SIGPIPE, &ignore, &previous_pipe);
    pid_t child = fork();
    if (child == 0) {
        close(report[0]);
        if (cancelled && setpgid(0, 0) < 0) {
            int code = errno;
            write(report[1], &code, sizeof code);
            _exit(127);
        }
        run_child(directory, &s, report[1], argv);
    }
    close(report[1]);
    for (int i = 0; i < 3; i++)
        close_if_open(s.child[i]);
    if (child < 0) {
        int code = errno;
        close(report[0]);
        for (int i = 0; i < 3; i++)
            close_if_open(s.parent[i]);
        if (has_input) sigaction(SIGPIPE, &previous_pipe, nullptr);
        return fail(code, error);
    }
    int failed = read_report(report[0]);
    struct capture captures[2] = {{s.parent[1], {}}, {s.parent[2], {}}};
    bool exchanged = exchange(&s, process->input.value, has_input, captures, token, cancelled);
    int io_error = exchanged ? 0 : errno;
    if (!exchanged) {
        close_if_open(captures[0].fd);
        close_if_open(captures[1].fd);
    }
    int status = 0;
    for (;;) {
        if (cancelled && (io_error || cancelled(token))) {
            if (!io_error) io_error = ECANCELED;
            if (!failed) (void)kill(-child, SIGKILL);
            cancelled = nullptr;
        }
        pid_t waited = waitpid(child, &status, cancelled ? WNOHANG : 0);
        if (waited == child) break;
        if (waited < 0 && errno != EINTR) {
            if (!io_error) io_error = errno;
            break;
        }
        if (!waited) pause_for(10000000);
    }
    if (has_input) sigaction(SIGPIPE, &previous_pipe, nullptr);
    if (failed) return fail(failed, error);
    if (io_error) return fail(io_error, error);
    out->code = WIFEXITED(status) ? WEXITSTATUS(status) : -1;
    out->output = text_of_bytes(captures[0].bytes);
    out->errors = text_of_bytes(captures[1].bytes);
    return true;
}

bool process_run(const struct process *process, struct process_result *out, struct file_error *error) {
    return process_run_cancellable(process, out, error, nullptr, nullptr);
}
#endif
