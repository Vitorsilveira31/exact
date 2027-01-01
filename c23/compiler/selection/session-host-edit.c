// session/src/hosts/undo.rs and the host edit paths of hosts.rs
#include "session-host-internal.h"
#include "session-web.h"
#include "cli-op.h"
#include "../base/file.h"
#include "../diag/diag.h"

static void shift_selection(struct session_hosts *hosts, struct session_host *held,
                            struct slice file, struct slice before, struct slice after,
                            uint32_t start, uint32_t end);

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
    struct slice current = {};
    struct file_error read_io = {};
    if (!file_read_text(path_join(hosts->app, accepted->file), &current, &read_io)
        || !slice_equal(current, accepted->after_text)) {
        *answer = OBJECT({TEXT("host"),
                          source_moved(held, accepted->file, accepted->id)});
        return true;
    }
    struct slice reverted = accepted->before_text;
    struct json record_copy = accepted->record;
    struct web_edit_result result = {};
    struct slice transport_error = {};
    if (!session_web_undo_file(held, &record_copy, accepted->file, reverted, &result,
                               &transport_error)) {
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
    shift_selection(hosts, held, accepted->file, accepted->after_text, reverted,
                    accepted->start, end);
    /* Append after copying fields out of the accepted entry. */
    PUSH(&held->edits, undo_edit);
    *answer = edited_payload(&result, edit_id, place, true, undid, true);
    return true;
}


struct style_edit_location {
    bool found;
    bool remove;
    bool bound;
    struct slice bound_value;
    uint32_t start;
    uint32_t end;
    struct slice was;
    struct slice written;
    struct slice after_text;
    struct slice message;
};

static bool style_ident_char(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')
           || c == '_' || c == '-' || c == '.';
}

static bool is_number_literal(struct slice value) {
    if (!value.length)
        return false;
    uint32_t at = 0;
    if (value.at[at] == '-' || value.at[at] == '+')
        at++;
    if (at >= value.length)
        return false;
    bool digit = false;
    while (at < value.length && value.at[at] >= '0' && value.at[at] <= '9') {
        at++;
        digit = true;
    }
    if (at < value.length && value.at[at] == '.') {
        at++;
        while (at < value.length && value.at[at] >= '0' && value.at[at] <= '9') {
            at++;
            digit = true;
        }
    }
    return digit && at == value.length;
}

static struct slice quote_style_value(struct slice value) {
    if (is_number_literal(value) || slice_is(value, "true") || slice_is(value, "false"))
        return value;
    struct builder out = {};
    put_byte(&out, '"');
    for (uint32_t i = 0; i < value.length; i++) {
        if (value.at[i] == '"' || value.at[i] == '\\')
            put_byte(&out, '\\');
        put_byte(&out, value.at[i]);
    }
    put_byte(&out, '"');
    return built(&out);
}

