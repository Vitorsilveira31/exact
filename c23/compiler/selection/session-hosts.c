// session/src/hosts.rs, hosts/{running,journal,style,undo,replay}.rs and handles.rs
#include "session-host-internal.h"
#include "session-web.h"
#include "cli-op.h"
#include "../base/file.h"
#include "../diag/diag.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static uint64_t now_ms(void) {
    int64_t now = clock_now();
    return now > 0 ? (uint64_t)(now / 1000000LL) : 0;
}

bool name_is_carrier(struct slice base) {
    return slice_is(base, "web");
}

struct slice carrier_of(struct slice name) {
    uint32_t hash = slice_find(name, TEXT("#"), 0);
    if (hash == NONE)
        return name;
    return (struct slice){name.at, hash};
}

static bool check_name(struct slice name, struct slice remedy, struct session_refused *refused) {
    struct path_component_list components = path_components(name);
    if (components.count == 1 && components.at[0].kind == PATH_NORMAL)
        return true;
    *refused = (struct session_refused){
        .refused = true,
        .code = TEXT("no-host"),
        .message = format("a host name must be one directory component; {}", remedy),
    };
    return false;
}

struct session_host *find_host(struct session_hosts *hosts, struct slice name) {
    EACH (item, hosts->held)
        if (slice_equal((*item)->name, name))
            return *item;
    return nullptr;
}

static void insert_host(struct session_hosts *hosts, struct session_host *host) {
    uint32_t at = 0;
    while (at < hosts->held.count && slice_order(&hosts->held.at[at]->name, &host->name) < 0)
        at++;
    if (hosts->held.count >= hosts->held.room)
        list_grow((void **)&hosts->held.at, &hosts->held.room, hosts->held.count, 1,
                  sizeof *hosts->held.at);
    memmove(hosts->held.at + at + 1, hosts->held.at + at,
            (hosts->held.count - at) * sizeof *hosts->held.at);
    hosts->held.at[at] = host;
    hosts->held.count++;
}

static void remove_host(struct session_hosts *hosts, struct slice name) {
    for (uint32_t i = 0; i < hosts->held.count; i++)
        if (slice_equal(hosts->held.at[i]->name, name)) {
            memmove(hosts->held.at + i, hosts->held.at + i + 1,
                    (hosts->held.count - i - 1) * sizeof *hosts->held.at);
            hosts->held.count--;
            return;
        }
}

struct session_hosts *session_hosts_new(struct slice app, struct slice dir) {
    struct session_hosts *hosts = NEW(struct session_hosts);
    *hosts = (struct session_hosts){.app = app, .dir = dir};
    return hosts;
}

// ---- Stage snapshots ------------------------------------------------------------

static struct slice stage_path(struct session_hosts *hosts, struct slice name) {
    return path_join(hosts->dir, format("{}.open-stage.json", name));
}

static bool write_stage(struct session_hosts *hosts, struct slice name, struct slice stage,
                        struct slice *error) {
    struct json value = OBJECT({TEXT("name"), json_text(stage)},
                               {TEXT("started_at_ms"), json_u64(now_ms())});
    struct file_error io = {};
    if (!file_write_text(stage_path(hosts, name), json_print(value), &io)) {
        *error = io.text;
        return false;
    }
    return true;
}

struct stage_value {
    bool ok;
    struct slice name;
    uint64_t started_at_ms;
};

static struct stage_value read_stage(struct session_hosts *hosts, struct slice name) {
    struct stage_value out = {};
    struct slice text = {};
    struct file_error io = {};
    if (!file_read_text(stage_path(hosts, name), &text, &io))
        return out;
    struct json parsed = {};
    struct slice parse_error = {};
    if (!json_parse(text, &parsed, &parse_error))
        return out;
    const struct json *stage = json_get(&parsed, TEXT("name"));
    const struct json *started = json_get(&parsed, TEXT("started_at_ms"));
    if (!stage || stage->kind != JSON_STRING || !started || started->kind != JSON_UNSIGNED)
        return out;
    out.ok = true;
    out.name = stage->string;
    out.started_at_ms = started->whole;
    return out;
}

static void remove_stage(struct session_hosts *hosts, struct slice name) {
    struct file_error io = {};
    file_remove(stage_path(hosts, name), &io);
}

// ---- Rust Debug text for journal digests ----------------------------------------

const struct json *answer_ok(const struct json *answer) {
    if (!answer || answer->kind != JSON_OBJECT)
        return nullptr;
    const struct json *result = json_get(answer, TEXT("result"));
    if (!result || result->kind != JSON_OBJECT)
        return nullptr;
    const struct json *ok = json_get(result, TEXT("Ok"));
    return ok;
}

const struct json *answer_err(const struct json *answer) {
    if (!answer || answer->kind != JSON_OBJECT)
        return nullptr;
    const struct json *result = json_get(answer, TEXT("result"));
    if (!result || result->kind != JSON_OBJECT)
        return nullptr;
    const struct json *err = json_get(result, TEXT("Err"));
    return err;
}

static void note_answer_at(struct session_host *host, const struct json *answer) {
    if (!answer || answer->kind != JSON_OBJECT)
        return;
    const struct json *at = json_get(answer, TEXT("at"));
    if (!at || at->kind != JSON_OBJECT)
        return;
    const struct json *applied = json_get(at, TEXT("applied"));
    const struct json *presented = json_get(at, TEXT("presented"));
    uint64_t value = 0;
    if (applied && json_is_u64(applied, &value))
        host->at_applied = value;
    if (presented && json_is_u64(presented, &value))
        host->at_presented = value;
}

bool capability_ticket(const struct json *cap, uint64_t *ticket) {
    return cap && cap->kind == JSON_OBJECT && json_is_u64(json_get(cap, TEXT("ticket")), ticket);
}

bool same_capability(const struct json *a, const struct json *b) {
    if (!a || !b || a->kind != JSON_OBJECT || b->kind != JSON_OBJECT)
        return false;
    uint64_t at = 0, bt = 0, as = 0, bs = 0, ag = 0, bg = 0, ao = 0, bo = 0;
    if (!capability_ticket(a, &at) || !capability_ticket(b, &bt) || at != bt)
        return false;
    if (!json_is_u64(json_get(a, TEXT("session")), &as)
        || !json_is_u64(json_get(b, TEXT("session")), &bs) || as != bs)
        return false;
    if (!json_is_u64(json_get(a, TEXT("generation")), &ag)
        || !json_is_u64(json_get(b, TEXT("generation")), &bg) || ag != bg)
        return false;
    if (!json_is_u64(json_get(a, TEXT("owner")), &ao)
        || !json_is_u64(json_get(b, TEXT("owner")), &bo) || ao != bo)
        return false;
    return json_equal(json_member(a, TEXT("kind")), json_member(b, TEXT("kind")));
}

