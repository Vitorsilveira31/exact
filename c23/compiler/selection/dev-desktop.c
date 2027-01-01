// cli/src/ops/linux.rs and cli/src/ops/windows.rs: desktop development dispatch.
#include "dev-desktop.h"
#include "dev-desktop-build-linux.h"
#include "dev-desktop-build-windows.h"
#include "dev-desktop-process.h"
#include "../base/file.h"
#include <stdio.h>
#include <stdlib.h>

static bool desktop_has_flag(const struct cli_session_params *params, struct slice name) {
    EACH (arg, params->argv)
        if (slice_equal(*arg, name))
            return true;
    return false;
}

static struct slice desktop_error(struct slice platform, struct slice detail) {
    return format("exact dev {}: {}", platform, detail);
}

struct desktop_watch_file {
    struct slice path;
    uint64_t size;
    int64_t modified, changed;
};
LIST(desktop_watch_file_list, struct desktop_watch_file);

static bool desktop_watch_ignored(struct slice name) {
    return !name.length || name.at[0] == '.' || slice_equal(name, TEXT("target"))
           || slice_equal(name, TEXT("node_modules"));
}

static void desktop_watch_walk(struct slice dir, struct desktop_watch_file_list *files) {
    struct directory_entry_list entries = {};
    if (!directory_entries(dir, &entries, nullptr))
        return;
    EACH (entry, entries) {
        if (desktop_watch_ignored(entry->name))
            continue;
        struct file_information info = {};
        if (!file_status(entry->path, &info, nullptr))
            continue;
        if (info.kind == FILE_DIRECTORY) {
            desktop_watch_walk(entry->path, files);
        } else if (info.kind == FILE_REGULAR) {
            PUSH(files, ((struct desktop_watch_file){entry->path, info.size, info.modified,
                                                      info.changed}));
        }
    }
}

static int desktop_watch_order(const void *left, const void *right) {
    const struct desktop_watch_file *a = left, *b = right;
    return path_order(a->path, b->path);
}

static struct desktop_watch_file_list desktop_watch_capture(struct slice root) {
    struct desktop_watch_file_list files = {};
    desktop_watch_walk(root, &files);
    if (files.count > 1)
        qsort(files.at, files.count, sizeof *files.at, desktop_watch_order);
    return files;
}

static bool desktop_watch_equal(const struct desktop_watch_file_list *a,
                                const struct desktop_watch_file_list *b) {
    if (a->count != b->count)
        return false;
    for (uint32_t i = 0; i < a->count; i++) {
        const struct desktop_watch_file *x = &a->at[i], *y = &b->at[i];
        if (!slice_equal(x->path, y->path) || x->size != y->size || x->modified != y->modified
            || x->changed != y->changed)
            return false;
    }
    return true;
}

static bool desktop_linux_launch(const struct dev_desktop_linux_product *product,
                                 struct dev_desktop_process *process, struct slice *error) {
    struct file_error why = {};
    if (dev_desktop_process_start(process, product->executable,
                                  LIST_OF(struct slice_list, TEXT("--dev")),
                                  product->directory, &why))
        return true;
    if (error)
        *error = format("Linux development runner could not start: {}", why.text);
    return false;
}

static bool desktop_linux_run(const struct cli_session_params *params, bool once,
                              struct slice *error) {
    struct desktop_watch_file_list seen = desktop_watch_capture(params->cwd);
    struct dev_desktop_linux_product current = {};
    if (!dev_desktop_linux_build(params, &current, error))
        return false;
    if (once)
        return true;

    struct dev_desktop_process child = {};
    if (!desktop_linux_launch(&current, &child, error)) {
        directory_remove_all(current.directory, nullptr);
        return false;
    }
    for (;;) {
        enum dev_desktop_process_state state;
        int code = 0;
        if (!dev_desktop_process_poll(&child, &state, &code, nullptr)) {
            if (error)
                *error = TEXT("could not inspect the Linux development runner process");
            directory_remove_all(current.directory, nullptr);
            return false;
        }
        if (state == DEV_DESKTOP_PROCESS_EXITED) {
            directory_remove_all(current.directory, nullptr);
            if (code) {
                if (error)
                    *error = format("Linux host exited with status {}", (int64_t)code);
                return false;
            }
            return true;
        }
        pause_for(200000000LL);
        struct desktop_watch_file_list now = desktop_watch_capture(params->cwd);
        if (desktop_watch_equal(&seen, &now))
            continue;
        seen = now;

        struct dev_desktop_linux_product next = {};
        struct slice build_error = {};
        if (!dev_desktop_linux_build(params, &next, &build_error)) {
            fprintf(stderr, "exact dev (linux): build failed\n%.*s\n",
                    (int)build_error.length, build_error.at);
            continue;
        }
        if (!dev_desktop_process_terminate(&child, nullptr)) {
            directory_remove_all(next.directory, nullptr);
            if (error)
                *error = TEXT("could not stop the previous Linux development runner");
            directory_remove_all(current.directory, nullptr);
            return false;
        }
        if (!desktop_linux_launch(&next, &child, error)) {
            directory_remove_all(next.directory, nullptr);
            if (!desktop_linux_launch(&current, &child, nullptr)) {
                directory_remove_all(current.directory, nullptr);
                return false;
            }
            continue;
        }
        directory_remove_all(current.directory, nullptr);
        current = next;
    }
}