static struct style_edit_location locate_style_on_line(struct slice source, uint32_t line_start,
                                                     uint32_t line_end, struct slice test_id,
                                                     struct slice property, struct slice value,
                                                     bool remove) {
    struct style_edit_location out = {};
    uint32_t at = 0;
    bool in_string = false, in_backtick = false;
    uint32_t prop_start = NONE, prop_quote_start = NONE, prop_quote_end = NONE;
    // Find an authored property attribute on this element line outside strings.
    at = line_start;
    in_string = false;
    in_backtick = false;
    while (at < line_end) {
        char c = source.at[at];
        if (in_string) {
            if (c == '\\' && at + 1 < line_end) {
                at += 2;
                continue;
            }
            if (c == '"')
                in_string = false;
            at++;
            continue;
        }
        if (c == '"') {
            in_string = true;
            at++;
            continue;
        }
        if (c == '`') {
            in_backtick = !in_backtick;
            at++;
            continue;
        }
        if (!in_backtick
            && (at == line_start || source.at[at - 1] == ' ' || source.at[at - 1] == '\t')
            && at + property.length <= line_end
            && memcmp(source.at + at, property.at, property.length) == 0
            && (at + property.length == line_end
                || !style_ident_char(source.at[at + property.length]))) {
            uint32_t p = at + property.length;
            while (p < line_end && (source.at[p] == ' ' || source.at[p] == '\t'))
                p++;
            if (p < line_end && source.at[p] == '=') {
                p++;
                while (p < line_end && (source.at[p] == ' ' || source.at[p] == '\t'))
                    p++;
                if (p < line_end && source.at[p] == '"') {
                    uint32_t value_end = p + 1;
                    while (value_end < line_end && source.at[value_end] != '"')
                        value_end++;
                    prop_start = at;
                    prop_quote_start = p;
                    prop_quote_end = value_end < line_end ? value_end + 1 : value_end;
                    out.bound_value = slice_range(source, p + 1, value_end);
                    bool has_dot = false;
                    for (uint32_t k = 0; k < out.bound_value.length; k++)
                        if (out.bound_value.at[k] == '.')
                            has_dot = true;
                    out.bound = has_dot && out.bound_value.length
                                && out.bound_value.at[0] != '#'
                                && !(out.bound_value.at[0] >= '0' && out.bound_value.at[0] <= '9');
                    break;
                }
            }
        }
        at++;
    }
    if (out.bound) {
        out.found = false;
        out.message = format("`{}` binds `{}` to \"{}\". Edit its source expression or use set-token on its declaration.",
                             test_id, property, out.bound_value);
        return out;
    }
    if (remove) {
        if (prop_start == NONE) {
            out.message = format("`{}` does not author `{}`. Inspect its style origin or remove a property it writes.",
                                 test_id, property);
            return out;
        }
        uint32_t start = prop_start;
        while (start > line_start && (source.at[start - 1] == ' ' || source.at[start - 1] == '\t'))
            start--;
        struct slice suffix = slice_from(source, prop_quote_end);
        out.after_text = format("{}{}", slice_range(source, 0, start), suffix);
        out.start = start;
        out.end = prop_quote_end;
        out.was = slice_range(source, start, prop_quote_end);
        out.written = (struct slice){};
        out.remove = true;
        out.found = true;
        return out;
    }
    if (prop_start != NONE) {
        struct slice rendered = format("\"{}\"", value);
        struct builder edit_builder = {};
        put(&edit_builder, slice_range(source, 0, prop_quote_start));
        put(&edit_builder, rendered);
        put(&edit_builder, slice_from(source, prop_quote_end));
        out.after_text = built(&edit_builder);
        out.start = prop_quote_start;
        out.end = prop_quote_end;
        out.was = slice_range(source, prop_quote_start, prop_quote_end);
        uint32_t end_after = out.after_text.length - (source.length - prop_quote_end);
        out.written = slice_range(out.after_text, prop_quote_start, end_after);
        out.found = true;
        return out;
    }
    uint32_t insert = line_end;
    while (insert > line_start && (source.at[insert - 1] == ' ' || source.at[insert - 1] == '\t'))
        insert--;
    if (insert > line_start && source.at[insert - 1] == ':')
        insert--;
    struct slice rendered = quote_style_value(value);
    struct builder edit_builder = {};
    put(&edit_builder, slice_range(source, 0, insert));
    put_byte(&edit_builder, ' ');
    put(&edit_builder, property);
    put_byte(&edit_builder, '=');
    put(&edit_builder, rendered);
    put(&edit_builder, slice_from(source, insert));
    out.after_text = built(&edit_builder);
    out.start = insert;
    out.end = insert;
    out.was = (struct slice){};
    uint32_t end_after = out.after_text.length - (source.length - insert);
    out.written = slice_range(out.after_text, insert, end_after);
    out.found = true;
    return out;
}

