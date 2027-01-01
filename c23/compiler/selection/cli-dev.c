// cli/src/ops/dev.rs, dev/watch.rs and dev/terminal.rs: `exact dev --once` and the web watcher.
#include "cli-dev.h"
#include "dev-server.h"
#include "cli-session-internal.h"
#include "../base/file.h"
#include "../base/thread.h"
#include "../base/command.h"
#include "../modules/modules.h"
#include "../web/output.h"
#include "../web/publish.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if __has_include("dev-apple.h")
#include "dev-apple.h"
#define DEV_HAS_APPLE 1
#endif
#if __has_include("dev-desktop.h")
#include "dev-desktop.h"
#define DEV_HAS_DESKTOP 1
#endif
#ifndef _WIN32
#include <termios.h>
#include <unistd.h>
#endif

static bool has_flag(const struct cli_session_params *params, struct slice name) {
    EACH (arg, params->argv)
        if (slice_equal(*arg, name))
            return true;
    return false;
}

static const struct json *arg_value(const struct cli_session_params *params, struct slice name) {
    const struct json *value = json_get(&params->args, name);
    return value && value->kind != JSON_NULL ? value : nullptr;
}

static struct json dev_no_app_diag(void) {
    struct json diagnostic = cli_diagnostic_new(
        &DEV_NO_APP, TEXT("no `app.contract` in the current directory"));
    json_set(&diagnostic, TEXT("lost"),
             json_text(TEXT("The development launcher did not start.")));
    json_set(&diagnostic, TEXT("expected"),
             json_text(TEXT("a directory containing `app.contract`")));
    cli_diagnostic_add_fix(
        &diagnostic,
        cli_fix_command(TEXT("See `exact dev` usage"), APPLICABILITY_NONE,
                        TEXTS(TEXT("exact"), TEXT("help"), TEXT("dev"))));
    return diagnostic;
}

static struct json dev_refused_diag(struct slice message, struct slice option_expected) {
    struct json diagnostic = cli_diagnostic_new(&DEV_REFUSED, message);
    json_set(&diagnostic, TEXT("lost"),
             json_text(TEXT("The development launcher did not complete.")));
    if (option_expected.length)
        json_set(&diagnostic, TEXT("expected"), json_text(option_expected));
    cli_diagnostic_add_fix(
        &diagnostic,
        cli_fix_command(TEXT("See `exact dev` options"), APPLICABILITY_NONE,
                        TEXTS(TEXT("exact"), TEXT("help"), TEXT("dev"))));
    return diagnostic;
}

static struct cli_outcome refused_diag(struct json diagnostic) {
    struct json_list findings = {};
    PUSH(&findings, diagnostic);
    return cli_outcome_refused(findings);
}

static struct slice dev_cache(struct slice app, struct slice host) {
    EACH (ancestor, path_ancestors(app)) {
        struct slice_option name = path_file_name(*ancestor);
        if (!name.some || !slice_equal(name.value, TEXT("apps")))
            continue;
        struct slice_option root_option = path_parent(*ancestor);
        if (!root_option.some)
            continue;
        struct slice root = root_option.value;
        if (!path_is_file(path_join(root, TEXT("loop/tables/units.toml")))
            || !path_is_file(path_join(root, TEXT("cli/tables/operations.toml"))))
            continue;
        struct slice_option relative = path_strip_prefix(app, root);
        if (relative.some)
            return path_join(path_join(path_join(root, TEXT("target")), host),
                             path_join(relative.value, TEXT("host")));
    }
    return path_join(path_join(app, TEXT(".exact")), host);
}

static struct slice once_run_id(void) {
    int64_t now_ms = clock_now() / 1000000;
    return format("{}-{}", (uint64_t)process_id(), (int64_t)now_ms);
}

static struct cli_outcome dev_result(struct slice host, bool has_host, struct slice url,
                                     bool has_url, uint64_t rebuilds, bool interactive,
                                     struct slice text) {
    struct json result = json_object();
    json_set(&result, TEXT("url"), has_url ? json_text(url) : json_null());
    json_set(&result, TEXT("host"), has_host ? json_text(host) : json_null());
    json_set(&result, TEXT("rebuilds"), json_u64(rebuilds));
    json_set(&result, TEXT("simulator"), json_null());
    json_set(&result, TEXT("interactive"), json_bool(interactive));
    return cli_outcome_new(result, text);
}

