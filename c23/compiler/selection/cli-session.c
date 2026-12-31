// session/src/cli.rs, session/src/client.rs, session/src/directories.rs and session/api/src/lib.rs
#include "cli-session.h"
#include "cli-session-internal.h"
#include "../base/file.h"
#include "../base/outside.h"
#include "../diag/diag.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>

// ---- Diagnostics ----------------------------------------------------------------

static struct json explained(const struct id *id, struct slice message) {
    struct json diagnostic = cli_diagnostic_new(id, message);
    json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
    cli_diagnostic_add_fix(&diagnostic,
                           cli_fix_command(format("Read the rule for {}", id->name), APPLICABILITY_NONE,
                                           TEXTS(TEXT("exact"), TEXT("explain"), id->name)));
    return diagnostic;
}

static struct json record_diag(const struct id *id, struct slice message, struct json fix) {
    struct json diagnostic = cli_diagnostic_new(id, message);
    json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
    cli_diagnostic_add_fix(&diagnostic, fix);
    return diagnostic;
}

static struct json internal_diag(struct slice message) {
    struct json diagnostic = cli_diagnostic_new(&CLI_INTERNAL, format("the session failed: {}", message));
    json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
    cli_diagnostic_add_fix(&diagnostic,
                           cli_fix_command(TEXT("Report this defect"), APPLICABILITY_NONE,
                                           TEXTS(TEXT("exact"), TEXT("version"), TEXT("--json"))));
    return diagnostic;
}

static struct json not_running_diag(void) {
    return record_diag(&SESSION_NOT_RUNNING, TEXT("no session runs for this app"),
                       cli_fix_command(TEXT("Open the app's first URL"), APPLICABILITY_POSSIBLY_WRONG,
                                       TEXTS(TEXT("exact"), TEXT("open"), TEXT("/"))));
}

static struct cli_outcome refused_one(struct json diagnostic) {
    struct json_list findings = {};
    PUSH(&findings, diagnostic);
    return cli_outcome_refused(findings);
}

static struct cli_outcome conflicting(struct slice message) {
    return refused_one(explained(&SESSION_CONFLICTING_ARGUMENTS, message));
}

// ---- The session directory and socket ----------------------------------------------

static uint64_t fnv1a(uint64_t hash, struct slice bytes) {
    for (uint32_t i = 0; i < bytes.length; i++) {
        hash ^= (unsigned char)bytes.at[i];
        hash *= 0x100000001b3ULL;
    }
    return hash;
}

static uint64_t digest0(struct slice bytes) {
    return fnv1a(0xcbf29ce484222325ULL, bytes);
}

static struct slice session_dir(struct slice cwd, struct slice *error) {
    struct slice canonical = {};
    struct file_error io = {};
    struct slice app = path_canonical(cwd, &canonical, &io) ? canonical : cwd;
    if (!path_canonical(cwd, &canonical, &io)) {
        *error = io.text;
        return (struct slice){};
    }
    uint32_t id = (uint32_t)digest0(app);
    return path_join(path_join(cwd, TEXT(".exact")), format("{:08x}", id));
}

static struct slice session_socket(struct slice dir) {
    struct slice canonical = {};
    struct slice name_dir = path_canonical(dir, &canonical, nullptr) ? canonical : dir;
    struct slice_option tmp = environment(TEXT("TMPDIR"));
    struct slice base = tmp.some && tmp.value.length ? tmp.value : TEXT("/tmp");
    return path_join(base, format("exact-sock-{:016x}", digest0(name_dir)));
}

// ---- The client ---------------------------------------------------------------------

static void verdict_fix(struct slice verdict, struct slice *out) {
    static const struct { const char *name, *fix; } FIXES[] = {
        {"WrongSession", "Use work issued by the current session."},
        {"StaleGeneration", "Ask again in the current generation."},
        {"Suspended", "Resume, then deliver the held completion."},
        {"OwnerGone", "Create a new owner and ask again."},
        {"OwnerPaused", "Activate the owner, then deliver the held completion."},
        {"OwnerInactive", "Activate the owner and ask again."},
        {"UnknownCapability", "Use a ticket from issued work."},
        {"Consumed", "Do not deliver this one-shot again."},
        {"OutOfOrder", "Deliver the next subscription sequence."},
        {"Cancelled", "Ask again under an active owner."},
        {"ReplyRefused", "Use the declared reply kind and type for a new request."},
        {"CommitRefused", "Repair the commit and retry the input."},
        {"AppRefused", "Repair the app input."},
        {"Ended", "Restore the session before posting work."},
        {"NotEnded", "End the session before restoring it."},
        {"InvalidOwner", "Use a live parent and the next owner kind."},
        {"QueueFull", "Drain posted calls before posting more."},
    };
    *out = TEXT("No repair required.");
    for (size_t i = 0; i < sizeof FIXES / sizeof *FIXES; i++)
        if (slice_is(verdict, FIXES[i].name)) {
            *out = slice_of(FIXES[i].fix);
            return;
        }
}

static struct json engine_refused(struct slice what, struct slice verdict) {
    struct slice fix = {};
    verdict_fix(verdict, &fix);
    struct json diagnostic =
        explained(&SESSION_REFUSED, format("{}: the engine answered {}", what, verdict));
    json_set(&diagnostic, TEXT("expected"), json_text(TEXT("Accepted")));
    json_set(&diagnostic, TEXT("actual"), json_text(fix));
    return diagnostic;
}

static struct json refused_to_diagnostic(struct slice code, struct slice message, struct slice verb) {
    if (slice_is(code, "closed"))
        return not_running_diag();
    if (slice_is(code, "out-of-order") || slice_is(code, "malformed"))
        return internal_diag(message);
    const struct id *id = &SESSION_REFUSED;
    if (slice_is(code, "missed"))
        id = &SESSION_WAIT_MISSED;
    else if (slice_is(code, "unknown-checkpoint"))
        id = &SESSION_UNKNOWN_CHECKPOINT;
    else if (slice_is(code, "not-reproduced"))
        id = &SESSION_NOT_REPRODUCED;
    else if (slice_is(code, "no-host"))
        id = &CLI_HOST_UNSUPPORTED;
    struct slice text = message;
    if (slice_is(code, "engine") && verb.length)
        text = format("exact {}: {}", verb, message);
    return explained(id, text);
}

// Calls the session with one operation. On success *answer holds the Answer payload
// (the value inside the variant); on refusal *diagnostic holds the record to report.
static bool client_call(struct session_client *client, struct json op, struct json *answer,
                        struct json *diagnostic) {
    client->seq++;
    uint64_t seq = client->seq;
    struct json request = json_object();
    json_set(&request, TEXT("seq"), json_u64(seq));
    json_set(&request, TEXT("op"), op);
    struct slice line = format("{}\n", json_print(request));
    size_t sent = 0;
    while (sent < line.length) {
        ssize_t written = send(client->fd, line.at + sent, line.length - sent, 0);
        if (written <= 0) {
            *diagnostic = refused_to_diagnostic(TEXT("closed"),
                                                format("the session's transport failed: {}", TEXT("closed")),
                                                client->verb);
            return false;
        }
        sent += (size_t)written;
    }
    char *buffer = nullptr;
    size_t room = 0;
    ssize_t got = getline(&buffer, &room, client->in);
    if (got <= 0) {
        *diagnostic = refused_to_diagnostic(TEXT("closed"),
                                            TEXT("the session's transport failed: failed to fill whole buffer"),
                                            client->verb);
        return false;
    }
    struct json reply = {}, parse_error_holder = {};
    struct slice parse_error = {};
    (void)parse_error_holder;
    if (!json_parse((struct slice){buffer, (uint32_t)got}, &reply, &parse_error)) {
        *diagnostic = refused_to_diagnostic(TEXT("malformed"), parse_error, client->verb);
        return false;
    }
    const struct json *checkpoint = json_get(&reply, TEXT("checkpoint"));
    if (checkpoint && checkpoint->kind == JSON_STRING && checkpoint->string.length)
        client->checkpoint = checkpoint->string;
    const struct json *result = json_get(&reply, TEXT("result"));
    const struct json *reply_seq = json_get(&reply, TEXT("seq"));
    uint64_t reply_number = reply_seq && reply_seq->kind == JSON_UNSIGNED ? reply_seq->whole : 0;
    const struct json *ok = result ? json_get(result, TEXT("Ok")) : nullptr;
    if (reply_number != seq && ok) {
        *diagnostic = refused_to_diagnostic(
            TEXT("out-of-order"), format("the reply to request {} came for {}", reply_number, seq),
            client->verb);
        return false;
    }
    if (ok) {
        *answer = *ok;
        return true;
    }
    const struct json *err = result ? json_get(result, TEXT("Err")) : nullptr;
    struct slice code = TEXT("closed"), message = TEXT("the session closed");
    if (err) {
        const struct json *c = json_get(err, TEXT("code"));
        const struct json *m = json_get(err, TEXT("message"));
        if (c && c->kind == JSON_STRING)
            code = c->string;
        if (m && m->kind == JSON_STRING)
            message = m->string;
    }
    *diagnostic = refused_to_diagnostic(code, message, client->verb);
    return false;
}

static const struct json *variant_payload(const struct json *answer, struct slice key) {
    return answer && answer->kind == JSON_OBJECT ? json_get(answer, key) : nullptr;
}

// ---- Attach and shaped outcomes -------------------------------------------------------

