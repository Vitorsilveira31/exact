// session/web/src/{lib,build}.rs: the web host carrier over the browser helper
#include "session-web.h"
#include "cli-op.h"
#include "../base/file.h"
#include "../diag/diag.h"
#include "../web/output.h"
#include "../web/publish.h"
#include "../driver/forma-params.h"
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
    struct slice design_file;
    struct json current_styles;
    struct json current_sites;
    bool has_offer;
    uint64_t offer_id;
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
    struct slice_option relative_design = path_strip_prefix(design_path, app);
    web->design_file = relative_design.some ? relative_design.value : (struct slice){};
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


// ---- Token edits ---------------------------------------------------------------

static bool copy_app_except_exact(struct slice from, struct slice to, struct slice *error) {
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
        if (slice_is(entry->name, ".exact"))
            continue;
        struct slice destination = path_join(to, entry->name);
        if (entry->kind == FILE_DIRECTORY) {
            if (!copy_app_except_exact(entry->path, destination, error))
                return false;
        } else if (!file_copy(entry->path, destination, &io)) {
            *error = io.text;
            return false;
        }
    }
    return true;
}

static struct slice html_normalize(struct slice html) {
    struct builder out = {};
    uint32_t at = 0;
    while (at < html.length) {
        if (at + 7 <= html.length && memcmp(html.at + at, "style=\"", 7) == 0) {
            uint32_t end = at + 7;
            while (end < html.length && html.at[end] != '"')
                end++;
            if (end < html.length)
                end++;
            at = end;
            continue;
        }
        if (at + 10 <= html.length && memcmp(html.at + at, " style=\"", 8) == 0) {
            uint32_t end = at + 8;
            while (end < html.length && html.at[end] != '"')
                end++;
            if (end < html.length)
                end++;
            at = end;
            continue;
        }
        if (at + 10 <= html.length && memcmp(html.at + at, "hostSites=", 10) == 0) {
            put(&out, TEXT("hostSites=SITES"));
            uint32_t end = at + 10;
            while (end + 17 <= html.length
                   && memcmp(html.at + end, ";const hostStyles", 17) != 0)
                end++;
            at = end;
            continue;
        }
        put_byte(&out, html.at[at++]);
    }
    return built(&out);
}

static bool extract_hostsites_and_styles(struct slice html, struct json *sites,
                                         struct json *styles, struct slice *error) {
    const char *marker = "hostSites=";
    uint32_t start = NONE;
    for (uint32_t i = 0; i + 10 <= html.length; i++)
        if (memcmp(html.at + i, marker, 10) == 0) {
            start = i + 10;
            break;
        }
    if (start == NONE) {
        *error = TEXT("the publication has no development sites");
        return false;
    }
    const char *end_marker = ";const hostStyles";
    uint32_t end = NONE;
    for (uint32_t i = start; i + 17 <= html.length; i++)
        if (memcmp(html.at + i, end_marker, 17) == 0) {
            end = i;
            break;
        }
    if (end == NONE) {
        *error = TEXT("the publication has no development sites");
        return false;
    }
    struct slice parse_error = {};
    if (!json_parse(slice_range(html, start, end), sites, &parse_error)) {
        *error = format("read development sites: {}", parse_error);
        return false;
    }
    *styles = json_object();
    uint32_t at = 0;
    while (at + 11 <= html.length) {
        uint32_t site_at = NONE;
        for (uint32_t i = at; i + 11 <= html.length; i++)
            if (memcmp(html.at + i, "data-site=\"", 11) == 0) {
                site_at = i;
                break;
            }
        if (site_at == NONE)
            break;
        uint32_t site_start = site_at + 11;
        uint32_t site_end = site_start;
        while (site_end < html.length && html.at[site_end] != '"')
            site_end++;
        struct slice site_text = slice_range(html, site_start, site_end);
        uint32_t tag_start = site_at;
        while (tag_start > 0 && html.at[tag_start - 1] != '<')
            tag_start--;
        bool quote = false;
        uint32_t tag_end = site_at;
        while (tag_end < html.length) {
            char c = html.at[tag_end];
            if (c == '"')
                quote = !quote;
            if (c == '>' && !quote) {
                tag_end++;
                break;
            }
            tag_end++;
        }
        struct slice tag = slice_range(html, tag_start, tag_end);
        struct slice style = {};
        for (uint32_t i = 0; i + 7 <= tag.length; i++)
            if (memcmp(tag.at + i, "style=\"", 7) == 0) {
                uint32_t value_start = i + 7, value_end = value_start;
                while (value_end < tag.length && tag.at[value_end] != '"')
                    value_end++;
                style = slice_range(tag, value_start, value_end);
                break;
            }
        json_set(styles, site_text, json_text(style));
        at = tag_end;
    }
    return true;
}

