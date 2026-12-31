// session/src/hosts/running.rs waits and session/src/hosts.rs reopen_in_place
#include "session-host-internal.h"
#include "session-web.h"
#include "cli-op.h"
#include "../base/file.h"

bool session_hosts_admit_wait(struct session_hosts *hosts, struct slice name, struct json *until,
                              struct session_refused *refused) {
    if (!until)
        return true;
    struct slice kind = until->kind == JSON_STRING ? until->string
                        : until->kind == JSON_OBJECT && until->object.count == 1
                            ? until->object.at[0].key : (struct slice){};
    if (slice_is(kind, "test_data") || slice_is(kind, "test_state")) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                            .message = TEXT("authored waits require a hostless test")};
        return false;
    }
    struct session_host *host = nullptr;
    if (!hosts_get(hosts, name, &host, refused))
        return false;
    if (slice_is(kind, "presented")) {
        struct json record = json_record_name(TEXT("revisions"));
        struct json answer = send_simple(hosts, host, &record);
        const struct json *ok = answer_ok(&answer);
        if (!ok || ok->kind != JSON_STRING || !slice_is(ok->string, "revisions")) {
            *refused = (struct session_refused){
                .refused = true, .code = TEXT("busy"),
                .message = format("presented wait on `{}`: the host did not answer revisions",
                                  name)};
            return false;
        }
        struct json *body = json_get(until, TEXT("presented"));
        if (body && body->kind == JSON_NULL) {
            const struct json *at = json_get(&answer, TEXT("at"));
            const struct json *applied = at ? json_get(at, TEXT("applied")) : nullptr;
            uint64_t value = 0;
            if (applied && json_is_u64(applied, &value))
                *body = json_u64(value);
        }
    } else if (slice_is(kind, "state")) {
        struct json record = OBJECT({TEXT("state"), until->object.at[0].value});
        struct json answer = send_simple(hosts, host, &record);
        const struct json *ok = answer_ok(&answer);
        if (!ok || ok->kind != JSON_OBJECT) {
            *refused = (struct session_refused){
                .refused = true, .code = TEXT("busy"),
                .message = format("state wait on `{}`: state reads are not ported yet", name)};
            return false;
        }
    }
    return true;
}