static void remember_capability(struct session_host *host, const struct json *capability) {
    if (!capability || capability->kind != JSON_OBJECT)
        return;
    EACH (existing, host->released)
        if (same_capability(existing, capability))
            return;
    PUSH(&host->released, json_clone(*capability));
}

void remember_work(struct session_host *host, const struct json *work) {
    if (!work || work->kind != JSON_ARRAY)
        return;
    EACH (item, work->array) {
        const struct json *capability = json_get(item, TEXT("capability"));
        remember_capability(host, capability);
    }
}

static bool answer_remember(struct session_host *host, const struct json *answer) {
    const struct json *ok = answer_ok(answer);
    if (!ok || ok->kind != JSON_OBJECT)
        return false;
    const struct json *work = json_get(ok, TEXT("requests"));
    if (work && work->kind == JSON_ARRAY) {
        remember_work(host, work);
        return true;
    }
    return false;
}

// ---- Diagnostics ----------------------------------------------------------------

static struct json explained_diag(const struct id *id, struct slice message) {
    struct json diagnostic = cli_diagnostic_new(id, message);
    json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
    cli_diagnostic_add_fix(&diagnostic,
                           cli_fix_command(format("Read the rule for {}", id->name),
                                           APPLICABILITY_NONE,
                                           (struct slice_list){
                                               .at = (struct slice[]){TEXT("exact"), TEXT("explain"), id->name},
                                               .count = 3, .room = 3}));
    return diagnostic;
}

static struct json internal_diag(struct slice message) {
    struct json diagnostic =
        cli_diagnostic_new(&CLI_INTERNAL, format("the session failed: {}", message));
    json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
    cli_diagnostic_add_fix(&diagnostic,
                           cli_fix_command(TEXT("Report this defect"), APPLICABILITY_NONE,
                                           (struct slice_list){
                                               .at = (struct slice[]){TEXT("exact"), TEXT("version"), TEXT("--json")},
                                               .count = 3, .room = 3}));
    return diagnostic;
}

static struct json host_refusal_answer(struct session_host *host, const struct id *id,
                                       struct slice message, struct slice verb) {
    struct json diagnostic = cli_diagnostic_new(id, message);
    cli_diagnostic_add_fix(&diagnostic,
                           cli_fix_command(TEXT("Read this operation"), APPLICABILITY_NONE,
                                           (struct slice_list){
                                               .at = (struct slice[]){TEXT("exact"), TEXT("help"), verb},
                                               .count = 3, .room = 3}));
    struct json at = OBJECT({TEXT("applied"), json_u64(host->at_applied)},
                            {TEXT("presented"), json_u64(host->at_presented)});
    return OBJECT({TEXT("at"), at}, {TEXT("result"), OBJECT({TEXT("Err"), diagnostic})});
}

static struct slice record_verb_c(struct json record) {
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
        const struct json *body = json_get(&record, TEXT("selected"));
        const struct json *property = body ? json_get(body, TEXT("property")) : nullptr;
        return property && property->kind != JSON_NULL ? TEXT("style") : TEXT("inspect");
    }
    if (slice_is(name, "mounted") || slice_is(name, "mounted_at")) return TEXT("lookup");
    if (slice_is(name, "set_token")) return TEXT("set-token");
    if (slice_is(name, "set_style")) return TEXT("set-style");
    if (slice_is(name, "relaunch")) return TEXT("reopen");
    return (struct slice){};
}

static struct json web_error_answer(struct session_host *host, struct json record,
                                    struct slice error) {
    struct slice name = record_name(record);
    if (slice_in(name, "published_site", "selected", "mounted_at")) {
        struct json diagnostic = cli_diagnostic_new(&SESSION_REFUSED, error);
        struct slice verb = record_verb_c(record);
        cli_diagnostic_add_fix(&diagnostic,
                               cli_fix_command(TEXT("Read this operation"), APPLICABILITY_NONE,
                                               (struct slice_list){
                                                   .at = (struct slice[]){TEXT("exact"), TEXT("help"), verb},
                                                   .count = 3, .room = 3}));
        struct json at = OBJECT({TEXT("applied"), json_u64(host->at_applied)},
                                {TEXT("presented"), json_u64(host->at_presented)});
        return OBJECT({TEXT("at"), at},
                      {TEXT("result"), OBJECT({TEXT("Err"), diagnostic})});
    }
    const struct id *id = slice_in(name, "set_token", "set_style", "scroll")
                              ? &SESSION_REFUSED
                              : &CLI_INTERNAL;
    struct slice verb = id == &SESSION_REFUSED ? TEXT("set-token") : TEXT("reopen");
    return host_refusal_answer(host, id, error, verb);
}

// ---- Sending records to a host --------------------------------------------------

static bool send_to_host(struct session_hosts *hosts, struct session_host *host,
                         const struct json *record, struct json *answer,
                         enum session_host_disposition *disposition) {
    (void)hosts;
    struct slice error = {};
    enum session_host_disposition disp = HOST_JOURNAL_KEEP;
    struct json received = {};
    bool ok = session_web_exchange(host, record, &received, &disp, &error);
    if (!ok) {
        received = web_error_answer(host, *record, error);
        disp = HOST_JOURNAL_KEEP;
    }
    note_answer_at(host, &received);
    answer_remember(host, &received);
    if (disposition)
        *disposition = disp;
    *answer = received;
    return true;
}

struct json send_simple(struct session_hosts *hosts, struct session_host *host,
                               const struct json *record) {
    struct json answer = {};
    send_to_host(hosts, host, record, &answer, nullptr);
    return answer;
}

struct json json_record_name(struct slice name) { return json_text(name); }

// ---- Reached observation --------------------------------------------------------

bool host_reached(struct session_hosts *hosts, struct session_host *host,
                         struct session_reached *out, struct slice *error) {
    struct json url_record = json_record_name(TEXT("url"));
    struct json url_answer = send_simple(hosts, host, &url_record);
    const struct json *url_ok = answer_ok(&url_answer);
    const struct json *url_value = url_ok && url_ok->kind == JSON_OBJECT
                                       ? json_get(url_ok, TEXT("url")) : nullptr;
    if (!url_value || url_value->kind != JSON_STRING) {
        *error = TEXT("the host did not answer its URL and requests");
        return false;
    }
    struct json requests_record = json_record_name(TEXT("requests"));
    struct json requests_answer = send_simple(hosts, host, &requests_record);
    const struct json *requests_ok = answer_ok(&requests_answer);
    const struct json *work = requests_ok && requests_ok->kind == JSON_OBJECT
                                  ? json_get(requests_ok, TEXT("requests")) : nullptr;
    if (!work || work->kind != JSON_ARRAY) {
        *error = TEXT("the host did not answer its URL and requests");
        return false;
    }
    out->url = url_value->string;
    out->work = *work;
    return true;
}

