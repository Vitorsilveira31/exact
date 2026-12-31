// session/web/src/{lib,build}.rs: the web host carrier over the browser helper
#include "session-web.h"
#include "cli-op.h"
#include "../base/file.h"
#include "../diag/diag.h"
#include "../web/output.h"
#include "../web/publish.h"
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

struct session_web {
    pid_t pid;
    FILE *input, *output;
    struct slice dir, publication, app;
    struct slice design_path, design_text, source_text;
    struct slice design_revision, source_revision;
    struct json build_record;
    uint64_t next_offer;
    bool closed;
    bool last_replay_a;
};

struct slice session_host_revision_of(struct slice design, struct slice source) {
    uint64_t hash = 0xcbf29ce484222325ULL;
    for (int which = 0; which < 2; which++) {
        struct slice bytes = which == 0 ? design : source;
        for (uint32_t i = 0; i < bytes.length; i++) {
            hash ^= (unsigned char)bytes.at[i];
            hash *= 0x100000001b3ULL;
        }
        hash ^= 0xff;
        hash *= 0x100000001b3ULL;
    }
    return format("{:016x}", hash);
}

static struct slice find_upwards(struct slice start, struct slice relative) {
    struct slice current = start;
    for (;;) {
        struct slice candidate = path_join(current, relative);
        if (path_is_file(candidate))
            return candidate;
        struct slice_option parent = path_parent(current);
        if (!parent.some || !parent.value.length || slice_equal(parent.value, current))
            break;
        current = parent.value;
    }
    return (struct slice){};
}

static struct slice helper_path(void) {
    struct slice exe = {};
    struct file_error io = {};
    if (program_path(&exe, &io)) {
        struct slice_option parent = path_parent(exe);
        if (parent.some) {
            struct slice found = find_upwards(parent.value, TEXT("session/web/helper.mjs"));
            if (found.length)
                return found;
        }
    }
    struct slice cwd = {};
    if (directory_current(&cwd, &io)) {
        struct slice found = find_upwards(cwd, TEXT("session/web/helper.mjs"));
        if (found.length)
            return found;
    }
    return (struct slice){};
}

static bool check_bun(struct slice *error) {
    struct slice_list words = {.at = (struct slice[]){TEXT("bun"), TEXT("--version")},
                               .count = 2, .room = 2};
    struct process process = {.words = words};
    struct process_result result = {};
    struct file_error io = {};
    if (!process_run(&process, &result, &io)) {
        *error = format("Start Bun: {}; install Bun", io.text);
        return false;
    }
    struct slice version = slice_trim(result.output);
    uint32_t major = 0, minor = 0;
    uint32_t at = 0;
    bool has_major = false, has_minor = false;
    while (at < version.length && version.at[at] >= '0' && version.at[at] <= '9') {
        has_major = true;
        major = major * 10 + (uint32_t)(version.at[at++] - '0');
    }
    if (at < version.length && version.at[at] == '.') {
        at++;
        while (at < version.length && version.at[at] >= '0' && version.at[at] <= '9') {
            has_minor = true;
            minor = minor * 10 + (uint32_t)(version.at[at++] - '0');
        }
    }
    if (has_major && has_minor && (major < 1 || (major == 1 && minor < 2))) {
        *error = format("The `bun` on your PATH is version {}, and a web session needs 1.2 or later. "
                        "Update it, or put a newer one first on your PATH", version);
        return false;
    }
    return true;
}

static bool read_design(struct slice app, struct slice *path_out, struct slice *text_out,
                        struct slice *error) {
    *path_out = (struct slice){};
    *text_out = (struct slice){};
    struct slice manifest_path = path_join(app, TEXT("app.json"));
    struct slice manifest_text = {};
    struct file_error io = {};
    if (file_read_text(manifest_path, &manifest_text, &io)) {
        struct json manifest = {};
        struct slice parse_error = {};
        if (json_parse(manifest_text, &manifest, &parse_error)) {
            const struct json *forma = json_get(&manifest, TEXT("forma"));
            if (forma && forma->kind == JSON_STRING && forma->string.length)
                *path_out = path_join(app, forma->string);
        }
    }
    if (!path_out->length) {
        struct slice beside = path_join(app, TEXT("app.forma"));
        if (path_is_file(beside))
            *path_out = beside;
    }
    if (path_out->length) {
        if (!file_read_text(*path_out, text_out, &io)) {
            *error = format("Could not read the launched design ({}). Restore the design selected by the app.",
                            io.text);
            return false;
        }
    }
    return true;
}