static bool connect_at(struct slice cwd, struct slice verb, struct session_client *client) {
    *client = (struct session_client){.verb = verb};
    struct slice error = {};
    struct slice dir = session_dir(cwd, &error);
    if (!dir.length)
        return false;
    struct slice path = session_socket(dir);
    if (path.length >= sizeof(((struct sockaddr_un *)0)->sun_path))
        return false;
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0)
        return false;
    struct sockaddr_un address = {};
    address.sun_family = AF_UNIX;
    memcpy(address.sun_path, path.at, path.length);
    if (connect(fd, (struct sockaddr *)&address, sizeof address) != 0) {
        close(fd);
        return false;
    }
    int dupfd = dup(fd);
    client->fd = fd;
    client->in = fdopen(dupfd, "r");
    if (!client->in)
        return false;
    return true;
}

static bool attach(struct slice cwd, struct slice verb, struct session_client *client,
                   struct json *diagnostic) {
    *client = (struct session_client){.verb = verb};
    if (!path_is_file(path_join(cwd, TEXT("app.contract")))) {
        struct json no_app = explained(&SESSION_NO_APP, TEXT("no app.contract in the current directory"));
        json_set(&no_app, TEXT("expected"), json_text(TEXT("an app directory")));
        *diagnostic = no_app;
        return false;
    }
    if (!connect_at(cwd, verb, client)) {
        *diagnostic = not_running_diag();
        return false;
    }
    return true;
}

// `acted`: a refusal after the session answered carries its checkpoint as the result.
static struct cli_outcome acted_refused(const struct session_client *client, struct json diagnostic) {
    struct cli_outcome outcome = cli_outcome_refused((struct json_list){});
    outcome.result = OBJECT({TEXT("checkpoint"), json_text(client->checkpoint)});
    PUSH(&outcome.findings, diagnostic);
    return outcome;
}

static struct cli_outcome attach_refused(struct json diagnostic) {
    return refused_one(diagnostic);
}

static bool call_variant(struct session_client *client, struct json op, struct slice variant,
                         struct json *payload, struct json *diagnostic) {
    struct json answer = {};
    if (!client_call(client, op, &answer, diagnostic))
        return false;
    const struct json *value = variant_payload(&answer, variant);
    if (!value) {
        *diagnostic = internal_diag(format("an answer of another kind: {}", json_print(answer)));
        return false;
    }
    *payload = *value;
    return true;
}

static struct slice member_text(const struct json *object, struct slice key) {
    const struct json *value = object ? json_get(object, key) : nullptr;
    return value && value->kind == JSON_STRING ? value->string : (struct slice){};
}

static bool member_u64(const struct json *object, struct slice key, uint64_t *out) {
    const struct json *value = object ? json_get(object, key) : nullptr;
    if (!value)
        return false;
    if (value->kind == JSON_UNSIGNED) {
        *out = value->whole;
        return true;
    }
    if (value->kind == JSON_SIGNED && value->negative >= 0) {
        *out = (uint64_t)value->negative;
        return true;
    }
    return false;
}

// ---- Host records --------------------------------------------------------------

bool cli_session_host_answer(const struct json *value, struct json *answered, struct json *diagnostic) {
    const struct json *result =
        value && value->kind == JSON_OBJECT ? json_get(value, TEXT("result")) : nullptr;
    const struct json *ok = variant_payload(result, TEXT("Ok"));
    if (ok) {
        *answered = *ok;
        return true;
    }
    const struct json *err = variant_payload(result, TEXT("Err"));
    *diagnostic = err ? *err : internal_diag(TEXT("the host answered another kind"));
    return false;
}

static bool on_record(struct session_client *client, struct slice host, struct json record,
                      struct json *answered, struct json *diagnostic) {
    struct json op = json_object();
    json_set(&op, TEXT("host"), json_text(host));
    json_set(&op, TEXT("record"), record);
    struct json wrapped = json_object();
    json_set(&wrapped, TEXT("host"), op);
    struct json answer = {};
    if (!client_call(client, wrapped, &answer, diagnostic)) {
        const struct json *host_fact = json_get(diagnostic, TEXT("host_fact"));
        (void)host_fact;
        if (slice_is(member_text(diagnostic, TEXT("id")), "cli.host-unsupported"))
            json_set(diagnostic, TEXT("host_fact"),
                     OBJECT({TEXT("host"), json_text(host)},
                            {TEXT("fact"), json_text(TEXT("the session holds no host by this name"))}));
        return false;
    }
    const struct json *host_value = variant_payload(&answer, TEXT("host"));
    if (!host_value) {
        const struct json *edited = variant_payload(&answer, TEXT("edited"));
        const struct json *inner = edited ? json_get(edited, TEXT("host")) : nullptr;
        if (!inner) {
            *diagnostic = internal_diag(format("an answer of another kind: {}", json_print(answer)));
            return false;
        }
        host_value = inner;
    }
    return cli_session_host_answer(host_value, answered, diagnostic);
}

static struct json released_of(const struct json *work) {
    const struct json *capability = json_get(work, TEXT("capability"));
    uint64_t ticket = 0;
    member_u64(capability, TEXT("ticket"), &ticket);
    struct builder body = {};
    const struct json *bytes = json_get(work, TEXT("body"));
    if (bytes && bytes->kind == JSON_ARRAY)
        EACH (byte, bytes->array) {
            uint64_t value = 0;
            if (byte->kind == JSON_UNSIGNED)
                value = byte->whole;
            put_byte(&body, (char)value);
        }
    struct json released = json_object();
    json_set(&released, TEXT("ticket"), json_u64(ticket));
    json_set(&released, TEXT("target"), json_member(work, TEXT("target")));
    json_set(&released, TEXT("method"), json_member(work, TEXT("method")));
    json_set(&released, TEXT("url"), json_member(work, TEXT("url")));
    json_set(&released, TEXT("forced"), json_member(work, TEXT("forced")));
    json_set(&released, TEXT("body"), json_text(built(&body)));
    return released;
}

static bool host_work(struct session_client *client, struct slice host, bool live,
                      struct json *work_out, struct json *diagnostic) {
    struct json answered = {};
    if (!on_record(client, host, json_text(live ? TEXT("live_requests") : TEXT("requests")), &answered,
                   diagnostic))
        return false;
    const struct json *work = variant_payload(&answered, TEXT("requests"));
    if (!work) {
        *diagnostic = internal_diag(TEXT("the host answered another kind"));
        return false;
    }
    *work_out = *work;
    return true;
}

static struct cli_outcome settled_at(struct slice checkpoint, struct slice url,
                                     const struct json_list *released, const struct json *cancelled) {
    struct builder text = {};
    put_format(&text, "{} at {}: {} released, cancelled [", url, checkpoint, released->count);
    if (cancelled && cancelled->kind == JSON_ARRAY)
        for (uint32_t i = 0; i < cancelled->array.count; i++) {
            if (i)
                put(&text, TEXT(", "));
            put_unsigned(&text, cancelled->array.at[i].kind == JSON_UNSIGNED
                                     ? cancelled->array.at[i].whole
                                     : 0);
        }
    put(&text, TEXT("]\n"));
    struct json result = json_object();
    json_set(&result, TEXT("checkpoint"), json_text(checkpoint));
    json_set(&result, TEXT("url"), json_text(url));
    json_set(&result, TEXT("released"), json_array(*released));
    json_set(&result, TEXT("cancelled"), cancelled ? *cancelled : json_array((struct json_list){}));
    return cli_outcome_new(result, built(&text));
}

static void report_reply_refusal(struct cli_outcome *outcome, struct slice verdict,
                                 struct slice_option cause) {
    struct json commit = json_object();
    json_set(&commit, TEXT("verdict"), json_text(verdict));
    if (cause.some)
        json_set(&commit, TEXT("cause"), json_text(cause.value));
    json_set(&outcome->result, TEXT("commit"), commit);
    struct builder text = {};
    put(&text, outcome->text);
    put(&text, slice_is(verdict, "ReplyRefused") ? TEXT("Reply refused") : TEXT("Commit refused"));
    if (cause.some)
        put_format(&text, ". {}", cause.value);
    put_byte(&text, '\n');
    outcome->text = built(&text);
}

static bool verdict_delivered(struct slice verdict) {
    return slice_in(verdict, "Accepted", "CommitRefused", "ReplyRefused");
}

static struct slice replied_verdict(const struct json *answered) {
    const struct json *value = variant_payload(answered, TEXT("replied"));
    return value && value->kind == JSON_STRING ? value->string : (struct slice){};
}

