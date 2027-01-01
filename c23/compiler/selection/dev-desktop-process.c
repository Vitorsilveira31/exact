// cli/src/ops/dev/{linux,windows}.rs: ownership of a launched desktop app process.
#ifndef _WIN32
#define _GNU_SOURCE
#endif
#include "dev-desktop-process.h"
#include "../base/file.h"

#ifdef _WIN32
#include "../base/windows-text.h"
#include <windows.h>
#include <wchar.h>

static bool windows_quote(struct builder *out, struct slice word) {
    if (memchr(word.at, '\0', word.length))
        return false;
    put_byte(out, '"');
    uint32_t slashes = 0;
    for (uint32_t i = 0; i < word.length; i++) {
        char c = word.at[i];
        if (c == '\\') {
            slashes++;
            continue;
        }
        if (c == '"') {
            for (uint32_t n = 0; n < slashes * 2 + 1; n++)
                put_byte(out, '\\');
            put_byte(out, '"');
            slashes = 0;
            continue;
        }
        while (slashes) {
            put_byte(out, '\\');
            slashes--;
        }
        put_byte(out, c);
    }
    for (uint32_t n = 0; n < slashes * 2; n++)
        put_byte(out, '\\');
    put_byte(out, '"');
    return true;
}

bool dev_desktop_process_start(struct dev_desktop_process *self, struct slice executable,
                               struct slice_list arguments, struct slice directory,
                               struct file_error *error) {
    if (!self || self->owned || !executable.length)
        return false;
    struct builder command = {};
    if (!windows_quote(&command, executable))
        return false;
    EACH (argument, arguments) {
        put_byte(&command, ' ');
        if (!windows_quote(&command, *argument))
            return false;
    }
    wchar_t *application = nullptr, *line = nullptr, *cwd = nullptr;
    if (!windows_wide(executable, &application, error)
        || !windows_wide(built(&command), &line, error)
        || (directory.length && !windows_wide(directory, &cwd, error)))
        return false;
    STARTUPINFOW startup = {.cb = sizeof startup};
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(application, line, nullptr, nullptr, FALSE, 0, nullptr,
                        directory.length ? cwd : nullptr, &startup, &process))
        return windows_fail(GetLastError(), error);
    CloseHandle(process.hThread);
    self->native = (intptr_t)process.hProcess;
    self->owned = true;
    return true;
}

static HANDLE process_handle(const struct dev_desktop_process *self) {
    return (HANDLE)self->native;
}

bool dev_desktop_process_poll(struct dev_desktop_process *self,
                              enum dev_desktop_process_state *state, int *exit_code,
                              struct file_error *error) {
    if (!self || !self->owned || !state)
        return false;
    DWORD wait = WaitForSingleObject(process_handle(self), 0);
    if (wait == WAIT_TIMEOUT) {
        *state = DEV_DESKTOP_PROCESS_RUNNING;
        return true;
    }
    if (wait != WAIT_OBJECT_0)
        return windows_fail(GetLastError(), error);
    DWORD code = 0;
    if (!GetExitCodeProcess(process_handle(self), &code))
        return windows_fail(GetLastError(), error);
    *state = DEV_DESKTOP_PROCESS_EXITED;
    if (exit_code)
        *exit_code = (int)code;
    CloseHandle(process_handle(self));
    self->native = 0;
    self->owned = false;
    return true;
}

bool dev_desktop_process_wait(struct dev_desktop_process *self, int *exit_code,
                              struct file_error *error) {
    if (!self || !self->owned)
        return false;
    if (WaitForSingleObject(process_handle(self), INFINITE) != WAIT_OBJECT_0)
        return windows_fail(GetLastError(), error);
    enum dev_desktop_process_state state;
    return dev_desktop_process_poll(self, &state, exit_code, error);
}

bool dev_desktop_process_terminate(struct dev_desktop_process *self, struct file_error *error) {
    if (!self || !self->owned)
        return true;
    if (!TerminateProcess(process_handle(self), 1))
        return windows_fail(GetLastError(), error);
    return dev_desktop_process_wait(self, nullptr, error);
}

bool dev_desktop_process_dispose(struct dev_desktop_process *self, struct file_error *error) {
    if (!self || !self->owned)
        return true;
    enum dev_desktop_process_state state;
    if (!dev_desktop_process_poll(self, &state, nullptr, error))
        return false;
    if (state == DEV_DESKTOP_PROCESS_RUNNING) {
        if (error)
            *error = file_error_other(TEXT("refusing to dispose a live child process"));
        return false;
    }
    return true;
}

#else
#include <errno.h>
#include <signal.h>
#include <spawn.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