static bool spawn_helper(struct session_web *web, struct slice helper, struct slice session_id,
                         struct slice *error) {
    int input_pipe[2] = {-1, -1}, output_pipe[2] = {-1, -1};
    if (pipe(input_pipe) != 0 || pipe(output_pipe) != 0) {
        if (input_pipe[0] >= 0) {
            close(input_pipe[0]);
            close(input_pipe[1]);
        }
        *error = format("Start Bun: {}", file_error_last().text);
        return false;
    }
    pid_t child = fork();
    if (child < 0) {
        *error = format("Start Bun: {}", file_error_last().text);
        close(input_pipe[0]);
        close(input_pipe[1]);
        close(output_pipe[0]);
        close(output_pipe[1]);
        return false;
    }
    if (child == 0) {
        dup2(input_pipe[0], STDIN_FILENO);
        dup2(output_pipe[1], STDOUT_FILENO);
        close(input_pipe[0]);
        close(input_pipe[1]);
        close(output_pipe[0]);
        close(output_pipe[1]);
        char *argv[] = {"bun", slice_c(helper), slice_c(web->dir), slice_c(session_id),
                        slice_c(web->source_revision), "publication", nullptr};
        execvp("bun", argv);
        _exit(127);
    }
    close(input_pipe[0]);
    close(output_pipe[1]);
    web->pid = child;
    web->input = fdopen(input_pipe[1], "w");
    web->output = fdopen(output_pipe[0], "r");
    if (!web->input || !web->output) {
        *error = format("Start Bun: {}", file_error_last().text);
        return false;
    }
    return true;
}

static bool read_web_line(struct session_web *web, struct json *reply, bool *closed,
                          struct slice *error) {
    char *line = nullptr;
    size_t room = 0;
    ssize_t got = getline(&line, &room, web->output);
    if (got <= 0) {
        free(line);
        if (closed)
            *closed = true;
        *error = TEXT("Web carrier closed before answering");
        return false;
    }
    struct slice parse_error = {};
    bool ok = json_parse((struct slice){line, (uint32_t)got}, reply, &parse_error);
    free(line);
    if (!ok) {
        *error = format("Web carrier did not answer: {}", parse_error);
        return false;
    }
    return true;
}

static struct slice record_name(const struct json *record) {
    if (!record)
        return (struct slice){};
    if (record->kind == JSON_STRING)
        return record->string;
    if (record->kind == JSON_OBJECT && record->object.count == 1)
        return record->object.at[0].key;
    return (struct slice){};
}