static bool step(struct session_client *client, struct slice host, struct json record,
                 struct cli_outcome *out, struct json *diagnostic) {
    struct json before = {};
    if (!host_work(client, host, false, &before, diagnostic))
        return false;
    uint64_t reply_ticket = 0;
    bool has_reply_ticket = false;
    const struct json *reply_record = json_get(&record, TEXT("reply"));
    if (reply_record && reply_record->kind == JSON_OBJECT) {
        const struct json *capability = json_get(reply_record, TEXT("capability"));
        has_reply_ticket = member_u64(capability, TEXT("ticket"), &reply_ticket);
    }
    struct json answered = {};
    if (!on_record(client, host, record, &answered, diagnostic))
        return false;
    struct slice verdict = replied_verdict(&answered);
    const struct json *input = variant_payload(&answered, TEXT("input"));
    if (input) {
        struct slice input_verdict = member_text(input, TEXT("verdict"));
        if (!slice_is(input_verdict, "Accepted")) {
            *diagnostic = engine_refused(TEXT("the input"), input_verdict);
            return false;
        }
    }
    if (verdict.length) {
        if (slice_is(verdict, "OwnerGone") && has_reply_ticket) {
            struct slice_list argv = {};
            PUSH(&argv, TEXT("exact"));
            PUSH(&argv, TEXT("requests"));
            PUSH(&argv, host);
            struct json refusal = record_diag(
                &SESSION_REFUSED, format("answering {}: the request's owner lease has changed", reply_ticket),
                cli_fix_command(TEXT("Discard the old reply. List the current request and answer its release."),
                                APPLICABILITY_MACHINE_APPLICABLE, argv));
            *diagnostic = refusal;
            return false;
        }
        if (!verdict_delivered(verdict)) {
            *diagnostic = engine_refused(TEXT("the answer"), verdict);
            return false;
        }
    }
    struct json after = {};
    if (!host_work(client, host, false, &after, diagnostic))
        return false;
    struct json_list released = {};
    if (after.kind == JSON_ARRAY)
        EACH (work, after.array) {
            uint64_t ticket = 0;
            member_u64(json_get(work, TEXT("capability")), TEXT("ticket"), &ticket);
            bool seen = false;
            if (before.kind == JSON_ARRAY)
                EACH (old, before.array) {
                    uint64_t old_ticket = 0;
                    member_u64(json_get(old, TEXT("capability")), TEXT("ticket"), &old_ticket);
                    seen |= old_ticket == ticket;
                }
            if (!seen)
                PUSH(&released, released_of(work));
        }
    struct json cancelled = {}, url_answer = {};
    if (!on_record(client, host, json_text(TEXT("cancelled")), &cancelled, diagnostic))
        return false;
    const struct json *cancelled_list = variant_payload(&cancelled, TEXT("cancelled"));
    if (!on_record(client, host, json_text(TEXT("url")), &url_answer, diagnostic))
        return false;
    const struct json *url_value = variant_payload(&url_answer, TEXT("url"));
    struct slice url = url_value && url_value->kind == JSON_STRING ? url_value->string : (struct slice){};
    *out = settled_at(client->checkpoint, url, &released,
                      cancelled_list ? cancelled_list : &(struct json){});
    // Variant-specific result fields, in the order the Rust handler adds them.
    const struct json *scrolled = variant_payload(&answered, TEXT("scrolled"));
    const struct json *through_value = nullptr;
    if (scrolled) {
        json_set(&out->result, TEXT("position"), json_member(scrolled, TEXT("position")));
        through_value = json_get(scrolled, TEXT("through"));
    } else if (input)
        through_value = json_get(input, TEXT("through"));
    const struct json *clocked = variant_payload(&answered, TEXT("clocked"));
    if (clocked)
        json_set(&out->result, TEXT("now_ms"), json_member(clocked, TEXT("now_ms")));
    if (verdict.length && (slice_is(verdict, "CommitRefused") || slice_is(verdict, "ReplyRefused")))
        report_reply_refusal(out, verdict, (struct slice_option){});
    const struct json *commit_refused = variant_payload(&answered, TEXT("reply_commit_refused"));
    if (commit_refused)
        report_reply_refusal(out, TEXT("CommitRefused"),
                             (struct slice_option){true, member_text(commit_refused, TEXT("cause"))});
    const struct json *reply_refused = variant_payload(&answered, TEXT("reply_refused"));
    if (reply_refused)
        report_reply_refusal(out, TEXT("ReplyRefused"),
                             (struct slice_option){true, member_text(reply_refused, TEXT("cause"))});
    if (through_value) {
        struct slice through = TEXT("platform");
        if (through_value->kind == JSON_OBJECT) {
            const struct json *engine = json_get(through_value, TEXT("engine"));
            if (!engine)
                engine = json_get(through_value, TEXT("Engine"));
            if (engine)
                through = format("engine: {}", engine->kind == JSON_STRING ? engine->string
                                                                           : json_print(*engine));
        }
        json_set(&out->result, TEXT("through"), json_text(through));
    }
    return true;
}

// ---- Engine inputs through the session ---------------------------------------------

static bool call_progress(struct session_client *client, struct json *progress,
                          struct json *diagnostic) {
    return call_variant(client, json_text(TEXT("progress")), TEXT("progress"), progress, diagnostic);
}

static struct slice commit_text(const struct json *commit) {
    if (commit->kind == JSON_STRING)
        return commit->string;
    if (commit->kind != JSON_OBJECT)
        return json_print(*commit);
    const struct json *accepted = json_get(commit, TEXT("accepted"));
    if (accepted)
        return TEXT("commit accepted");
    const struct json *refused = json_get(commit, TEXT("refused"));
    if (refused && refused->kind == JSON_OBJECT) {
        const struct json *cause = json_get(refused, TEXT("cause"));
        return format("commit refused: {}; nothing changed",
                      cause && cause->kind == JSON_STRING ? cause->string : json_print(*refused));
    }
    const struct json *reply = json_get(commit, TEXT("reply_refused"));
    if (reply && reply->kind == JSON_OBJECT) {
        const struct json *cause = json_get(reply, TEXT("cause"));
        return format("reply refused as invalid: {}. Request settled as failed",
                      cause && cause->kind == JSON_STRING ? cause->string : json_print(*reply));
    }
    const struct json *door = json_get(commit, TEXT("door"));
    if (door && door->kind == JSON_OBJECT) {
        const struct json *verdict = json_get(door, TEXT("verdict"));
        return format("refused at the door: {}; nothing ran",
                      verdict && verdict->kind == JSON_STRING ? verdict->string : json_print(*door));
    }
    return json_print(*commit);
}

static bool settle(struct session_client *client, uint64_t from, bool has_reply, uint64_t reply,
                   struct cli_outcome *out, struct json *progress_out, struct json *diagnostic) {
    struct json op = json_object();
    json_set(&op, TEXT("from"), json_u64(from));
    json_set(&op, TEXT("reply"), has_reply ? json_u64(reply) : json_null());
    struct json wrapped = json_object();
    json_set(&wrapped, TEXT("effects"), op);
    struct json payload = {};
    if (!call_variant(client, wrapped, TEXT("effects"), &payload, diagnostic))
        return false;
    const struct json *err = variant_payload(&payload, TEXT("Err"));
    if (err) {
        uint64_t index = 0;
        struct slice verdict = TEXT("Ended"), commit = TEXT("commit");
        if (err->kind == JSON_ARRAY && err->array.count >= 2) {
            const struct json *first = &err->array.at[0];
            if (first->kind == JSON_UNSIGNED)
                index = first->whole;
            const struct json *second = &err->array.at[1];
            if (second->kind == JSON_STRING)
                verdict = second->string;
            if (err->array.count > 2) {
                const struct json *third = &err->array.at[2];
                commit = commit_text(third);
            }
        }
        *diagnostic = engine_refused(format("turn {} ({})", index, commit), verdict);
        return false;
    }
    const struct json *ok = variant_payload(&payload, TEXT("Ok"));
    if (!ok) {
        *diagnostic = internal_diag(format("an answer of another kind: {}", json_print(payload)));
        return false;
    }
    struct json_list released = {};
    const struct json *work = json_get(ok, TEXT("released"));
    if (work && work->kind == JSON_ARRAY)
        EACH (item, work->array)
            PUSH(&released, released_of(item));
    *out = settled_at(client->checkpoint, member_text(ok, TEXT("url")), &released,
                      json_get(ok, TEXT("cancelled")));
    *progress_out = json_member(ok, TEXT("progress"));
    return true;
}

static bool input_event(struct session_client *client, struct json event, bool is_clock,
                        bool is_scroll, struct slice scroll_target, struct cli_outcome *out,
                        struct json *diagnostic) {
    struct json progress = {};
    if (!call_progress(client, &progress, diagnostic))
        return false;
    uint64_t from = 0;
    member_u64(&progress, TEXT("next_turn"), &from);
    struct json wrapped = json_object();
    json_set(&wrapped, TEXT("input"), event);
    struct json verdict_value = {};
    if (!call_variant(client, wrapped, TEXT("verdict"), &verdict_value, diagnostic))
        return false;
    struct slice verdict = verdict_value.kind == JSON_STRING ? verdict_value.string : (struct slice){};
    struct json after = {};
    if (!settle(client, from, false, 0, out, &after, diagnostic))
        return false;
    uint64_t next_turn = 0;
    member_u64(&after, TEXT("next_turn"), &next_turn);
    if (next_turn == from) {
        *diagnostic = engine_refused(TEXT("the input"), verdict);
        return false;
    }
    if (is_clock)
        json_set(&out->result, TEXT("now_ms"), json_member(&after, TEXT("now_ms")));
    const struct json *position = json_get(&after, TEXT("position"));
    if (is_scroll && position && position->kind == JSON_OBJECT) {
        json_set(&out->result, TEXT("position"), *position);
        struct slice offset = json_print(json_member(position, TEXT("offset")));
        struct slice maximum = json_print(json_member(position, TEXT("maximum")));
        struct builder text = {};
        put(&text, out->text);
        put_format(&text, "offset {} of {}px\n", offset, maximum);
        out->text = built(&text);
    }
    (void)scroll_target;
    return true;
}

static bool find_node(struct session_client *client, struct slice test_id, uint32_t *node,
                      struct json *diagnostic) {
    struct json question = json_object();
    json_set(&question, TEXT("test_id"), json_text(test_id));
    struct json find = json_object();
    json_set(&find, TEXT("Find"), question);
    struct json wrapped = json_object();
    json_set(&wrapped, TEXT("sync"), find);
    struct json payload = {};
    if (!call_variant(client, wrapped, TEXT("answered"), &payload, diagnostic))
        return false;
    const struct json *node_value = json_get(&payload, TEXT("Node"));
    if (!node_value || node_value->kind == JSON_NULL) {
        *diagnostic = explained(&SESSION_NO_TARGET, format("no node has test id `{}`", test_id));
        return false;
    }
    if (node_value->kind != JSON_UNSIGNED) {
        *diagnostic = explained(&SESSION_NO_TARGET, format("no node has test id `{}`", test_id));
        return false;
    }
    *node = (uint32_t)node_value->whole;
    return true;
}