static struct style_edit_location locate_style_edit(struct slice source, struct slice test_id,
                                                    struct slice property, struct slice value,
                                                    bool remove) {
    struct style_edit_location out = {};
    uint32_t at = 0, line_start = 0;
    bool in_string = false, in_backtick = false;
    uint32_t test_line_start = 0;
    int test_count = 0;
    while (at < source.length) {
        char c = source.at[at];
        if (c == '\n') {
            line_start = at + 1;
            in_string = false;
            in_backtick = false;
            at++;
            continue;
        }
        if (in_string) {
            if (c == '\\' && at + 1 < source.length) {
                at += 2;
                continue;
            }
            if (c == '"')
                in_string = false;
            at++;
            continue;
        }
        if (in_backtick) {
            if (c == '`')
                in_backtick = false;
            at++;
            continue;
        }
        if (c == '"') {
            in_string = true;
            at++;
            continue;
        }
        if (c == '`') {
            in_backtick = true;
            at++;
            continue;
        }
        if (c == '/' && at + 1 < source.length && source.at[at + 1] == '/') {
            while (at < source.length && source.at[at] != '\n')
                at++;
            continue;
        }
        if ((at == line_start || source.at[at - 1] == ' ' || source.at[at - 1] == '\t')
            && at + 6 <= source.length && memcmp(source.at + at, "testId", 6) == 0
            && (at + 6 == source.length || !style_ident_char(source.at[at + 6]))) {
            uint32_t p = at + 6;
            while (p < source.length && (source.at[p] == ' ' || source.at[p] == '\t'))
                p++;
            if (p < source.length && source.at[p] == '=') {
                p++;
                while (p < source.length && (source.at[p] == ' ' || source.at[p] == '\t'))
                    p++;
                if (p < source.length && source.at[p] == '"') {
                    uint32_t value_start = p + 1, value_end = value_start;
                    while (value_end < source.length && source.at[value_end] != '"')
                        value_end++;
                    if (value_end < source.length
                        && slice_equal(slice_range(source, value_start, value_end), test_id)) {
                        test_line_start = line_start;
                        test_count++;
                    }
                    at = value_end < source.length ? value_end + 1 : value_end;
                    continue;
                }
            }
        }
        at++;
    }
    if (test_count != 1) {
        if (test_count)
            out.message = format("testId \"{}\" is ambiguous; use a literal written by one element, or select the node and omit the target.",
                                 test_id);
        else
            out.message = format("no element of the app's source writes testId \"{}\"; give a literal test id, or select the node and omit the target",
                                 test_id);
        return out;
    }
    uint32_t line_end = test_line_start;
    while (line_end < source.length && source.at[line_end] != '\n')
        line_end++;
    return locate_style_on_line(source, test_line_start, line_end, test_id, property, value,
                                remove);
}

static bool selected_style_location(struct session_hosts *hosts, struct session_host *held,
                                    struct json *identity_out, struct slice *file_out,
                                    uint32_t *place_start, uint32_t *place_end,
                                    struct slice *label_out, struct slice *source_out,
                                    struct session_refused *refused, struct json *answer) {
    if (!held->selections.count || !held->selections.at[held->selections.count - 1].has_identity)
        return false;
    struct json identity = held->selections.at[held->selections.count - 1].identity;
    const struct json *place = json_get(&identity, TEXT("place"));
    const struct json *file = place ? json_get(place, TEXT("file")) : nullptr;
    uint64_t start = 0, end = 0;
    if (!place || !file || file->kind != JSON_STRING
        || !json_is_u64(json_get(place, TEXT("start")), &start)
        || !json_is_u64(json_get(place, TEXT("end")), &end))
        return false;
    struct slice source = {};
    struct file_error io = {};
    if (!file_read_text(path_join(hosts->app, file->string), &source, &io)) {
        struct json diagnostic = cli_diagnostic_new(
            &SESSION_NO_SELECTION,
            format("The selected declaration has no source. Run exact select <host> <test id | node n | --point x,y> and retry."));
        json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
        *answer = OBJECT({TEXT("host"), host_error_answer(held, &diagnostic)});
        return false;
    }
    struct slice revision = session_host_revision_of((struct slice){}, source);
    const struct json *identity_revision = json_get(&identity, TEXT("revision"));
    if (identity_revision && identity_revision->kind == JSON_STRING
        && !slice_equal(identity_revision->string, revision)) {
        struct json diagnostic = cli_diagnostic_new(
            &SESSION_REFUSED,
            format("{} changed since the selection was read; reopen the page before editing.",
                   file->string));
        json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
        *answer = OBJECT({TEXT("host"), host_error_answer(held, &diagnostic)});
        return false;
    }
    const struct json *test = json_get(&identity, TEXT("test_id"));
    const struct json *node = json_get(&identity, TEXT("node"));
    if (test && test->kind == JSON_STRING)
        *label_out = test->string;
    else if (node && json_is_u64(node, &(uint64_t){0}))
        *label_out = format("node {}", node->whole);
    else
        *label_out = TEXT("node");
    *identity_out = identity;
    *file_out = file->string;
    *place_start = (uint32_t)start;
    *place_end = (uint32_t)end;
    *source_out = source;
    (void)refused;
    return true;
}