static uint64_t observe_and_push(struct session_hosts *hosts, struct session_host *host,
                                 struct json *out_answer, struct slice *error) {
    struct session_reached reached = {};
    if (!host_reached(hosts, host, &reached, error))
        return 0;
    PUSH(&host->reacheds, reached);
    return host->reacheds.count - 1;
}

static uint32_t current_reached_index(struct session_host *host) {
    if (!host->points.count)
        return 0;
    return host->points.at[host->points.count - 1].reached;
}

static struct json stage_prior_observation(struct session_hosts *hosts, struct session_host *host) {
    struct json answer = {};
    struct slice error = {};
    struct json pending = json_record_name(TEXT("requests"));
    send_to_host(hosts, host, &pending, &answer, nullptr);
    return answer;
}

// ---- Journaling -----------------------------------------------------------------

static bool answered_admits(const struct json *ok) {
    if (!ok)
        return false;
    if (ok->kind == JSON_STRING)
        return true;
    if (ok->kind != JSON_OBJECT)
        return true;
    const struct json *opened = json_get(ok, TEXT("opened"));
    if (opened) {
        if (opened->kind != JSON_OBJECT)
            return false;
        return json_get(opened, TEXT("Ok")) != nullptr;
    }
    const struct json *replied = json_get(ok, TEXT("replied"));
    if (replied && replied->kind == JSON_STRING)
        return slice_in(replied->string, "Accepted", "CommitRefused", "ReplyRefused");
    if (json_get(ok, TEXT("reply_commit_refused")) || json_get(ok, TEXT("reply_refused")))
        return true;
    return true;
}

bool sent_admits(const struct session_sent *sent, const struct json *ok) {
    if (!ok)
        return false;
    if (sent->kind == SENT_INVERSE) {
        struct slice record = record_name(sent->record);
        if (slice_is(record, "set_token"))
            return ok->kind == JSON_OBJECT && json_get(ok, TEXT("token_set")) != nullptr;
    }
    if (sent->kind == SENT_STYLED || sent->kind == SENT_INVERSE
        || (sent->kind == SENT_RECORD && slice_is(record_name(sent->record), "set_style"))) {
        if (ok->kind == JSON_OBJECT && json_get(ok, TEXT("style_set")) != nullptr)
            return true;
        return false;
    }
    return answered_admits(ok);
}

uint64_t publish_sent(struct session_host *host, struct session_sent sent, uint32_t reached) {
    uint64_t at = host->points.at[host->points.count - 1].digest;
    uint64_t digest = session_digest_fmt(at, sent.debug);
    if (sent.kind == SENT_SECURE_TYPE && !host->has_first_secure) {
        host->has_first_secure = true;
        host->first_secure_type = host->journal.count;
    }
    if (sent.kind == SENT_REOPENED_TOKEN)
        host->has_first_secure = false;
    PUSH(&host->points, ((struct session_point){.digest = digest, .reached = reached}));
    PUSH(&host->journal, sent);
    return digest;
}

static bool host_event(struct session_hosts *hosts, struct session_host *host,
                       struct json record, struct json *answer_out, struct slice *error) {
    struct json answer = {};
    enum session_host_disposition disposition = HOST_JOURNAL_KEEP;
    send_to_host(hosts, host, &record, &answer, &disposition);
    const struct json *ok = answer_ok(&answer);
    bool result_ok = ok != nullptr;
    struct slice name = record_name(record);
    struct session_sent sent = {.kind = SENT_RECORD, .record = record,
                                .debug = record_debug(&record)};
    if (disposition == HOST_JOURNAL_KEEP && result_ok && sent_admits(&sent, ok)) {
        struct session_reached reached = {};
        if (!host_reached(hosts, host, &reached, error))
            return false;
        PUSH(&host->reacheds, reached);
        publish_sent(host, sent, host->reacheds.count - 1);
        *answer_out = answer;
        return true;
    }
    if (disposition == HOST_JOURNAL_SECURE_TYPE) {
        bool accepted_error = !result_ok;
        bool accepted_input = false;
        if (result_ok && ok->kind == JSON_OBJECT) {
            const struct json *input = json_get(ok, TEXT("input"));
            if (input && input->kind == JSON_OBJECT) {
                const struct json *verdict = json_get(input, TEXT("verdict"));
                accepted_input = !verdict || verdict->kind != JSON_STRING
                                 || slice_is(verdict->string, "Accepted");
            }
        }
        if (slice_is(name, "type") && (accepted_error || accepted_input)) {
            struct session_sent secure = {.kind = SENT_SECURE_TYPE,
                                          .debug = TEXT("SecureType")};
            if (result_ok) {
                struct session_reached reached = {};
                if (!host_reached(hosts, host, &reached, error))
                    return false;
                PUSH(&host->reacheds, reached);
                publish_sent(host, secure, host->reacheds.count - 1);
            } else {
                publish_sent(host, secure, current_reached_index(host));
            }
            *answer_out = answer;
            return true;
        }
    }
    *answer_out = answer;
    return true;
}

// ---- Host launch ----------------------------------------------------------------

static bool host_launch(struct session_hosts *hosts, struct slice name,
                        struct session_host **out, struct session_refused *refused) {
    struct slice base = carrier_of(name);
    if (!name_is_carrier(base)) {
        *refused = (struct session_refused){
            .refused = true,
            .code = TEXT("no-host"),
            .message = format("`{}` did not launch: the session holds no `{}`; register its carrier",
                              name, name),
        };
        return false;
    }
    struct session_host *host = NEW(struct session_host);
    host->name = name;
    host->kind = SESSION_HOST_WEB;
    host->at_applied = 0;
    host->at_presented = 0;
    struct slice host_dir = path_join(hosts->dir, name);
    uint64_t initial = session_digest(0, name);
    struct slice error = {};
    if (!session_web_launch(host, hosts->app, host_dir, name, &error)) {
        *refused = (struct session_refused){
            .refused = true,
            .code = TEXT("no-host"),
            .message = format("`{}` did not launch: {}", name, error),
        };
        return false;
    }
    host->points.at = nullptr;
    PUSH(&host->points, ((struct session_point){.digest = initial, .reached = 0}));
    struct session_reached reached = {};
    if (!host_reached(hosts, host, &reached, &error)) {
        session_web_close(host);
        directory_remove_all(host_dir, nullptr);
        *refused = (struct session_refused){
            .refused = true,
            .code = TEXT("no-host"),
            .message = format("`{}` did not launch: {}", name, error),
        };
        return false;
    }
    PUSH(&host->reacheds, reached);
    host->points.at[0].reached = 0;
    insert_host(hosts, host);
    *out = host;
    return true;
}

bool hosts_get(struct session_hosts *hosts, struct slice name,
                      struct session_host **out, struct session_refused *refused) {
    if (!check_name(name, TEXT("use a name such as web#detail"), refused))
        return false;
    struct session_host *host = find_host(hosts, name);
    if (!host)
        return host_launch(hosts, name, out, refused);
    *out = host;
    return true;
}