static bool build_candidate_publication(struct session_host *host, struct slice file,
                                        struct slice new_text, struct json *new_styles,
                                        struct json *new_sites, struct slice *key,
                                        struct slice *error) {
    struct session_web *web = host->web;
    struct slice candidate_app = path_join(web->dir, TEXT("candidate-app"));
    struct slice candidate_pub = path_join(web->dir, TEXT("candidate-pub"));
    struct file_error io = {};
    if (path_exists(candidate_app))
        directory_remove_all(candidate_app, &io);
    if (path_exists(candidate_pub))
        directory_remove_all(candidate_pub, &io);
    if (!copy_app_except_exact(web->app, candidate_app, error))
        return false;
    if (!file_write_text(path_join(candidate_app, file), new_text, &io)) {
        *error = io.text;
        return false;
    }
    struct web_recording recording = {.development = true, .session_selection = true};
    struct web_build build = {.recording = &recording};
    struct slice compile_error = {};
    if (!web_compile_site(path_join(candidate_app, TEXT("app.contract")), &build, &compile_error)) {
        if (build.findings.count) {
            struct json first = build.findings.at[0];
            struct json message = json_member(&first, TEXT("message"));
            *error = message.kind == JSON_STRING ? message.string : compile_error;
        } else {
            *error = compile_error;
        }
        return false;
    }
    if (!web_publish_new(candidate_pub, build.files, &compile_error)) {
        *error = compile_error;
        return false;
    }
    *key = web_publication_key(&recording);
    struct slice html = {};
    if (!file_read_text(path_join(candidate_pub, TEXT("index.html")), &html, &io)) {
        *error = io.text;
        return false;
    }
    struct slice old_html = {};
    if (!file_read_text(path_join(web->publication, TEXT("index.html")), &old_html, &io)) {
        *error = io.text;
        return false;
    }
    struct slice old_stripped = html_normalize(old_html);
    struct slice new_stripped = html_normalize(html);
    if (!slice_equal(old_stripped, new_stripped)) {
        *error = TEXT("The edited page differs beyond its styles, so it cannot be kept in place; reopen the page on the edited source");
        return false;
    }
    if (!extract_hostsites_and_styles(html, new_sites, new_styles, error))
        return false;
    return true;
}

static struct slice changed_line(char sign, struct slice line) {
    struct builder out = {};
    put_byte(&out, sign);
    put(&out, line);
    return built(&out);
}

static struct json json_diff_lines(struct slice before, struct slice after) {
    struct slice_list old = slice_lines(before), next = slice_lines(after);
    uint32_t start = 0;
    while (start < old.count && start < next.count && slice_equal(old.at[start], next.at[start]))
        start++;
    uint32_t old_end = old.count, next_end = next.count;
    while (old_end > start && next_end > start
           && slice_equal(old.at[old_end - 1], next.at[next_end - 1])) {
        old_end--;
        next_end--;
    }
    struct json_list lines = {};
    for (uint32_t i = start; i < old_end; i++) {
        struct slice line = old.at[i];
        if (line.length && line.at[line.length - 1] == '\n')
            line.length--;
        if (line.length && line.at[line.length - 1] == '\r')
            line.length--;
        PUSH(&lines, json_text(changed_line('-', line)));
    }
    for (uint32_t i = start; i < next_end; i++) {
        struct slice line = next.at[i];
        if (line.length && line.at[line.length - 1] == '\n')
            line.length--;
        if (line.length && line.at[line.length - 1] == '\r')
            line.length--;
        PUSH(&lines, json_text(changed_line('+', line)));
    }
    return json_array(lines);
}