static void shift_selection(struct session_hosts *hosts, struct session_host *held,
                            struct slice file, struct slice before, struct slice after,
                            uint32_t start, uint32_t end) {
    if (!held->selections.count)
        return;
    struct session_selection_record *last = &held->selections.at[held->selections.count - 1];
    if (!last->has_identity || last->identity.kind != JSON_OBJECT)
        return;
    struct json identity = last->identity;
    struct json *place = json_get(&identity, TEXT("place"));
    const struct json *place_file = place ? json_get(place, TEXT("file")) : nullptr;
    const struct json *revision = json_get(&identity, TEXT("revision"));
    struct slice before_revision = session_host_revision_of((struct slice){}, before);
    if (!place_file || place_file->kind != JSON_STRING || !slice_equal(place_file->string, file)
        || !revision || revision->kind != JSON_STRING
        || !slice_equal(revision->string, before_revision))
        return;
    uint64_t place_start = 0, place_end = 0;
    if (!json_is_u64(json_get(place, TEXT("start")), &place_start)
        || !json_is_u64(json_get(place, TEXT("end")), &place_end))
        return;
    int64_t delta = (int64_t)after.length - (int64_t)before.length;
    bool stale = start < end && start <= place_start && place_end <= end;
    struct session_selection_record record = {.after = held->journal.count};
    if (!stale) {
        if (place_start >= end)
            place_start = (uint64_t)((int64_t)place_start + delta);
        if (place_end >= end)
            place_end = (uint64_t)((int64_t)place_end + delta);
        json_set(place, TEXT("start"), json_u64(place_start));
        json_set(place, TEXT("end"), json_u64(place_end));
        json_set(&identity, TEXT("revision"),
                 json_text(session_host_revision_of((struct slice){}, after)));
        record.has_identity = true;
        record.identity = identity;
    }
    (void)hosts;
    PUSH(&held->selections, record);
}