static bool desktop_platform_run(const struct cli_session_params *params, struct slice platform,
                                 struct slice *error) {
    if (slice_equal(platform, TEXT("linux")) || slice_equal(platform, TEXT("windows"))) {
#ifdef DEV_HAS_DESKTOP
        return dev_desktop_run(params, platform, error);
#else
        *error = format("the C23 desktop dev backend is not linked for `{}`", platform);
        return false;
#endif
    }
    *error = format("unsupported dev host `{}`", platform);
    return false;
}

static struct cli_outcome run_platform(const struct cli_session_params *params,
                                       struct slice platform) {
    struct slice error = {};
    if (!desktop_platform_run(params, platform, &error))
        return refused_diag(dev_refused_diag(error, (struct slice){}));
    return dev_result(platform, true, (struct slice){}, false, 1, false,
                      format("exact dev: {} host stopped.\n", platform));
}

#ifdef DEV_HAS_APPLE
static struct dev_apple_session *apple_session_start(const struct cli_session_params *params,
                                                     struct slice platform, bool pick,
                                                     struct slice *error) {
    struct cli_session_params selected = *params;
    if (pick && !has_flag(&selected, TEXT("--pick")))
        PUSH(&selected.argv, TEXT("--pick"));
    struct dev_apple_session *session =
        dev_apple_session_open(&selected, platform, error);
    if (!session)
        return nullptr;
    if (slice_equal(platform, TEXT("ios"))) {
        struct slice simulator = {};
        if (!dev_apple_session_select_simulator(session, &simulator, error))
            goto failed;
        fprintf(stderr, "exact dev (ios): selected simulator %.*s\n",
                (int)simulator.length, simulator.at);
    }
    if (!dev_apple_session_start(session, error))
        goto failed;
    return session;

failed:
    {
        struct slice end_error = {};
        if (!dev_apple_session_end(session, &end_error) && end_error.length)
            fprintf(stderr, "exact dev (%.*s): session cleanup: %.*s\n",
                    (int)platform.length, platform.at,
                    (int)end_error.length, end_error.at);
    }
    return nullptr;
}

static bool apple_session_end(struct dev_apple_session **session, struct slice platform,
                              struct slice *error) {
    if (!*session)
        return true;
    if (!dev_apple_session_end(*session, error)) {
        if (error->length)
            fprintf(stderr, "exact dev (%.*s): session cleanup: %.*s\n",
                    (int)platform.length, platform.at,
                    (int)error->length, error->at);
        return false;
    }
    *session = nullptr;
    return true;
}

static bool apple_session_reload(struct dev_apple_session *session, struct slice platform,
                                 struct slice *error) {
    if (!session) {
        *error = TEXT("start an Apple development session first");
        return false;
    }
    if (!dev_apple_session_reload(session, error))
        return false;
    fprintf(stderr, "exact dev (%.*s): reloaded\n",
            (int)platform.length, platform.at);
    return true;
}

static bool apple_session_logs(struct dev_apple_session *session, struct slice platform,
                               struct slice *error) {
    if (!session) {
        *error = TEXT("start an Apple development session first");
        return false;
    }
    struct slice logs = {};
    if (!dev_apple_session_logs(session, &logs, error))
        return false;
    fprintf(stderr, "exact dev (%.*s): logs\n%.*s",
            (int)platform.length, platform.at, (int)logs.length, logs.at);
    if (logs.length && logs.at[logs.length - 1] != '\n')
        fputc('\n', stderr);
    return true;
}
#endif

static struct cli_outcome once_web(struct slice app, bool has_host, struct slice host) {
    struct slice out_dir = path_join(dev_cache(app, TEXT("dev-web")),
                                     format("once-{}", once_run_id()));
    struct web_recording recording = {.development = true};
    struct web_build build = {.recording = &recording};
    struct slice error = {};
    bool compiled = web_compile_site(path_join(app, TEXT("app.contract")), &build, &error);
    bool passed = compiled && !build.environment_error;
    if (passed && !web_publish_new(out_dir, build.files, &error)) {
        passed = false;
        build.findings.count = 0;
    }
    directory_remove_all(out_dir, nullptr);
    if (!passed) {
        if (build.findings.count)
            return cli_outcome_refused(build.findings);
        return refused_diag(dev_refused_diag(error.length ? error : TEXT("build failed"),
                                            (struct slice){}));
    }
    struct slice text = TEXT("exact dev --once: web build passed. For its files, run `exact build web`.\n");
    return dev_result(host, has_host, (struct slice){}, false, 1, false, text);
}

