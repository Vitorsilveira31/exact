// session/src/hosts/running.rs selection and session/src/hosts/journal.rs checks
#include "session-host-internal.h"
#include "session-web.h"
#include "cli-op.h"
#include "../base/file.h"

static struct json selection_absent(struct slice reason) {
    return OBJECT({TEXT("reason"), json_text(reason)});
}

static struct json place_json(struct slice file, uint64_t start, uint64_t end) {
    return OBJECT({TEXT("file"), json_text(file)}, {TEXT("start"), json_u64(start)},
                  {TEXT("end"), json_u64(end)});
}

static bool selection_file_text(struct session_hosts *hosts, struct slice file,
                                struct slice *text, struct slice *revision) {
    if (slice_starts(file, TEXT("exact:"))) {
        *text = (struct slice){};
        *revision = TEXT("builtin");
        return true;
    }
    struct file_error io = {};
    if (!file_read_text(path_join(hosts->app, file), text, &io))
        return false;
    *revision = session_host_revision_of((struct slice){}, *text);
    return true;
}

static bool test_id_attr_in(struct slice window, struct slice id) {
    for (uint32_t i = 0; i + 6 <= window.length; i++) {
        if (memcmp(window.at + i, "testId", 6) != 0)
            continue;
        uint32_t at = i + 6;
        while (at < window.length && (window.at[at] == ' ' || window.at[at] == '\t'))
            at++;
        if (at >= window.length || window.at[at] != '=')
            continue;
        at++;
        while (at < window.length && (window.at[at] == ' ' || window.at[at] == '\t'))
            at++;
        if (at >= window.length || window.at[at] != '"')
            continue;
        at++;
        if (at + id.length > window.length || memcmp(window.at + at, id.at, id.length) != 0)
            continue;
        if (at + id.length < window.length && window.at[at + id.length] == '"')
            return true;
    }
    return false;
}

static struct json selection_identity(struct session_hosts *hosts, const struct json *found,
                                      struct slice *error) {
    const struct json *node = json_get(found, TEXT("node"));
    const struct json *file = json_get(found, TEXT("file"));
    const struct json *site = json_get(found, TEXT("site"));
    const struct json *source = site && site->kind == JSON_OBJECT ? json_get(site, TEXT("source")) : nullptr;
    const struct json *keys = node && node->kind == JSON_OBJECT ? json_get(node, TEXT("keys")) : nullptr;
    if (!found || found->kind != JSON_OBJECT || !node || node->kind != JSON_OBJECT
        || !file || file->kind != JSON_STRING || !source || source->kind != JSON_OBJECT
        || !keys || keys->kind != JSON_ARRAY) {
        *error = TEXT("the host supplied no authored identity; reopen the host and select again");
        return json_null();
    }
    uint64_t start = 0, end = 0;
    if (!json_is_u64(json_get(source, TEXT("start")), &start)
        || !json_is_u64(json_get(source, TEXT("end")), &end)) {
        *error = TEXT("the host supplied no authored identity; reopen the host and select again");
        return json_null();
    }
    struct slice text = {}, revision = {};
    if (!selection_file_text(hosts, file->string, &text, &revision)) {
        *error = TEXT("the declaration's source is absent; reopen the app");
        return json_null();
    }
    const struct json *test_id = json_get(node, TEXT("test_id"));
    struct json anchor = json_null();
    if (test_id && test_id->kind == JSON_STRING && start <= end && end <= text.length) {
        struct slice window = {text.at + start, (uint32_t)(end - start)};
        uint32_t kind_end = 0;
        while (kind_end < window.length && window.at[kind_end] != ' '
               && window.at[kind_end] != '\t' && window.at[kind_end] != '\n'
               && window.at[kind_end] != '(')
            kind_end++;
        if (kind_end && kind_end < window.length && test_id_attr_in(window, test_id->string))
            anchor = JSON_LIST(json_text(test_id->string),
                               json_text((struct slice){window.at, kind_end}));
    }
    struct json identity = OBJECT({TEXT("place"), place_json(file->string, start, end)},
                                  {TEXT("revision"), json_text(revision)},
                                  {TEXT("keys"), json_clone(*keys)},
                                  {TEXT("anchor"), anchor});
    const struct json *node_number = json_get(node, TEXT("node"));
    const struct json *node_test = json_get(node, TEXT("test_id"));
    if (node_number)
        json_set(&identity, TEXT("node"), json_clone(*node_number));
    if (node_test && node_test->kind == JSON_STRING)
        json_set(&identity, TEXT("test_id"), json_clone(*node_test));
    return identity;
}