static struct slice record_verb(const struct json *record) {
    struct slice name = record_name(record);
    if (slice_is(name, "build")) return TEXT("why");
    if (slice_is(name, "style_trace") || slice_is(name, "style")) return TEXT("style");
    if (slice_is(name, "open") || slice_is(name, "open_live")) return TEXT("open");
    if (slice_is(name, "start_frames") || slice_is(name, "stop_frames")) return TEXT("record");
    if (slice_is(name, "press")) return TEXT("press");
    if (slice_is(name, "type")) return TEXT("type");
    if (slice_is(name, "back")) return TEXT("back");
    if (slice_in(name, "scroll", "drag", "finish_drag")) return TEXT("scroll");
    if (slice_is(name, "clock")) return TEXT("clock");
    if (slice_is(name, "texts")) return TEXT("show");
    if (slice_in(name, "screenshot", "enter", "has")) return TEXT("test");
    if (slice_is(name, "state")) return TEXT("wait");
    if (slice_is(name, "requests") || slice_is(name, "live_requests")) return TEXT("requests");
    if (slice_is(name, "reply")) return TEXT("answer");
    if (slice_is(name, "inspect") || slice_is(name, "published_site")) return TEXT("inspect");
    if (slice_is(name, "select_node")) return TEXT("select");
    if (slice_is(name, "selected")) {
        struct json body = json_member(record, TEXT("selected"));
        const struct json *property = json_get(&body, TEXT("property"));
        return property && property->kind != JSON_NULL ? TEXT("style") : TEXT("inspect");
    }
    if (slice_is(name, "mounted") || slice_is(name, "mounted_at")) return TEXT("lookup");
    if (slice_is(name, "set_token")) return TEXT("set-token");
    if (slice_is(name, "set_style")) return TEXT("set-style");
    if (slice_is(name, "relaunch")) return TEXT("reopen");
    return (struct slice){};
}

static bool record_needs_live(const struct json *record) {
    struct slice name = record_name(record);
    return slice_is(name, "live_requests") || slice_is(name, "start_frames")
           || slice_is(name, "stop_frames") || slice_is(name, "drag")
           || slice_is(name, "finish_drag");
}

static struct json refusal_answer(struct session_host *host, const struct id *id,
                                  struct slice message, struct slice verb) {
    struct json diagnostic = cli_diagnostic_new(id, message);
    if (verb.length)
        cli_diagnostic_add_fix(&diagnostic,
                               cli_fix_command(TEXT("Read this operation"), APPLICABILITY_NONE,
                                               (struct slice_list){
                                                   .at = (struct slice[]){TEXT("exact"), TEXT("help"), verb},
                                                   .count = 3, .room = 3}));
    struct json at = OBJECT({TEXT("applied"), json_u64(host->at_applied)},
                            {TEXT("presented"), json_u64(host->at_presented)});
    return OBJECT({TEXT("at"), at}, {TEXT("result"), OBJECT({TEXT("Err"), diagnostic})});
}

static struct json error_answer(struct session_host *host, const struct id *id,
                                struct slice message, struct slice verb) {
    return refusal_answer(host, id, message, verb);
}

static struct slice transform_wire(struct session_host *host, const struct json *record) {
    struct json wire = json_clone(*record);
    struct slice name = record_name(record);
    if (slice_is(name, "selected")) {
        struct json *selected = json_get(&wire, TEXT("selected"));
        if (selected && selected->kind == JSON_OBJECT)
            json_set(selected, TEXT("source_revision"),
                     json_text(host->web->source_revision));
    } else if (slice_is(name, "published_site")) {
        struct json *site = json_get(&wire, TEXT("published_site"));
        if (site) {
            if (site->kind == JSON_STRING)
                *site = OBJECT({TEXT("id"), *site},
                               {TEXT("source_revision"), json_text(host->web->source_revision)});
            else if (site->kind == JSON_OBJECT) {
                json_set(site, TEXT("text_lines"), json_bool(true));
                json_set(site, TEXT("source_revision"), json_text(host->web->source_revision));
            }
        }
    } else if (slice_is(name, "mounted_at")) {
        struct json *body = json_get(&wire, TEXT("mounted_at"));
        if (body && body->kind == JSON_OBJECT)
            json_set(body, TEXT("live_revision"), json_text(host->web->source_revision));
    }
    return json_print(wire);
}

static void close_process(struct session_web *web) {
    if (web->input) {
        fclose(web->input);
        web->input = nullptr;
    }
    if (web->output) {
        fclose(web->output);
        web->output = nullptr;
    }
    if (web->pid > 0) {
        int status = 0;
        waitpid(web->pid, &status, 0);
        web->pid = 0;
    }
}

void session_web_close(struct session_host *host) {
    struct session_web *web = host->web;
    if (!web)
        return;
    if (!web->closed && web->input) {
        fputs("\"close\"\n", web->input);
        fflush(web->input);
        struct json reply = {};
        struct slice error = {};
        bool closed = false;
        read_web_line(web, &reply, &closed, &error);
    }
    web->closed = true;
    close_process(web);
}