// ---- Input watching (dev/watch.rs) ---------------------------------------------------

struct watch_file {
    struct slice path;
    uint64_t size;
    int64_t modified, changed;
    uint64_t device, node;
    enum file_kind kind;
};

LIST(watch_file_list, struct watch_file);

struct dev_snapshot {
    struct watch_file_list files;
    bool has_strings;
};

static bool watch_name_ignored(struct slice name) {
    if (!name.length || name.at[0] == '.')
        return true;
    if (slice_equal(name, TEXT("target")) || slice_equal(name, TEXT("node_modules")))
        return true;
    return slice_ends(name, TEXT(".log"));
}

static void watch_walk(struct slice app, struct slice dir, struct watch_file_list *out) {
    struct directory_entry_list entries = {};
    if (!directory_entries(dir, &entries, nullptr))
        return;
    for (uint32_t i = 0; i < entries.count; i++) {
        struct slice name = entries.at[i].name;
        if (watch_name_ignored(name))
            continue;
        struct file_information info = {};
        if (!file_link_status(entries.at[i].path, &info, nullptr))
            continue;
        if (info.kind == FILE_DIRECTORY) {
            watch_walk(app, entries.at[i].path, out);
        } else if (info.kind == FILE_LINK) {
            struct slice_option parent = path_parent(entries.at[i].path);
            struct slice modules = path_join(app, TEXT("modules"));
            struct slice resolved = {};
            struct slice ignored = {};
            if (parent.some && slice_equal(parent.value, modules)
                && linked_module(app, name, (struct slice_option){}, &resolved, &ignored)
                && path_is_directory(resolved)) {
                PUSH(out, ((struct watch_file){.path = entries.at[i].path, .size = info.size,
                                               .modified = info.modified, .changed = info.changed,
                                               .device = info.device, .node = info.node,
                                               .kind = info.kind}));
                watch_walk(app, entries.at[i].path, out);
            }
        } else if (info.kind == FILE_REGULAR) {
            PUSH(out, ((struct watch_file){.path = entries.at[i].path, .size = info.size,
                                           .modified = info.modified, .changed = info.changed,
                                           .device = info.device, .node = info.node,
                                           .kind = info.kind}));
        }
    }
}

static int watch_file_order(const void *left, const void *right) {
    const struct watch_file *a = left, *b = right;
    return path_order(a->path, b->path);
}

static struct dev_snapshot watch_capture(struct slice app, struct slice_list sources) {
    struct dev_snapshot snapshot = {.has_strings =
                                        path_is_directory(path_join(app, TEXT("strings")))};
    watch_walk(app, app, &snapshot.files);
    EACH (source, sources) {
        struct file_information info = {};
        struct slice path = *source;
        if (path_is_absolute(path) && file_status(path, &info, nullptr)
            && info.kind == FILE_REGULAR)
            PUSH(&snapshot.files, ((struct watch_file){
                .path = path, .size = info.size, .modified = info.modified,
                .changed = info.changed, .device = info.device, .node = info.node,
                .kind = info.kind}));
        else if (!path_is_absolute(path)
                 && file_status(path_join(app, path), &info, nullptr)
                 && info.kind == FILE_REGULAR)
            PUSH(&snapshot.files, ((struct watch_file){
                .path = path_join(app, path), .size = info.size, .modified = info.modified,
                .changed = info.changed, .device = info.device, .node = info.node,
                .kind = info.kind}));
    }
    if (snapshot.files.count > 1)
        qsort(snapshot.files.at, snapshot.files.count, sizeof *snapshot.files.at, watch_file_order);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < snapshot.files.count; i++) {
        if (kept && slice_equal(snapshot.files.at[kept - 1].path, snapshot.files.at[i].path))
            continue;
        snapshot.files.at[kept++] = snapshot.files.at[i];
    }
    snapshot.files.count = kept;
    return snapshot;
}