static struct json edit_error_answer(struct session_host *host, struct slice message) {
    struct json diagnostic = cli_diagnostic_new(&SESSION_REFUSED, message);
    cli_diagnostic_add_fix(&diagnostic,
                           cli_fix_command(TEXT("Read this operation"), APPLICABILITY_NONE,
                                           (struct slice_list){
                                               .at = (struct slice[]){TEXT("exact"), TEXT("help"), TEXT("set-token")},
                                               .count = 3, .room = 3}));
    struct json at = OBJECT({TEXT("applied"), json_u64(host->at_applied)},
                            {TEXT("presented"), json_u64(host->at_presented)});
    return OBJECT({TEXT("at"), at}, {TEXT("result"), OBJECT({TEXT("Err"), diagnostic})});
}

static bool helper_exchange_line(struct session_host *host, const struct json *command,
                                 struct json *reply, struct slice *error) {
    struct session_web *web = host->web;
    if (!web->input || !web->output) {
        *error = TEXT("Web carrier closed before answering");
        return false;
    }
    struct slice line = format("{}\n", json_print(*command));
    if (fwrite(line.at, 1, line.length, web->input) != line.length || fflush(web->input) != 0) {
        *error = TEXT("Web carrier closed before answering");
        return false;
    }
    bool closed = false;
    return read_web_line(web, reply, &closed, error);
}