// ---- Driving records ------------------------------------------------------------

static bool parse_record(const struct json *value, struct json *out, struct slice *name,
                         struct session_refused *refused) {
    if (!value) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                            .message = TEXT("not a request: missing record")};
        return false;
    }
    const char *known[] = {"build", "state", "style_trace", "open", "open_live", "start_frames",
                           "stop_frames", "drag", "finish_drag", "press", "type", "back", "scroll",
                           "clock", "texts", "screenshot", "enter", "has", "url", "requests",
                           "live_requests", "cancelled", "reply", "inspect", "published_site",
                           "select_node", "selected", "mounted", "mounted_at", "set_token",
                           "set_style", "style", "revisions", "replay_drafts", "relaunch",
                           "close"};
    *name = record_name(*value);
    if (!name->length) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                            .message = TEXT("not a request: invalid record")};
        return false;
    }
    bool found = false;
    for (size_t i = 0; i < sizeof known / sizeof *known; i++)
        if (slice_is(*name, known[i]))
            found = true;
    if (!found) {
        *refused = (struct session_refused){
            .refused = true,
            .code = TEXT("malformed"),
            .message = format("unknown variant `{}`, expected a host record", *name),
        };
        return false;
    }
    *out = json_clone(*value);
    return true;
}

static void debug_u8_array(struct builder *out, const struct json *bytes) {
    put_byte(out, '[');
    if (bytes && bytes->kind == JSON_ARRAY)
        for (uint32_t i = 0; i < bytes->array.count; i++) {
            if (i)
                put(out, TEXT(", "));
            const struct json *item = &bytes->array.at[i];
            if (item->kind == JSON_UNSIGNED)
                put_format(out, "{}", item->whole);
            else
                put(out, json_print(*item));
        }
    put_byte(out, ']');
}

static void debug_completion(struct builder *out, const struct json *reply) {
    if (!reply || reply->kind != JSON_OBJECT || reply->object.count != 1) {
        put(out, json_print(reply ? *reply : json_null()));
        return;
    }
    struct slice kind = reply->object.at[0].key;
    const struct json *body = &reply->object.at[0].value;
    if (slice_is(kind, "Response") && body->kind == JSON_OBJECT) {
        const struct json *status = json_get(body, TEXT("status"));
        const struct json *headers = json_get(body, TEXT("headers"));
        const struct json *bytes = json_get(body, TEXT("body"));
        put(out, TEXT("Response { status: "));
        if (status)
            put(out, json_print(*status));
        put(out, TEXT(", headers: ["));
        if (headers && headers->kind == JSON_ARRAY)
            for (uint32_t i = 0; i < headers->array.count; i++) {
                if (i)
                    put(out, TEXT(", "));
                const struct json *pair = &headers->array.at[i];
                put_byte(out, '(');
                debug_json_string(out, pair->kind == JSON_ARRAY && pair->array.count ? &pair->array.at[0] : nullptr);
                put(out, TEXT(", "));
                debug_json_string(out, pair->kind == JSON_ARRAY && pair->array.count > 1 ? &pair->array.at[1] : nullptr);
                put_byte(out, ')');
            }
        put(out, TEXT("], body: "));
        debug_u8_array(out, bytes);
        put(out, TEXT(" }"));
        return;
    }
    if (slice_is(kind, "Failed") && body->kind == JSON_OBJECT) {
        const struct json *fk = json_get(body, TEXT("kind"));
        const struct json *message = json_get(body, TEXT("message"));
        put(out, TEXT("Failed { kind: "));
        if (fk && fk->kind == JSON_STRING)
            put(out, fk->string);
        put(out, TEXT(", message: "));
        debug_json_string(out, message);
        put(out, TEXT(" }"));
        return;
    }
    put(out, json_print(*reply));
}

static bool host_reply_record(struct session_hosts *hosts, struct session_host *host,
                              struct json record, struct json *answer, struct slice *error) {
    const struct json *body = json_get(&record, TEXT("reply"));
    const struct json *capability = body ? json_get(body, TEXT("capability")) : nullptr;
    const struct json *reply = body ? json_get(body, TEXT("reply")) : nullptr;
    if (!capability || !reply) {
        struct json received = send_simple(hosts, host, &record);
        *answer = received;
        return true;
    }
    uint64_t ticket = 0;
    capability_ticket(capability, &ticket);
    bool found = false;
    uint32_t position = 0;
    for (uint32_t i = 0; i < host->released.count; i++) {
        uint64_t existing = 0;
        if (capability_ticket(&host->released.at[i], &existing) && existing == ticket) {
            found = true;
            position = i;
            break;
        }
    }
    struct json wire = record;
    if (found) {
        struct json rewritten = OBJECT({TEXT("capability"), host->released.at[position]},
                                       {TEXT("reply"), *reply});
        wire = OBJECT({TEXT("reply"), rewritten});
        struct json received = {};
        enum session_host_disposition disposition = HOST_JOURNAL_KEEP;
        send_to_host(hosts, host, &wire, &received, &disposition);
        const struct json *ok = answer_ok(&received);
        struct slice verdict = {};
        bool delivered = false;
        if (ok && ok->kind == JSON_OBJECT) {
            const struct json *replied = json_get(ok, TEXT("replied"));
            if (replied && replied->kind == JSON_STRING) {
                verdict = replied->string;
                delivered = slice_in(verdict, "Accepted", "CommitRefused", "ReplyRefused");
            }
        }
        if (disposition == HOST_JOURNAL_KEEP && delivered && verdict.length) {
            struct builder debug = {};
            put_format(&debug, "Reply({}, ", (uint64_t)position);
            debug_completion(&debug, reply);
            put_format(&debug, ", {})", verdict);
            struct session_sent sent = {.kind = SENT_REPLY,
                                        .position = position,
                                        .reply = json_clone(*reply),
                                        .verdict = verdict,
                                        .debug = built(&debug)};
            struct session_reached reached = {};
            if (!host_reached(hosts, host, &reached, error))
                return false;
            PUSH(&host->reacheds, reached);
            publish_sent(host, sent, host->reacheds.count - 1);
        }
        *answer = received;
        return true;
    }
    struct json received = send_simple(hosts, host, &wire);
    *answer = received;
    return true;
}