static bool watch_same(const struct dev_snapshot *a, const struct dev_snapshot *b) {
    if (a->has_strings != b->has_strings || a->files.count != b->files.count)
        return false;
    for (uint32_t i = 0; i < a->files.count; i++) {
        const struct watch_file *x = &a->files.at[i], *y = &b->files.at[i];
        if (!slice_equal(x->path, y->path) || x->size != y->size || x->modified != y->modified
            || x->changed != y->changed || x->device != y->device || x->node != y->node)
            return false;
    }
    return true;
}

// ---- Interactive terminal --------------------------------------------------------------

struct dev_terminal {
#ifndef _WIN32
    struct termios saved;
#endif
    bool active;
};

static bool terminal_enter(struct dev_terminal *terminal) {
#ifndef _WIN32
    if (!isatty(STDIN_FILENO))
        return false;
    if (tcgetattr(STDIN_FILENO, &terminal->saved) != 0)
        return false;
    struct termios raw = terminal->saved;
    raw.c_lflag &= (tcflag_t) ~(ICANON | ECHO | ISIG);
    raw.c_cc[VMIN] = 0;
    raw.c_cc[VTIME] = 1;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &raw) != 0)
        return false;
    terminal->active = true;
    return true;
#else
    (void)terminal;
    return false;
#endif
}

static void terminal_leave(struct dev_terminal *terminal) {
#ifndef _WIN32
    if (terminal->active)
        tcsetattr(STDIN_FILENO, TCSANOW, &terminal->saved);
#else
    (void)terminal;
#endif
    terminal->active = false;
}

static bool stdout_is_tty(void) {
#ifndef _WIN32
    return isatty(STDIN_FILENO) && isatty(STDOUT_FILENO)
           && getenv("CI") == nullptr && getenv("EXACT_NON_INTERACTIVE") == nullptr;
#else
    return false;
#endif
}

static void launch_open(struct slice url) {
#ifndef _WIN32
    struct process process = {.words = {.at = (struct slice[]){TEXT("open"), url},
                                        .count = 2, .room = 2},
                              .output = PROCESS_DISCARDED,
                              .errors = PROCESS_DISCARDED};
    struct process_result result = {};
    (void)process_run(&process, &result, nullptr);
#endif
}

// ---- Main loop -------------------------------------------------------------------------

static void report_build(const struct dev_build_outcome *outcome) {
    if (outcome->repeated)
        return;
    if (outcome->passed) {
        fprintf(stderr, "exact dev (web): built (%.*s)\n", (int)outcome->revision.length,
                outcome->revision.at);
        EACH (warning, outcome->warnings)
            fprintf(stderr, "%.*s\n", (int)warning->length, warning->at);
    } else {
        fprintf(stderr, "exact dev (web): build failed (%.*s)\n%.*s\n",
                (int)outcome->revision.length, outcome->revision.at,
                (int)outcome->summary.length, outcome->summary.at);
    }
}

static void print_keybar(void) {
    fprintf(stderr,
            "keys: w web · i iOS · I pick sim · m macOS · r reload · l logs · ? keys · q quit\n");
}