bool session_web_apply_edit(struct session_host *host, const struct json *record,
                            struct slice file, struct slice new_design,
                            struct web_edit_result *out, struct slice *error) {
    struct session_web *web = host->web;
    struct slice old_file_text = {};
    struct file_error before_io = {};
    file_read_text(path_join(web->app, file), &old_file_text, &before_io);
    struct json new_styles = json_object(), new_sites = json_array((struct json_list){});
    struct slice key = {};
    struct slice build_error = {};
    if (web->current_styles.kind != JSON_OBJECT) {
        struct slice current_html = {};
        struct file_error state_io = {};
        if (file_read_text(path_join(web->publication, TEXT("index.html")), &current_html, &state_io)) {
            struct slice state_error = {};
            extract_hostsites_and_styles(current_html, &web->current_sites,
                                         &web->current_styles, &state_error);
        }
    }
    if (!build_candidate_publication(host, file, new_design, &new_styles, &new_sites, &key, &build_error)) {
        out->edited = false;
        out->answer = edit_error_answer(host, build_error);
        out->diff = json_array((struct json_list){});
        out->design = host->design_revision;
        return true;
    }
    struct json styles_changed = json_object();
    if (new_styles.kind == JSON_OBJECT) {
        EACH (entry, new_styles.object) {
            struct slice site_key = entry->key;
            const struct json *old_value = web->current_styles.kind == JSON_OBJECT
                                               ? json_get(&web->current_styles, site_key)
                                               : nullptr;
            if (!old_value || !json_equal(*old_value, entry->value))
                json_set(&styles_changed, site_key, entry->value);
        }
    }
    struct json publication = OBJECT(
        {TEXT("styles"), styles_changed}, {TEXT("sites"), new_sites},
        {TEXT("inputs_sha256"), json_text(key)});
    uint64_t offer = ++web->next_offer;
    struct slice record_key = json_get(record, TEXT("set_token")) ? TEXT("set_token")
                                                               : TEXT("set_style");
    struct json body = json_clone(*json_get(record, record_key));
    if (body.kind != JSON_OBJECT)
        body = json_object();
    json_set(&body, TEXT("publication"), publication);
    json_set(&body, TEXT("offer"), json_u64(offer));
    struct json command = OBJECT({record_key, body});
    struct json reply = {};
    if (!helper_exchange_line(host, &command, &reply, error))
        return false;
    const struct json *error_value = json_get(&reply, TEXT("error"));
    if (error_value && error_value->kind == JSON_STRING) {
        out->edited = false;
        out->answer = edit_error_answer(host, error_value->string);
        out->diff = json_array((struct json_list){});
        out->design = host->design_revision;
        return true;
    }
    const struct json *refusal = json_get(&reply, TEXT("inputRefusal"));
    if (refusal && refusal->kind == JSON_STRING) {
        out->edited = false;
        out->answer = edit_error_answer(host, refusal->string);
        out->diff = json_array((struct json_list){});
        out->design = host->design_revision;
        return true;
    }
    const struct json *result = json_get(&reply, TEXT("result"));
    const struct json *ok = result ? json_get(result, TEXT("Ok")) : nullptr;
    if (!ok || ok->kind != JSON_OBJECT) {
        out->edited = false;
        out->answer = edit_error_answer(host, TEXT("The web helper refused the edit"));
        out->diff = json_array((struct json_list){});
        out->design = host->design_revision;
        return true;
    }
    const struct json *offer_value = json_get(&reply, TEXT("offer"));
    uint64_t returned_offer = 0;
    if (!offer_value || !json_is_u64(offer_value, &returned_offer) || returned_offer != offer) {
        out->edited = false;
        out->answer = edit_error_answer(host, TEXT("The document did not return the session's offer id; reopen the page"));
        out->diff = json_array((struct json_list){});
        out->design = host->design_revision;
        return true;
    }
    web->has_offer = true;
    web->offer_id = offer;
    struct json position = OBJECT({TEXT("position"), (struct json){.kind = JSON_BOOL, .boolean = true}});
    struct json frame = {};
    struct slice position_error = {};
    if (!helper_exchange_line(host, &position, &frame, &position_error)) {
        out->edited = false;
        out->answer = edit_error_answer(host, position_error);
        out->diff = json_array((struct json_list){});
        out->design = host->design_revision;
        return true;
    }
    const struct json *frame_error = json_get(&frame, TEXT("error"));
    if (frame_error && frame_error->kind == JSON_STRING) {
        out->edited = false;
        out->answer = edit_error_answer(host, frame_error->string);
        out->diff = json_array((struct json_list){});
        out->design = host->design_revision;
        return true;
    }
    struct file_error io = {};
    if (!file_write_text(path_join(web->app, file), new_design, &io)) {
        struct json refuse = OBJECT({TEXT("edit_decision"),
                                     OBJECT({TEXT("id"), json_u64(offer)},
                                            {TEXT("accept"), json_bool(false)})});
        struct json ignored = {};
        struct slice ignored_error = {};
        helper_exchange_line(host, &refuse, &ignored, &ignored_error);
        web->has_offer = false;
        out->edited = false;
        out->answer = edit_error_answer(host, io.text);
        out->diff = json_array((struct json_list){});
        out->design = host->design_revision;
        return true;
    }
    struct json decision = OBJECT({TEXT("edit_decision"),
                                   OBJECT({TEXT("id"), json_u64(offer)},
                                          {TEXT("accept"), json_bool(true)})});
    struct json decided = {};
    struct slice decision_error = {};
    if (!helper_exchange_line(host, &decision, &decided, &decision_error)) {
        file_write_text(path_join(web->app, file), old_file_text, &io);
        web->has_offer = false;
        out->edited = false;
        out->answer = edit_error_answer(host, decision_error);
        out->diff = json_array((struct json_list){});
        out->design = host->design_revision;
        return true;
    }
    const struct json *decision_error_value = json_get(&decided, TEXT("error"));
    const struct json *acknowledged = json_get(&decided, TEXT("editAcknowledged"));
    if ((decision_error_value && decision_error_value->kind == JSON_STRING)
        || !acknowledged || acknowledged->kind != JSON_BOOL || !acknowledged->boolean) {
        file_write_text(path_join(web->app, file), old_file_text, &io);
        web->has_offer = false;
        struct slice why = decision_error_value && decision_error_value->kind == JSON_STRING
                               ? decision_error_value->string
                               : TEXT("The web helper did not acknowledge the edit decision");
        out->edited = false;
        out->answer = edit_error_answer(host, why);
        out->diff = json_array((struct json_list){});
        out->design = host->design_revision;
        return true;
    }
    web->has_offer = false;
    if (slice_equal(file, web->design_file)) {
        web->design_text = new_design;
        web->design_revision = session_host_revision_of(new_design, web->source_text);
    } else if (slice_is(file, "app.contract")) {
        web->source_text = new_design;
        web->source_revision = session_host_revision_of(web->design_text, new_design);
        host->source_revision = web->source_revision;
        web->design_revision = web->source_revision;
    }
    web->current_styles = new_styles;
    web->current_sites = new_sites;
    host->design_revision = web->design_revision;
    const struct json *at = json_get(&frame, TEXT("at"));
    const struct json *applied = at ? json_get(at, TEXT("applied")) : nullptr;
    const struct json *presented = at ? json_get(at, TEXT("presented")) : nullptr;
    uint64_t value = 0;
    if (applied && json_is_u64(applied, &value))
        host->at_applied = value;
    if (presented && json_is_u64(presented, &value))
        host->at_presented = value;
    struct json out_at = at && at->kind == JSON_OBJECT
                             ? *at
                             : OBJECT({TEXT("applied"), json_u64(host->at_applied)},
                                      {TEXT("presented"), json_u64(host->at_presented)});
    out->edited = true;
    out->answer = OBJECT({TEXT("at"), out_at},
                         {TEXT("result"), *result});
    out->diff = json_diff_lines(old_file_text, new_design);
    out->design = web->design_revision;
    return true;
}