static struct file_error process_error(int code) {
    errno = code;
    return file_error_last();
}

static char *process_word(struct slice text) {
    char *out = allocate((size_t)text.length + 1);
    memcpy(out, text.at, text.length);
    out[text.length] = '\0';
    return out;
}

static bool has_nul(struct slice text) {
    return memchr(text.at, '\0', text.length) != nullptr;
}

bool dev_desktop_process_start(struct dev_desktop_process *self, struct slice executable,
                               struct slice_list arguments, struct slice directory,
                               struct file_error *error) {
    if (!self || self->owned || !executable.length || has_nul(executable)
        || (directory.length && has_nul(directory)))
        return false;
    struct slice_list words = {};
    PUSH(&words, executable);
    EACH (argument, arguments) {
        if (has_nul(*argument))
            return false;
        PUSH(&words, *argument);
    }
    char **argv = allocate((size_t)(words.count + 1) * sizeof *argv);
    for (uint32_t i = 0; i < words.count; i++)
        argv[i] = process_word(words.at[i]);
    argv[words.count] = nullptr;
    posix_spawn_file_actions_t actions;
    int code = posix_spawn_file_actions_init(&actions);
    if (code) {
        if (error)
            *error = process_error(code);
        return false;
    }
#if defined(__GLIBC__) || defined(__APPLE__)
    if (directory.length) {
#ifdef __APPLE__
        code = posix_spawn_file_actions_addchdir(&actions, process_word(directory));
#else
        code = posix_spawn_file_actions_addchdir_np(&actions, process_word(directory));
#endif
        if (code) {
            posix_spawn_file_actions_destroy(&actions);
            if (error)
                *error = process_error(code);
            return false;
        }
    }
#else
    if (directory.length) {
        posix_spawn_file_actions_destroy(&actions);
        if (error)
            *error = file_error_other(TEXT("child working directory is unsupported on this POSIX host"));
        return false;
    }
#endif
    pid_t child = 0;
    code = posix_spawnp(&child, argv[0], &actions, nullptr, argv, environ);
    posix_spawn_file_actions_destroy(&actions);
    if (code) {
        if (error)
            *error = process_error(code);
        return false;
    }
    self->native = (intptr_t)child;
    self->owned = true;
    return true;
}

bool dev_desktop_process_poll(struct dev_desktop_process *self,
                              enum dev_desktop_process_state *state, int *exit_code,
                              struct file_error *error) {
    if (!self || !self->owned || !state)
        return false;
    int status = 0;
    pid_t result;
    do {
        result = waitpid((pid_t)self->native, &status, WNOHANG);
    } while (result < 0 && errno == EINTR);
    if (result == 0) {
        *state = DEV_DESKTOP_PROCESS_RUNNING;
        return true;
    }
    if (result < 0) {
        if (error)
            *error = file_error_last();
        return false;
    }
    *state = DEV_DESKTOP_PROCESS_EXITED;
    if (exit_code)
        *exit_code = WIFEXITED(status) ? WEXITSTATUS(status)
                                      : WIFSIGNALED(status) ? 128 + WTERMSIG(status) : 1;
    self->native = 0;
    self->owned = false;
    return true;
}

bool dev_desktop_process_wait(struct dev_desktop_process *self, int *exit_code,
                              struct file_error *error) {
    if (!self || !self->owned)
        return false;
    int status = 0;
    pid_t result;
    do {
        result = waitpid((pid_t)self->native, &status, 0);
    } while (result < 0 && errno == EINTR);
    if (result < 0) {
        if (error)
            *error = file_error_last();
        return false;
    }
    if (exit_code)
        *exit_code = WIFEXITED(status) ? WEXITSTATUS(status)
                                      : WIFSIGNALED(status) ? 128 + WTERMSIG(status) : 1;
    self->native = 0;
    self->owned = false;
    return true;
}

bool dev_desktop_process_terminate(struct dev_desktop_process *self, struct file_error *error) {
    if (!self || !self->owned)
        return true;
    if (kill((pid_t)self->native, SIGKILL) && errno != ESRCH) {
        if (error)
            *error = file_error_last();
        return false;
    }
    return dev_desktop_process_wait(self, nullptr, error);
}

bool dev_desktop_process_dispose(struct dev_desktop_process *self, struct file_error *error) {
    if (!self || !self->owned)
        return true;
    enum dev_desktop_process_state state;
    if (!dev_desktop_process_poll(self, &state, nullptr, error))
        return false;
    if (state == DEV_DESKTOP_PROCESS_RUNNING) {
        if (error)
            *error = file_error_other(TEXT("refusing to dispose a live child process"));
        return false;
    }
    return true;
}
#endif