static bool hosts_drive(struct session_hosts *hosts, struct slice name, struct json record,
                        struct json *answer, struct session_refused *refused) {
    struct session_host *host = nullptr;
    if (!hosts_get(hosts, name, &host, refused))
        return false;
    struct slice kind = record_name(record);
    if (slice_is(kind, "relaunch") || slice_is(kind, "close")) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                            .message = TEXT("the session relaunches hosts")};
        hosts->sent++;
        return false;
    }
    struct slice error = {};
    bool ok = true;
    if (slice_in(kind, "open", "press", "enter", "type", "back", "scroll", "clock")) {
        ok = host_event(hosts, host, record, answer, &error);
    } else if (slice_is(kind, "texts")) {
        struct json received = send_simple(hosts, host, &record);
        const struct json *ok_value = answer_ok(&received);
        const struct json *texts = ok_value && ok_value->kind == JSON_OBJECT
                                       ? json_get(ok_value, TEXT("texts")) : nullptr;
        if (texts && texts->kind == JSON_ARRAY) {
            const struct json *id = json_get(&record, TEXT("texts"));
            if (id && id->kind == JSON_STRING)
                PUSH(&host->reads, ((struct session_read){.after = host->journal.count,
                                                          .test_id = id->string,
                                                          .texts = json_clone(*texts)}));
        }
        *answer = received;
    } else if (slice_is(kind, "reply")) {
        ok = host_reply_record(hosts, host, record, answer, &error);
    } else {
        struct json received = send_simple(hosts, host, &record);
        *answer = received;
    }
    hosts->sent++;
    if (!ok) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                            .message = error};
        return false;
    }
    return true;
}

// ---- Ending a host --------------------------------------------------------------

static struct json end_host_answer(struct session_hosts *hosts, struct slice name) {
    struct session_host *host = find_host(hosts, name);
    if (!host)
        return json_null();
    remove_host(hosts, name);
    struct json close = json_record_name(TEXT("close"));
    struct json answer = send_simple(hosts, host, &close);
    session_web_close(host);
    struct slice dir = path_join(hosts->dir, name);
    struct file_error io = {};
    bool removed = !path_exists(dir) || directory_remove_all(dir, &io);
    remove_stage(hosts, name);
    if (!removed) {
        const struct json *ok = answer_ok(&answer);
        bool closed = ok && ok->kind == JSON_STRING && slice_is(ok->string, "closed");
        if (closed) {
            struct slice message = format("`{}` closed, and its directory {} stays: {}",
                                          name, dir, io.text);
            struct json diagnostic = cli_diagnostic_new(&CLI_INTERNAL, message);
            cli_diagnostic_add_fix(&diagnostic,
                                   cli_fix_command(TEXT("Remove it"), APPLICABILITY_POSSIBLY_WRONG,
                                                   (struct slice_list){
                                                       .at = (struct slice[]){TEXT("rm"), TEXT("-r"), slice_c(dir)},
                                                       .count = 3, .room = 3}));
            json_set(&diagnostic, TEXT("host_fact"),
                     OBJECT({TEXT("host"), json_text(name)},
                            {TEXT("fact"), json_text(TEXT("its close left its directory"))}));
            struct json at = json_member(&answer, TEXT("at"));
            answer = OBJECT({TEXT("at"), at},
                            {TEXT("result"), OBJECT({TEXT("Err"), diagnostic})});
        }
    }
    return answer;
}

void session_hosts_close_all(struct session_hosts *hosts, struct json_list *closed) {
    hosts->closing = true;
    while (hosts->held.count) {
        struct slice name = hosts->held.at[0]->name;
        struct json answer = end_host_answer(hosts, name);
        struct json pair = JSON_LIST(json_text(name), answer);
        PUSH(closed, pair);
    }
}

// ---- Handle values --------------------------------------------------------------

static struct json handle_info_json(struct session_open_work *work) {
    struct json result = OBJECT(
        {TEXT("handle"), json_text(work->handle)},
        {TEXT("kind"), json_text(work->kind)},
        {TEXT("host"), json_text(work->host)},
        {TEXT("url"), json_text(work->url)},
        {TEXT("started_at_ms"), json_u64(work->started_at_ms)},
        {TEXT("state"), json_text(work->state)},
        {TEXT("stage"), json_text(work->stage)},
        {TEXT("stage_elapsed_ms"), json_u64(work->stage_elapsed_ms)},
        {TEXT("verdict"), work->has_verdict ? work->verdict : json_null()});
    return result;
}

static struct slice open_verdict_text(struct slice url, struct slice checkpoint,
                                      const struct json *released, const struct json *cancelled) {
    uint32_t count = released && released->kind == JSON_ARRAY ? released->array.count : 0;
    return format("{} at {}: {} released, cancelled {}\n", url, checkpoint, count,
                  debug_vec_ints(cancelled));
}

static struct json released_entry(const struct json *work) {
    const struct json *capability = json_get(work, TEXT("capability"));
    uint64_t ticket = 0;
    capability_ticket(capability, &ticket);
    struct builder body = {};
    const struct json *bytes = json_get(work, TEXT("body"));
    if (bytes && bytes->kind == JSON_ARRAY)
        EACH (byte, bytes->array) {
            uint64_t value = 0;
            if (json_is_u64(byte, &value))
                put_byte(&body, (char)value);
        }
    return OBJECT({TEXT("ticket"), json_u64(ticket)},
                  {TEXT("target"), json_member(work, TEXT("target"))},
                  {TEXT("method"), json_member(work, TEXT("method"))},
                  {TEXT("url"), json_member(work, TEXT("url"))},
                  {TEXT("forced"), json_member(work, TEXT("forced"))},
                  {TEXT("body"), json_text(built(&body))});
}

static struct json released_since(const struct json_list *before, const struct json *after) {
    struct json_list rows = {};
    if (after && after->kind == JSON_ARRAY)
        EACH (work, after->array) {
            const struct json *capability = json_get(work, TEXT("capability"));
            uint64_t ticket = 0;
            capability_ticket(capability, &ticket);
            bool seen = false;
            EACH (old, *before) {
                uint64_t old_ticket = 0;
                capability_ticket(old, &old_ticket);
                seen |= old_ticket == ticket;
            }
            if (!seen)
                PUSH(&rows, released_entry(work));
        }
    return json_array(rows);
}

struct slice checkpoint_of_host(struct session_hosts *hosts, struct slice name) {
    struct session_host *host = find_host(hosts, name);
    if (!host || !host->points.count)
        return (struct slice){};
    return format("{}.{:016x}", (uint64_t)host->journal.count,
                  host->points.at[host->points.count - 1].digest);
}

struct slice session_hosts_checkpoint(struct session_hosts *hosts, struct slice name) {
    return checkpoint_of_host(hosts, name);
}

// ---- Open work -----------------------------------------------------------------