struct token_capture {
    struct session_host *host;
    bool captured;
    struct slice design;
};

static bool capture_token_design(void *context, struct plan plan, struct source_map map,
                                 struct slice *error) {
    (void)plan;
    (void)map;
    struct token_capture *capture = context;
    struct file_error io = {};
    struct slice text = {};
    if (!file_read_text(path_join(capture->host->web->app, capture->host->web->design_file),
                        &text, &io)) {
        *error = io.text;
        return false;
    }
    capture->captured = true;
    capture->design = text;
    *error = TEXT("capture");
    return false;
}

bool session_web_edit_token(struct session_host *host, const struct json *record,
                            struct web_edit_result *out, struct slice *error) {
    struct session_web *web = host->web;
    out->edited = false;
    out->diff = json_array((struct json_list){});
    out->design = host->design_revision;
    const struct json *body = json_get(record, TEXT("set_token"));
    const struct json *name = body ? json_get(body, TEXT("name")) : nullptr;
    const struct json *value = body ? json_get(body, TEXT("value")) : nullptr;
    if (!name || name->kind != JSON_STRING || !value || value->kind != JSON_STRING) {
        out->answer = edit_error_answer(host, TEXT("invalid set-token request"));
        return true;
    }
    if (!web->design_file.length) {
        out->answer = edit_error_answer(host, TEXT("The page has no selected design. Add app.forma or select a design in app.json and reopen."));
        return true;
    }
    struct compile_session session = compile_session_for_target((struct slice_option){true, TEXT("web")});
    struct token_capture capture = {.host = host};
    struct slice_list lines = {};
    struct slice compile_error = {};
    struct slice entry = path_join(web->app, TEXT("app.contract"));
    compile_session_edit_design_token_for_target(&session, entry, name->string, value->string,
                                                 (struct slice_option){true, TEXT("web")}, false,
                                                 capture_token_design, &capture, &lines,
                                                 &compile_error);
    if (!capture.captured) {
        out->answer = edit_error_answer(host, compile_error.length ? compile_error
                                                                  : TEXT("the design refused the edit"));
        return true;
    }
    return session_web_apply_edit(host, record, web->design_file, capture.design, out, error);
}

bool session_web_undo_token(struct session_host *host, const struct json *record,
                            struct slice before_design, struct web_edit_result *out,
                            struct slice *error) {
    out->edited = false;
    out->diff = json_array((struct json_list){});
    out->design = host->design_revision;
    return session_web_apply_edit(host, record, host->web->design_file, before_design, out, error);
}

struct slice session_web_design_file(struct session_host *host) {
    return host->web ? host->web->design_file : (struct slice){};
}

struct slice session_web_design_text(struct session_host *host) {
    return host->web ? host->web->design_text : (struct slice){};
}

struct slice session_web_source_text(struct session_host *host) {
    return host->web ? host->web->source_text : (struct slice){};
}


bool session_web_style_edit(struct session_host *host, struct json record,
                            struct slice file, struct slice after_text,
                            struct web_edit_result *out, struct slice *error) {
    return session_web_apply_edit(host, &record, file, after_text, out, error);
}

bool session_web_undo_file(struct session_host *host, const struct json *record,
                           struct slice file, struct slice before_text,
                           struct web_edit_result *out, struct slice *error) {
    return session_web_apply_edit(host, record, file, before_text, out, error);
}