bool session_web_launch(struct session_host *host, struct slice app, struct slice dir,
                        struct slice session_id, struct slice *error) {
    if (!check_bun(error))
        return false;
    struct slice helper = helper_path();
    if (!helper.length) {
        *error = TEXT("the browser helper is missing; run the pinned bootstrap with open web to fetch its browser part");
        return false;
    }
    struct slice source = {};
    struct file_error io = {};
    if (!file_read_text(path_join(app, TEXT("app.contract")), &source, &io)) {
        *error = format("Read the launched source: {}; restore app.contract", io.text);
        return false;
    }
    struct slice design_path = {}, design = {};
    if (!read_design(app, &design_path, &design, error))
        return false;
    if (!directory_make(dir, &io)) {
        *error = format("Session {} lease: {}; close its holder or use another id",
                        session_id, io.text);
        return false;
    }
    struct web_recording recording = {.development = true, .session_selection = true};
    struct web_build build = {.recording = &recording};
    struct slice contract = path_join(app, TEXT("app.contract"));
    struct slice compile_error = {};
    if (!web_compile_site(contract, &build, &compile_error)) {
        if (build.findings.count) {
            struct json first = build.findings.at[0];
            struct json message = json_member(&first, TEXT("message"));
            *error = format("Development publication: {}",
                            message.kind == JSON_STRING ? message.string : compile_error);
        } else {
            *error = format("Development publication: {}", compile_error);
        }
        directory_remove_all(dir, nullptr);
        return false;
    }
    struct slice publication = path_join(dir, TEXT("publication"));
    if (!web_publish_new(publication, build.files, &compile_error)) {
        *error = format("Development publication: {}", compile_error);
        directory_remove_all(dir, nullptr);
        return false;
    }
    struct session_web *web = NEW(struct session_web);
    web->dir = dir;
    web->publication = publication;
    web->app = app;
    web->design_path = design_path;
    web->design_text = design;
    web->source_text = source;
    web->source_revision = session_host_revision_of(design, source);
    web->design_revision = web->source_revision;
    struct slice key = web_publication_key(&recording);
    struct json step = OBJECT({TEXT("name"), json_text(TEXT("publication"))},
                              {TEXT("status"), json_text(TEXT("rebuilt"))},
                              {TEXT("inputs"), json_array((struct json_list){})});
    struct json steps = json_array((struct json_list){});
    PUSH(&steps.array, step);
    web->build_record = OBJECT({TEXT("target"), json_text(format("{}/publication", session_id))},
                               {TEXT("key"), json_text(key)},
                               {TEXT("previous_key"), json_null()},
                               {TEXT("steps"), steps});
    host->web = web;
    host->dir = dir;
    host->source_revision = web->source_revision;
    host->design_revision = web->design_revision;
    if (!spawn_helper(web, helper, session_id, error)) {
        directory_remove_all(dir, nullptr);
        return false;
    }
    struct json ready = {};
    struct slice read_error = {};
    bool closed = false;
    if (!read_web_line(web, &ready, &closed, &read_error)) {
        *error = read_error;
        close_process(web);
        directory_remove_all(dir, nullptr);
        return false;
    }
    const struct json *port = json_get(&ready, TEXT("port"));
    bool port_ok = port && port->kind == JSON_UNSIGNED && port->whole > 0 && port->whole <= 65535;
    if (!port_ok) {
        *error = format("Web launch: {}; The web helper did not name its port; check the browser and carrier installation",
                        json_print(ready));
        close_process(web);
        directory_remove_all(dir, nullptr);
        return false;
    }
    return true;
}

bool session_web_build(struct session_host *host, struct json *build_record) {
    if (!host->web)
        return false;
    *build_record = host->web->build_record;
    return true;
}