static void debug_identity(struct builder *out, const struct json *identity) {
    struct json place = json_member(identity, TEXT("place"));
    struct slice file = json_member(&place, TEXT("file")).string;
    struct json start = json_member(&place, TEXT("start"));
    struct json end = json_member(&place, TEXT("end"));
    put(out, TEXT("Identity { place: Place { file: "));
    debug_json_string(out, &(struct json){.kind = JSON_STRING, .string = file});
    put_format(out, ", start: {}, end: {} }}", start.whole, end.whole);
    put(out, TEXT(", revision: "));
    debug_json_string(out, json_get(identity, TEXT("revision")));
    put(out, TEXT(", keys: ["));
    const struct json *keys = json_get(identity, TEXT("keys"));
    if (keys && keys->kind == JSON_ARRAY)
        for (uint32_t i = 0; i < keys->array.count; i++) {
            if (i)
                put(out, TEXT(", "));
            debug_json_string(out, &keys->array.at[i]);
        }
    put(out, TEXT("], anchor: "));
    const struct json *anchor = json_get(identity, TEXT("anchor"));
    if (anchor && anchor->kind == JSON_ARRAY && anchor->array.count == 2) {
        put(out, TEXT("Some(("));
        debug_json_string(out, &anchor->array.at[0]);
        put(out, TEXT(", "));
        debug_json_string(out, &anchor->array.at[1]);
        put(out, TEXT("))"));
    } else {
        put(out, TEXT("None"));
    }
    const struct json *use_id = json_get(identity, TEXT("use_id"));
    if (use_id && use_id->kind == JSON_UNSIGNED)
        put_format(out, ", use_id: {}", use_id->whole);
    put(out, TEXT(" }"));
}

static struct json resolved_place(struct session_hosts *hosts, const struct json *identity) {
    const struct json *place = json_get(identity, TEXT("place"));
    const struct json *file = place ? json_get(place, TEXT("file")) : nullptr;
    const struct json *revision = json_get(identity, TEXT("revision"));
    if (!place || !file || file->kind != JSON_STRING)
        return OBJECT({TEXT("Err"),
                       OBJECT({TEXT("reason"), json_text(TEXT("selection.stale"))},
                              {TEXT("file"), json_text(TEXT(""))},
                              {TEXT("from_revision"), json_text(TEXT("missing"))},
                              {TEXT("to_revision"), json_text(TEXT("missing"))})});
    struct slice text = {}, current = {};
    selection_file_text(hosts, file->string, &text, &current);
    if (revision && revision->kind == JSON_STRING && slice_equal(current, revision->string))
        return OBJECT({TEXT("Ok"),
                       OBJECT({TEXT("place"), json_clone(*place)})});
    return OBJECT({TEXT("Err"),
                   OBJECT({TEXT("reason"), json_text(TEXT("selection.stale"))},
                          {TEXT("file"), json_clone(*file)},
                          {TEXT("from_revision"),
                           revision && revision->kind == JSON_STRING ? *revision
                                                                    : json_text(TEXT("missing"))},
                          {TEXT("to_revision"), json_text(current.length ? current : TEXT("missing"))})});
}

