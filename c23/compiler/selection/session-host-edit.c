// session/src/hosts/undo.rs and the host edit paths of hosts.rs
#include "session-host-internal.h"
#include "session-web.h"
#include "cli-op.h"
#include "../base/file.h"
#include "../diag/diag.h"

static struct json host_error_answer(struct session_host *host, const struct json *diagnostic) {
    struct json at = OBJECT({TEXT("applied"), json_u64(host ? host->at_applied : 0)},
                            {TEXT("presented"), json_u64(host ? host->at_presented : 0)});
    return OBJECT({TEXT("at"), at},
                  {TEXT("result"), OBJECT({TEXT("Err"), json_clone(*diagnostic)})});
}

static struct json host_diag(struct slice idname, struct json diagnostic) {
    (void)idname;
    return diagnostic;
}

static void splice_between(struct slice before, struct slice after, uint32_t *start,
                           struct slice *was, struct slice *written) {
    uint32_t left = 0;
    uint32_t limit = before.length < after.length ? before.length : after.length;
    while (left < limit && before.at[left] == after.at[left])
        left++;
    uint32_t right_b = before.length, right_a = after.length;
    while (right_b > left && right_a > left
           && before.at[right_b - 1] == after.at[right_a - 1]) {
        right_b--;
        right_a--;
    }
    *start = left;
    *was = slice_range(before, left, right_b);
    *written = slice_range(after, left, right_a);
}

static struct json state_error_answer(struct session_host *host, const struct id *id,
                                      struct slice message, bool lost, struct slice fix_title,
                                      struct slice_list argv) {
    struct json diagnostic = cli_diagnostic_new(id, message);
    if (lost)
        json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
    if (argv.count)
        cli_diagnostic_add_fix(&diagnostic,
                               cli_fix_command(fix_title, APPLICABILITY_NONE, argv));
    return host_error_answer(host, &diagnostic);
}

static struct json nothing_to_undo(struct session_host *host, struct slice name) {
    struct json diagnostic =
        cli_diagnostic_new(&SESSION_NOTHING_TO_UNDO,
                           format("This session has no accepted source edit to undo on `{}`.", name));
    json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
    return host_error_answer(host, &diagnostic);
}

static struct json source_moved(struct session_host *host, struct slice file, struct slice edit) {
    struct json diagnostic =
        cli_diagnostic_new(&SESSION_SOURCE_MOVED,
                           format("{} changed after {}; re-read or revert it before undoing.", file,
                                  edit));
    json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
    struct slice_list argv = {.at = (struct slice[]){TEXT("exact"), TEXT("explain"),
                                                      TEXT("session.source-moved")},
                              .count = 3, .room = 3};
    cli_diagnostic_add_fix(&diagnostic,
                           cli_fix_command(TEXT("Re-read the source or revert the intervening change"),
                                           APPLICABILITY_NONE, argv));
    return host_error_answer(host, &diagnostic);
}

static bool publish_edit_journal(struct session_hosts *hosts, struct session_host *host,
                                 struct session_sent sent, struct slice *error) {
    struct session_reached reached = {};
    if (!host_reached(hosts, host, &reached, error))
        return false;
    PUSH(&host->reacheds, reached);
    publish_sent(host, sent, host->reacheds.count - 1);
    return true;
}

static struct json edited_payload(struct web_edit_result *res, struct slice id,
                                  struct json place, bool has_place, struct slice undid,
                                  bool has_undid) {
    struct json edited = OBJECT({TEXT("diff"), res->diff},
                                {TEXT("design"), json_text(res->design)},
                                {TEXT("host"), res->answer},
                                {TEXT("edit"), json_text(id)});
    if (has_place)
        json_set(&edited, TEXT("place"), place);
    if (has_undid)
        json_set(&edited, TEXT("undid"), json_text(undid));
    return OBJECT({TEXT("edited"), edited});
}