static struct cli_outcome outcome_or_refused(struct session_client *client, bool ok,
                                             struct cli_outcome outcome, struct json diagnostic) {
    if (ok)
        return outcome;
    return acted_refused(client, diagnostic);
}

// ---- Verbs ---------------------------------------------------------------------------

static struct cli_outcome verb_checkpoint(struct slice cwd, struct slice verb) {
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(cwd, verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct json payload = {};
    bool ok = call_variant(&client, json_text(TEXT("url")), TEXT("url"), &payload, &diagnostic);
    struct cli_outcome outcome = {};
    if (ok) {
        struct slice checkpoint = client.checkpoint;
        outcome = cli_outcome_new(OBJECT({TEXT("checkpoint"), json_text(checkpoint)}),
                                  format("{}\n", checkpoint));
    }
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

static struct cli_outcome verb_handles(struct slice cwd, struct slice verb) {
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(cwd, verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct json payload = {};
    bool ok = call_variant(&client, json_text(TEXT("handles")), TEXT("handles"), &payload, &diagnostic);
    struct cli_outcome outcome = {};
    if (ok) {
        struct builder text = {};
        if (payload.kind == JSON_ARRAY)
            EACH (handle, payload.array) {
                uint64_t elapsed = 0;
                member_u64(handle, TEXT("stage_elapsed_ms"), &elapsed);
                put_format(&text, "{}: {} {} {} {} ({} ms)\n", member_text(handle, TEXT("handle")),
                           member_text(handle, TEXT("kind")), member_text(handle, TEXT("host")),
                           member_text(handle, TEXT("state")), member_text(handle, TEXT("stage")),
                           elapsed);
            }
        struct json result = json_object();
        json_set(&result, TEXT("checkpoint"), json_text(client.checkpoint));
        json_set(&result, TEXT("handles"), payload);
        outcome = cli_outcome_new(result, built(&text));
    }
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

static struct cli_outcome verb_close(const struct cli_session_params *params) {
    if (params->has_host && params->has_target)
        return conflicting(format("Name one of `{}` and `{}` to close.", params->host,
                                  params->target));
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct slice named = params->has_host ? params->host : params->target;
    bool has_named = params->has_host || params->has_target;
    struct json op = json_text(TEXT("close"));
    if (has_named) {
        struct json host_op = json_object();
        json_set(&host_op, TEXT("host"), json_text(named));
        json_set(&host_op, TEXT("record"), json_text(TEXT("close")));
        op = json_object();
        json_set(&op, TEXT("host"), host_op);
    }
    struct json answer = {};
    bool ok = client_call(&client, op, &answer, &diagnostic);
    struct cli_outcome outcome = {};
    if (ok) {
        const struct json *closed_list = variant_payload(&answer, TEXT("closed"));
        const struct json *unsaved = variant_payload(&answer, TEXT("unsaved"));
        struct json ended = json_object();
        if (unsaved) {
            closed_list = json_get(unsaved, TEXT("hosts"));
            const struct json *stored = json_get(unsaved, TEXT("ended"));
            if (stored)
                ended = *stored;
        }
        struct slice_list closed = {};
        struct json_list refused = {};
        if (closed_list && closed_list->kind == JSON_ARRAY)
            EACH (pair, closed_list->array) {
                if (pair->kind != JSON_ARRAY || pair->array.count < 2)
                    continue;
                struct slice host = pair->array.at[0].kind == JSON_STRING ? pair->array.at[0].string
                                                                          : (struct slice){};
                struct json answered = {}, host_diag = {};
                if (cli_session_host_answer(&pair->array.at[1], &answered, &host_diag)) {
                    if (answered.kind == JSON_STRING && slice_is(answered.string, "closed"))
                        PUSH(&closed, host);
                    else {
                        struct json other_diag =
                            internal_diag(format("the host answered another kind: {}", json_print(answered)));
                        json_set(&other_diag, TEXT("host_fact"),
                                 OBJECT({TEXT("host"), json_text(host)},
                                        {TEXT("fact"), json_text(TEXT("it did not close"))}));
                        PUSH(&refused, other_diag);
                    }
                } else {
                    json_set(&host_diag, TEXT("host_fact"),
                             OBJECT({TEXT("host"), json_text(host)},
                                    {TEXT("fact"), json_text(TEXT("it did not close"))}));
                    PUSH(&refused, host_diag);
                }
            }
        struct slice session = has_named ? TEXT("running") : TEXT("closed");
        if (!has_named && client.checkpoint.length)
            PUSH(&closed, TEXT("engine"));
        struct builder text = {};
        put(&text, TEXT("closed ["));
        for (uint32_t i = 0; i < closed.count; i++) {
            if (i)
                put(&text, TEXT(", "));
            put(&text, json_print(json_text(closed.at[i])));
        }
        put_format(&text, "]; the session is {}\n", session);
        uint64_t saved = 0, refused_count = 0, unconfirmed = 0, within_ms = 0, unstored = 0;
        member_u64(&ended, TEXT("unsaved"), &saved);
        member_u64(&ended, TEXT("refused"), &refused_count);
        member_u64(&ended, TEXT("unconfirmed"), &unconfirmed);
        member_u64(&ended, TEXT("within_ms"), &within_ms);
        member_u64(&ended, TEXT("unstored_replies"), &unstored);
        struct json result = json_object();
        json_set(&result, TEXT("closed"), json_texts(closed));
        json_set(&result, TEXT("session"), json_text(session));
        json_set(&result, TEXT("unsaved"), json_u64(saved));
        if (unstored)
            json_set(&result, TEXT("unstored_replies"), json_u64(unstored));
        const struct json *store_close = json_get(&ended, TEXT("store_close"));
        if (store_close && store_close->kind == JSON_STRING)
            json_set(&result, TEXT("store_close"), *store_close);
        // not_saved findings (session/src/cli/unsaved.rs).
        struct {
            uint64_t count;
            struct slice what, lost;
        } ways[] = {
            {refused_count, TEXT("refused by the collection's writer"), TEXT("The app's data holds none of them.")},
            {unconfirmed, TEXT("may or may not be saved: the writer could not confirm"),
             TEXT("Open the app again to see which its data holds.")},
        };
        uint64_t unanswered = saved > refused_count + unconfirmed ? saved - refused_count - unconfirmed : 0;
        struct slice within = within_ms % 1000 == 0 ? format("{} s", within_ms / 1000)
                                                    : format("{} ms", within_ms);
        struct slice verb_was = refused_count == 1 ? TEXT("was") : TEXT("were");
        struct slice unanswered_what = format("{} had no answer from the collection's writer within {}",
                                              verb_was, within);
        ways[0].what = format("{} refused by the collection's writer", verb_was);
        for (size_t i = 0; i < 2; i++) {
            if (!ways[i].count)
                continue;
            struct json finding = cli_diagnostic_new(
                &SESSION_REFUSED,
                format("{} {} the app took {}", ways[i].count,
                       ways[i].count == 1 ? TEXT("edit") : TEXT("edits"), ways[i].what));
            json_set(&finding, TEXT("lost"), json_text(ways[i].lost));
            cli_diagnostic_add_fix(&finding,
                                   cli_fix_command(format("Read the rule for {}", SESSION_REFUSED.name),
                                                   APPLICABILITY_NONE,
                                                   TEXTS(TEXT("exact"), TEXT("explain"),
                                                         TEXT("session.refused"))));
            PUSH(&refused, finding);
        }
        if (unanswered) {
            struct json finding = cli_diagnostic_new(
                &SESSION_REFUSED,
                format("{} {} the app took {}", unanswered,
                       unanswered == 1 ? TEXT("edit") : TEXT("edits"), unanswered_what));
            json_set(&finding, TEXT("lost"),
                     json_text(TEXT("The app's data holds none of them, unless the writer finished one as it stopped.")));
            cli_diagnostic_add_fix(&finding,
                                   cli_fix_command(format("Read the rule for {}", SESSION_REFUSED.name),
                                                   APPLICABILITY_NONE,
                                                   TEXTS(TEXT("exact"), TEXT("explain"),
                                                         TEXT("session.refused"))));
            PUSH(&refused, finding);
        }
        if (unstored) {
            struct json finding = cli_diagnostic_new(
                &SESSION_REFUSED,
                format("{} {} of the collection's source {} not known stored when the session ended",
                       unstored, unstored == 1 ? TEXT("reply") : TEXT("replies"),
                       unstored == 1 ? TEXT("was") : TEXT("were")));
            json_set(&finding, TEXT("lost"),
                     json_text(TEXT("A reply is not an edit the app took: the next launch shows what the store holds and asks the source again.")));
            json_set(&finding, TEXT("severity"), json_text(TEXT("warning")));
            PUSH(&refused, finding);
        }
        if (store_close && store_close->kind == JSON_STRING) {
            struct json finding = cli_diagnostic_new(
                &SESSION_REFUSED,
                format("the collection's store refused its close: {}", store_close->string));
            json_set(&finding, TEXT("lost"),
                     json_text(TEXT("What the writer answered as saved stays saved; the next launch recovers the store.")));
            json_set(&finding, TEXT("severity"), json_text(TEXT("warning")));
            PUSH(&refused, finding);
        }
        if (!refused.count)
            outcome = cli_outcome_new(result, built(&text));
        else {
            json_set(&result, TEXT("checkpoint"), json_text(client.checkpoint));
            outcome = cli_outcome_refused(refused);
            outcome.result = result;
        }
        return outcome;
    }
    return acted_refused(&client, diagnostic);
}

static bool listed_work(const struct cli_session_params *params, struct session_client *client,
                        struct json *work_out, struct json *diagnostic) {
    if (params->has_host)
        return host_work(client, params->host, false, work_out, diagnostic);
    struct json payload = {};
    if (!call_variant(client, json_text(TEXT("outstanding")), TEXT("work"), &payload, diagnostic))
        return false;
    *work_out = payload;
    return true;
}

static struct cli_outcome verb_requests(const struct cli_session_params *params) {
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct json work = {};
    bool ok = listed_work(params, &client, &work, &diagnostic);
    struct cli_outcome outcome = {};
    if (ok) {
        struct builder text = {};
        struct json_list outstanding = {};
        if (work.kind == JSON_ARRAY)
            EACH (item, work.array) {
                uint64_t ticket = 0;
                member_u64(json_get(item, TEXT("capability")), TEXT("ticket"), &ticket);
                put_format(&text, "{} {} {}\n", ticket, member_text(item, TEXT("method")),
                           member_text(item, TEXT("url")));
                PUSH(&outstanding, released_of(item));
            }
        struct json calls = json_array((struct json_list){});
        if (!params->has_host) {
            struct json payload = {};
            ok = call_variant(&client, json_text(TEXT("calls")), TEXT("calls"), &payload, &diagnostic);
            if (ok) {
                calls = payload;
                if (payload.kind == JSON_ARRAY)
                    EACH (call, payload.array) {
                        uint64_t call_ticket = 0;
                        member_u64(call, TEXT("ticket"), &call_ticket);
                        put_format(&text, "{} call {} {} {}\n", call_ticket,
                                   member_text(call, TEXT("source")), member_text(call, TEXT("args")),
                                   member_text(call, TEXT("settled")));
                    }
            }
        }
        if (ok) {
            struct json result = json_object();
            json_set(&result, TEXT("checkpoint"), json_text(client.checkpoint));
            json_set(&result, TEXT("outstanding"), json_array(outstanding));
            json_set(&result, TEXT("calls"), calls);
            outcome = cli_outcome_new(result, built(&text));
        }
    }
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

static const struct json *arg_get(const struct cli_session_params *params, struct slice name) {
    const struct json *value = json_get(&params->args, name);
    return value && value->kind != JSON_NULL ? value : nullptr;
}

static struct slice arg_text(const struct cli_session_params *params, struct slice name) {
    const struct json *value = arg_get(params, name);
    return value && value->kind == JSON_STRING ? value->string : (struct slice){};
}

static bool arg_int(const struct cli_session_params *params, struct slice name, int64_t *out) {
    const struct json *value = arg_get(params, name);
    if (!value)
        return false;
    if (value->kind == JSON_SIGNED) {
        *out = value->negative;
        return true;
    }
    if (value->kind == JSON_UNSIGNED) {
        *out = (int64_t)value->whole;
        return true;
    }
    return false;
}

static bool argv_flag(const struct cli_session_params *params, struct slice name) {
    EACH (word, params->argv) {
        if (!slice_starts(*word, TEXT("--")))
            continue;
        struct slice body = slice_from(*word, 2);
        uint32_t eq = slice_find(body, TEXT("="), 0);
        if (eq != NONE)
            body.length = eq;
        if (slice_equal(body, name))
            return true;
    }
    return false;
}

static struct json reply_of(const struct cli_session_params *params, struct slice *error, bool *bad) {
    *bad = false;
    const struct json *body = arg_get(params, TEXT("body"));
    const struct json *failed = arg_get(params, TEXT("failed"));
    int64_t status = 0;
    bool has_status = arg_int(params, TEXT("status"), &status);
    if (body && body->kind == JSON_STRING && !failed) {
        struct u8_list bytes = {};
        struct file_error io = {};
        struct slice path = path_join(params->cwd, body->string);
        if (!file_read(path, &bytes, &io)) {
            *error = io.text;
            *bad = true;
            return json_null();
        }
        struct json_list byte_values = {};
        for (uint32_t i = 0; i < bytes.count; i++)
            PUSH(&byte_values, json_u64(bytes.at[i]));
        struct json reply = json_object();
        json_set(&reply, TEXT("status"), json_u64(has_status ? (uint64_t)status : 200));
        json_set(&reply, TEXT("headers"), json_array((struct json_list){}));
        json_set(&reply, TEXT("body"), json_array(byte_values));
        struct json wrapped = json_object();
        json_set(&wrapped, TEXT("Response"), reply);
        return wrapped;
    }
    if (!body && failed && failed->kind == JSON_STRING && !has_status) {
        struct json reply = json_object();
        json_set(&reply, TEXT("kind"), json_text(TEXT("network")));
        json_set(&reply, TEXT("message"), json_text(failed->string));
        struct json wrapped = json_object();
        json_set(&wrapped, TEXT("Failed"), reply);
        return wrapped;
    }
    *bad = true;
    *error = TEXT("conflicting");
    return json_null();
}

static struct cli_outcome verb_answer(const struct cli_session_params *params) {
    struct slice error = {};
    bool bad = false;
    struct json reply = reply_of(params, &error, &bad);
    if (bad && slice_is(error, "conflicting"))
        return conflicting(TEXT("give `--body` (with `--status` if not 200) or `--failed`"));
    if (bad)
        return refused_one(internal_diag(error));
    uint64_t wanted = 0;
    bool has_ticket = false;
    if (params->has_target) {
        struct slice text = params->target;
        has_ticket = slice_u64(text, &wanted);
    }
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct json work = {};
    bool ok = listed_work(params, &client, &work, &diagnostic);
    struct cli_outcome outcome = {};
    if (ok) {
        struct json capability = {};
        bool found = false;
        if (work.kind == JSON_ARRAY)
            EACH (item, work.array) {
                uint64_t ticket = 0;
                if (member_u64(json_get(item, TEXT("capability")), TEXT("ticket"), &ticket)
                    && has_ticket && ticket == wanted) {
                    capability = json_member(item, TEXT("capability"));
                    found = true;
                }
            }
        if (!found) {
            diagnostic = engine_refused(TEXT("the ticket"), TEXT("UnknownCapability"));
            return acted_refused(&client, diagnostic);
        }
        if (params->has_host) {
            struct json record = json_object();
            json_set(&record, TEXT("capability"), capability);
            json_set(&record, TEXT("reply"), reply);
            struct json wrapped = json_object();
            json_set(&wrapped, TEXT("reply"), record);
            ok = step(&client, params->host, wrapped, &outcome, &diagnostic);
            return outcome_or_refused(&client, ok, outcome, diagnostic);
        }
        struct json progress = {};
        ok = call_progress(&client, &progress, &diagnostic);
        if (ok) {
            uint64_t from = 0;
            member_u64(&progress, TEXT("next_turn"), &from);
            struct json op = json_object();
            json_set(&op, TEXT("capability"), capability);
            json_set(&op, TEXT("reply"), reply);
            struct json wrapped = json_object();
            json_set(&wrapped, TEXT("answer_report"), op);
            struct json delivery = {};
            ok = call_variant(&client, wrapped, TEXT("delivery_report"), &delivery, &diagnostic);
            if (ok) {
                struct slice verdict = member_text(&delivery, TEXT("verdict"));
                if (verdict_delivered(verdict)) {
                    struct json after = {};
                    ok = settle(&client, from, true, wanted, &outcome, &after, &diagnostic);
                    if (ok && (slice_is(verdict, "CommitRefused") || slice_is(verdict, "ReplyRefused"))) {
                        const struct json *cause = json_get(&delivery, TEXT("refusal"));
                        report_reply_refusal(&outcome, verdict,
                                             cause && cause->kind == JSON_STRING
                                                 ? (struct slice_option){true, cause->string}
                                                 : (struct slice_option){});
                    }
                } else if (slice_is(verdict, "StaleGeneration")) {
                    diagnostic = record_diag(
                        &SESSION_STALE_GENERATION,
                        format("answering {}: the session abandoned this release by restoring a checkpoint",
                               wanted),
                        cli_fix_command(
                            TEXT("Discard the old reply. Find a current request and answer it with its own reply."),
                            APPLICABILITY_MACHINE_APPLICABLE,
                            TEXTS(TEXT("exact"), TEXT("requests"))));
                    ok = false;
                } else if (slice_is(verdict, "OwnerGone")) {
                    struct slice_list argv = {};
                    PUSH(&argv, TEXT("exact"));
                    PUSH(&argv, TEXT("requests"));
                    diagnostic = record_diag(
                        &SESSION_REFUSED,
                        format("answering {}: the request's owner lease has changed", wanted),
                        cli_fix_command(TEXT("Discard the old reply. List the current request and answer its release."),
                                        APPLICABILITY_MACHINE_APPLICABLE, argv));
                    ok = false;
                } else {
                    diagnostic = engine_refused(format("answering {}", wanted), verdict);
                    ok = false;
                }
            }
        }
    }
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

static struct cli_outcome verb_wait(const struct cli_session_params *params) {
    int64_t within_value = 0;
    uint64_t within_ms = arg_int(params, TEXT("within"), &within_value) && within_value > 0
                             ? (uint64_t)within_value
                             : 0;
    const struct json *shows = arg_get(params, TEXT("shows"));
    int64_t settled_value = 0;
    bool has_settled = arg_int(params, TEXT("settled"), &settled_value);
    const struct json *state = arg_get(params, TEXT("state"));
    bool presented = argv_flag(params, TEXT("presented"));
    if (state) {
        // The condition compiler is not ported yet; its refusals arrive before any attach.
        return refused_one(explained(&SESSION_REFUSED, TEXT("the condition could not be read")));
    }
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct cli_outcome outcome = {};
    bool ok = false;
    if (params->has_target && !shows && !has_settled && !state && !presented && !params->has_host) {
        struct json op = json_object();
        json_set(&op, TEXT("handle"), json_text(params->target));
        json_set(&op, TEXT("within_ms"), json_u64(within_ms));
        struct json wrapped = json_object();
        json_set(&wrapped, TEXT("wait_handle"), op);
        struct json payload = {};
        ok = call_variant(&client, wrapped, TEXT("open_done"), &payload, &diagnostic);
        if (ok) {
            const struct json *result = json_get(&payload, TEXT("result"));
            const struct json *findings = json_get(&payload, TEXT("findings"));
            bool refused = (!result || result->kind == JSON_NULL)
                           && findings && findings->kind == JSON_ARRAY && findings->array.count;
            outcome.result = refused ? OBJECT({TEXT("checkpoint"), json_text(client.checkpoint)})
                                     : (result ? *result : json_null());
            outcome.text = member_text(&payload, TEXT("text"));
            if (findings && findings->kind == JSON_ARRAY)
                outcome.findings = findings->array;
        }
        return outcome_or_refused(&client, ok, outcome, diagnostic);
    }
    struct json until = {};
    if (presented) {
        uint64_t revision = 0;
        bool has_revision = params->has_target && slice_u64(params->target, &revision);
        if (params->has_target && !has_revision)
            return conflicting(TEXT("a presented revision must be a non-negative integer"));
        struct json inner = json_object();
        json_set(&inner, TEXT("presented"), has_revision ? json_u64(revision) : json_null());
        until = inner;
    } else if (shows && shows->kind == JSON_STRING && params->has_target) {
        struct json fields = json_object();
        json_set(&fields, TEXT("test_id"), json_text(params->target));
        json_set(&fields, TEXT("text"), json_text(shows->string));
        struct json inner = json_object();
        json_set(&inner, TEXT("shows"), fields);
        until = inner;
    } else if (!params->has_target && has_settled) {
        struct json inner = json_object();
        json_set(&inner, TEXT("settled"), json_u64((uint64_t)settled_value));
        until = inner;
    } else
        return conflicting(TEXT("give `--state`, `--presented`, a test id with `--shows`, `--settled`, or a handle"));
    struct json op = json_object();
    json_set(&op, TEXT("until"), until);
    json_set(&op, TEXT("within_ms"), json_u64(within_ms));
    if (params->has_host)
        json_set(&op, TEXT("host"), json_text(params->host));
    struct json wrapped = json_object();
    json_set(&wrapped, TEXT("wait"), op);
    struct json payload = {};
    ok = call_variant(&client, wrapped, TEXT("held"), &payload, &diagnostic);
    if (ok) {
        struct slice held = payload.kind == JSON_STRING ? payload.string : (struct slice){};
        struct json result = json_object();
        json_set(&result, TEXT("checkpoint"), json_text(client.checkpoint));
        json_set(&result, TEXT("held"), payload);
        outcome = cli_outcome_new(result, format("{}\n", held));
    }
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

static struct cli_outcome verb_press(const struct cli_session_params *params) {
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct cli_outcome outcome = {};
    bool ok = false;
    if (params->has_host) {
        struct json record = json_object();
        json_set(&record, TEXT("press"), json_text(params->target));
        ok = step(&client, params->host, record, &outcome, &diagnostic);
    } else {
        uint32_t node = 0;
        ok = find_node(&client, params->target, &node, &diagnostic);
        if (ok) {
            struct json event = json_object();
            json_set(&event, TEXT("node"), json_u64(node));
            struct json wrapped = json_object();
            json_set(&wrapped, TEXT("Press"), event);
            ok = input_event(&client, wrapped, false, false, (struct slice){}, &outcome, &diagnostic);
        }
    }
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

static struct cli_outcome verb_type(const struct cli_session_params *params) {
    struct slice text = arg_text(params, TEXT("text"));
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct cli_outcome outcome = {};
    bool ok = false;
    if (params->has_host) {
        struct json fields = json_object();
        json_set(&fields, TEXT("test_id"), json_text(params->target));
        json_set(&fields, TEXT("text"), json_text(text));
        struct json record = json_object();
        json_set(&record, TEXT("type"), fields);
        ok = step(&client, params->host, record, &outcome, &diagnostic);
    } else {
        uint32_t node = 0;
        ok = find_node(&client, params->target, &node, &diagnostic);
        if (ok) {
            struct json event = json_object();
            json_set(&event, TEXT("node"), json_u64(node));
            json_set(&event, TEXT("text"), json_text(text));
            struct json wrapped = json_object();
            json_set(&wrapped, TEXT("Text"), event);
            ok = input_event(&client, wrapped, false, false, (struct slice){}, &outcome, &diagnostic);
        }
    }
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

static struct cli_outcome verb_back(const struct cli_session_params *params) {
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct cli_outcome outcome = {};
    bool ok = params->has_host
                  ? step(&client, params->host, json_text(TEXT("back")), &outcome, &diagnostic)
                  : input_event(&client, json_text(TEXT("Back")), false, false, (struct slice){},
                                &outcome, &diagnostic);
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

static bool parse_pixels(struct slice text, double *out) {
    struct slice trimmed = slice_trim(text);
    if (!trimmed.length)
        return false;
    char *end = nullptr;
    double value = strtod(trimmed.at, &end);
    // The slice is not NUL-terminated; strtod reads into the following bytes, so verify the
    // whole slice was consumed by length instead.
    if (end != trimmed.at + trimmed.length) {
        // Reparse with a bounded copy.
        char buffer[64];
        if (trimmed.length >= sizeof buffer)
            return false;
        memcpy(buffer, trimmed.at, trimmed.length);
        buffer[trimmed.length] = '\0';
        char *again = nullptr;
        value = strtod(buffer, &again);
        if (!again || *again)
            return false;
    }
    if (!(value == value) || value == __builtin_huge_val() || value == -__builtin_huge_val())
        return false;
    *out = value;
    return true;
}

static struct cli_outcome verb_scroll(const struct cli_session_params *params) {
    struct slice usage = TEXT("give `--to start|end|<px>` or `--by <px>`");
    const struct json *to_json = arg_get(params, TEXT("to"));
    const struct json *by_json = arg_get(params, TEXT("by"));
    int64_t drag_ms = 0;
    bool has_drag = arg_int(params, TEXT("drag-ms"), &drag_ms);
    struct slice to = to_json && to_json->kind == JSON_STRING ? to_json->string : (struct slice){};
    bool has_to = to_json && to_json->kind == JSON_STRING;
    double by_px = 0;
    bool has_by = by_json && by_json->kind == JSON_STRING && parse_pixels(by_json->string, &by_px);
    if (has_drag) {
        if (!(params->has_host && slice_is(params->host, "ios") && !has_to && has_by && by_px != 0))
            return conflicting(TEXT("Use `scroll ios <test-id> --by <nonzero distance> --drag-ms <ms>`."));
        struct session_client client = {};
        struct json diagnostic = {};
        if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
            return attach_refused(diagnostic);
        struct json fields = json_object();
        json_set(&fields, TEXT("test_id"), json_text(params->target));
        json_set(&fields, TEXT("by"), json_f64(by_px));
        json_set(&fields, TEXT("duration_ms"), json_u64((uint64_t)drag_ms));
        struct json record = json_object();
        json_set(&record, TEXT("drag"), fields);
        struct cli_outcome outcome = {};
        bool ok = step(&client, TEXT("ios"), record, &outcome, &diagnostic);
        return outcome_or_refused(&client, ok, outcome, diagnostic);
    }
    struct json motion = {};
    if (has_to && !by_json && slice_is(to, "start"))
        motion = json_text(TEXT("Start"));
    else if (has_to && !by_json && slice_is(to, "end"))
        motion = json_text(TEXT("End"));
    else if (has_to && !by_json) {
        double px = 0;
        if (!parse_pixels(to, &px))
            return conflicting(usage);
        motion = OBJECT({TEXT("Offset"), json_f64(px)});
    } else if (!has_to && by_json) {
        if (!has_by)
            return conflicting(TEXT("give a finite pixel count with `--by`"));
        motion = OBJECT({TEXT("By"), json_f64(by_px)});
    } else
        return conflicting(usage);
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct cli_outcome outcome = {};
    bool ok = false;
    if (params->has_host) {
        struct json fields = json_object();
        json_set(&fields, TEXT("test_id"), json_text(params->target));
        json_set(&fields, TEXT("motion"), motion);
        struct json record = json_object();
        json_set(&record, TEXT("scroll"), fields);
        ok = step(&client, params->host, record, &outcome, &diagnostic);
    } else {
        uint32_t node = 0;
        ok = find_node(&client, params->target, &node, &diagnostic);
        if (ok) {
            struct json event = json_object();
            json_set(&event, TEXT("node"), json_u64(node));
            json_set(&event, TEXT("motion"), motion);
            json_set(&event, TEXT("position"), json_null());
            struct json wrapped = json_object();
            json_set(&wrapped, TEXT("Scroll"), event);
            ok = input_event(&client, wrapped, false, true, params->target, &outcome, &diagnostic);
            if (!ok)
                json_set(&diagnostic, TEXT("actual"),
                         json_text(format("`{}` must be a scroll container", params->target)));
        }
    }
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

static struct cli_outcome verb_clock(const struct cli_session_params *params) {
    struct slice target = params->has_target ? params->target : (struct slice){};
    bool has_by = false;
    uint64_t by_value = 0;
    if (!slice_is(target, "settle")) {
        if (!slice_starts(target, TEXT("+")) || !slice_u64(slice_from(target, 1), &by_value)
            || by_value > 9007199254740991ULL)
            return conflicting(TEXT("give `+<ms>` or `settle`"));
        has_by = true;
    }
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct cli_outcome outcome = {};
    bool ok = false;
    if (params->has_host) {
        struct json fields = json_object();
        json_set(&fields, TEXT("by_ms"), has_by ? json_f64((double)by_value) : json_null());
        struct json record = json_object();
        json_set(&record, TEXT("clock"), fields);
        ok = step(&client, params->host, record, &outcome, &diagnostic);
    } else {
        struct json fields = json_object();
        json_set(&fields, TEXT("by_ms"), has_by ? json_f64((double)by_value) : json_null());
        struct json wrapped = json_object();
        json_set(&wrapped, TEXT("Clock"), fields);
        ok = input_event(&client, wrapped, true, false, (struct slice){}, &outcome, &diagnostic);
    }
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

static bool unavailable_absence(struct slice reason) {
    return slice_in(reason, "unselected", "not_mounted", "ambiguous", "foreign_publication");
}

static struct slice describe_selection(const struct json *selection) {
    const struct json *mounted = json_get(selection, TEXT("node")) ? selection : nullptr;
    const struct json *reason = json_get(selection, TEXT("reason"));
    if (!mounted) {
        if (!reason || reason->kind != JSON_STRING)
            return (struct slice){};
        struct slice word = reason->string;
        if (unavailable_absence(word))
            return slice_is(word, "unselected")       ? TEXT("no node is selected")
                   : slice_is(word, "not_mounted")    ? TEXT("the authored site is not mounted")
                   : slice_is(word, "ambiguous")      ? TEXT("the authored site is ambiguous")
                                                      : TEXT("the element belongs to another publication");
        struct slice file = member_text(selection, TEXT("file"));
        struct slice changed = slice_is(word, "selection.stale")
                                   ? format("{} changed", file)
                                   : TEXT("the selected component use could not be identified");
        return format("{}: {} from {} to {}; select a mounted declaration", word, changed,
                      member_text(selection, TEXT("from_revision")),
                      member_text(selection, TEXT("to_revision")));
    }
    const struct json *node = json_get(mounted, TEXT("node"));
    struct slice label = member_text(node, TEXT("test_id"));
    if (!label.length) {
        uint64_t number = 0;
        member_u64(node, TEXT("node"), &number);
        label = format("node {}", number);
    }
    const struct json *place = json_get(mounted, TEXT("place"));
    uint64_t place_start = 0, place_end = 0;
    if (place) {
        member_u64(place, TEXT("start"), &place_start);
        member_u64(place, TEXT("end"), &place_end);
    }
    uint64_t presented = 0;
    member_u64(mounted, TEXT("presented_revision"), &presented);
    return format("selected {} at {}:{}..{}, source {}, presented {}", label,
                  member_text(place, TEXT("file")), place_start, place_end,
                  member_text(mounted, TEXT("source_revision")), presented);
}

static struct cli_outcome verb_show(const struct cli_session_params *params) {
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct cli_outcome outcome = {};
    bool ok = false;
    struct json_list texts = {};
    struct json selection = {};
    bool has_selection = false;
    if (params->has_host) {
        struct json answered = {};
        ok = on_record(&client, params->host,
                       OBJECT({TEXT("texts"), json_text(params->target)}), &answered, &diagnostic);
        if (ok) {
            const struct json *list = variant_payload(&answered, TEXT("texts"));
            if (list && list->kind == JSON_ARRAY)
                texts = list->array;
            if (!texts.count && params->has_target) {
                diagnostic = explained(&SESSION_NO_TARGET,
                                       format("no node has test id `{}`", params->target));
                return acted_refused(&client, diagnostic);
            }
            if (!slice_is(params->host, "ios")) {
                struct json query = json_object();
                json_set(&query, TEXT("host"), json_text(params->host));
                json_set(&query, TEXT("query"), json_text(TEXT("current")));
                struct json wrapped = json_object();
                json_set(&wrapped, TEXT("selection"), query);
                struct json payload = {};
                ok = call_variant(&client, wrapped, TEXT("selection"), &payload, &diagnostic);
                if (ok) {
                    const struct json *result = variant_payload(&payload, TEXT("Ok"));
                    if (result) {
                        selection = *result;
                        has_selection = true;
                    } else {
                        const struct json *err = variant_payload(&payload, TEXT("Err"));
                        diagnostic = explained(&SESSION_REFUSED,
                                               err && err->kind == JSON_STRING ? err->string
                                                                                : (struct slice){});
                        ok = false;
                    }
                }
            }
        }
    } else {
        struct json payload = {};
        struct json wrapped = json_object();
        json_set(&wrapped, TEXT("show"), params->has_target ? json_text(params->target) : json_null());
        ok = call_variant(&client, wrapped, TEXT("shown"), &payload, &diagnostic);
        if (ok) {
            const struct json *err = variant_payload(&payload, TEXT("Err"));
            if (err) {
                diagnostic = explained(&SESSION_REFUSED,
                                       err->kind == JSON_STRING ? err->string : (struct slice){});
                return acted_refused(&client, diagnostic);
            }
            const struct json *pair = variant_payload(&payload, TEXT("Ok"));
            if (!pair || pair->kind == JSON_NULL) {
                diagnostic = explained(&SESSION_NO_TARGET,
                                       format("no node has test id `{}`", params->target));
                return acted_refused(&client, diagnostic);
            }
            if (pair->kind == JSON_ARRAY && pair->array.count == 2) {
                if (pair->array.at[0].kind == JSON_ARRAY)
                    texts = pair->array.at[0].array;
                selection = pair->array.at[1];
                has_selection = true;
                ok = true;
            }
        }
    }
    if (ok) {
        struct builder text = {};
        for (uint32_t i = 0; i < texts.count; i++) {
            if (i)
                put_byte(&text, '\n');
            if (texts.at[i].kind == JSON_STRING)
                put(&text, texts.at[i].string);
        }
        put_byte(&text, '\n');
        struct json result = json_object();
        json_set(&result, TEXT("target"), json_text(params->target));
        json_set(&result, TEXT("texts"), json_array(texts));
        if (has_selection) {
            bool unselected =
                slice_is(member_text(&selection, TEXT("reason")), "unselected") && !json_get(&selection, TEXT("node"));
            if (!unselected) {
                struct slice described = describe_selection(&selection);
                if (described.length) {
                    put(&text, described);
                    put_byte(&text, '\n');
                }
            }
            json_set(&result, TEXT("selection"), selection);
        }
        json_set(&result, TEXT("checkpoint"), json_text(client.checkpoint));
        outcome = cli_outcome_new(result, built(&text));
    }
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}


// ---- Selection -------------------------------------------------------------------

enum selection_kind { SELECTION_MOUNTED, SELECTION_ABSENT, SELECTION_STALE };

static enum selection_kind selection_kind_of(const struct json *selection) {
    if (json_get(selection, TEXT("node")))
        return SELECTION_MOUNTED;
    struct slice reason = member_text(selection, TEXT("reason"));
    if (slice_in(reason, "unselected", "not_mounted", "ambiguous", "foreign_publication"))
        return SELECTION_ABSENT;
    return SELECTION_STALE;
}

static struct slice absence_text(struct slice reason) {
    if (slice_is(reason, "unselected"))
        return TEXT("no node is selected");
    if (slice_is(reason, "not_mounted"))
        return TEXT("the authored site is not mounted");
    if (slice_is(reason, "ambiguous"))
        return TEXT("the authored site is ambiguous");
    return TEXT("the element belongs to another publication");
}

static bool ask_selection(const struct cli_session_params *params, struct session_client *client,
                          struct json query, struct json *selection, struct json *diagnostic) {
    struct json op = json_object();
    json_set(&op, TEXT("host"), params->has_host ? json_text(params->host) : json_null());
    json_set(&op, TEXT("query"), query);
    struct json wrapped = json_object();
    json_set(&wrapped, TEXT("selection"), op);
    struct json answer = {};
    if (!client_call(client, wrapped, &answer, diagnostic))
        return false;
    const struct json *sel = variant_payload(&answer, TEXT("selection"));
    if (sel) {
        const struct json *ok = variant_payload(sel, TEXT("Ok"));
        if (ok) {
            *selection = *ok;
            return true;
        }
        const struct json *err = variant_payload(sel, TEXT("Err"));
        *diagnostic = explained(&SESSION_REFUSED,
                                err && err->kind == JSON_STRING ? err->string : (struct slice){});
        return false;
    }
    const struct json *host_value = variant_payload(&answer, TEXT("host"));
    if (host_value) {
        struct json answered = {}, host_diag = {};
        if (!cli_session_host_answer(host_value, &answered, &host_diag)) {
            *diagnostic = host_diag;
            return false;
        }
        *diagnostic = internal_diag(TEXT("the host answered another kind"));
        return false;
    }
    *diagnostic = internal_diag(format("an answer of another kind: {}", json_print(answer)));
    return false;
}

static bool finite_number(struct slice text, double *out) {
    char buffer[64];
    struct slice trimmed = slice_trim(text);
    if (!trimmed.length || trimmed.length >= sizeof buffer)
        return false;
    memcpy(buffer, trimmed.at, trimmed.length);
    buffer[trimmed.length] = '\0';
    char *end = nullptr;
    double value = strtod(buffer, &end);
    if (!end || *end || !(value == value) || value == __builtin_huge_val()
        || value == -__builtin_huge_val())
        return false;
    *out = value;
    return true;
}

static struct cli_outcome selection_answer(const struct session_client *client,
                                           struct json selection) {
    struct slice described = describe_selection(&selection);
    struct json result = json_object();
    json_set(&result, TEXT("checkpoint"), json_text(client->checkpoint));
    json_set(&result, TEXT("selection"), selection);
    return cli_outcome_new(result, format("{}\n", described));
}

static struct cli_outcome verb_select(const struct cli_session_params *params) {
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct slice name = params->has_target ? params->target : (struct slice){};
    const struct json *point = arg_get(params, TEXT("point"));
    struct json target = json_object();
    if (params->has_target && !point) {
        if (slice_starts(name, TEXT("node "))) {
            uint64_t number = 0;
            if (!slice_u64(slice_from(name, 5), &number))
                return refused_one(explained(&SESSION_REFUSED,
                                             TEXT("give a current node number after `node`")));
            json_set(&target, TEXT("node"), json_u64(number));
        } else
            json_set(&target, TEXT("test_id"), json_text(name));
    } else if (!params->has_target && point && point->kind == JSON_STRING
               && params->has_host && slice_is(params->host, "web")) {
        struct slice text = point->string;
        uint32_t comma = slice_find(text, TEXT(","), 0);
        double x = 0, y = 0;
        if (comma == NONE || !finite_number(slice_to(text, comma), &x)
            || !finite_number(slice_from(text, comma + 1), &y))
            return refused_one(explained(&SESSION_REFUSED,
                                         TEXT("give two finite CSS pixel coordinates as `--point x,y`")));
        json_set(&target, TEXT("point"), JSON_LIST(json_f64(x), json_f64(y)));
        name = point->string;
    } else if (!params->has_target && point)
        return refused_one(explained(&SESSION_REFUSED,
                                     TEXT("points are read on the web host; give a test id on the engine")));
    else
        return refused_one(explained(&SESSION_REFUSED,
                                     TEXT("give one test id, node number or web point")));
    struct json query = json_object();
    json_set(&query, TEXT("select"), target);
    struct json selection = {};
    bool ok = ask_selection(params, &client, query, &selection, &diagnostic);
    struct cli_outcome outcome = {};
    if (ok) {
        enum selection_kind kind = selection_kind_of(&selection);
        if (kind == SELECTION_MOUNTED)
            return selection_answer(&client, selection);
        if (kind == SELECTION_STALE) {
            diagnostic = explained(&SESSION_REFUSED, describe_selection(&selection));
            ok = false;
        } else {
            diagnostic = explained(&SESSION_NO_TARGET,
                                   format("`{}`: {}; select a uniquely mounted test id or point", name,
                                          absence_text(member_text(&selection, TEXT("reason")))));
            ok = false;
        }
    }
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

static struct cli_outcome verb_deselect(const struct cli_session_params *params) {
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct json selection = {};
    bool ok = ask_selection(params, &client, json_text(TEXT("deselect")), &selection, &diagnostic);
    struct cli_outcome outcome = {};
    if (ok)
        outcome = selection_answer(&client, selection);
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

static struct cli_outcome verb_reopen(const struct cli_session_params *params) {
    struct session_client client = {};
    struct json diagnostic = {};
    if (!attach(params->cwd, params->op->verb, &client, &diagnostic))
        return attach_refused(diagnostic);
    struct json op = json_object();
    if (params->has_host) {
        struct json inner = json_object();
        json_set(&inner, TEXT("host"), json_text(params->host));
        json_set(&inner, TEXT("checkpoint"), json_text(params->target));
        json_set(&op, TEXT("reopen_host"), inner);
    } else
        json_set(&op, TEXT("reopen"), json_text(params->target));
    struct json answer = {};
    bool ok = client_call(&client, op, &answer, &diagnostic);
    struct cli_outcome outcome = {};
    if (ok) {
        const struct json *url_value = variant_payload(&answer, TEXT("url"));
        const struct json *reopened = variant_payload(&answer, TEXT("reopened_host"));
        struct slice url = {};
        bool has_text_verified = false;
        bool text_verified = false;
        if (url_value && url_value->kind == JSON_STRING)
            url = url_value->string;
        else if (reopened && reopened->kind == JSON_OBJECT) {
            url = member_text(reopened, TEXT("url"));
            const struct json *verified = json_get(reopened, TEXT("text_verified"));
            if (verified && verified->kind == JSON_BOOL) {
                has_text_verified = true;
                text_verified = verified->boolean;
            }
        }
        struct builder text = {};
        put_format(&text, "{} at {}\n", url, client.checkpoint);
        struct json result = json_object();
        json_set(&result, TEXT("checkpoint"), json_text(client.checkpoint));
        json_set(&result, TEXT("url"), json_text(url));
        if (has_text_verified) {
            json_set(&result, TEXT("text_verified"), json_bool(text_verified));
            if (!text_verified)
                put(&text, TEXT("Text was not verified for this checkpoint.\n"));
        }
        outcome = cli_outcome_new(result, built(&text));
    }
    return outcome_or_refused(&client, ok, outcome, diagnostic);
}

// ---- Internal surface for cli-session-open.c ---------------------------------------

struct slice cli_session_dir(struct slice cwd, struct slice *error) {
    return session_dir(cwd, error);
}
bool cli_session_connect_at(struct slice cwd, struct slice verb, struct session_client *client) {
    return connect_at(cwd, verb, client);
}
bool cli_session_argv_flag(const struct cli_session_params *params, struct slice name) {
    return argv_flag(params, name);
}
struct cli_outcome cli_session_conflicting(struct slice message) {
    return conflicting(message);
}
struct json cli_session_explained(const struct id *id, struct slice message) {
    return explained(id, message);
}
struct json cli_session_internal_diag(struct slice message) {
    return internal_diag(message);
}
struct json cli_session_not_running_diag(void) {
    return not_running_diag();
}
struct cli_outcome cli_session_refused_one(struct json diagnostic) {
    return refused_one(diagnostic);
}
bool cli_session_call_variant(struct session_client *client, struct json op, struct slice variant,
                              struct json *payload, struct json *diagnostic) {
    return call_variant(client, op, variant, payload, diagnostic);
}
bool cli_session_call_progress(struct session_client *client, struct json *progress,
                               struct json *diagnostic) {
    return call_progress(client, progress, diagnostic);
}
const struct json *cli_session_variant_payload(const struct json *answer, struct slice key) {
    return variant_payload(answer, key);
}
struct slice cli_session_member_text(const struct json *object, struct slice key) {
    return member_text(object, key);
}
bool cli_session_member_u64(const struct json *object, struct slice key, uint64_t *out) {
    return member_u64(object, key, out);
}
bool cli_session_settle(struct session_client *client, uint64_t from, bool has_reply,
                        uint64_t reply, struct cli_outcome *out, struct json *progress_out,
                        struct json *diagnostic) {
    return settle(client, from, has_reply, reply, out, progress_out, diagnostic);
}
struct cli_outcome cli_session_outcome_or_refused(struct session_client *client, bool ok,
                                                 struct cli_outcome outcome,
                                                 struct json diagnostic) {
    return outcome_or_refused(client, ok, outcome, diagnostic);
}

struct cli_outcome cli_session_run(const struct cli_session_params *params) {
    struct slice verb = params->op->verb;
    if (slice_is(verb, "checkpoint"))
        return verb_checkpoint(params->cwd, verb);
    if (slice_is(verb, "handles"))
        return verb_handles(params->cwd, verb);
    if (slice_is(verb, "close"))
        return verb_close(params);
    if (slice_is(verb, "requests"))
        return verb_requests(params);
    if (slice_is(verb, "answer"))
        return verb_answer(params);
    if (slice_is(verb, "wait"))
        return verb_wait(params);
    if (slice_is(verb, "press"))
        return verb_press(params);
    if (slice_is(verb, "type"))
        return verb_type(params);
    if (slice_is(verb, "back"))
        return verb_back(params);
    if (slice_is(verb, "scroll"))
        return verb_scroll(params);
    if (slice_is(verb, "clock"))
        return verb_clock(params);
    if (slice_is(verb, "show"))
        return verb_show(params);
    if (slice_is(verb, "select"))
        return verb_select(params);
    if (slice_is(verb, "deselect"))
        return verb_deselect(params);
    if (slice_is(verb, "reopen"))
        return verb_reopen(params);
    if (slice_is(verb, "open"))
        return cli_session_open_verb(params);
    if (slice_is(verb, "set-token"))
        return cli_session_set_token_verb(params);
    if (slice_is(verb, "set-style"))
        return cli_session_set_style_verb(params);
    if (slice_is(verb, "undo"))
        return cli_session_undo_verb(params);
    return refused_one(internal_diag(TEXT("this session verb is not ported yet")));
}

bool cli_session_call_answer(struct session_client *client, struct json op, struct json *answer,
                             struct json *diagnostic) {
    return client_call(client, op, answer, diagnostic);
}

bool cli_session_settle_effects(struct session_client *client, uint64_t from,
                                struct cli_outcome *out, struct json *after,
                                struct json *diagnostic) {
    return settle(client, from, false, 0, out, after, diagnostic);
}