struct cli_outcome cli_dev_run(const struct cli_session_params *params) {
    struct slice app = params->cwd;
    if (!path_is_file(path_join(app, TEXT("app.contract"))))
        return refused_diag(dev_no_app_diag());
    bool has_host = params->has_host;
    struct slice host = has_host ? params->host : (struct slice){};
    bool pick = has_flag(params, TEXT("--pick"));
    bool once = has_flag(params, TEXT("--once"));
    bool lan = has_flag(params, TEXT("--lan"));
    bool no_interactive = has_flag(params, TEXT("--no-interactive"));
    bool json = has_flag(params, TEXT("--json"));
    bool can_tty = !no_interactive && !once && !json && stdout_is_tty();
    if (has_host && (slice_equal(host, TEXT("linux")) || slice_equal(host, TEXT("windows")))) {
        bool linux = slice_equal(host, TEXT("linux"));
        if (lan)
            return refused_diag(dev_refused_diag(
                linux
                    ? TEXT("`--lan` is only available for the web dev server on Linux")
                    : TEXT("`--lan` is not available for the Windows dev host"),
                (struct slice){}));
        if (pick || arg_value(params, TEXT("sim")) || arg_value(params, TEXT("port")))
            return refused_diag(dev_refused_diag(
                linux ? TEXT("Linux dev takes no simulator, picker or port")
                      : TEXT("Windows dev takes no simulator, picker or port"),
                (struct slice){}));
        return run_platform(params, host);
    }
    if (pick && (!can_tty || !has_host || slice_equal(host, TEXT("web"))
                  || slice_equal(host, TEXT("macos")))) {
        struct slice reason = slice_equal(host, TEXT("web"))
                                  ? TEXT("`--pick` selects an iOS Simulator and cannot be combined with host `web`")
                              : slice_equal(host, TEXT("macos"))
                                  ? TEXT("`--pick` selects an iOS Simulator and cannot be combined with host `macos`")
                                  : TEXT("`--pick` requires an interactive terminal (cannot be used with `--once`, `--json`, `--no-interactive`, or non-TTY stdio)");
        return refused_diag(dev_refused_diag(reason, TEXT("--sim <udid|name>")));
    }
    bool apple_host = has_host
                      && (slice_equal(host, TEXT("ios")) || slice_equal(host, TEXT("macos")));
    struct dev_apple_session *apple_session = nullptr;
    struct slice apple_platform = {};
    if (apple_host) {
#ifdef DEV_HAS_APPLE
        struct slice error = {};
        apple_session = apple_session_start(params, host, pick, &error);
        if (!apple_session)
            return refused_diag(dev_refused_diag(error, (struct slice){}));
        apple_platform = host;
#else
        return refused_diag(dev_refused_diag(
            format("the C23 Apple dev backend is not linked for `{}`", host),
            (struct slice){}));
#endif
    }
    if (once) {
        if (!apple_host)
            return once_web(app, has_host, host);
#ifdef DEV_HAS_APPLE
        struct slice error = {};
        (void)apple_session_end(&apple_session, apple_platform, &error);
#endif
        return dev_result(host, true, (struct slice){}, false, 1, false,
                          format("exact dev --once: {} build passed.\n", host));
    }
    struct slice_list watched_sources = {};
    struct dev_snapshot seen = watch_capture(app, watched_sources);