bool session_hosts_holds(struct session_hosts *hosts, struct slice name, const struct json *until,
                         struct slice *seen, bool *met, struct session_refused *refused) {
    *met = false;
    *seen = (struct slice){};
    struct session_host *host = find_host(hosts, name);
    if (!host) {
        *refused = (struct session_refused){
            .refused = true, .code = TEXT("no-host"),
            .message = format("`{}` closed while waiting", name)};
        return false;
    }
    if (!until)
        return true;
    struct slice kind = until->kind == JSON_STRING ? until->string
                        : until->kind == JSON_OBJECT && until->object.count == 1
                            ? until->object.at[0].key : (struct slice){};
    if (slice_is(kind, "presented")) {
        struct json record = json_record_name(TEXT("revisions"));
        struct json answer = send_simple(hosts, host, &record);
        const struct json *ok = answer_ok(&answer);
        if (!ok) {
            const struct json *err = answer_err(&answer);
            *seen = err ? json_print(json_member(err, TEXT("message"))) : TEXT("revisions refused");
            return true;
        }
        const struct json *at = json_get(&answer, TEXT("at"));
        uint64_t applied = 0, presented = 0, wanted = 0;
        const struct json *a = at ? json_get(at, TEXT("applied")) : nullptr;
        const struct json *p = at ? json_get(at, TEXT("presented")) : nullptr;
        json_is_u64(a, &applied);
        json_is_u64(p, &presented);
        const struct json *w = json_get(until, TEXT("presented"));
        json_is_u64(w, &wanted);
        *seen = format("revisions engine {} applied {} presented {}; wanted {}",
                       applied, applied, presented, wanted);
        *met = presented >= wanted;
        return true;
    }
    if (slice_is(kind, "shows")) {
        const struct json *body = &until->object.at[0].value;
        const struct json *id = body ? json_get(body, TEXT("test_id")) : nullptr;
        const struct json *text = body ? json_get(body, TEXT("text")) : nullptr;
        struct json record = OBJECT({TEXT("texts"), id ? *id : json_text(TEXT(""))});
        struct json answer = send_simple(hosts, host, &record);
        const struct json *ok = answer_ok(&answer);
        const struct json *texts = ok && ok->kind == JSON_OBJECT ? json_get(ok, TEXT("texts")) : nullptr;
        if (!texts || texts->kind != JSON_ARRAY) {
            *seen = json_print(answer);
            return true;
        }
        bool contains = false;
        if (text && text->kind == JSON_STRING)
            EACH (item, texts->array)
                if (item->kind == JSON_STRING && slice_equal(item->string, text->string))
                    contains = true;
        *seen = debug_texts(texts);
        if (contains)
            *met = true;
        else if (texts->array.count == 0 && id && id->kind == JSON_STRING)
            *seen = format("no node has test id {}", id->string);
        return true;
    }
    if (slice_is(kind, "settled")) {
        const struct json *body = &until->object.at[0].value;
        uint64_t ticket = 0;
        json_is_u64(body, &ticket);
        struct json record = json_record_name(TEXT("requests"));
        struct json answer = send_simple(hosts, host, &record);
        const struct json *ok = answer_ok(&answer);
        const struct json *work = ok && ok->kind == JSON_OBJECT ? json_get(ok, TEXT("requests")) : nullptr;
        if (!work || work->kind != JSON_ARRAY) {
            *seen = json_print(answer);
            return true;
        }
        bool outstanding = false;
        EACH (item, work->array) {
            const struct json *cap = json_get(item, TEXT("capability"));
            uint64_t value = 0;
            if (capability_ticket(cap, &value) && value == ticket)
                outstanding = true;
        }
        bool released = false;
        EACH (cap, host->released) {
            uint64_t value = 0;
            if (capability_ticket(cap, &value) && value == ticket)
                released = true;
        }
        if (!outstanding && released) {
            *seen = format("request {} settled", ticket);
            *met = true;
        } else if (outstanding) {
            *seen = format("request {} outstanding", ticket);
        } else {
            *seen = format("no request {} was released", ticket);
        }
        return true;
    }
    if (slice_is(kind, "state")) {
        *seen = TEXT("state waits are not ported yet");
        return true;
    }
    *seen = format("unknown wait condition `{}`", kind);
    return true;
}


static bool parse_u64_bytes(struct slice text, int base, uint64_t *out) {
    if (!text.length)
        return false;
    uint64_t value = 0;
    for (uint32_t i = 0; i < text.length; i++) {
        char c = text.at[i];
        unsigned digit;
        if (c >= '0' && c <= '9')
            digit = (unsigned)(c - '0');
        else if (base == 16 && c >= 'a' && c <= 'f')
            digit = (unsigned)(c - 'a' + 10);
        else if (base == 16 && c >= 'A' && c <= 'F')
            digit = (unsigned)(c - 'A' + 10);
        else
            return false;
        if (digit >= (unsigned)base)
            return false;
        if (value > (UINT64_MAX - digit) / (uint64_t)base)
            return false;
        value = value * (uint64_t)base + digit;
    }
    *out = value;
    return true;
}

static bool parse_checkpoint_id(struct slice id, uint64_t *turns, uint64_t *digest) {
    uint32_t dot = slice_find(id, TEXT("."), 0);
    if (dot == NONE)
        return false;
    return parse_u64_bytes((struct slice){id.at, dot}, 10, turns)
           && parse_u64_bytes((struct slice){id.at + dot + 1, id.length - dot - 1}, 16, digest);
}

static bool same_request_json(const struct json *a, const struct json *b) {
    const char *fields[] = {"target", "method", "url", "headers", "body", "forced"};
    for (size_t i = 0; i < sizeof fields / sizeof *fields; i++) {
        struct slice key = slice_of(fields[i]);
        if (!json_equal(json_member(a, key), json_member(b, key)))
            return false;
    }
    return true;
}

static bool same_reached(const struct session_reached *a, struct slice url,
                         const struct json *work) {
    if (!slice_equal(a->url, url))
        return false;
    if (work->kind != JSON_ARRAY || a->work.kind != JSON_ARRAY
        || work->array.count != a->work.array.count)
        return false;
    for (uint32_t i = 0; i < work->array.count; i++)
        if (!same_request_json(&a->work.array.at[i], &work->array.at[i]))
            return false;
    return true;
}