bool session_web_exchange(struct session_host *host, const struct json *record,
                          struct json *answer, enum session_host_disposition *disposition,
                          struct slice *error) {
    struct session_web *web = host->web;
    *disposition = HOST_JOURNAL_KEEP;
    struct slice name = record_name(record);
    struct slice verb = record_verb(record);
    if (slice_is(name, "build")) {
        struct json body = {.kind = JSON_STRING, .string = TEXT("build")};
        struct json at = OBJECT({TEXT("applied"), json_u64(host->at_applied)},
                                {TEXT("presented"), json_u64(host->at_presented)});
        *answer = OBJECT({TEXT("at"), at},
                         {TEXT("result"),
                          OBJECT({TEXT("Ok"),
                                  OBJECT({TEXT("build"), host->web->build_record})})});
        (void)body;
        return true;
    }
    if (slice_is(name, "open_live") || record_needs_live(record)) {
        *answer = refusal_answer(host, &SESSION_REFUSED,
                                 TEXT("Use `exact open ios / --live` for device time."),
                                 TEXT("open"));
        return true;
    }
    if (web->closed) {
        *answer = refusal_answer(host, &CLI_INTERNAL,
                                 TEXT("The web host is closed; launch a new host"),
                                 TEXT("reopen"));
        return true;
    }
    struct slice wire = transform_wire(host, record);
    if (!web->input || !web->output) {
        *error = TEXT("Web carrier closed before answering");
        return false;
    }
    if (fwrite(wire.at, 1, wire.length, web->input) != wire.length
        || fputc('\n', web->input) == EOF || fflush(web->input) != 0) {
        *error = TEXT("Web carrier closed before answering");
        return false;
    }
    struct json reply = {};
    bool closed = false;
    if (!read_web_line(web, &reply, &closed, error))
        return false;
    if (reply.kind != JSON_OBJECT) {
        *error = TEXT("Web carrier did not answer a record");
        return false;
    }
    const struct json *error_value = json_get(&reply, TEXT("error"));
    const struct json *refusal = json_get(&reply, TEXT("inputRefusal"));
    if (refusal && refusal->kind == JSON_STRING) {
        const struct json *missing = json_get(&reply, TEXT("missingInput"));
        bool is_missing = missing && missing->kind == JSON_BOOL && missing->boolean;
        if (!verb.length) {
            *error = TEXT("a browser input refusal must name a verb");
            return false;
        }
        *answer = refusal_answer(host, is_missing ? &SESSION_NO_TARGET : &SESSION_REFUSED,
                                 refusal->string, verb);
        if (slice_is(name, "type"))
            *disposition = HOST_JOURNAL_OMIT;
        return true;
    }
    if (error_value && error_value->kind == JSON_STRING) {
        *error = error_value->string;
        return false;
    }
    const struct json *at = json_get(&reply, TEXT("at"));
    const struct json *result = json_get(&reply, TEXT("result"));
    if (!at || at->kind != JSON_OBJECT || !result || result->kind != JSON_OBJECT) {
        *error = format("Web answer: missing field `at` or `result`");
        return false;
    }
    if (slice_is(name, "type")) {
        const struct json *capture = json_get(&reply, TEXT("typeCapture"));
        if (!capture) {
            *error = TEXT("The web helper did not report its type capture; reopen the page");
            return false;
        }
        const struct json *secure = json_get(capture, TEXT("secure"));
        const struct json *accepted = json_get(capture, TEXT("accepted"));
        if (secure->kind != JSON_BOOL || accepted->kind != JSON_BOOL) {
            *error = TEXT("The web helper returned an invalid type capture; reopen the page");
            return false;
        }
        if (secure->boolean)
            *disposition = accepted->boolean ? HOST_JOURNAL_SECURE_TYPE : HOST_JOURNAL_OMIT;
        else
            *disposition = HOST_JOURNAL_KEEP;
    }
    struct json normalized = json_clone(*result);
    struct json *inner = json_get(&normalized, TEXT("Ok"));
    if (inner && inner->kind == JSON_OBJECT) {
        struct json *clocked = json_get(inner, TEXT("clocked"));
        struct json *now = clocked ? json_get(clocked, TEXT("now_ms")) : nullptr;
        if (now && (now->kind == JSON_UNSIGNED || now->kind == JSON_SIGNED)) {
            double value = now->kind == JSON_UNSIGNED ? (double)now->whole : (double)now->negative;
            json_set(clocked, TEXT("now_ms"), json_f64(value));
        }
        struct json *scrolled = json_get(inner, TEXT("scrolled"));
        struct json *position = scrolled ? json_get(scrolled, TEXT("position")) : nullptr;
        if (position && position->kind == JSON_OBJECT) {
            const char *fields[] = {"offset", "maximum"};
            for (size_t i = 0; i < 2; i++) {
                struct json *value = json_get(position, slice_of(fields[i]));
                if (value && (value->kind == JSON_UNSIGNED || value->kind == JSON_SIGNED)) {
                    double number = value->kind == JSON_UNSIGNED ? (double)value->whole
                                                                 : (double)value->negative;
                    json_set(position, slice_of(fields[i]), json_f64(number));
                }
            }
        }
    }
    *answer = OBJECT({TEXT("at"), *at}, {TEXT("result"), normalized});
    const struct json *applied = json_get(at, TEXT("applied"));
    const struct json *presented = json_get(at, TEXT("presented"));
    if (applied && (applied->kind == JSON_UNSIGNED
                    || (applied->kind == JSON_SIGNED && applied->negative >= 0)))
        host->at_applied = applied->kind == JSON_UNSIGNED ? applied->whole
                                                          : (uint64_t)applied->negative;
    if (presented && (presented->kind == JSON_UNSIGNED
                      || (presented->kind == JSON_SIGNED && presented->negative >= 0)))
        host->at_presented = presented->kind == JSON_UNSIGNED ? presented->whole
                                                              : (uint64_t)presented->negative;
    if (slice_is(name, "type")) {
        struct json result_value = *result;
        const struct json *err = json_get(&result_value, TEXT("Err"));
        if (err && *disposition != HOST_JOURNAL_SECURE_TYPE)
            *disposition = HOST_JOURNAL_OMIT;
    }
    return true;
}