bool hosts_edit_token(struct session_hosts *hosts, struct slice host, const struct json *record,
                      struct json *answer, struct session_refused *refused) {
    struct session_host *held = nullptr;
    if (!hosts_get(hosts, host, &held, refused))
        return false;
    hosts->sent++;
    if (held->live) {
        struct json diagnostic =
            cli_diagnostic_new(&SESSION_REFUSED,
                               format("Live time disables `set-token`. First close {} and open without --live.",
                                      held->live_name));
        *answer = OBJECT({TEXT("host"), host_error_answer(held, &diagnostic)});
        return true;
    }
    struct slice before_text = session_web_design_text(held);
    struct web_edit_result result = {};
    struct slice transport_error = {};
    if (!session_web_edit_token(held, record, &result, &transport_error)) {
        struct json diagnostic = cli_diagnostic_new(&CLI_INTERNAL, transport_error);
        cli_diagnostic_add_fix(&diagnostic,
                               cli_fix_command(TEXT("Read this operation"), APPLICABILITY_NONE,
                                               (struct slice_list){
                                                   .at = (struct slice[]){TEXT("exact"), TEXT("help"), TEXT("reopen")},
                                                   .count = 3, .room = 3}));
        *answer = OBJECT({TEXT("host"), host_error_answer(held, &diagnostic)});
        return true;
    }
    if (!result.edited) {
        *answer = OBJECT({TEXT("host"), result.answer});
        return true;
    }
    struct slice after_text = session_web_design_text(held);
    struct slice file = session_web_design_file(held);
    uint32_t start = 0;
    struct slice was = {}, written = {};
    splice_between(before_text, after_text, &start, &was, &written);
    const struct json *ok = answer_ok(&result.answer);
    const struct json *token_set = ok && ok->kind == JSON_OBJECT
                                       ? json_get(ok, TEXT("token_set")) : nullptr;
    struct slice applied = token_set && token_set->kind == JSON_STRING
                               ? token_set->string : TEXT("kept");
    uint64_t serial = ++hosts->edit_serial;
    struct slice edit_id = format("host-{}", serial);
    struct slice record_text = record_debug(record);
    struct session_sent sent = {.kind = SENT_RECORD, .record = json_clone(*record),
                                .debug = record_text};
    if (slice_is(applied, "reopen")) {
        sent.kind = SENT_REOPENED_TOKEN;
        sent.position = held->released.count;
        struct slice inner = record_text.length > 9 ? slice_range(record_text, 7, record_text.length - 1)
                                                    : record_text;
        sent.debug = format("reopen {}", inner);
    }
    struct slice journal_error = {};
    if (!publish_edit_journal(hosts, held, sent, &journal_error)) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                            .message = journal_error};
        return false;
    }
    int last_index = held->edits.count ? (int)held->edits.count - 1 : -1;
    int previous = last_index >= 0 ? held->edits.at[last_index].head : -1;
    PUSH(&held->edits, ((struct session_edit){
                           .point = held->journal.count,
                           .id = edit_id,
                           .file = file,
                           .before_text = before_text,
                           .after_text = after_text,
                           .was = was,
                           .written = written,
                           .start = start,
                           .barrier = false,
                           .head = (int)(held->edits.count),
                           .previous = previous,
                           .undid = -1,
                           .record = json_clone(*record),
                       }));
    *answer = edited_payload(&result, edit_id, json_null(), false, (struct slice){}, false);
    return true;
}