bool hosts_selection(struct session_hosts *hosts, struct slice host, const struct json *query,
                     struct json *answer, struct session_refused *refused) {
    bool is_current = query && query->kind == JSON_STRING && slice_is(query->string, "current");
    bool is_deselect = query && query->kind == JSON_STRING && slice_is(query->string, "deselect");
    const struct json *select_target = nullptr;
    if (query && query->kind == JSON_OBJECT && query->object.count == 1
        && slice_is(query->object.at[0].key, "select")
        && query->object.at[0].value.kind == JSON_OBJECT)
        select_target = &query->object.at[0].value;
    if (!is_current && !is_deselect && !select_target) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                            .message = TEXT("invalid selection query")};
        return false;
    }
    struct session_host *held = find_host(hosts, host);
    if (!held) {
        if (is_current) {
            *answer = OBJECT({TEXT("Ok"), selection_absent(TEXT("unselected"))});
            return true;
        }
        *refused = (struct session_refused){
            .refused = true,
            .code = TEXT("busy"),
            .message = format("open `{}` before selecting a node", host)};
        return false;
    }
    struct json current_identity = json_null();
    bool has_current = false;
    if (held->selections.count && held->selections.at[held->selections.count - 1].has_identity) {
        current_identity = held->selections.at[held->selections.count - 1].identity;
        has_current = true;
    }
    struct json selection = selection_absent(TEXT("unselected"));
    bool has_result = true;
    bool has_identity = false;
    struct json identity = json_null();
    bool send_select = false;
    struct json candidate = json_object();
    if (select_target) {
        json_set(&candidate, TEXT("target"), json_clone(*select_target));
        send_select = true;
    } else if (is_current && has_current) {
        struct json site = json_object();
        json_set(&site, TEXT("keys"), current_identity.kind == JSON_OBJECT
                                         ? json_member(&current_identity, TEXT("keys"))
                                         : json_array((struct json_list){}));
        struct json here = resolved_place(hosts, &current_identity);
        json_set(&site, TEXT("here"), here);
        json_set(&site, TEXT("launched"), here);
        json_set(&candidate, TEXT("site"), site);
        send_select = true;
    }
    if (send_select) {
        struct json select_answer = {};
        struct slice error = {};
        if (!session_web_select(held, &candidate, &select_answer, &error)) {
            *answer = OBJECT({TEXT("Err"), json_text(error)});
            return true;
        }
        const struct json *ok = answer_ok(&select_answer);
        if (!ok) {
            const struct json *err = answer_err(&select_answer);
            struct json message_value = err && err->kind == JSON_OBJECT
                                            ? json_member(err, TEXT("message")) : json_null();
            struct slice message = message_value.kind == JSON_STRING
                                       ? message_value.string : TEXT("selection refused");
            *answer = OBJECT({TEXT("Err"), json_text(message)});
            return true;
        }
        const struct json *read = ok->kind == JSON_OBJECT ? json_get(ok, TEXT("selection_read")) : nullptr;
        const struct json *stale = ok->kind == JSON_OBJECT ? json_get(ok, TEXT("selection_stale")) : nullptr;
        if (stale && stale->kind == JSON_OBJECT) {
            selection = json_clone(*stale);
        } else if (read && read->kind == JSON_OBJECT) {
            const struct json *found = json_get(read, TEXT("Ok"));
            const struct json *absence = json_get(read, TEXT("Err"));
            if (found && found->kind == JSON_OBJECT) {
                struct slice identity_error = {};
                identity = selection_identity(hosts, found, &identity_error);
                if (!identity.kind || identity.kind == JSON_NULL) {
                    *answer = OBJECT({TEXT("Err"), json_text(identity_error)});
                    return true;
                }
                has_identity = true;
                const struct json *found_place = json_get(found, TEXT("place"));
                (void)found_place;
                const struct json *node = json_get(found, TEXT("node"));
                const struct json *file = json_get(found, TEXT("file"));
                const struct json *site = json_get(found, TEXT("site"));
                const struct json *source = site && site->kind == JSON_OBJECT
                                                ? json_get(site, TEXT("source")) : nullptr;
                const struct json *source_revision = json_get(found, TEXT("source_revision"));
                uint64_t start = 0, end = 0;
                json_is_u64(source ? json_get(source, TEXT("start")) : nullptr, &start);
                json_is_u64(source ? json_get(source, TEXT("end")) : nullptr, &end);
                const struct json *at = json_get(&select_answer, TEXT("at"));
                uint64_t presented = 0;
                json_is_u64(at ? json_get(at, TEXT("presented")) : nullptr, &presented);
                selection = OBJECT(
                    {TEXT("node"), node ? json_clone(*node) : json_object()},
                    {TEXT("place"), place_json(file && file->kind == JSON_STRING ? file->string
                                                                                 : (struct slice){},
                                               start, end)},
                    {TEXT("source_revision"),
                     source_revision && source_revision->kind == JSON_STRING
                         ? json_text(source_revision->string)
                         : json_text(held->source_revision)},
                    {TEXT("presented_revision"), json_u64(presented)});
            } else if (absence && absence->kind == JSON_STRING) {
                selection = selection_absent(absence->string);
            } else {
                selection = selection_absent(TEXT("not_mounted"));
            }
        } else {
            *answer = OBJECT({TEXT("Err"),
                              json_text(format("selection received {}; reopen the host",
                                               json_print(*ok)))});
            return true;
        }
        if (select_target && has_result) {
            /* A mounted selection must supply an identity; it was built above. */
        }
    }
    bool change = false;
    bool change_has_identity = false;
    struct json change_identity = json_null();
    if (select_target) {
        if (has_identity && (!has_current || !json_equal(current_identity, identity))) {
            change = true;
            change_has_identity = true;
            change_identity = identity;
        }
    } else if (is_deselect && has_current) {
        change = true;
        change_has_identity = false;
        change_identity = json_null();
    }
    if (change) {
        struct json frame = {};
        struct slice error = {};
        if (!session_web_position(held, true, &frame, &error)) {
            *answer = OBJECT({TEXT("Err"), json_text(error)});
            return true;
        }
        const struct json *at = json_get(&frame, TEXT("at"));
        const struct json *applied = at ? json_get(at, TEXT("applied")) : nullptr;
        const struct json *presented = at ? json_get(at, TEXT("presented")) : nullptr;
        uint64_t value = 0;
        if (applied && json_is_u64(applied, &value))
            held->at_applied = value;
        if (presented && json_is_u64(presented, &value))
            held->at_presented = value;
        const struct json *work = json_get(&frame, TEXT("work"));
        remember_work(held, work);
        const struct json *url = json_get(&frame, TEXT("url"));
        PUSH(&held->reacheds, ((struct session_reached){
                                  .url = url && url->kind == JSON_STRING ? url->string : (struct slice){},
                                  .work = work && work->kind == JSON_ARRAY ? *work : json_array((struct json_list){})}));
        struct builder debug = {};
        put(&debug, TEXT("selection "));
        if (change_has_identity) {
            put(&debug, TEXT("Some("));
            debug_identity(&debug, &change_identity);
            put(&debug, TEXT(")"));
        } else {
            put(&debug, TEXT("None"));
        }
        struct session_sent sent = {.kind = SENT_SELECTION,
                                    .debug = built(&debug),
                                    .has_selection = change_has_identity,
                                    .selection = change_has_identity ? change_identity : json_null()};
        publish_sent(held, sent, held->reacheds.count - 1);
        PUSH(&held->selections,
             ((struct session_selection_record){.after = held->journal.count,
                                                .has_identity = change_has_identity,
                                                .identity = change_has_identity
                                                                ? change_identity
                                                                : json_null()}));
    }
    *answer = OBJECT({TEXT("Ok"), selection});
    return true;
}
