// session/host/src/lease.rs: the machine lease registry, listing side (`exact leases`)
#include "cli-leases.h"
#include "../base/file.h"
#include "../base/outside.h"
#include <stdio.h>
#include <time.h>
#include <stdlib.h>

struct lease_entry {
    struct json lease; // the Lease object as stored (alive rewritten)
    struct slice resource;
};
LIST(lease_entry_list, struct lease_entry);

static bool ps_field(uint32_t pid, struct slice field, struct slice *out, struct slice *error) {
    struct slice_list words = {};
    PUSH(&words, TEXT("ps"));
    PUSH(&words, TEXT("-p"));
    PUSH(&words, format("{}", pid));
    PUSH(&words, TEXT("-o"));
    PUSH(&words, field);
    struct process process = {.words = words, .output = PROCESS_CAPTURED, .errors = PROCESS_CAPTURED};
    struct process_result result = {};
    struct file_error io = {};
    struct slice_list env_words = {};
    (void)env_words;
    if (!process_run(&process, &result, &io)) {
        *error = format("cannot inspect lease holder: {}; restore ps", io.text);
        return false;
    }
    if (result.code != 0 && result.code != 1) {
        *error = TEXT("cannot inspect lease holder; check ps");
        return false;
    }
    struct slice text = slice_trim(result.output);
    if (result.code == 0 && text.length) {
        *out = text;
        return true;
    }
    *out = (struct slice){};
    return true;
}

static bool parse_elapsed(struct slice elapsed, uint64_t *out) {
    uint64_t days = 0, hours = 0, minutes = 0, seconds = 0;
    struct slice clock = elapsed;
    uint32_t dash = slice_find(elapsed, TEXT("-"), 0);
    if (dash != NONE) {
        if (!slice_u64(slice_to(elapsed, dash), &days))
            return false;
        clock = slice_from(elapsed, dash + 1);
    }
    // [[days-]hours:]minutes:seconds
    struct slice parts[3];
    uint32_t count = 0;
    uint32_t at = 0;
    for (;;) {
        uint32_t colon = slice_find(clock, TEXT(":"), at);
        if (colon == NONE) {
            if (count >= 3)
                return false;
            parts[count++] = slice_from(clock, at);
            break;
        }
        if (count >= 3)
            return false;
        parts[count++] = (struct slice){clock.at + at, colon - at};
        at = colon + 1;
    }
    if (count == 1) {
        if (!slice_u64(parts[0], &seconds))
            return false;
    } else if (count == 2) {
        if (!slice_u64(parts[0], &minutes) || !slice_u64(parts[1], &seconds))
            return false;
    } else if (count == 3) {
        if (!slice_u64(parts[0], &hours) || !slice_u64(parts[1], &minutes)
            || !slice_u64(parts[2], &seconds))
            return false;
    } else
        return false;
    *out = ((days * 24 + hours) * 60 + minutes) * 60 + seconds;
    return true;
}

static uint64_t now_ms(void) {
    return (uint64_t)(clock_now() / 1000000);
}