    const struct json *port_value = arg_value(params, TEXT("port"));
    int64_t port = 0;
    bool has_port = port_value != nullptr;
    if (port_value) {
        if (port_value->kind == JSON_UNSIGNED)
            port = (int64_t)port_value->whole;
        else if (port_value->kind == JSON_SIGNED)
            port = port_value->negative;
    }
    struct dev_server *server = nullptr;
    struct slice url = {};
    if (!has_host || slice_equal(host, TEXT("web"))) {
        struct slice error = {};
        server = dev_server_bind(app, port, has_port, lan, &error);
        if (!server)
            return refused_diag(dev_refused_diag(error, (struct slice){}));
        struct dev_build_outcome first = dev_server_rebuild(server);
        watched_sources = first.source_paths;
        seen = watch_capture(app, watched_sources);
        url = dev_server_url(server);
        fprintf(stderr, "exact dev: serving %.*s\n", (int)url.length, url.at);
        if (lan)
            fprintf(stderr, "exact dev: replace 127.0.0.1 with this computer's LAN IPv4 address\n");
        report_build(&first);
        (void)dev_server_port;
        if (slice_equal(host, TEXT("web")))
            launch_open(url);
    }
    struct dev_terminal terminal = {};
    bool interactive = can_tty && terminal_enter(&terminal);
    if (interactive)
        print_keybar();
    int64_t last_poll = clock_monotonic();
    int interval_ms = 300;
    for (;;) {
        bool manual = false;
        if (interactive) {
            char byte = 0;
#ifndef _WIN32
            ssize_t got = read(STDIN_FILENO, &byte, 1);
            if (got == 1) {
                if (byte == 'q' || byte == 3) {
#ifdef DEV_HAS_APPLE
                    struct slice error = {};
                    (void)apple_session_end(&apple_session, apple_platform, &error);
#endif
                    break;
                }
                if (byte == 'r') {
                    manual = true;
                    struct slice error = {};
#ifdef DEV_HAS_APPLE
                    if (apple_session
                        && !apple_session_reload(apple_session, apple_platform, &error))
                        fprintf(stderr, "exact dev (%.*s): %.*s\n",
                                (int)apple_platform.length, apple_platform.at,
                                (int)error.length, error.at);
#endif
                } else if (byte == 'w') {
                    if (!server) {
                        struct slice error = {};
                        server = dev_server_bind(app, port, has_port, lan, &error);
                        if (!server)
                            fprintf(stderr, "exact dev (web): %.*s\n", (int)error.length, error.at);
                        else {
                            struct dev_build_outcome first = dev_server_rebuild(server);
                            url = dev_server_url(server);
                            fprintf(stderr, "exact dev: serving %.*s\n", (int)url.length, url.at);
                            report_build(&first);
                            fprintf(stderr, "exact dev: opening %.*s\n", (int)url.length, url.at);
                            launch_open(url);
                        }
                    } else {
                        fprintf(stderr, "exact dev: opening %.*s\n", (int)url.length, url.at);
                        launch_open(url);
                    }
                } else if (byte == '?') {
                    print_keybar();
                } else if (byte == 'i' || byte == 'I' || byte == 'm') {
                    struct slice platform = byte == 'm' ? TEXT("macos") : TEXT("ios");
                    terminal_leave(&terminal);
                    struct slice error = {};
#ifdef DEV_HAS_APPLE
                    if (apple_session
                        && !apple_session_end(&apple_session, apple_platform, &error)) {
                        fprintf(stderr, "exact dev (%.*s): %.*s\n",
                                (int)apple_platform.length, apple_platform.at,
                                (int)error.length, error.at);
                    } else {
                        apple_platform = (struct slice){};
                        apple_session = apple_session_start(params, platform, byte == 'I',
                                                            &error);
                        if (apple_session)
                            apple_platform = platform;
                        else
                            fprintf(stderr, "exact dev (%.*s): %.*s\n",
                                    (int)platform.length, platform.at,
                                    (int)error.length, error.at);
                    }
#else
                    error = format("the C23 Apple dev backend is not linked for `{}`", platform);
                    fprintf(stderr, "exact dev (%.*s): %.*s\n",
                            (int)platform.length, platform.at,
                            (int)error.length, error.at);
#endif
                    if (!terminal_enter(&terminal)) {
                        interactive = false;
                        fprintf(stderr, "exact dev: interactive keys unavailable\n");
                    }
                } else if (byte == 'l') {
                    struct slice error = {};
#ifdef DEV_HAS_APPLE
                    if (!apple_session_logs(apple_session, apple_platform, &error))
                        fprintf(stderr, "exact dev (%.*s): %.*s\n",
                                (int)apple_platform.length, apple_platform.at,
                                (int)error.length, error.at);
#else
                    fprintf(stderr, "exact dev: the C23 Apple dev backend is not linked\n");
#endif
                }
            }
#else
            (void)byte;
#endif
        } else {
            pause_for(200000000LL);
        }
        int64_t now = clock_monotonic();
        if (manual || now - last_poll >= (int64_t)interval_ms * 1000000LL) {
            last_poll = now;
            for (;;) {
                struct dev_snapshot scratch = watch_capture(app, watched_sources);
                if (!manual && watch_same(&seen, &scratch))
                    break;
                bool manual_was_set = manual;
                manual = false;
                if (interactive || !server)
                    fprintf(stderr, "exact dev: rebuilding...\n");
                seen = scratch;
                if (server) {
                    struct dev_build_outcome built = manual_was_set
                        ? dev_server_rebuild(server) : dev_server_refresh(server);
                    if (built.passed)
                        watched_sources = built.source_paths;
                    report_build(&built);
                }
#ifdef DEV_HAS_APPLE
                if (!manual_was_set && apple_session) {
                    struct slice error = {};
                    if (!apple_session_reload(apple_session, apple_platform, &error))
                        fprintf(stderr, "exact dev (%.*s): %.*s\n",
                                (int)apple_platform.length, apple_platform.at,
                                (int)error.length, error.at);
                }
#endif
            }
        }
    }
    uint64_t rebuilds = server ? dev_server_rebuilds(server) : 0;
    bool has_url = server != nullptr;
    if (server)
        dev_server_shutdown(server);
#ifdef DEV_HAS_APPLE
    {
        struct slice error = {};
        (void)apple_session_end(&apple_session, apple_platform, &error);
    }
#endif
    terminal_leave(&terminal);
    struct slice note = has_url ? format(" ({})", url) : (struct slice){};
    struct slice text = format("exact dev: stopped after {} build(s){}\n", rebuilds, note);
    return dev_result(host, has_host, url, has_url, rebuilds, interactive, text);
}
