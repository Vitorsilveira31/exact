// cli/src/ops/feedback/session.rs
#include "cli-feedback.h"
#include "../base/serde.h"

// ---- Types and their serde descriptions ---------------------------------------------------------

static const struct serde_type text_option = {
    .kind = SERDE_OPTION, .size = sizeof(struct slice_option),
    .at = offsetof(struct slice_option, value), .of = &serde_text};
static const struct serde_type u64_option_type = {
    .kind = SERDE_OPTION, .size = sizeof(struct u64_option),
    .at = offsetof(struct u64_option, value), .of = &serde_u64};
static const struct serde_type u32_option_type = {
    .kind = SERDE_OPTION, .size = sizeof(struct u32_option),
    .at = offsetof(struct u32_option, value), .of = &serde_u32};
static const struct serde_type bool_option_type = {
    .kind = SERDE_OPTION, .size = sizeof(struct bool_option),
    .at = offsetof(struct bool_option, value), .of = &serde_bool};

#define CF_FIELD(row, key, wire) \
    {.name = #key, .at = offsetof(struct row, key), .type = &wire}
#define CF_ZERO(row, key, wire) \
    {.name = #key, .at = offsetof(struct row, key), .type = &wire, .zero = true}
#define CF_SKIP(row, key, wire) \
    {.name = #key, .at = offsetof(struct row, key), .type = &wire, .zero = true, .skip = serde_is_none}
#define CF_FIELD_NAME(row, json, key, wire) \
    {.name = json, .at = offsetof(struct row, key), .type = &wire}
#define CF_ZERO_NAME(row, json, key, wire) \
    {.name = json, .at = offsetof(struct row, key), .type = &wire, .zero = true}
#define CF_SKIP_NAME(row, json, key, wire) \
    {.name = json, .at = offsetof(struct row, key), .type = &wire, .zero = true, .skip = serde_is_none}
#define CF_FIELDS(list) .fields = list, .count = sizeof list / sizeof *list
#define CF_LIST(list_type, item_type, wire)                                                    \
    static const struct serde_type list_type = {                                             \
        .kind = SERDE_LIST, .size = sizeof(struct item_type##_list),                        \
        .step = sizeof(struct item_type), .of = &wire}

static const struct serde_type error_codes_type = {
    .kind = SERDE_LIST, .size = sizeof(struct slice_list), .step = sizeof(struct slice),
    .of = &serde_text};
static const struct serde_field telemetry_line_fields[] = {
    CF_FIELD(cli_feedback_telemetry_line, id, serde_text),
    CF_FIELD(cli_feedback_telemetry_line, ts, serde_text),
    CF_FIELD(cli_feedback_telemetry_line, epoch, serde_u64),
    CF_FIELD(cli_feedback_telemetry_line, source, serde_text),
    CF_FIELD(cli_feedback_telemetry_line, component, serde_text),
    CF_SKIP_NAME(cli_feedback_telemetry_line, "exactRevision", exact_revision, text_option),
    CF_FIELD(cli_feedback_telemetry_line, verb, serde_text),
    CF_SKIP(cli_feedback_telemetry_line, target, text_option),
    CF_FIELD(cli_feedback_telemetry_line, exit, serde_i32),
    CF_FIELD(cli_feedback_telemetry_line, ms, serde_u64),
    CF_ZERO_NAME(cli_feedback_telemetry_line, "errorCodes", error_codes, error_codes_type),
};
static const struct serde_type telemetry_line_type = {
    .kind = SERDE_STRUCT, .name = "CliTelemetryLine",
    .size = sizeof(struct cli_feedback_telemetry_line),
    CF_FIELDS(telemetry_line_fields)};

static const struct serde_type telemetry_line_option = {
    .kind = SERDE_OPTION, .size = sizeof(struct cli_feedback_telemetry_line_option),
    .at = offsetof(struct cli_feedback_telemetry_line_option, value),
    .of = &telemetry_line_type};
static const struct serde_field note_detail_fields[] = {
    CF_SKIP(cli_feedback_note_detail, expected, text_option),
    CF_SKIP(cli_feedback_note_detail, observed, text_option),
    CF_SKIP(cli_feedback_note_detail, workaround, text_option),
    CF_SKIP(cli_feedback_note_detail, detail, text_option),
    CF_SKIP_NAME(cli_feedback_note_detail, "reproInput", repro_input, text_option),
    CF_SKIP_NAME(cli_feedback_note_detail, "reproUrl", repro_url, text_option),
    CF_SKIP_NAME(cli_feedback_note_detail, "exactRevision", exact_revision, text_option),
    CF_SKIP(cli_feedback_note_detail, command, telemetry_line_option),
};
static const struct serde_type note_detail_type = {
    .kind = SERDE_STRUCT, .name = "NoteDetail",
    .size = sizeof(struct cli_feedback_note_detail),
    CF_FIELDS(note_detail_fields)};
static const struct serde_type note_detail_option = {
    .kind = SERDE_OPTION, .size = sizeof(struct cli_feedback_note_detail_option),
    .at = offsetof(struct cli_feedback_note_detail_option, value),
    .of = &note_detail_type};
static const struct serde_field note_fields[] = {
    CF_FIELD(cli_feedback_note, id, serde_text),
    CF_FIELD(cli_feedback_note, ts, serde_text),
    CF_FIELD(cli_feedback_note, component, serde_text),
    CF_FIELD(cli_feedback_note, kind, serde_text),
    CF_SKIP(cli_feedback_note, area, text_option),
    CF_SKIP(cli_feedback_note, capability, text_option),
    CF_SKIP(cli_feedback_note, status, text_option),
    CF_SKIP_NAME(cli_feedback_note, "errorCode", error_code, text_option),
    CF_SKIP(cli_feedback_note, seam, text_option),
    CF_SKIP_NAME(cli_feedback_note, "receiptRef", receipt_ref, text_option),
    CF_SKIP_NAME(cli_feedback_note, "costMin", cost_min, u32_option_type),
    CF_FIELD(cli_feedback_note, summary, serde_text),
    CF_SKIP(cli_feedback_note, detail, note_detail_option),
    CF_ZERO_NAME(cli_feedback_note, "secretMatches", secret_matches, serde_size),
    CF_ZERO_NAME(cli_feedback_note, "highEntropyHits", high_entropy_hits, serde_size),
};
static const struct serde_type note_type = {
    .kind = SERDE_STRUCT, .name = "FeedbackNote", .size = sizeof(struct cli_feedback_note),
    CF_FIELDS(note_fields)};
static const struct serde_field ack_fields[] = {
    CF_FIELD(cli_feedback_receipt_ack, ts, serde_text),
    CF_FIELD_NAME(cli_feedback_receipt_ack, "receiptId", receipt_id, serde_text),
    CF_FIELD(cli_feedback_receipt_ack, reason, serde_text),
    CF_ZERO_NAME(cli_feedback_receipt_ack, "secretMatches", secret_matches, serde_size),
    CF_ZERO_NAME(cli_feedback_receipt_ack, "highEntropyHits", high_entropy_hits, serde_size),
};
static const struct serde_type ack_type = {
    .kind = SERDE_STRUCT, .name = "ReceiptAck",
    .size = sizeof(struct cli_feedback_receipt_ack), CF_FIELDS(ack_fields)};
static const struct serde_field blocking_receipt_fields[] = {
    CF_FIELD(cli_feedback_blocking_receipt, id, serde_text),
    CF_FIELD(cli_feedback_blocking_receipt, kind, serde_text),
    CF_FIELD(cli_feedback_blocking_receipt, description, serde_text),
    CF_FIELD(cli_feedback_blocking_receipt, explained, serde_bool),
    CF_FIELD(cli_feedback_blocking_receipt, acked, serde_bool),
};
static const struct serde_type blocking_receipt_type = {
    .kind = SERDE_STRUCT, .name = "BlockingReceipt",
    .size = sizeof(struct cli_feedback_blocking_receipt),
    CF_FIELDS(blocking_receipt_fields)};
static const struct serde_field audit_summary_fields[] = {
    CF_FIELD_NAME(cli_feedback_audit_summary, "totalReceipts", total_receipts, serde_size),
    CF_FIELD_NAME(cli_feedback_audit_summary, "explainedReceipts", explained_receipts, serde_size),
    CF_FIELD_NAME(cli_feedback_audit_summary, "ackedReceipts", acked_receipts, serde_size),
    CF_FIELD_NAME(cli_feedback_audit_summary, "unexplainedReceipts", unexplained_receipts,
                  serde_size),
    CF_FIELD_NAME(cli_feedback_audit_summary, "noteCount", note_count, serde_size),
    CF_FIELD_NAME(cli_feedback_audit_summary, "workaroundCount", workaround_count, serde_size),
    CF_FIELD_NAME(cli_feedback_audit_summary, "needCount", need_count, serde_size),
    CF_FIELD_NAME(cli_feedback_audit_summary, "winCount", win_count, serde_size),
    CF_FIELD_NAME(cli_feedback_audit_summary, "uncodedCliFailures", uncoded_cli_failures,
                  serde_size),
};
static const struct serde_type audit_summary_type = {
    .kind = SERDE_STRUCT, .name = "AuditSummary",
    .size = sizeof(struct cli_feedback_audit_summary), CF_FIELDS(audit_summary_fields)};
static const struct serde_field telemetry_event_fields[] = {
    CF_FIELD(cli_feedback_telemetry_event, component, serde_text),
    CF_FIELD(cli_feedback_telemetry_event, source, serde_text),
    CF_FIELD_NAME(cli_feedback_telemetry_event, "eventType", event_type, serde_text),
    CF_SKIP(cli_feedback_telemetry_event, verb, text_option),
    CF_SKIP(cli_feedback_telemetry_event, target, text_option),
    CF_SKIP_NAME(cli_feedback_telemetry_event, "codeOrTopic", code_or_topic, text_option),
    CF_FIELD(cli_feedback_telemetry_event, count, serde_u64),
    CF_SKIP_NAME(cli_feedback_telemetry_event, "spanMs", span_ms, u64_option_type),
    CF_SKIP(cli_feedback_telemetry_event, recovered, bool_option_type),
};
static const struct serde_type telemetry_event_type = {
    .kind = SERDE_STRUCT, .name = "TelemetryEventExport",
    .size = sizeof(struct cli_feedback_telemetry_event), CF_FIELDS(telemetry_event_fields)};
static const struct serde_field session_meta_fields[] = {
    CF_FIELD_NAME(cli_feedback_session_meta, "sessionId", session_id, serde_text),
    CF_SKIP_NAME(cli_feedback_session_meta, "runId", run_id, text_option),
    CF_FIELD_NAME(cli_feedback_session_meta, "startedAt", started_at, serde_text),
    CF_FIELD_NAME(cli_feedback_session_meta, "startedEpoch", started_epoch, serde_u64),
    CF_FIELD_NAME(cli_feedback_session_meta, "lastActivityEpoch", last_activity_epoch, serde_u64),
    CF_SKIP_NAME(cli_feedback_session_meta, "endedAt", ended_at, text_option),
    CF_SKIP_NAME(cli_feedback_session_meta, "endedEpoch", ended_epoch, u64_option_type),
    CF_ZERO(cli_feedback_session_meta, sealed, serde_bool),
    CF_SKIP_NAME(cli_feedback_session_meta, "cohortProjectId", cohort_project_id, text_option),
    CF_SKIP_NAME(cli_feedback_session_meta, "baseGitHead", base_git_head, text_option),
};
static const struct serde_type session_meta_type = {
    .kind = SERDE_STRUCT, .name = "SessionMeta",
    .size = sizeof(struct cli_feedback_session_meta), CF_FIELDS(session_meta_fields)};

CF_LIST(telemetry_lines_type, cli_feedback_telemetry_line, telemetry_line_type);
CF_LIST(notes_type, cli_feedback_note, note_type);
CF_LIST(acks_type, cli_feedback_receipt_ack, ack_type);
CF_LIST(blocking_receipts_type, cli_feedback_blocking_receipt, blocking_receipt_type);
CF_LIST(telemetry_events_type, cli_feedback_telemetry_event, telemetry_event_type);

static struct slice compact_text(const struct serde_type *type, const void *value) {
    struct slice out = {}, error = {};
    if (!serde_print(type, value, &out, &error))
        panic(error);
    return out;
}

static struct slice pretty_text(const struct serde_type *type, const void *value) {
    struct slice out = {}, error = {};
    if (!serde_print_pretty(type, value, &out, &error))
        panic(error);
    return out;
}

static struct json value_of(const struct serde_type *type, const void *value) {
    struct json out = json_null();
    struct slice error = {};
    if (!serde_value(type, value, &out, &error))
        panic(error);
    return out;
}

// ---- Time and paths ------------------------------------------------------------------------------

struct slice cli_feedback_format_utc_rfc3339(uint64_t epoch_secs) {
    uint64_t days = epoch_secs / 86400;
    uint64_t rem = epoch_secs % 86400;
    uint64_t hh = rem / 3600;
    uint64_t mm = (rem % 3600) / 60;
    uint64_t ss = rem % 60;
    int64_t z = (int64_t)days + 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    uint64_t doe = (uint64_t)(z - era * 146097);
    uint64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int64_t y = (int64_t)yoe + era * 400;
    uint64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    uint64_t mp = (5 * doy + 2) / 153;
    uint64_t d = doy - (153 * mp + 2) / 5 + 1;
    uint64_t m = mp < 10 ? mp + 3 : mp - 9;
    int64_t year = m <= 2 ? y + 1 : y;
    return format("{:04}-{:02}-{:02}T{:02}:{:02}:{:02}Z", year, m, d, hh, mm, ss);
}

uint64_t cli_feedback_now_epoch_secs(void) {
    int64_t now = clock_now();
    return now < 0 ? 0 : (uint64_t)(now / 1000000000);
}

struct slice cli_feedback_now_rfc3339(void) {
    return cli_feedback_format_utc_rfc3339(cli_feedback_now_epoch_secs());
}

struct slice cli_feedback_feedback_root(struct slice project_dir) {
    return path_join(path_join(project_dir, TEXT(".exact3")), TEXT("feedback"));
}

struct slice cli_feedback_session_dir(struct slice project_dir, struct slice session_id) {
    return path_join(path_join(cli_feedback_feedback_root(project_dir), TEXT("sessions")),
                     session_id);
}

static struct slice active_pointer_path(struct slice project_dir) {
    return path_join(cli_feedback_feedback_root(project_dir), TEXT("active-session"));
}

bool cli_feedback_is_safe_session_id(struct slice s) {
    if (!s.length || s.length > 64)
        return false;
    for (uint32_t i = 0; i < s.length; i++) {
        uint8_t b = (uint8_t)s.at[i];
        if (!(is_ascii_alphanumeric(b) || b == '-' || b == '_'))
            return false;
    }
    return true;
}

// ---- Files, locking and atomic writes ------------------------------------------------------------

bool cli_feedback_lock_file(struct slice lock_path, int32_t *fd, struct slice *error) {
    struct slice_option parent = path_parent(lock_path);
    struct file_error io = {};
    if (parent.some && !directory_make_all(parent.value, &io)) {
        *error = io.text;
        return false;
    }
    if (!file_open(lock_path, (struct file_options){.read = true, .write = true, .create = true}, fd,
                   &io)) {
        *error = io.text;
        return false;
    }
    while (!file_try_lock(*fd, &io)) {
        if (io.kind != FILE_WOULD_BLOCK) {
            *error = io.text;
            file_close(*fd);
            *fd = -1;
            return false;
        }
        pause_for(1000000);
    }
    return true;
}

void cli_feedback_unlock_file(int32_t fd) {
    file_unlock(fd);
    file_close(fd);
}

bool cli_feedback_write_atomic(struct slice path, struct slice bytes, struct slice *error) {
    struct slice_option parent_option = path_parent(path);
    struct slice parent = parent_option.some ? parent_option.value : TEXT(".");
    struct file_error io = {};
    if (!directory_make_all(parent, &io)) {
        *error = io.text;
        return false;
    }
    struct slice_option name_option = path_file_name(path);
    struct slice name = name_option.some ? name_option.value : TEXT("file");
    struct slice temp =
        path_join(parent, format(".{}.tmp.{}", name, cli_feedback_mint_uuid_v4()));
    int32_t fd;
    bool ok = false;
    if (file_open(temp, (struct file_options){.write = true, .create = true, .truncate = true}, &fd,
                  &io)
        && file_write_to(fd, bytes, &io) && file_synchronize(fd, &io)) {
        file_close(fd);
        ok = file_rename(temp, path, &io);
    } else {
        if (fd >= 0)
            file_close(fd);
        *error = io.text;
    }
    if (!ok) {
        if (!error->length)
            *error = io.text;
        (void)file_remove(temp, nullptr);
    }
    return ok;
}

static bool append_single_jsonl(struct slice path, const struct serde_type *type, const void *item,
                                struct slice *error) {
    struct slice line = compact_text(type, item);
    struct builder out = {};
    put(&out, line);
    put_byte(&out, '\n');
    int32_t fd;
    struct file_error io = {};
    if (!file_open(path, (struct file_options){.append = true, .create = true}, &fd, &io)) {
        *error = io.text;
        return false;
    }
    bool ok = file_write_to(fd, built(&out), &io);
    file_close(fd);
    if (!ok)
        *error = io.text;
    return ok;
}

// ---- Session meta -------------------------------------------------------------------------------

static bool parse_meta(struct slice text, struct cli_feedback_session_meta *out) {
    struct slice error = {};
    return serde_read_text(&session_meta_type, text, out, &error);
}

bool cli_feedback_session_meta_parse(struct slice text, struct cli_feedback_session_meta *out,
                                     struct slice *error) {
    return serde_read_text(&session_meta_type, text, out, error);
}

bool cli_feedback_load_session_meta(struct slice project_dir, struct slice sid,
                                    struct cli_feedback_session_meta *out) {
    struct slice path = path_join(cli_feedback_session_dir(project_dir, sid), TEXT("meta.json"));
    struct slice text;
    if (!file_read_text(path, &text, nullptr))
        return false;
    return parse_meta(text, out);
}

bool cli_feedback_save_session_meta(struct slice project_dir,
                                    const struct cli_feedback_session_meta *meta,
                                    struct slice *error) {
    struct slice dir = cli_feedback_session_dir(project_dir, meta->session_id);
    struct slice bytes = pretty_text(&session_meta_type, meta);
    return cli_feedback_write_atomic(path_join(dir, TEXT("meta.json")), bytes, error);
}

bool cli_feedback_begin_session(struct slice project_dir, struct slice_option cohort_project_id,
                                struct cli_feedback_session_meta *out, struct slice *error) {
    uint64_t now = cli_feedback_now_epoch_secs();
    struct slice_option explicit_sid = environment(TEXT("EXACT3_FEEDBACK_SESSION"));
    struct slice sid;
    if (explicit_sid.some && cli_feedback_is_safe_session_id(explicit_sid.value))
        sid = explicit_sid.value;
    else
        sid = cli_feedback_mint_uuid_v4();
    struct slice_option run_id = environment(TEXT("EXPO_FEEDBACK_RUN_ID"));
    if (run_id.some && !slice_trim(run_id.value).length)
        run_id = (struct slice_option){};
    struct slice base_head = {};
    struct slice_option base = {};
    if (cli_feedback_git_rev_parse(project_dir, TEXT("HEAD"), &base_head))
        base = (struct slice_option){true, base_head};
    struct cli_feedback_session_meta meta = {
        .session_id = sid,
        .run_id = run_id,
        .started_at = cli_feedback_format_utc_rfc3339(now),
        .started_epoch = now,
        .last_activity_epoch = now,
        .sealed = false,
        .cohort_project_id = cohort_project_id,
        .base_git_head = base,
    };
    if (!cli_feedback_save_session_meta(project_dir, &meta, error))
        return false;
    if (!explicit_sid.some) {
        if (!cli_feedback_write_atomic(active_pointer_path(project_dir),
                                       (struct slice){sid.at, sid.length}, error))
            return false;
    }
    *out = meta;
    return true;
}

bool cli_feedback_resolve_or_create_active_session(struct slice project_dir,
                                                   struct slice_option default_label,
                                                   struct cli_feedback_session_meta *out,
                                                   struct slice *error) {
    uint64_t now = cli_feedback_now_epoch_secs();
    struct slice_option explicit_sid = environment(TEXT("EXACT3_FEEDBACK_SESSION"));
    if (explicit_sid.some && cli_feedback_is_safe_session_id(explicit_sid.value)) {
        struct cli_feedback_session_meta meta;
        if (cli_feedback_load_session_meta(project_dir, explicit_sid.value, &meta)
            && !meta.sealed) {
            meta.last_activity_epoch = now;
            struct slice ignore = {};
            (void)cli_feedback_save_session_meta(project_dir, &meta, &ignore);
            *out = meta;
            return true;
        }
        return cli_feedback_begin_session(project_dir, default_label, out, error);
    }
    struct slice pointer = active_pointer_path(project_dir);
    struct slice raw;
    if (file_read_text(pointer, &raw, nullptr)) {
        struct slice sid = slice_trim(raw);
        struct cli_feedback_session_meta meta;
        if (cli_feedback_is_safe_session_id(sid)
            && cli_feedback_load_session_meta(project_dir, sid, &meta) && !meta.sealed
            && (meta.last_activity_epoch == 0
                || (now >= meta.last_activity_epoch
                    && now - meta.last_activity_epoch <= CLI_FEEDBACK_DEFAULT_SESSION_GAP_SECS))) {
            if (meta.last_activity_epoch != 0) {
                meta.last_activity_epoch = now;
                struct slice ignore = {};
                (void)cli_feedback_save_session_meta(project_dir, &meta, &ignore);
            }
            *out = meta;
            return true;
        }
    }
    return cli_feedback_begin_session(project_dir, default_label, out, error);
}

bool cli_feedback_seal_session(struct slice project_dir, struct cli_feedback_session_meta *meta,
                               struct slice *error) {
    uint64_t now = cli_feedback_now_epoch_secs();
    meta->sealed = true;
    meta->ended_epoch = (struct u64_option){true, now};
    meta->ended_at = (struct slice_option){true, cli_feedback_format_utc_rfc3339(now)};
    meta->last_activity_epoch = now;
    if (!cli_feedback_save_session_meta(project_dir, meta, error))
        return false;
    struct slice pointer = active_pointer_path(project_dir);
    struct slice raw;
    if (file_read_text(pointer, &raw, nullptr) && slice_equal(slice_trim(raw), meta->session_id))
        (void)file_remove(pointer, nullptr);
    return true;
}

// ---- JSONL records -------------------------------------------------------------------------------

static bool parse_telemetry_line(struct slice text, struct cli_feedback_telemetry_line *out) {
    struct slice error = {};
    return serde_read_text(&telemetry_line_type, text, out, &error);
}

static bool parse_note(struct slice text, struct cli_feedback_note *out) {
    struct slice error = {};
    return serde_read_text(&note_type, text, out, &error);
}

static bool parse_ack(struct slice text, struct cli_feedback_receipt_ack *out) {
    struct slice error = {};
    return serde_read_text(&ack_type, text, out, &error);
}

bool cli_feedback_telemetry_line_parse(struct slice text, struct cli_feedback_telemetry_line *out,
                                       struct slice *error) {
    return serde_read_text(&telemetry_line_type, text, out, error);
}

bool cli_feedback_note_parse(struct slice text, struct cli_feedback_note *out, struct slice *error) {
    return serde_read_text(&note_type, text, out, error);
}

bool cli_feedback_receipt_ack_parse(struct slice text, struct cli_feedback_receipt_ack *out,
                                    struct slice *error) {
    return serde_read_text(&ack_type, text, out, error);
}

static struct slice read_file_text_optional(struct slice path) {
    struct slice text = {};
    if (!file_read_text(path, &text, nullptr))
        return (struct slice){};
    return text;
}

static struct cli_feedback_telemetry_line_list read_telemetry_lines(struct slice path) {
    struct cli_feedback_telemetry_line_list out = {};
    struct slice text = read_file_text_optional(path);
    if (!text.length)
        return out;
    EACH (line, slice_lines(text)) {
        if (!slice_trim(*line).length)
            continue;
        struct cli_feedback_telemetry_line item;
        if (parse_telemetry_line(*line, &item))
            PUSH(&out, item);
    }
    return out;
}

static struct cli_feedback_note_list read_notes(struct slice path) {
    struct cli_feedback_note_list out = {};
    struct slice text = read_file_text_optional(path);
    if (!text.length)
        return out;
    EACH (line, slice_lines(text)) {
        if (!slice_trim(*line).length)
            continue;
        struct cli_feedback_note item;
        if (parse_note(*line, &item))
            PUSH(&out, item);
    }
    return out;
}

static struct cli_feedback_receipt_ack_list read_acks(struct slice path) {
    struct cli_feedback_receipt_ack_list out = {};
    struct slice text = read_file_text_optional(path);
    if (!text.length)
        return out;
    EACH (line, slice_lines(text)) {
        if (!slice_trim(*line).length)
            continue;
        struct cli_feedback_receipt_ack item;
        if (parse_ack(*line, &item))
            PUSH(&out, item);
    }
    return out;
}

static bool parse_seq_id(struct slice id, struct slice prefix, uint64_t *out) {
    struct slice rest;
    if (!slice_strip_prefix(id, prefix, &rest))
        return false;
    return slice_u64(rest, out);
}

static bool append_telemetry_locked(struct slice dir, struct cli_feedback_telemetry_line line,
                                    struct slice *error) {
    struct slice path = path_join(dir, TEXT("telemetry.jsonl"));
    struct slice seq_path = path_join(dir, TEXT("telemetry.seq"));
    struct cli_feedback_telemetry_line_list all = read_telemetry_lines(path);
    struct slice seq_text = read_file_text_optional(seq_path);
    uint64_t stored_seq = 0;
    if (seq_text.length)
        (void)slice_u64(slice_trim(seq_text), &stored_seq);
    uint64_t max_existing = 0;
    EACH (entry, all) {
        uint64_t id = 0;
        if (parse_seq_id(entry->id, TEXT("r-"), &id) && id > max_existing)
            max_existing = id;
    }
    uint64_t next_seq = max_existing;
    if (stored_seq > next_seq)
        next_seq = stored_seq;
    if (all.count > next_seq)
        next_seq = all.count;
    next_seq++;
    line.id = format("r-{:03}", next_seq);
    PUSH(&all, line);
    while (all.count > CLI_FEEDBACK_MAX_CLI_TELEMETRY_LINES) {
        uint32_t remove = NONE;
        for (uint32_t i = 0; i < all.count; i++) {
            if (all.at[i].exit == 0) {
                remove = i;
                break;
            }
        }
        if (remove == NONE)
            remove = 0;
        REMOVE(&all, remove, 1);
    }
    struct builder out = {};
    EACH (item, all) {
        put(&out, compact_text(&telemetry_line_type, item));
        put_byte(&out, '\n');
    }
    if (!cli_feedback_write_atomic(seq_path, format("{}", next_seq), error))
        return false;
    return cli_feedback_write_atomic(path, built(&out), error);
}

bool cli_feedback_append_cli_telemetry(struct slice project_dir, struct slice sid,
                                       struct cli_feedback_telemetry_line line, struct slice *error) {
    struct slice dir = cli_feedback_session_dir(project_dir, sid);
    int32_t lock;
    if (!cli_feedback_lock_file(path_join(dir, TEXT(".telemetry.lock")), &lock, error))
        return false;
    bool ok = append_telemetry_locked(dir, line, error);
    cli_feedback_unlock_file(lock);
    return ok;
}

static bool append_note_locked(struct slice dir, struct cli_feedback_note *note,
                               struct slice *error) {
    struct slice path = path_join(dir, TEXT("notes.jsonl"));
    struct slice text = read_file_text_optional(path);
    uint64_t count = 0, max_id = 0;
    if (text.length) {
        EACH (line, slice_lines(text)) {
            struct cli_feedback_note item;
            if (!parse_note(*line, &item))
                continue;
            count++;
            uint64_t id = 0;
            if (parse_seq_id(item.id, TEXT("n-"), &id) && id > max_id)
                max_id = id;
        }
    }
    uint64_t next = max_id > count ? max_id : count;
    if (next == UINT64_MAX) {
        *error = TEXT("feedback note sequence exhausted");
        return false;
    }
    next++;
    note->id = format("n-{:03}", next);
    return append_single_jsonl(path, &note_type, note, error);
}

bool cli_feedback_append_note(struct slice project_dir, struct slice sid,
                              struct cli_feedback_note *note, struct slice *error) {
    struct slice dir = cli_feedback_session_dir(project_dir, sid);
    int32_t lock;
    if (!cli_feedback_lock_file(path_join(dir, TEXT(".notes.lock")), &lock, error))
        return false;
    bool ok = append_note_locked(dir, note, error);
    cli_feedback_unlock_file(lock);
    return ok;
}

bool cli_feedback_append_ack(struct slice project_dir, struct slice sid,
                             const struct cli_feedback_receipt_ack *ack, struct slice *error) {
    struct slice dir = cli_feedback_session_dir(project_dir, sid);
    int32_t lock;
    if (!cli_feedback_lock_file(path_join(dir, TEXT(".acks.lock")), &lock, error))
        return false;
    bool ok = append_single_jsonl(path_join(dir, TEXT("acks.jsonl")), &ack_type, ack, error);
    cli_feedback_unlock_file(lock);
    return ok;
}

// ---- Audit ---------------------------------------------------------------------------------------

static void parse_git_status_porcelain_z(struct slice stdout, struct slice_set *files) {
    uint32_t at = 0;
    while (at < stdout.length) {
        uint32_t end = at;
        while (end < stdout.length && stdout.at[end] != '\0')
            end++;
        struct slice entry = slice_range(stdout, at, end);
        at = end < stdout.length ? end + 1 : end;
        if (entry.length < 4 || entry.at[2] != ' ')
            continue;
        uint8_t x = (uint8_t)entry.at[0], y = (uint8_t)entry.at[1];
        slice_set_add(files, lossy_utf8(entry.at + 3, entry.length - 3));
        if (x == 'R' || x == 'C' || y == 'R' || y == 'C') {
            uint32_t skip = at;
            while (skip < stdout.length && stdout.at[skip] != '\0')
                skip++;
            at = skip < stdout.length ? skip + 1 : skip;
        }
    }
}

static bool git_changed(struct slice project_dir, struct slice_list args, struct slice *out) {
    static const char *const PROJECT_FILES[] = {"--", ".", ":(exclude).exact3"};
    struct slice_list full = {};
    EACH (arg, args)
        PUSH(&full, *arg);
    for (size_t i = 0; i < sizeof PROJECT_FILES / sizeof *PROJECT_FILES; i++)
        PUSH(&full, slice_of(PROJECT_FILES[i]));
    return cli_feedback_git_output(project_dir, full, out);
}

static size_t local_git_changed_file_count(struct slice project_dir,
                                           struct slice_option base_head) {
    struct slice top;
    if (!cli_feedback_git_rev_parse(project_dir, TEXT("--show-toplevel"), &top))
        return 0;
    struct slice_set files = {};
    struct slice output;
    struct slice_list status_args = {};
    PUSH(&status_args, TEXT("status"));
    PUSH(&status_args, TEXT("--porcelain=v1"));
    PUSH(&status_args, TEXT("-z"));
    if (git_changed(project_dir, status_args, &output))
        parse_git_status_porcelain_z(output, &files);
    if (base_head.some) {
        struct slice_list diff_args = {};
        PUSH(&diff_args, TEXT("diff"));
        PUSH(&diff_args, TEXT("--name-only"));
        PUSH(&diff_args, TEXT("-z"));
        PUSH(&diff_args, base_head.value);
        PUSH(&diff_args, TEXT("HEAD"));
        if (git_changed(project_dir, diff_args, &output)) {
            uint32_t at = 0;
            while (at < output.length) {
                uint32_t end = at;
                while (end < output.length && output.at[end] != '\0')
                    end++;
                if (end > at)
                    slice_set_add(&files, lossy_utf8(output.at + at, end - at));
                at = end < output.length ? end + 1 : end;
            }
        }
    }
    return files.count;
}

struct cli_feedback_telemetry_line_list cli_feedback_command_receipts(struct slice project_dir,
                                                                       struct slice session_id) {
    return read_telemetry_lines(
        path_join(cli_feedback_session_dir(project_dir, session_id), TEXT("telemetry.jsonl")));
}

struct streak_key {
    struct slice verb;
    struct slice_option target;
};
struct streak_value {
    uint64_t count, first_epoch, last_epoch;
    struct slice_set codes;
    struct slice first_id;
};
static int streak_key_order(const void *a, const void *b) {
    const struct streak_key *x = a, *y = b;
    int order = slice_compare(x->verb, y->verb);
    if (order)
        return order;
    if (x->target.some != y->target.some)
        return x->target.some ? 1 : -1;
    return x->target.some ? slice_compare(x->target.value, y->target.value) : 0;
}
MAP(streak_map, struct streak_key, struct streak_value, streak_key_order);

static struct slice join_codes(struct slice_set codes) {
    struct builder out = {};
    EACH (code, codes) {
        if (code != codes.at)
            put(&out, TEXT(", "));
        put(&out, *code);
    }
    return built(&out);
}

static uint64_t saturating_span_ms(uint64_t newer, uint64_t older) {
    uint64_t seconds = newer > older ? newer - older : 0;
    return seconds > UINT64_MAX / 1000 ? UINT64_MAX : seconds * 1000;
}

struct cli_feedback_audit_evaluation
cli_feedback_evaluate_session_audit(struct slice project_dir,
                                    const struct cli_feedback_session_meta *meta) {
    struct slice dir = cli_feedback_session_dir(project_dir, meta->session_id);
    struct cli_feedback_telemetry_line_list cli_lines =
        cli_feedback_command_receipts(project_dir, meta->session_id);
    struct cli_feedback_note_list notes = read_notes(path_join(dir, TEXT("notes.jsonl")));
    struct cli_feedback_receipt_ack_list acks = read_acks(path_join(dir, TEXT("acks.jsonl")));
    struct slice_set explained_refs = {}, acked_refs = {};
    EACH (note, notes)
        if (note->receipt_ref.some)
            slice_set_add(&explained_refs, note->receipt_ref.value);
    EACH (ack, acks)
        slice_set_add(&acked_refs, ack->receipt_id);

    struct cli_feedback_blocking_receipt_list receipts = {};
    struct cli_feedback_telemetry_event_list telemetry_events = {};
    size_t cli_failures = 0, uncoded_cli_failures = 0;
    struct streak_map open = {};
    EACH (line, cli_lines) {
        struct streak_key key = {.verb = line->verb, .target = line->target};
        if (line->exit != 0) {
            cli_failures++;
            bool uncoded = !line->error_codes.count;
            EACH (code, line->error_codes)
                if (slice_is(*code, "UNCODED"))
                    uncoded = true;
            if (uncoded)
                uncoded_cli_failures++;
            bool fresh = false;
            struct streak_value *entry = streak_map_entry(&open, key, &fresh);
            if (fresh) {
                entry->count = 0;
                entry->first_epoch = line->epoch;
                entry->last_epoch = line->epoch;
                entry->codes = (struct slice_set){};
                entry->first_id = line->id;
            }
            entry->count++;
            entry->last_epoch = line->epoch;
            EACH (code, line->error_codes)
                slice_set_add(&entry->codes, *code);
        } else {
            struct streak_value closed = {};
            if (!streak_map_remove(&open, key, &closed))
                continue;
            if (closed.count >= 2) {
                uint64_t span_ms = saturating_span_ms(line->epoch, closed.first_epoch);
                struct slice codes = join_codes(closed.codes);
                bool explained = slice_set_has(explained_refs, closed.first_id);
                bool acked = !explained && slice_set_has(acked_refs, closed.first_id);
                PUSH(&receipts, ((struct cli_feedback_blocking_receipt){
                                    .id = closed.first_id,
                                    .kind = TEXT("retry_streak"),
                                    .description = format(
                                        "exact `{}` failed {}x ({}) before passing ({}s)",
                                        key.verb, closed.count, codes, span_ms / 1000),
                                    .explained = explained,
                                    .acked = acked}));
                PUSH(&telemetry_events, ((struct cli_feedback_telemetry_event){
                                             .component = TEXT("exact3"),
                                             .source = TEXT("cli"),
                                             .event_type = TEXT("retry_streak"),
                                             .verb = {true, key.verb},
                                             .target = key.target,
                                             .code_or_topic = closed.codes.count
                                                                  ? (struct slice_option){
                                                                        true, closed.codes.at[0]}
                                                                  : (struct slice_option){},
                                             .count = closed.count,
                                             .span_ms = {true, span_ms},
                                             .recovered = {true, true}}));
            }
        }
    }
    EACH (entry, open) {
        struct streak_key key = entry->key;
        struct streak_value value = entry->value;
        uint64_t span_ms = saturating_span_ms(value.last_epoch, value.first_epoch);
        struct slice codes = join_codes(value.codes);
        bool explained = slice_set_has(explained_refs, value.first_id);
        bool acked = !explained && slice_set_has(acked_refs, value.first_id);
        PUSH(&receipts, ((struct cli_feedback_blocking_receipt){
                            .id = value.first_id,
                            .kind = TEXT("unrecovered_failure"),
                            .description = format(
                                "exact `{}` exited non-zero {}x ({}) — not yet passed",
                                key.verb, value.count, codes),
                            .explained = explained,
                            .acked = acked}));
        PUSH(&telemetry_events, ((struct cli_feedback_telemetry_event){
                                     .component = TEXT("exact3"),
                                     .source = TEXT("cli"),
                                     .event_type = value.count >= 2 ? TEXT("retry_streak")
                                                                    : TEXT("error_code"),
                                     .verb = {true, key.verb},
                                     .target = key.target,
                                     .code_or_topic = value.codes.count
                                                          ? (struct slice_option){true,
                                                                                  value.codes.at[0]}
                                                          : (struct slice_option){},
                                     .count = value.count,
                                     .span_ms = value.count >= 2 ? (struct u64_option){true, span_ms}
                                                                 : (struct u64_option){},
                                     .recovered = {true, false}}));
    }
    size_t workaround_count = 0, need_count = 0, win_count = 0;
    EACH (note, notes) {
        if (slice_is(note->kind, "workaround"))
            workaround_count++;
        else if (slice_is(note->kind, "need"))
            need_count++;
        else if (slice_is(note->kind, "win"))
            win_count++;
    }
    size_t changed_files =
        local_git_changed_file_count(project_dir, meta->base_git_head);
    if (changed_files > 0) {
        bool explained = (workaround_count + need_count + win_count > 0)
                         || slice_set_has(explained_refs, TEXT("diff-check"));
        bool acked = !explained && slice_set_has(acked_refs, TEXT("diff-check"));
        PUSH(&receipts,
             ((struct cli_feedback_blocking_receipt){
                 .id = TEXT("diff-check"),
                 .kind = TEXT("diff_check"),
                 .description = format(
                     "local diff ({} file(s) changed, local only — never uploaded): did you "
                     "hand-roll any helper, shim, or Contract workaround even though tests pass?",
                     changed_files),
                 .explained = explained,
                 .acked = acked}));
    }
    size_t total_receipts = receipts.count;
    size_t explained_receipts = 0, acked_receipts = 0;
    EACH (receipt, receipts) {
        if (receipt->explained)
            explained_receipts++;
        else if (receipt->acked)
            acked_receipts++;
    }
    size_t resolved = explained_receipts + acked_receipts;
    size_t unexplained_receipts = total_receipts > resolved ? total_receipts - resolved : 0;
    struct cli_feedback_audit_evaluation evaluation = {
        .meta = *meta,
        .receipts = receipts,
        .summary =
            {
                .total_receipts = total_receipts,
                .explained_receipts = explained_receipts,
                .acked_receipts = acked_receipts,
                .unexplained_receipts = unexplained_receipts,
                .note_count = notes.count,
                .workaround_count = workaround_count,
                .need_count = need_count,
                .win_count = win_count,
                .uncoded_cli_failures = uncoded_cli_failures,
            },
        .telemetry_events = telemetry_events,
        .commands = cli_lines,
        .cli_failures = cli_failures,
        .uncoded_cli_failures = uncoded_cli_failures,
        .notes = notes,
        .acks = acks,
    };
    return evaluation;
}

// ---- JSON values ---------------------------------------------------------------------------------

struct json cli_feedback_session_meta_value(const struct cli_feedback_session_meta *meta) {
    return value_of(&session_meta_type, meta);
}
struct json cli_feedback_telemetry_line_value(const struct cli_feedback_telemetry_line *line) {
    return value_of(&telemetry_line_type, line);
}
struct json cli_feedback_note_detail_value(const struct cli_feedback_note_detail *detail) {
    return value_of(&note_detail_type, detail);
}
struct json cli_feedback_note_value(const struct cli_feedback_note *note) {
    return value_of(&note_type, note);
}
struct json cli_feedback_receipt_ack_value(const struct cli_feedback_receipt_ack *ack) {
    return value_of(&ack_type, ack);
}
struct json cli_feedback_blocking_receipt_value(const struct cli_feedback_blocking_receipt *receipt) {
    return value_of(&blocking_receipt_type, receipt);
}
struct json cli_feedback_audit_summary_value(const struct cli_feedback_audit_summary *summary) {
    return value_of(&audit_summary_type, summary);
}
struct json cli_feedback_telemetry_event_value(const struct cli_feedback_telemetry_event *event) {
    return value_of(&telemetry_event_type, event);
}