static bool open_host_run(struct session_hosts *hosts, struct slice host, struct slice url,
                          bool live, struct json *result_out, struct slice *text_out,
                          struct json_list *findings) {
    bool first_live = live && find_host(hosts, host) == nullptr;
    struct json_list before = {};
    struct session_refused refused = {};
    struct json failed = {};
    bool has_failure = false;
    struct session_refused failure_refused = {};

    if (!first_live) {
        struct json record = json_record_name(TEXT("requests"));
        struct json answer = {};
        if (!hosts_drive(hosts, host, record, &answer, &refused)) {
            has_failure = true;
            failure_refused = refused;
        } else {
            const struct json *err = answer_err(&answer);
            if (err) {
                has_failure = true;
                failure_refused = (struct session_refused){
                    .refused = true, .code = TEXT("malformed"),
                    .message = err->kind == JSON_OBJECT
                                   ? json_print(*json_get(err, TEXT("message")))
                                   : json_print(*err)};
            } else {
                const struct json *ok = answer_ok(&answer);
                const struct json *work = ok && ok->kind == JSON_OBJECT
                                              ? json_get(ok, TEXT("requests")) : nullptr;
                if (!work || work->kind != JSON_ARRAY) {
                    has_failure = true;
                    failure_refused = (struct session_refused){
                        .refused = true, .code = TEXT("malformed"),
                        .message = TEXT("the host answered another kind")};
                } else {
                    EACH (item, work->array) {
                        uint64_t ticket = 0;
                        const struct json *cap = json_get(item, TEXT("capability"));
                        if (capability_ticket(cap, &ticket))
                            PUSH(&before, json_u64(ticket));
                    }
                }
            }
        }
    }
    if (!has_failure && !first_live) {
        struct slice error = {};
        if (!write_stage(hosts, host, TEXT("first scene"), &error)) {
            has_failure = true;
            failure_refused = (struct session_refused){
                .refused = true, .code = TEXT("malformed"), .message = error};
        }
    }

    struct json_list released = {};
    struct json cancelled = json_array((struct json_list){});
    struct slice final_url = {};
    if (!has_failure) {
        struct json fields = json_object();
        json_set(&fields, live ? TEXT("open_live") : TEXT("open"), json_text(url));
        struct json record = fields;
        struct json answer = {};
        struct session_refused drive_refused = {};
        if (!hosts_drive(hosts, host, record, &answer, &drive_refused)) {
            has_failure = true;
            failure_refused = drive_refused;
        } else {
            const struct json *err = answer_err(&answer);
            if (err) {
                has_failure = true;
                failure_refused = (struct session_refused){
                    .refused = true, .code = TEXT("malformed"),
                    .message = err->kind == JSON_OBJECT
                                   ? json_print(*json_get(err, TEXT("message")))
                                   : json_print(*err)};
            } else {
                const struct json *ok = answer_ok(&answer);
                const struct json *opened = ok && ok->kind == JSON_OBJECT
                                                ? json_get(ok, TEXT("opened")) : nullptr;
                if (opened && opened->kind == JSON_OBJECT && json_get(opened, TEXT("Ok"))) {
                    struct json requests_record = json_record_name(TEXT("requests"));
                    struct json after_answer = {};
                    if (!hosts_drive(hosts, host, requests_record, &after_answer, &refused)) {
                        has_failure = true;
                        failure_refused = refused;
                    } else {
                        const struct json *after_ok = answer_ok(&after_answer);
                        const struct json *work = after_ok && after_ok->kind == JSON_OBJECT
                                                      ? json_get(after_ok, TEXT("requests")) : nullptr;
                        if (!work || work->kind != JSON_ARRAY) {
                            has_failure = true;
                            failure_refused = (struct session_refused){
                                .refused = true, .code = TEXT("malformed"),
                                .message = TEXT("the host answered another kind")};
                        } else {
                            released = released_since(&before, work).array;
                            struct json cancelled_record = json_record_name(TEXT("cancelled"));
                            struct json cancelled_answer = {};
                            struct json url_record = json_record_name(TEXT("url"));
                            struct json url_answer = {};
                            if (!hosts_drive(hosts, host, cancelled_record, &cancelled_answer,
                                             &refused)
                                || !hosts_drive(hosts, host, url_record, &url_answer, &refused)) {
                                has_failure = true;
                                failure_refused = refused;
                            } else {
                                const struct json *c_ok = answer_ok(&cancelled_answer);
                                const struct json *c_list =
                                    c_ok && c_ok->kind == JSON_OBJECT
                                        ? json_get(c_ok, TEXT("cancelled")) : nullptr;
                                if (c_list && c_list->kind == JSON_ARRAY)
                                    cancelled = *c_list;
                                const struct json *u_ok = answer_ok(&url_answer);
                                const struct json *u_value =
                                    u_ok && u_ok->kind == JSON_OBJECT
                                        ? json_get(u_ok, TEXT("url")) : nullptr;
                                if (!u_value || u_value->kind != JSON_STRING) {
                                    has_failure = true;
                                    failure_refused = (struct session_refused){
                                        .refused = true, .code = TEXT("malformed"),
                                        .message = TEXT("the host answered another kind")};
                                } else {
                                    final_url = u_value->string;
                                }
                            }
                        }
                    }
                } else if (opened && opened->kind == JSON_OBJECT
                           && json_get(opened, TEXT("Err"))) {
                    const struct json *err_body = json_get(opened, TEXT("Err"));
                    const struct json *reason = json_get(err_body, TEXT("reason"));
                    const struct json *detail = json_get(err_body, TEXT("detail"));
                    const struct json *fix = json_get(err_body, TEXT("fix"));
                    struct slice reason_text = reason && reason->kind == JSON_STRING
                                                   ? reason->string : (struct slice){};
                    struct slice detail_text = detail && detail->kind == JSON_STRING
                                                   ? detail->string : (struct slice){};
                    struct json diagnostic = explained_diag(
                        &SESSION_REFUSED,
                        format("the engine refused the URL: {}: {}", reason_text, detail_text));
                    if (fix && fix->kind == JSON_STRING)
                        json_set(&diagnostic, TEXT("actual"), json_text(fix->string));
                    struct json_list list = {};
                    PUSH(&list, diagnostic);
                    PUSH(findings, diagnostic);
                    struct slice checkpoint = checkpoint_of_host(hosts, host);
                    *result_out = OBJECT({TEXT("checkpoint"), json_text(checkpoint)});
                    *text_out = (struct slice){};
                    (void)list;
                    has_failure = true;
                } else {
                    has_failure = true;
                    failure_refused = (struct session_refused){
                        .refused = true, .code = TEXT("malformed"),
                        .message = TEXT("the host answered another kind")};
                }
            }
        }
    }

    if (has_failure) {
        if (failure_refused.message.length || failure_refused.code.length) {
            struct json diagnostic = {};
            if (slice_is(failure_refused.code, "no-host")) {
                diagnostic = explained_diag(&CLI_HOST_UNSUPPORTED, failure_refused.message);
                json_set(&diagnostic, TEXT("host_fact"),
                         OBJECT({TEXT("host"), json_text(host)},
                                {TEXT("fact"), json_text(TEXT("the session holds no host by this name"))}));
            } else if (slice_is(failure_refused.code, "malformed")) {
                diagnostic = internal_diag(failure_refused.message);
            } else {
                diagnostic = explained_diag(&SESSION_REFUSED, failure_refused.message);
            }
            PUSH(findings, diagnostic);
        }
        if (first_live && find_host(hosts, host))
            end_host_answer(hosts, host);
        struct slice checkpoint = checkpoint_of_host(hosts, host);
        *result_out = OBJECT({TEXT("checkpoint"), json_text(checkpoint)});
        *text_out = (struct slice){};
        return false;
    }
    struct slice checkpoint = checkpoint_of_host(hosts, host);
    *result_out = OBJECT({TEXT("checkpoint"), json_text(checkpoint)},
                         {TEXT("url"), json_text(final_url)},
                         {TEXT("released"), json_array(released)},
                         {TEXT("cancelled"), cancelled});
    struct json released_json = json_array(released);
    *text_out = open_verdict_text(final_url, checkpoint, &released_json, &cancelled);
    return true;
}