static bool copy_tree(struct slice from, struct slice to, struct slice *error) {
    struct file_error io = {};
    if (!directory_make_all(to, &io)) {
        *error = io.text;
        return false;
    }
    struct directory_entry_list entries = {};
    if (!directory_entries(from, &entries, &io)) {
        *error = io.text;
        return false;
    }
    EACH (entry, entries) {
        struct slice destination = path_join(to, entry->name);
        if (entry->kind == FILE_DIRECTORY) {
            if (!copy_tree(entry->path, destination, error))
                return false;
        } else if (!file_copy(entry->path, destination, &io)) {
            *error = io.text;
            return false;
        }
    }
    return true;
}

bool session_web_begin_replay(struct session_host *host, struct slice *error) {
    struct session_web *web = host->web;
    struct slice slot = web->last_replay_a ? TEXT("reopen-b") : TEXT("reopen-a");
    struct slice destination = path_join(web->dir, slot);
    struct file_error io = {};
    if (path_exists(destination))
        directory_remove_all(destination, &io);
    if (!copy_tree(web->publication, destination, error))
        return false;
    struct json command = OBJECT({TEXT("begin_replay"), json_text(slot)},
                                 {TEXT("source_revision"), json_text(web->source_revision)});
    struct slice line = format("{}\n", json_print(command));
    if (!web->input || fwrite(line.at, 1, line.length, web->input) != line.length
        || fflush(web->input) != 0) {
        *error = TEXT("Web carrier closed before answering");
        return false;
    }
    struct json reply = {};
    bool closed = false;
    if (!read_web_line(web, &reply, &closed, error))
        return false;
    const struct json *error_value = json_get(&reply, TEXT("error"));
    if (error_value && error_value->kind == JSON_STRING) {
        *error = error_value->string;
        return false;
    }
    const struct json *ready = json_get(&reply, TEXT("replayReady"));
    if (!ready || ready->kind != JSON_BOOL || !ready->boolean) {
        *error = format("Web replay: {}", json_print(reply));
        return false;
    }
    web->last_replay_a = !web->last_replay_a;
    return true;
}