static bool read_live(struct slice path, struct lease_entry *out, struct slice *error) {
    struct u8_list bytes = {};
    struct file_error io = {};
    if (!file_read(path, &bytes, &io)) {
        *error = format("{}: {}", path, io.text);
        return false;
    }
    struct json stored = {}, parse_error_holder = {};
    struct slice parse_error = {};
    if (!json_parse(text_of_bytes(bytes), &stored, &parse_error)) {
        *error = format("{}: {}; repair this lease", path, parse_error);
        return false;
    }
    (void)parse_error_holder;
    const struct json *lease = json_get(&stored, TEXT("resource")) ? &stored : nullptr;
    if (!lease || lease->kind != JSON_OBJECT) {
        *error = format("{}: missing field `resource`; repair this lease", path);
        return false;
    }
    const struct json *holder = json_get(lease, TEXT("holder"));
    const struct json *pid_json = holder ? json_get(holder, TEXT("pid")) : nullptr;
    uint64_t pid = 0;
    if (!pid_json || pid_json->kind != JSON_UNSIGNED)
        pid = 0;
    else
        pid = pid_json->whole;
    bool utc_start = false;
    const struct json *utc = json_get(&stored, TEXT("utc_start"));
    if (utc && utc->kind == JSON_BOOL)
        utc_start = utc->boolean;
    bool alive = false;
    if (utc_start) {
        struct slice identity = {};
        if (!ps_field((uint32_t)pid, TEXT("lstart="), &identity, error))
            return false;
        const struct json *process = holder ? json_get(holder, TEXT("process")) : nullptr;
        alive = identity.length && process && process->kind == JSON_STRING
                && slice_equal(identity, process->string);
    } else {
        struct slice elapsed = {};
        if (!ps_field((uint32_t)pid, TEXT("etime="), &elapsed, error))
            return false;
        if (!elapsed.length)
            alive = false;
        else {
            uint64_t seconds = 0;
            if (!parse_elapsed(elapsed, &seconds)) {
                *error = TEXT("cannot read the lease holder's elapsed time. Check ps -o etime");
                return false;
            }
            const struct json *taken = json_get(lease, TEXT("taken_at_ms"));
            uint64_t taken_ms = taken && taken->kind == JSON_UNSIGNED ? taken->whole : 0;
            uint64_t age = now_ms() > taken_ms ? (now_ms() - taken_ms) / 1000 : 0;
            alive = seconds >= age;
        }
    }
    struct json copy = json_object();
    {
        const struct json *resource = json_get(lease, TEXT("resource"));
        const struct json *taken = json_get(lease, TEXT("taken_at_ms"));
        const struct json *expires = json_get(lease, TEXT("expires_at_ms"));
        json_set(&copy, TEXT("resource"), resource ? *resource : json_null());
        json_set(&copy, TEXT("holder"), holder ? *holder : json_null());
        json_set(&copy, TEXT("taken_at_ms"), taken ? *taken : json_null());
        json_set(&copy, TEXT("expires_at_ms"), expires ? *expires : json_null());
    }
    json_set(&copy, TEXT("alive"), json_bool(alive));
    const struct json *resource = json_get(&copy, TEXT("resource"));
    *out = (struct lease_entry){.lease = copy,
                                .resource = resource && resource->kind == JSON_STRING
                                                ? resource->string
                                                : (struct slice){}};
    return true;
}

static int lease_order(const void *a, const void *b) {
    const struct lease_entry *left = a, *right = b;
    return slice_compare(left->resource, right->resource);
}

static struct slice contention(const struct json *lease) {
    const struct json *holder = json_get(lease, TEXT("holder"));
    struct slice resource = {}, session = {}, app = {}, pid = {};
    const struct json *r = json_get(lease, TEXT("resource"));
    const struct json *s = holder ? json_get(holder, TEXT("session")) : nullptr;
    const struct json *a = holder ? json_get(holder, TEXT("app")) : nullptr;
    const struct json *p = holder ? json_get(holder, TEXT("pid")) : nullptr;
    if (r && r->kind == JSON_STRING)
        resource = r->string;
    if (s && s->kind == JSON_STRING)
        session = s->string;
    if (a && a->kind == JSON_STRING)
        app = a->string;
    if (p && p->kind == JSON_UNSIGNED)
        pid = format("{}", p->whole);
    const struct json *expires = json_get(lease, TEXT("expires_at_ms"));
    struct slice wait;
    if (expires && expires->kind == JSON_UNSIGNED) {
        uint64_t now = now_ms();
        wait = format("{} ms to expiry", expires->whole > now ? expires->whole - now : 0);
    } else
        wait = TEXT("until released");
    return format("{} held by session {} ({}, pid {}); wait {}", resource, session, app, pid, wait);
}