static bool hosts_start_open(struct session_hosts *hosts, struct slice host, struct slice url,
                             bool live, struct json *handle_json,
                             struct session_refused *refused) {
    if (!check_name(host, TEXT("use web or ios"), refused))
        return false;
    struct slice error = {};
    if (!write_stage(hosts, host, TEXT("launch"), &error)) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                            .message = error};
        return false;
    }
    struct slice_option session = path_file_name(hosts->dir);
    struct slice session_name = session.some ? session.value : (struct slice){};
    uint64_t n = hosts->work.count + 1;
    struct slice handle_text = format("{}/open-{}", session_name, n);
    struct session_open_work work = {
        .handle = handle_text,
        .kind = TEXT("open"),
        .host = host,
        .url = url,
        .started_at_ms = now_ms(),
        .state = TEXT("running"),
        .stage = TEXT("launch"),
        .stage_elapsed_ms = 0,
    };
    PUSH(&hosts->work, work);
    uint32_t index = hosts->work.count - 1;
    struct json result = {};
    struct slice text = {};
    struct json_list findings = {};
    bool passed = open_host_run(hosts, host, url, live, &result, &text, &findings);
    struct session_open_work *slot = &hosts->work.at[index];
    slot->state = passed ? TEXT("passed") : TEXT("refused");
    slot->has_verdict = true;
    slot->finished = true;
    slot->finished_at_ns = clock_monotonic();
    slot->verdict = OBJECT({TEXT("result"), result},
                           {TEXT("text"), json_text(text)},
                           {TEXT("findings"), json_array(findings)});
    struct stage_value stage = read_stage(hosts, host);
    if (stage.ok) {
        slot->stage = stage.name;
        uint64_t now = now_ms();
        slot->stage_elapsed_ms = now >= stage.started_at_ms ? now - stage.started_at_ms : 0;
    }
    remove_stage(hosts, host);
    *handle_json = OBJECT(
        {TEXT("handle"), json_text(slot->handle)},
        {TEXT("kind"), json_text(slot->kind)},
        {TEXT("host"), json_text(slot->host)},
        {TEXT("url"), json_text(slot->url)},
        {TEXT("started_at_ms"), json_u64(slot->started_at_ms)},
        {TEXT("state"), json_text(TEXT("running"))},
        {TEXT("stage"), json_text(TEXT("launch"))},
        {TEXT("stage_elapsed_ms"), json_u64(0)},
        {TEXT("verdict"), json_null()});
    return true;
}

static bool hosts_handles(struct session_hosts *hosts, struct json *answer) {
    struct json_list list = {};
    EACH (work, hosts->work)
        PUSH(&list, handle_info_json(work));
    *answer = json_array(list);
    return true;
}

static bool hosts_wait_handle(struct session_hosts *hosts, struct slice handle, uint64_t within_ms,
                              struct json *answer, struct session_refused *refused,
                              struct slice *checkpoint) {
    if (within_ms > 86400000ULL) {
        *refused = (struct session_refused){
            .refused = true, .code = TEXT("malformed"),
            .message = TEXT("wait bound is over one day; use at most 86400000 ms")};
        return false;
    }
    struct session_open_work *work = nullptr;
    EACH (item, hosts->work)
        if (slice_equal(item->handle, handle))
            work = item;
    if (!work) {
        *refused = (struct session_refused){
            .refused = true, .code = TEXT("busy"),
            .message = format("no handle `{}` in this session; run exact handles", handle)};
        return false;
    }
    if (work->finished) {
        const struct json *verdict_checkpoint =
            json_get(json_get(&work->verdict, TEXT("result")), TEXT("checkpoint"));
        if (verdict_checkpoint && verdict_checkpoint->kind == JSON_STRING)
            *checkpoint = verdict_checkpoint->string;
        else
            *checkpoint = checkpoint_of_host(hosts, work->host);
        *answer = work->verdict;
        return true;
    }
    *refused = (struct session_refused){
        .refused = true, .code = TEXT("busy"),
        .message = format("`{}` is still running", handle)};
    return false;
}

// ---- Selection and edits (minimal host surface) --------------------------------

// ---- Operation entry ------------------------------------------------------------

bool session_hosts_target(const struct json *op, struct slice *name) {
    if (!op)
        return false;
    if (op->kind == JSON_STRING) {
        return false;
    }
    if (op->kind != JSON_OBJECT || op->object.count != 1)
        return false;
    struct slice key = op->object.at[0].key;
    const struct json *body = &op->object.at[0].value;
    if (slice_in(key, "host", "reopen_host", "edit_host_token", "undo_host", "start_open",
                 "start_live_open")) {
        const struct json *host = json_get(body, TEXT("host"));
        if (host && host->kind == JSON_STRING)
            *name = host->string;
        return true;
    }
    if (slice_in(key, "selection", "edit_style", "wait")) {
        const struct json *host = json_get(body, TEXT("host"));
        if (host && host->kind == JSON_STRING) {
            *name = host->string;
            return true;
        }
    }
    return false;
}