bool session_web_finish_replay(struct session_host *host, bool accept, struct slice *error) {
    struct session_web *web = host->web;
    struct json command = OBJECT({TEXT("finish_replay"), json_bool(accept)});
    struct slice line = format("{}\n", json_print(command));
    if (!web->input || fwrite(line.at, 1, line.length, web->input) != line.length
        || fflush(web->input) != 0) {
        *error = TEXT("Web carrier closed before answering");
        return false;
    }
    struct json reply = {};
    bool closed = false;
    if (!read_web_line(web, &reply, &closed, error))
        return false;
    const struct json *error_value = json_get(&reply, TEXT("error"));
    if (error_value && error_value->kind == JSON_STRING) {
        *error = error_value->string;
        return false;
    }
    const struct json *settled = json_get(&reply, TEXT("replaySettled"));
    if (!settled || settled->kind != JSON_BOOL || !settled->boolean) {
        *error = format("Web replay: {}", json_print(reply));
        return false;
    }
    return true;
}

struct slice session_web_source_revision(struct session_host *host) {
    return host->web ? host->web->source_revision : (struct slice){};
}

struct slice session_web_design_revision(struct session_host *host) {
    return host->web ? host->web->design_revision : (struct slice){};
}

bool session_web_position(struct session_host *host, bool selection, struct json *reopened,
                          struct slice *error) {
    struct session_web *web = host->web;
    if (!web->input || !web->output) {
        *error = TEXT("Web carrier closed before answering");
        return false;
    }
    struct json command = OBJECT({TEXT("position"),
                                  selection ? json_text(TEXT("selection")) : json_bool(true)});
    struct slice line = format("{}\n", json_print(command));
    if (fwrite(line.at, 1, line.length, web->input) != line.length || fflush(web->input) != 0) {
        *error = TEXT("Web carrier closed before answering");
        return false;
    }
    struct json reply = {};
    bool closed = false;
    if (!read_web_line(web, &reply, &closed, error))
        return false;
    const struct json *error_value = json_get(&reply, TEXT("error"));
    if (error_value && error_value->kind == JSON_STRING) {
        *error = error_value->string;
        return false;
    }
    *reopened = reply;
    return true;
}

bool session_web_select(struct session_host *host, const struct json *select_node,
                        struct json *answer, struct slice *error) {
    struct session_web *web = host->web;
    if (!web->input || !web->output) {
        *error = TEXT("Web carrier closed before answering");
        return false;
    }
    struct json body = json_clone(*select_node);
    json_set(&body, TEXT("source_revision"), json_text(web->source_revision));
    struct json wire = OBJECT({TEXT("select_node"), body});
    struct slice line = format("{}\n", json_print(wire));
    if (fwrite(line.at, 1, line.length, web->input) != line.length || fflush(web->input) != 0) {
        *error = TEXT("Web carrier closed before answering");
        return false;
    }
    struct json reply = {};
    bool closed = false;
    if (!read_web_line(web, &reply, &closed, error))
        return false;
    if (reply.kind != JSON_OBJECT) {
        *error = TEXT("Web carrier did not answer a record");
        return false;
    }
    const struct json *error_value = json_get(&reply, TEXT("error"));
    if (error_value && error_value->kind == JSON_STRING) {
        *error = error_value->string;
        return false;
    }
    const struct json *at = json_get(&reply, TEXT("at"));
    const struct json *result = json_get(&reply, TEXT("result"));
    if (!at || !result) {
        *error = TEXT("Web answer: missing field `at` or `result`");
        return false;
    }
    *answer = OBJECT({TEXT("at"), *at}, {TEXT("result"), *result});
    return true;
}