bool hosts_undo(struct session_hosts *hosts, struct slice host, struct slice expect,
                struct json *answer, struct session_refused *refused) {
    struct slice base = carrier_of(host);
    if (!slice_is(base, "web")) {
        struct json diagnostic = cli_diagnostic_new(&CLI_HOST_UNSUPPORTED,
                                                    format("`undo` does not run on `{}`", host));
        json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
        json_set(&diagnostic, TEXT("host_fact"),
                 OBJECT({TEXT("host"), json_text(host)},
                        {TEXT("fact"), json_text(format("`undo` is not done on `{}`", host))}));
        struct slice_list argv = {.at = (struct slice[]){TEXT("exact"), TEXT("help"), TEXT("undo")},
                                  .count = 3, .room = 3};
        cli_diagnostic_add_fix(&diagnostic,
                               cli_fix_command(TEXT("See where `undo` runs"), APPLICABILITY_NONE,
                                               argv));
        struct json at = OBJECT({TEXT("applied"), json_u64(0)}, {TEXT("presented"), json_u64(0)});
        *answer = OBJECT({TEXT("host"),
                          OBJECT({TEXT("at"), at},
                                 {TEXT("result"), OBJECT({TEXT("Err"), diagnostic})})});
        return true;
    }
    struct session_host *held = find_host(hosts, host);
    if (!held) {
        *answer = OBJECT({TEXT("host"), nothing_to_undo(nullptr, host)});
        return true;
    }
    if (held->live) {
        struct json diagnostic =
            cli_diagnostic_new(&SESSION_REFUSED,
                               format("Live time disables `undo`. First close {} and open without --live.",
                                      held->live_name));
        *answer = OBJECT({TEXT("host"), host_error_answer(held, &diagnostic)});
        return true;
    }
    int index = held->edits.count ? held->edits.at[held->edits.count - 1].head : -1;
    if (index < 0 || (uint32_t)index >= held->edits.count) {
        *answer = OBJECT({TEXT("host"), nothing_to_undo(held, host)});
        return true;
    }
    struct session_edit *accepted = &held->edits.at[index];
    if (accepted->barrier) {
        struct json diagnostic = cli_diagnostic_new(
            &SESSION_NOTHING_TO_UNDO,
            format("The last edit cannot be taken back on `{}` because its design file is outside the app's named sources. Revert that edit in source.",
                   host));
        json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
        struct slice_list argv = {.at = (struct slice[]){TEXT("exact"), TEXT("explain"),
                                                          TEXT("session.nothing-to-undo")},
                                  .count = 3, .room = 3};
        cli_diagnostic_add_fix(&diagnostic,
                               cli_fix_command(TEXT("Read the undo rules"), APPLICABILITY_NONE, argv));
        *answer = OBJECT({TEXT("host"), host_error_answer(held, &diagnostic)});
        return true;
    }
    uint32_t end = accepted->start + (uint32_t)accepted->written.length;
    if (expect.length && !slice_equal(expect, accepted->id)) {
        struct json diagnostic = cli_diagnostic_new(
            &SESSION_EXPECTATION,
            format("The next edit is {} at {}:{}..{}. Retry with that edit id.", accepted->id,
                   accepted->file, accepted->start, end));
        json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
        struct slice_list argv = {.at = (struct slice[]){TEXT("exact"), TEXT("undo"), host,
                                                          TEXT("--expect"), accepted->id},
                                  .count = 5, .room = 5};
        cli_diagnostic_add_fix(&diagnostic,
                               cli_fix_command(TEXT("Undo this edit"), APPLICABILITY_NONE, argv));
        *answer = OBJECT({TEXT("host"), host_error_answer(held, &diagnostic)});
        return true;
    }
    struct slice current = session_web_design_text(held);
    if (!slice_equal(current, accepted->after_text)) {
        *answer = OBJECT({TEXT("host"),
                          source_moved(held, accepted->file, accepted->id)});
        return true;
    }
    struct slice reverted = accepted->before_text;
    struct json record_copy = accepted->record;
    struct web_edit_result result = {};
    struct slice transport_error = {};
    if (!session_web_undo_token(held, &record_copy, reverted, &result, &transport_error)) {
        struct json diagnostic = cli_diagnostic_new(&CLI_INTERNAL, transport_error);
        *answer = OBJECT({TEXT("host"), host_error_answer(held, &diagnostic)});
        return true;
    }
    if (!result.edited) {
        *answer = OBJECT({TEXT("host"), result.answer});
        return true;
    }
    uint32_t undid_serial_index = (uint32_t)held->edits.count;
    struct slice record_text = record_debug(&record_copy);
    struct slice inner = record_text.length > 9 ? slice_range(record_text, 7, record_text.length - 1)
                                                : record_text;
    struct session_sent sent = {.kind = SENT_INVERSE,
                                .record = json_clone(record_copy),
                                .position = undid_serial_index,
                                .debug = format("Inverse({}, {})", inner,
                                                (uint64_t)undid_serial_index)};
    struct slice journal_error = {};
    if (!publish_edit_journal(hosts, held, sent, &journal_error)) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                            .message = journal_error};
        return false;
    }
    uint64_t serial = ++hosts->edit_serial;
    struct slice edit_id = format("host-{}", serial);
    int last_index = held->edits.count ? (int)held->edits.count - 1 : -1;
    int previous = last_index >= 0 ? held->edits.at[last_index].head : -1;
    uint32_t start = 0;
    struct slice was = {}, written = {};
    splice_between(accepted->after_text, reverted, &start, &was, &written);
    struct session_edit undo_edit = {
        .point = held->journal.count,
        .id = edit_id,
        .file = accepted->file,
        .before_text = accepted->after_text,
        .after_text = reverted,
        .was = was,
        .written = written,
        .start = start,
        .barrier = false,
        .head = accepted->previous,
        .previous = previous,
        .undid = index,
        .record = json_clone(record_copy),
    };
    struct json place = OBJECT({TEXT("file"), json_text(accepted->file)},
                               {TEXT("start"), json_u64(accepted->start)},
                               {TEXT("end"), json_u64(end)},
                               {TEXT("was"), json_text(accepted->written)});
    struct slice undid = accepted->id;
    /* Append after copying fields out of the accepted entry. */
    PUSH(&held->edits, undo_edit);
    *answer = edited_payload(&result, edit_id, place, true, undid, true);
    return true;
}