bool session_hosts_handle(struct session_hosts *hosts, const struct json *op, struct json *answer,
                          struct session_refused *refused, struct slice *checkpoint) {
    if (op && op->kind == JSON_STRING && slice_is(op->string, "handles")) {
        struct json handles = {};
        hosts_handles(hosts, &handles);
        *answer = OBJECT({TEXT("handles"), handles});
        return true;
    }
    if (!op || op->kind != JSON_OBJECT || op->object.count != 1)
        return false;
    struct slice key = op->object.at[0].key;
    const struct json *body = &op->object.at[0].value;
    if (slice_is(key, "start_open") || slice_is(key, "start_live_open")) {
        const struct json *host = json_get(body, TEXT("host"));
        const struct json *url = json_get(body, TEXT("url"));
        if (!host || host->kind != JSON_STRING || !url || url->kind != JSON_STRING) {
            *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                                .message = TEXT("invalid open request")};
            return true;
        }
        *checkpoint = checkpoint_of_host(hosts, host->string);
        struct json handle = {};
        if (!hosts_start_open(hosts, host->string, url->string,
                              slice_is(key, "start_live_open"), &handle, refused))
            return true;
        *answer = OBJECT({TEXT("handle"), handle});
        return true;
    }
    if (slice_is(key, "handles")) {
        struct json handles = {};
        hosts_handles(hosts, &handles);
        *answer = OBJECT({TEXT("handles"), handles});
        return true;
    }
    if (slice_is(key, "wait_handle")) {
        const struct json *handle = json_get(body, TEXT("handle"));
        const struct json *within = json_get(body, TEXT("within_ms"));
        uint64_t within_ms = 0;
        if (!handle || handle->kind != JSON_STRING || !within || !json_is_u64(within, &within_ms)) {
            *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                                .message = TEXT("invalid wait_handle")};
            return true;
        }
        struct json done = {};
        if (!hosts_wait_handle(hosts, handle->string, within_ms, &done, refused, checkpoint))
            return true;
        *answer = OBJECT({TEXT("open_done"), done});
        return true;
    }
    if (slice_is(key, "host")) {
        const struct json *host = json_get(body, TEXT("host"));
        const struct json *record_value = json_get(body, TEXT("record"));
        if (!host || host->kind != JSON_STRING) {
            *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                                .message = TEXT("invalid host request")};
            return true;
        }
        struct json record = {};
        struct slice record_kind = {};
        if (!parse_record(record_value, &record, &record_kind, refused))
            return true;
        if (slice_is(record_kind, "close")) {
            struct slice base = carrier_of(host->string);
            if (!name_is_carrier(base)) {
                *refused = (struct session_refused){
                    .refused = true, .code = TEXT("no-host"),
                    .message = format("the session holds no `{}`", host->string)};
                return true;
            }
            hosts->sent++;
            struct json answer_value = end_host_answer(hosts, host->string);
            struct json_list pairs = {};
            if (answer_value.kind != JSON_NULL)
                PUSH(&pairs, JSON_LIST(json_text(host->string), answer_value));
            *answer = OBJECT({TEXT("closed"), json_array(pairs)});
            *checkpoint = checkpoint_of_host(hosts, host->string);
            return true;
        }
        struct json result = {};
        if (!hosts_drive(hosts, host->string, record, &result, refused)) {
            *checkpoint = checkpoint_of_host(hosts, host->string);
            return true;
        }
        *answer = OBJECT({TEXT("host"), result});
        *checkpoint = checkpoint_of_host(hosts, host->string);
        return true;
    }
    if (slice_is(key, "selection")) {
        const struct json *host = json_get(body, TEXT("host"));
        const struct json *query = json_get(body, TEXT("query"));
        if (!host || host->kind != JSON_STRING) {
            *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                                .message = TEXT("invalid selection request")};
            return true;
        }
        struct json selection = {};
        if (!hosts_selection(hosts, host->string, query, &selection, refused))
            return true;
        *answer = OBJECT({TEXT("selection"), selection});
        *checkpoint = checkpoint_of_host(hosts, host->string);
        return true;
    }
    if (slice_is(key, "reopen_host")) {
        const struct json *host = json_get(body, TEXT("host"));
        const struct json *id = json_get(body, TEXT("checkpoint"));
        if (!host || host->kind != JSON_STRING || !id || id->kind != JSON_STRING) {
            *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                                .message = TEXT("invalid reopen_host request")};
            return true;
        }
        struct json reopened = {};
        struct slice cp = {};
        if (hosts_reopen(hosts, host->string, id->string, &reopened, refused, &cp))
            *answer = reopened;
        *checkpoint = cp.length ? cp : checkpoint_of_host(hosts, host->string);
        return true;
    }
    if (slice_is(key, "edit_host_token")) {
        const struct json *host = json_get(body, TEXT("host"));
        if (!host || host->kind != JSON_STRING) {
            *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                                .message = TEXT("invalid host edit request")};
            return true;
        }
        const struct json *request_record = json_get(body, TEXT("record"));
        struct json fields = json_object();
        if (json_get(body, TEXT("name")))
            json_set(&fields, TEXT("name"), *json_get(body, TEXT("name")));
        if (json_get(body, TEXT("value")))
            json_set(&fields, TEXT("value"), *json_get(body, TEXT("value")));
        if (json_get(body, TEXT("range")))
            json_set(&fields, TEXT("range"), *json_get(body, TEXT("range")));
        struct json record = OBJECT({TEXT("set_token"), fields});
        if (request_record && request_record->kind == JSON_OBJECT
            && json_get(request_record, TEXT("set_token")))
            record = json_clone(*request_record);
        if (!hosts_edit_token(hosts, host->string, &record, answer, refused))
            return true;
        *checkpoint = checkpoint_of_host(hosts, host->string);
        return true;
    }
    if (slice_is(key, "undo_host")) {
        const struct json *host = json_get(body, TEXT("host"));
        if (!host || host->kind != JSON_STRING) {
            *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                                .message = TEXT("invalid host edit request")};
            return true;
        }
        const struct json *expect = json_get(body, TEXT("expect"));
        struct slice expect_text = expect && expect->kind == JSON_STRING ? expect->string
                                                                         : (struct slice){};
        if (!hosts_undo(hosts, host->string, expect_text, answer, refused))
            return true;
        *checkpoint = checkpoint_of_host(hosts, host->string);
        return true;
    }
    if (slice_is(key, "edit_style")) {
        const struct json *host = json_get(body, TEXT("host"));
        const struct json *test_id = json_get(body, TEXT("test_id"));
        const struct json *property = json_get(body, TEXT("property"));
        const struct json *value = json_get(body, TEXT("value"));
        const struct json *remove = json_get(body, TEXT("remove"));
        if (!host || host->kind != JSON_STRING || !property || property->kind != JSON_STRING) {
            *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                                .message = TEXT("invalid host edit request")};
            return true;
        }
        bool removing = (value && value->kind == JSON_NULL)
                        || (remove && remove->kind == JSON_BOOL && remove->boolean);
        struct slice text = {};
        if (value && value->kind == JSON_STRING)
            text = value->string;
        else if (value && value->kind == JSON_OBJECT) {
            const struct json *set = json_get(value, TEXT("Set"));
            if (!set)
                set = json_get(value, TEXT("set"));
            if (set && set->kind == JSON_STRING)
                text = set->string;
        }
        struct slice test = test_id && test_id->kind == JSON_STRING ? test_id->string
                                                                   : (struct slice){};
        if (!hosts_edit_style(hosts, host->string, test, property->string, text, removing,
                              answer, refused))
            return true;
        *checkpoint = checkpoint_of_host(hosts, host->string);
        return true;
    }
    return false;
}