static bool replay_observe(struct session_host *host, struct session_hosts *hosts,
                           struct json *url_out, struct json *work_out, struct json *answer_at,
                           struct slice *error) {
    (void)hosts;
    struct json record = json_record_name(TEXT("url"));
    struct json answer = {};
    enum session_host_disposition disposition = HOST_JOURNAL_KEEP;
    if (!session_web_exchange(host, &record, &answer, &disposition, error))
        return false;
    const struct json *ok = answer_ok(&answer);
    const struct json *url = ok && ok->kind == JSON_OBJECT ? json_get(ok, TEXT("url")) : nullptr;
    if (!url || url->kind != JSON_STRING) {
        *error = TEXT("the host did not answer its URL and requests");
        return false;
    }
    *url_out = *url;
    struct json requests = json_record_name(TEXT("requests"));
    answer = (struct json){};
    if (!session_web_exchange(host, &requests, &answer, &disposition, error))
        return false;
    ok = answer_ok(&answer);
    const struct json *work = ok && ok->kind == JSON_OBJECT
                                  ? json_get(ok, TEXT("requests")) : nullptr;
    if (!work || work->kind != JSON_ARRAY) {
        *error = TEXT("the host did not answer its URL and requests");
        return false;
    }
    *work_out = *work;
    if (answer_at)
        *answer_at = json_member(&answer, TEXT("at"));
    return true;
}

static void released_add_list(struct json_list *list, const struct json *work) {
    if (!work || work->kind != JSON_ARRAY)
        return;
    EACH (item, work->array) {
        const struct json *capability = json_get(item, TEXT("capability"));
        if (!capability || capability->kind != JSON_OBJECT)
            continue;
        bool exists = false;
        EACH (existing, *list)
            if (same_capability(existing, capability))
                exists = true;
        if (!exists)
            PUSH(list, json_clone(*capability));
    }
}