static bool desktop_windows_launch(const struct dev_desktop_windows_product *product,
                                   struct dev_desktop_process *process, struct slice *error) {
    struct file_error why = {};
    struct slice_list arguments = {
        .at = (struct slice[]){TEXT("--dev"), product->package}, .count = 2, .room = 2};
    if (dev_desktop_process_start(process, product->executable, arguments,
                                  product->directory, &why))
        return true;
    if (error)
        *error = format("Windows development runner could not start: {}", why.text);
    return false;
}

static bool desktop_windows_run(const struct cli_session_params *params, bool once,
                                struct slice *error) {
    struct desktop_watch_file_list seen = desktop_watch_capture(params->cwd);
    struct dev_desktop_windows_product current = {};
    if (!dev_desktop_windows_build(params, &current, error))
        return false;
    if (once)
        return true;

    struct dev_desktop_process child = {};
    if (!desktop_windows_launch(&current, &child, error)) {
        directory_remove_all(current.directory, nullptr);
        return false;
    }
    for (;;) {
        enum dev_desktop_process_state state;
        int code = 0;
        if (!dev_desktop_process_poll(&child, &state, &code, nullptr)) {
            if (error)
                *error = TEXT("could not inspect the Windows development runner process");
            directory_remove_all(current.directory, nullptr);
            return false;
        }
        if (state == DEV_DESKTOP_PROCESS_EXITED) {
            directory_remove_all(current.directory, nullptr);
            if (code) {
                if (error)
                    *error = format("Windows host exited with status {}", (int64_t)code);
                return false;
            }
            return true;
        }
        pause_for(200000000LL);
        struct desktop_watch_file_list now = desktop_watch_capture(params->cwd);
        if (desktop_watch_equal(&seen, &now))
            continue;
        seen = now;

        struct dev_desktop_windows_product next = {};
        struct slice build_error = {};
        if (!dev_desktop_windows_build(params, &next, &build_error)) {
            fprintf(stderr, "exact dev (windows): build failed\n%.*s\n",
                    (int)build_error.length, build_error.at);
            continue;
        }
        if (!dev_desktop_process_terminate(&child, nullptr)) {
            directory_remove_all(next.directory, nullptr);
            if (error)
                *error = TEXT("could not stop the previous Windows development runner");
            directory_remove_all(current.directory, nullptr);
            return false;
        }
        if (!desktop_windows_launch(&next, &child, error)) {
            directory_remove_all(next.directory, nullptr);
            if (!desktop_windows_launch(&current, &child, nullptr)) {
                directory_remove_all(current.directory, nullptr);
                return false;
            }
            continue;
        }
        directory_remove_all(current.directory, nullptr);
        current = next;
    }
}

bool dev_desktop_run(const struct cli_session_params *params, struct slice platform,
                     struct slice *error) {
    if (error)
        *error = (struct slice){};
    if (!params || (!slice_equal(platform, TEXT("linux"))
                    && !slice_equal(platform, TEXT("windows")))) {
        if (error)
            *error = desktop_error(platform, TEXT("unsupported desktop platform"));
        return false;
    }
#if defined(_WIN32)
    if (slice_equal(platform, TEXT("linux"))) {
        if (error)
            *error = desktop_error(platform, TEXT("Linux dev cannot run on a Windows host"));
        return false;
    }
#elif defined(__linux__)
    if (slice_equal(platform, TEXT("windows"))) {
        if (error)
            *error = desktop_error(platform, TEXT("Windows dev cannot run on a Linux host"));
        return false;
    }
#endif
    if (!path_is_file(path_join(params->cwd, TEXT("app.contract")))) {
        if (error)
            *error = desktop_error(platform, TEXT("no `app.contract` in the current directory"));
        return false;
    }
    if (desktop_has_flag(params, TEXT("--lan")) || desktop_has_flag(params, TEXT("--pick"))
        || json_get(&params->args, TEXT("sim")) || json_get(&params->args, TEXT("port"))) {
        if (error)
            *error = desktop_error(platform, TEXT("desktop dev takes no LAN, simulator, picker or port options"));
        return false;
    }
    if (slice_equal(platform, TEXT("windows"))) {
        struct slice why = {};
        if (desktop_windows_run(params, desktop_has_flag(params, TEXT("--once")), &why))
            return true;
        if (error)
            *error = desktop_error(platform, why);
        return false;
    }

    if (slice_equal(platform, TEXT("linux"))) {
        struct slice why = {};
        if (desktop_linux_run(params, desktop_has_flag(params, TEXT("--once")), &why))
            return true;
        if (error)
            *error = desktop_error(platform, why);
        return false;
    }

    if (error)
        *error = desktop_error(
            platform,
            desktop_has_flag(params, TEXT("--once"))
                ? TEXT("the C23 desktop build/stamp API is not present; --once cannot be built here")
                : TEXT("the C23 desktop build/stamp API is not present; launch and reload are unavailable"));
    return false;
}