struct cli_outcome cli_leases_run(void) {
    struct slice_option home = environment(TEXT("HOME"));
    struct slice error = {};
    struct lease_entry_list entries = {};
    if (!home.some) {
        struct json_list findings = {};
        struct json diagnostic = cli_diagnostic_new(&SESSION_REFUSED,
                                                    TEXT("HOME is absent; set it to locate machine leases"));
        json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
        cli_diagnostic_add_fix(&diagnostic,
                               cli_fix_command(format("Read the rule for {}", SESSION_REFUSED.name),
                                               APPLICABILITY_NONE,
                                               TEXTS(TEXT("exact"), TEXT("explain"),
                                                     TEXT("session.refused"))));
        PUSH(&findings, diagnostic);
        return cli_outcome_refused(findings);
    }
    struct slice root = path_join(path_join(home.value, TEXT(".cache/exact3")), TEXT("leases"));
    struct file_error io = {};
    int32_t lock_file = -1;
    bool ok = directory_make_all(root, &io)
              && file_open(path_join(root, TEXT("lock")),
                           (struct file_options){.read = true, .write = true, .create = true},
                           &lock_file, &io);
    if (ok) {
        for (;;) {
            struct file_error refused = {};
            if (file_try_lock(lock_file, &refused))
                break;
            if (refused.kind != FILE_WOULD_BLOCK) {
                io = refused;
                ok = false;
                break;
            }
            struct timespec delay = {.tv_nsec = 1000000};
            nanosleep(&delay, nullptr);
        }
    }
    if (ok) {
        struct directory_entry_list dir = {};
        if (!directory_entries(root, &dir, &io))
            ok = false;
        else
            EACH (item, dir) {
                struct slice name = item->name;
                uint32_t dot = NONE;
                for (uint32_t i = 0; i < name.length; i++)
                    if (name.at[i] == '.' && i)
                        dot = i;
                if (dot == NONE || !slice_is(slice_from(name, dot + 1), "json"))
                    continue;
                struct lease_entry entry = {};
                if (!read_live(item->path, &entry, &error)) {
                    ok = false;
                    break;
                }
                PUSH(&entries, entry);
            }
    }
    if (lock_file >= 0)
        file_unlock(lock_file);
    if (!ok) {
        if (!error.length)
            error = io.text;
        struct json_list findings = {};
        struct json diagnostic = cli_diagnostic_new(&SESSION_REFUSED, error);
        json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
        cli_diagnostic_add_fix(&diagnostic,
                               cli_fix_command(format("Read the rule for {}", SESSION_REFUSED.name),
                                               APPLICABILITY_NONE,
                                               TEXTS(TEXT("exact"), TEXT("explain"),
                                                     TEXT("session.refused"))));
        PUSH(&findings, diagnostic);
        return cli_outcome_refused(findings);
    }
    sort(entries.at, entries.count, sizeof *entries.at, lease_order);
    struct builder text = {};
    struct json_list leases = {};
    EACH (entry, entries) {
        uint64_t taken = 0, expires = 0;
        bool has_expiry = false;
        const struct json *taken_json = json_get(&entry->lease, TEXT("taken_at_ms"));
        const struct json *expires_json = json_get(&entry->lease, TEXT("expires_at_ms"));
        const struct json *alive_json = json_get(&entry->lease, TEXT("alive"));
        if (taken_json && taken_json->kind == JSON_UNSIGNED)
            taken = taken_json->whole;
        if (expires_json && expires_json->kind == JSON_UNSIGNED) {
            expires = expires_json->whole;
            has_expiry = true;
        }
        bool alive = alive_json && alive_json->kind == JSON_BOOL && alive_json->boolean;
        put_format(&text, "{}; taken {}; expiry {}; alive {}\n", contention(&entry->lease), taken,
                   has_expiry ? format("{}", expires) : TEXT("until released"), alive);
        PUSH(&leases, entry->lease);
    }
    struct json result = json_object();
    json_set(&result, TEXT("leases"), json_array(leases));
    return cli_outcome_new(result, built(&text));
}