bool hosts_reopen(struct session_hosts *hosts, struct slice name, struct slice id,
                         struct json *answer, struct session_refused *refused,
                         struct slice *checkpoint) {
    struct session_host *host = find_host(hosts, name);
    if (!host) {
        struct slice base = carrier_of(name);
        if (!name_is_carrier(base)) {
            *refused = (struct session_refused){
                .refused = true, .code = TEXT("no-host"),
                .message = format("the session holds no `{}`; register its carrier", name)};
        } else {
            *refused = (struct session_refused){
                .refused = true, .code = TEXT("unknown-checkpoint"),
                .message = format("no checkpoint {} on `{}`'s journal", id, name)};
        }
        return false;
    }
    uint64_t turns = 0, digest = 0;
    bool parsed = parse_checkpoint_id(id, &turns, &digest);
    bool known = parsed && turns <= host->journal.count;
    if (known) {
        struct session_point *point = &host->points.at[turns];
        struct slice expected = format("{}.{:016x}", turns, point->digest);
        known = slice_equal(expected, id);
    }
    if (known && host->has_first_secure && host->first_secure_type < turns) {
        hosts->sent++;
        *refused = (struct session_refused){
            .refused = true, .code = TEXT("not-reproduced"),
            .message = format("replay event {} is secure field input and cannot be replayed; reopen a checkpoint before it",
                              host->first_secure_type)};
        return false;
    }
    if (!known) {
        *refused = (struct session_refused){
            .refused = true, .code = TEXT("unknown-checkpoint"),
            .message = format("no checkpoint {} on `{}`'s journal", id, name)};
        return false;
    }
    hosts->sent++;
    uint32_t n = (uint32_t)turns;
    // Saved edits after the checkpoint cannot be replayed in place.
    for (uint32_t i = n; i < host->journal.count; i++) {
        struct session_sent *sent = &host->journal.at[i];
        struct slice file = {};
        if (sent->kind == SENT_STYLED)
            file = sent->file;
        else if (sent->kind == SENT_REOPENED_TOKEN)
            file = TEXT("app.forma");
        else if (sent->kind == SENT_RECORD
                 && slice_is(record_name(sent->record), "set_token"))
            file = TEXT("app.forma");
        if (file.length) {
            *refused = (struct session_refused){
                .refused = true, .code = TEXT("not-reproduced"),
                .message = format("The checkpoint predates the saved edit in {}; revert that edit before reopening",
                                  file)};
            return false;
        }
    }
    uint64_t old_applied = host->at_applied, old_presented = host->at_presented;
    struct slice error = {};
    if (!session_web_begin_replay(host, &error)) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("not-reproduced"),
                                            .message = error};
        return false;
    }
    bool failed = false;
    struct json final_url = {};
    struct json final_work = {};
    struct json final_at = {};
    struct json_list new_released = {};
    for (uint32_t i = 0; i < n && !failed; i++) {
        struct session_sent *sent = &host->journal.at[i];
        if (sent->kind == SENT_SELECTION)
            continue;
        if (sent->kind != SENT_RECORD) {
            failed = true;
            error = sent->kind == SENT_SECURE_TYPE
                        ? format("replay event {} is secure field input and cannot be replayed; reopen a checkpoint before it", i)
                        : TEXT("recorded carrier answers need scoped replay");
            break;
        }
        struct json replay_answer = {};
        enum session_host_disposition disposition = HOST_JOURNAL_KEEP;
        if (!session_web_exchange(host, &sent->record, &replay_answer, &disposition, &error)) {
            failed = true;
            break;
        }
        const struct json *ok = answer_ok(&replay_answer);
        if (!ok || !sent_admits(sent, ok)) {
            failed = true;
            error = format("Event {} replays refused", i);
            break;
        }
        struct json url = {}, work = {};
        if (!replay_observe(host, hosts, &url, &work, nullptr, &error)) {
            failed = true;
            break;
        }
        released_add_list(&new_released, &work);
    }
    if (!failed) {
        if (!replay_observe(host, hosts, &final_url, &final_work, &final_at, &error))
            failed = true;
    }
    if (!failed) {
        struct session_reached *wanted = &host->reacheds.at[host->points.at[n].reached];
        if (!same_reached(wanted, final_url.string, &final_work)) {
            failed = true;
            error = format("The replay reaches {}, expected {}", final_url.string, wanted->url);
        }
    }
    if (!failed) {
        for (uint32_t i = 0; i < host->reads.count; i++) {
            struct session_read *read = &host->reads.at[i];
            if (read->after != n)
                continue;
            struct json record = OBJECT({TEXT("texts"), json_text(read->test_id)});
            struct json replay_answer = {};
            enum session_host_disposition disposition = HOST_JOURNAL_KEEP;
            if (!session_web_exchange(host, &record, &replay_answer, &disposition, &error)) {
                failed = true;
                break;
            }
            const struct json *ok = answer_ok(&replay_answer);
            const struct json *texts = ok && ok->kind == JSON_OBJECT
                                           ? json_get(ok, TEXT("texts")) : nullptr;
            if (!texts || !json_equal(*texts, read->texts)) {
                failed = true;
                error = format("`{}` replays as {}, expected {}", read->test_id,
                               json_print(texts ? *texts : json_null()),
                               json_print(read->texts));
                break;
            }
        }
    }
    struct slice settle_error = {};
    bool settled = session_web_finish_replay(host, !failed, &settle_error);
    if (failed || !settled) {
        host->at_applied = old_applied;
        host->at_presented = old_presented;
        if (failed && settle_error.length)
            error = format("{}; discard the candidate: {}", error, settle_error);
        else if (!failed && settle_error.length)
            error = settle_error;
        *refused = (struct session_refused){.refused = true, .code = TEXT("not-reproduced"),
                                            .message = error};
        return false;
    }
    host->released.count = 0;
    host->released.at = new_released.at;
    host->released.count = new_released.count;
    host->released.room = new_released.room;
    const struct json *applied = json_get(&final_at, TEXT("applied"));
    const struct json *presented = json_get(&final_at, TEXT("presented"));
    uint64_t value = 0;
    if (applied && json_is_u64(applied, &value))
        host->at_applied = value;
    if (presented && json_is_u64(presented, &value))
        host->at_presented = value;
    host->journal.count = n;
    host->points.count = n + 1;
    while (host->reads.count && host->reads.at[host->reads.count - 1].after > n)
        host->reads.count--;
    while (host->selections.count && host->selections.at[host->selections.count - 1].after > n)
        host->selections.count--;
    if (host->has_first_secure && host->first_secure_type >= n)
        host->has_first_secure = false;
    struct session_reached *wanted = &host->reacheds.at[host->points.at[n].reached];
    *answer = OBJECT({TEXT("url"), json_text(wanted->url)});
    *checkpoint = checkpoint_of_host(hosts, name);
    return true;
}