bool hosts_edit_style(struct session_hosts *hosts, struct slice host, struct slice test_id,
                      struct slice property, struct slice value, bool remove,
                      struct json *answer, struct session_refused *refused) {
    struct session_host *held = nullptr;
    if (!hosts_get(hosts, host, &held, refused))
        return false;
    hosts->sent++;
    if (held->live) {
        struct json diagnostic = cli_diagnostic_new(
            &SESSION_REFUSED,
            format("Live time disables `set-style`. First close {} and open without --live.",
                   held->live_name));
        *answer = OBJECT({TEXT("host"), host_error_answer(held, &diagnostic)});
        return true;
    }
    struct slice edit_file = TEXT("app.contract");
    bool by_selection = false;
    struct json selected_place = json_null();
    uint32_t selected_start = 0, selected_end = 0;
    struct slice source = {};
    if (!test_id.length) {
        struct json identity = {};
        struct slice selected_label = {}, selected_file = {};
        if (!selected_style_location(hosts, held, &identity, &selected_file, &selected_start,
                                     &selected_end, &selected_label, &source, refused, answer)) {
            if (answer->kind == JSON_OBJECT && json_get(answer, TEXT("host")))
                return true;
            struct json diagnostic = cli_diagnostic_new(
                &SESSION_NO_SELECTION,
                TEXT("No node is selected. Run exact select <host> <test id | node n | --point x,y> and retry."));
            json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
            struct slice_list argv = {
                .at = (struct slice[]){TEXT("exact"), TEXT("select"), TEXT("<host>"),
                                       TEXT("<test id | node n | --point x,y>")},
                .count = 4, .room = 4};
            cli_diagnostic_add_fix(&diagnostic,
                                   cli_fix_command(TEXT("Select a mounted node"), APPLICABILITY_NONE,
                                                   argv));
            *answer = OBJECT({TEXT("host"), host_error_answer(held, &diagnostic)});
            return true;
        }
        test_id = selected_label;
        edit_file = selected_file;
        by_selection = true;
        selected_place = OBJECT({TEXT("file"), json_text(edit_file)},
                                {TEXT("start"), json_u64(selected_start)},
                                {TEXT("end"), json_u64(selected_end)});
    } else {
        source = session_web_source_text(held);
    }
    struct style_edit_location location = {};
    if (by_selection) {
        uint32_t header_start = selected_start;
        while (header_start > 0 && source.at[header_start - 1] != '\n')
            header_start--;
        bool indented = true;
        for (uint32_t i = header_start; i < selected_start && i < source.length; i++)
            if (source.at[i] != ' ' && source.at[i] != '\t')
                indented = false;
        if (selected_start >= source.length || !indented) {
            location.message = format("The selected range {}:{}..{} has no authored element. Select the mounted node again.",
                                      edit_file, selected_start, selected_end);
        } else {
            uint32_t line_end = selected_start;
            while (line_end < source.length && source.at[line_end] != '\n')
                line_end++;
            location = locate_style_on_line(source, header_start, line_end, test_id, property,
                                            value, remove);
        }
    } else {
        location = locate_style_edit(source, test_id, property, value, remove);
    }
    if (!location.found) {
        bool bound = location.bound_value.length != 0
                     || (location.message.length
                         && (slice_contains(location.message, TEXT(" does not author "))
                             || slice_contains(location.message, TEXT("no element of the app's source writes testId"))
                             || slice_contains(location.message, TEXT("is ambiguous"))
                             || slice_contains(location.message, TEXT("has no authored element"))));
        struct json diagnostic = cli_diagnostic_new(bound ? &SESSION_NO_TARGET : &SESSION_REFUSED,
                                                    location.message);
        if (bound) {
            json_set(&diagnostic, TEXT("lost"), json_text(TEXT("Nothing ran.")));
            struct slice_list argv = {.at = (struct slice[]){TEXT("exact"), TEXT("explain"),
                                                              TEXT("session.no-target")},
                                      .count = 3, .room = 3};
            cli_diagnostic_add_fix(&diagnostic,
                                   cli_fix_command(TEXT("Read the rule for session.no-target"),
                                                   APPLICABILITY_NONE, argv));
        }
        *answer = OBJECT({TEXT("host"), host_error_answer(held, &diagnostic)});
        return true;
    }
    struct json record_body = OBJECT({TEXT("test_id"), json_text(test_id)},
                                     {TEXT("property"), json_text(property)},
                                     {TEXT("value"),
                                      remove ? json_null() : json_text(value)});
    struct json record = OBJECT({TEXT("set_style"), record_body});
    struct web_edit_result result = {};
    struct slice transport_error = {};
    if (!session_web_style_edit(held, record, edit_file, location.after_text, &result,
                                &transport_error)) {
        struct json diagnostic = cli_diagnostic_new(&CLI_INTERNAL, transport_error);
        *answer = OBJECT({TEXT("host"), host_error_answer(held, &diagnostic)});
        return true;
    }
    if (!result.edited) {
        *answer = OBJECT({TEXT("host"), result.answer});
        return true;
    }
    struct slice after_text = {};
    struct file_error after_io = {};
    if (!file_read_text(path_join(hosts->app, edit_file), &after_text, &after_io))
        after_text = source;
    uint64_t serial = ++hosts->edit_serial;
    struct slice edit_id = format("host-{}", serial);
    struct slice record_text = record_debug(&record);
    struct slice inner = record_text.length > 9 ? slice_range(record_text, 7, record_text.length - 1)
                                                : record_text;
    struct builder styled_debug = {};
    put(&styled_debug, TEXT("Styled("));
    put(&styled_debug, inner);
    put(&styled_debug, TEXT(", "));
    debug_json_string(&styled_debug, &(struct json){.kind = JSON_STRING, .string = edit_file});
    put(&styled_debug, TEXT(", "));
    if (by_selection) {
        put(&styled_debug, TEXT("Some(Place { file: "));
        debug_json_string(&styled_debug, json_get(&selected_place, TEXT("file")));
        put_format(&styled_debug, ", start: {}, end: {} }})",
                    json_get(&selected_place, TEXT("start"))->whole,
                    json_get(&selected_place, TEXT("end"))->whole);
    } else {
        put(&styled_debug, TEXT("None"));
    }
    put(&styled_debug, TEXT(")"));
    struct session_sent sent = {.kind = SENT_STYLED, .record = json_clone(record),
                                .file = edit_file,
                                .debug = built(&styled_debug)};
    struct slice journal_error = {};
    if (!publish_edit_journal(hosts, held, sent, &journal_error)) {
        *refused = (struct session_refused){.refused = true, .code = TEXT("malformed"),
                                            .message = journal_error};
        return false;
    }
    shift_selection(hosts, held, edit_file, source, after_text, location.start, location.end);
    int last_index = held->edits.count ? (int)held->edits.count - 1 : -1;
    int previous = last_index >= 0 ? held->edits.at[last_index].head : -1;
    PUSH(&held->edits, ((struct session_edit){
                           .point = held->journal.count,
                           .id = edit_id,
                           .file = edit_file,
                           .before_text = source,
                           .after_text = after_text,
                           .was = location.was,
                           .written = location.written,
                           .start = location.start,
                           .barrier = false,
                           .head = (int)(held->edits.count),
                           .previous = previous,
                           .undid = -1,
                           .record = json_clone(record),
                       }));
    struct json place = OBJECT({TEXT("file"), json_text(edit_file)},
                               {TEXT("start"), json_u64(location.start)},
                               {TEXT("end"), json_u64(location.end)},
                               {TEXT("was"), json_text(location.was)});
    *answer = edited_payload(&result, edit_id, place, true, (struct slice){}, false);
    return true;
}
