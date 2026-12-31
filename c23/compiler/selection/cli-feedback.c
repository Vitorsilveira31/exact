// cli/src/ops/feedback/mod.rs
#include "cli-feedback.h"
#include "../base/command.h"
#include "../base/serde.h"
#include <errno.h>
#include <stdio.h>
#ifndef _WIN32
#include <unistd.h>
#else
#include <io.h>
#endif

#define DEFAULT_ENDPOINT "https://expo-authoring-diaries-v2.ccheever-0f6.workers.dev"

// ---- Request and outcomes -----------------------------------------------------------------------

struct cli_feedback_request cli_feedback_request_new(struct slice cwd, struct slice action) {
    return (struct cli_feedback_request){.cwd = cwd, .action = action};
}

void cli_feedback_request_set_string(struct cli_feedback_request *request, struct slice name,
                                     struct slice value) {
    slice_slice_map_put(&request->strings, name, value);
}

void cli_feedback_request_set_integer(struct cli_feedback_request *request, struct slice name,
                                      int64_t value) {
    slice_slice_map_put(&request->integers, name, format("{}", value));
}

void cli_feedback_request_set_flag(struct cli_feedback_request *request, struct slice name) {
    slice_set_add(&request->flags, name);
}

static bool request_string(const struct cli_feedback_request *request, struct slice name,
                           struct slice *out) {
    const struct slice *value = slice_slice_map_get(request->strings, name);
    if (!value)
        return false;
    *out = *value;
    return true;
}

static bool request_integer(const struct cli_feedback_request *request, struct slice name,
                            int64_t *out) {
    const struct slice *value = slice_slice_map_get(request->integers, name);
    return value && slice_i64(*value, out);
}

static bool request_flag(const struct cli_feedback_request *request, struct slice name) {
    return slice_set_has(request->flags, name);
}

static bool nonempty(const struct cli_feedback_request *request, struct slice name,
                     struct slice *out) {
    struct slice value;
    if (!request_string(request, name, &value))
        return false;
    value = slice_trim(value);
    if (!value.length)
        return false;
    *out = value;
    return true;
}

static struct slice_option some_text(struct slice text) {
    return (struct slice_option){true, text};
}

static struct json json_option_text(struct slice_option option) {
    return option.some ? json_text(option.value) : json_null();
}

static struct cli_outcome outcome_new(struct json result, struct slice text) {
    return cli_outcome_new(result, text);
}

static struct cli_outcome refused_message(struct slice message) {
    struct json_list findings = {};
    PUSH(&findings, cli_diagnostic_new(&CLI_ARGUMENT_MALFORMED, message));
    return cli_outcome_refused(findings);
}

static struct cli_outcome disabled_outcome(struct slice action) {
    return outcome_new(
        OBJECT({TEXT("action"), json_text(action)}, {TEXT("ok"), json_bool(true)},
               {TEXT("data"), json_object()}),
        TEXT("disabled"));
}

static struct cli_outcome disabled_notice(struct slice action) {
    return outcome_new(
        OBJECT({TEXT("action"), json_text(action)}, {TEXT("ok"), json_bool(true)},
               {TEXT("data"), OBJECT({TEXT("disabled"), json_bool(true)})}),
        TEXT("feedback is disabled (`never`)."));
}

static struct slice_option source_revision(void) {
#ifdef EXACT_SOURCE_REVISION
    return (struct slice_option){true, TEXT(EXACT_SOURCE_REVISION)};
#else
    return (struct slice_option){};
#endif
}

// ---- Environment and endpoints -------------------------------------------------------------------

static struct slice_option ingest_token(void) {
    struct slice_option token = environment(TEXT("EXACT3_FEEDBACK_TOKEN"));
    if (!token.some || !slice_trim(token.value).length)
        return (struct slice_option){};
    return token;
}

static struct slice collector_endpoint(struct slice_option explicit_endpoint) {
    struct slice candidate;
    if (explicit_endpoint.some) {
        candidate = explicit_endpoint.value;
    } else {
        struct slice_option env = environment(TEXT("EXACT3_FEEDBACK_ENDPOINT"));
        if (!env.some)
            return TEXT(DEFAULT_ENDPOINT);
        candidate = env.value;
    }
    if (!slice_trim(candidate).length)
        return TEXT(DEFAULT_ENDPOINT);
    return candidate;
}

static bool env_auto_send(void) {
    struct slice_option value = environment(TEXT("EXACT3_FEEDBACK_AUTO_SEND"));
    if (!value.some)
        return false;
    struct slice text = slice_trim(value.value);
    return slice_is(text, "1") || slice_is_ignore_case(text, "true");
}

static bool stdin_is_terminal(void) {
#ifdef _WIN32
    return _isatty(_fileno(stdin)) != 0;
#else
    return isatty(0) != 0;
#endif
}

static bool stdout_is_terminal(void) {
#ifdef _WIN32
    return _isatty(_fileno(stdout)) != 0;
#else
    return isatty(1) != 0;
#endif
}

static struct slice platform_name(void) {
#if defined(_WIN32)
    const char *os = "windows";
#elif defined(__ANDROID__)
    const char *os = "android";
#elif defined(__APPLE__)
    const char *os = "macos";
#elif defined(__linux__)
    const char *os = "linux";
#else
    const char *os = "unknown";
#endif
#if defined(__aarch64__) || defined(_M_ARM64)
    const char *arch = "aarch64";
#elif defined(__x86_64__) || defined(_M_X64)
    const char *arch = "x86_64";
#elif defined(__arm__) || defined(_M_ARM)
    const char *arch = "arm";
#elif defined(__i386__) || defined(_M_IX86)
    const char *arch = "x86";
#else
    const char *arch = "unknown";
#endif
    return format("{} {}", slice_of(os), slice_of(arch));
}

static bool contains_byte(struct slice text, char byte) {
    for (uint32_t i = 0; i < text.length; i++)
        if (text.at[i] == byte)
            return true;
    return false;
}

static bool decimal_component(struct slice part, uint32_t *out) {
    if (!part.length || part.length > 3)
        return false;
    if (part.length > 1 && part.at[0] == '0')
        return false;
    uint32_t value = 0;
    for (uint32_t i = 0; i < part.length; i++) {
        if (!is_ascii_digit((uint8_t)part.at[i]))
            return false;
        value = value * 10 + (uint32_t)(part.at[i] - '0');
    }
    if (value > 255)
        return false;
    *out = value;
    return true;
}

static bool parse_ipv4(struct slice text, uint8_t out[4]) {
    uint32_t start = 0, index = 0;
    while (start <= text.length) {
        uint32_t end = start;
        while (end < text.length && text.at[end] != '.')
            end++;
        if (index >= 4)
            return false;
        uint32_t value;
        if (!decimal_component(slice_range(text, start, end), &value))
            return false;
        out[index++] = (uint8_t)value;
        if (end == text.length)
            break;
        start = end + 1;
    }
    return index == 4;
}

static bool ipv6_groups(struct slice text, struct u16_option *groups, uint32_t *count) {
    if (!text.length)
        return true;
    uint32_t start = 0;
    while (start <= text.length) {
        uint32_t end = start;
        while (end < text.length && text.at[end] != ':')
            end++;
        struct slice part = slice_range(text, start, end);
        if (!part.length || part.length > 4)
            return false;
        uint32_t value = 0;
        for (uint32_t i = 0; i < part.length; i++) {
            int digit = hex_digit((uint8_t)part.at[i]);
            if (digit < 0)
                return false;
            value = value * 16 + (uint32_t)digit;
        }
        if (*count >= 8)
            return false;
        groups[(*count)++] = (struct u16_option){true, (uint16_t)value};
        if (end == text.length)
            break;
        start = end + 1;
    }
    return true;
}

static bool is_loopback_ipv6(struct slice text) {
    uint32_t first = slice_find(text, TEXT("::"), 0);
    if (first != NONE && slice_find(text, TEXT("::"), first + 2) != NONE)
        return false;
    struct u16_option left[8] = {}, right[8] = {};
    uint32_t left_count = 0, right_count = 0;
    if (first == NONE) {
        if (!ipv6_groups(text, left, &left_count) || left_count != 8)
            return false;
    } else {
        struct slice before = slice_to(text, first);
        struct slice after = slice_from(text, first + 2);
        if (!ipv6_groups(before, left, &left_count)
            || !ipv6_groups(after, right, &right_count) || left_count + right_count > 7)
            return false;
    }
    uint16_t groups[8] = {};
    if (first == NONE) {
        for (uint32_t i = 0; i < 8; i++)
            groups[i] = left[i].value;
    } else {
        for (uint32_t i = 0; i < left_count; i++)
            groups[i] = left[i].value;
        for (uint32_t i = 0; i < right_count; i++)
            groups[8 - right_count + i] = right[i].value;
    }
    for (uint32_t i = 0; i < 7; i++)
        if (groups[i])
            return false;
    return groups[7] == 1;
}

static bool is_loopback_authority(struct slice authority) {
    if (authority.length && authority.at[0] == '[') {
        uint32_t close = slice_find(authority, TEXT("]"), 1);
        if (close == NONE)
            return false;
        struct slice inside = slice_range(authority, 1, close);
        bool loop = is_loopback_ipv6(inside);
        if (!loop)
            return false;
        if (close + 1 == authority.length)
            return true;
        if (authority.at[close + 1] != ':')
            return false;
        uint16_t port;
        return slice_u16(slice_from(authority, close + 2), &port);
    }
    uint32_t colon = slice_find(authority, TEXT(":"), 0);
    struct slice host = authority;
    if (colon != NONE) {
        uint16_t port;
        if (!slice_u16(slice_from(authority, colon + 1), &port))
            return false;
        host = slice_to(authority, colon);
    }
    uint8_t address[4];
    return parse_ipv4(host, address) && address[0] == 127;
}

static bool validate_collector_endpoint(struct slice endpoint, struct slice *error) {
    for (uint32_t at = 0; at < endpoint.length;) {
        uint32_t_bad:;
        uint32_t code = next_code_point(endpoint, &at);
        if (is_control(code) || is_whitespace(code)) {
            *error = TEXT("feedback endpoint contains invalid URL characters");
            return false;
        }
    }
    if (contains_byte(endpoint, '?') || contains_byte(endpoint, '#')
        || contains_byte(endpoint, '\\')) {
        *error = TEXT("feedback endpoint contains invalid URL characters");
        return false;
    }
    struct slice scheme, rest;
    if (!slice_split_once(endpoint, TEXT("://"), &scheme, &rest)) {
        *error = TEXT("feedback endpoint must be an https:// URL");
        return false;
    }
    uint32_t slash = slice_find(rest, TEXT("/"), 0);
    struct slice authority = slash == NONE ? rest : slice_to(rest, slash);
    if (!authority.length || contains_byte(authority, '@')) {
        *error = TEXT("feedback endpoint must have a host and no userinfo");
        return false;
    }
    if (slice_is(scheme, "https"))
        return true;
    if (slice_is(scheme, "http")) {
        if (is_loopback_authority(authority))
            return true;
        *error = TEXT("feedback endpoint requires https:// (plain http:// is allowed only for "
                      "literal loopback IPs)");
        return false;
    }
    *error = TEXT("feedback endpoint must use https://");
    return false;
}

// ---- Curl and terminal confirmation -------------------------------------------------------------

struct curl_header {
    struct slice name, value;
};
LIST(curl_header_list, struct curl_header);

static bool escape_curl_config_value(struct slice value, struct slice *out, struct slice *error) {
    for (uint32_t at = 0; at < value.length;) {
        uint32_t code = next_code_point(value, &at);
        if (is_control(code)) {
            *error = TEXT("header value contains control characters");
            return false;
        }
    }
    struct builder text = {};
    put_byte(&text, '"');
    for (uint32_t i = 0; i < value.length; i++) {
        char c = value.at[i];
        if (c == '\\' || c == '"')
            put_byte(&text, '\\');
        put_byte(&text, c);
    }
    put_byte(&text, '"');
    *out = built(&text);
    return true;
}

static bool create_private_temp_body(struct slice bytes, struct slice *out_path,
                                     struct slice *error) {
    struct temporary_options options = {
        .prefix = TEXT("exact3-fb-"),
        .suffix = TEXT(".json"),
    };
    int32_t fd = -1;
    struct file_error io = {};
    if (!temporary_file_new(options, out_path, &fd, &io)) {
        *error = format("create temp feedback body: {}", io.text);
        return false;
    }
    bool ok = file_write_to(fd, bytes, &io);
    file_close(fd);
    if (!ok) {
        *error = format("write temp feedback body: {}", io.text);
        (void)file_remove(*out_path, nullptr);
        return false;
    }
    return true;
}

static bool curl_request(struct slice method, struct slice url, struct curl_header_list headers,
                         bool has_body, struct slice body, uint16_t *out_status,
                         struct slice *out_body, struct slice *error) {
    struct builder config = {};
    EACH (header, headers) {
        struct slice line = format("{}: {}", header->name, header->value);
        struct slice escaped;
        if (!escape_curl_config_value(line, &escaped, error))
            return false;
        put(&config, TEXT("header = "));
        put(&config, escaped);
        put_byte(&config, '\n');
    }
    struct slice_list words = {};
    PUSH(&words, TEXT("curl"));
    PUSH(&words, TEXT("-sS"));
    PUSH(&words, TEXT("--max-time"));
    PUSH(&words, TEXT("15"));
    PUSH(&words, TEXT("-X"));
    PUSH(&words, method);
    PUSH(&words, TEXT("-w"));
    PUSH(&words, TEXT("\n%{http_code}"));
    PUSH(&words, TEXT("-K"));
    PUSH(&words, TEXT("-"));
    struct slice temp_path = {};
    bool has_temp = false;
    if (has_body) {
        if (!create_private_temp_body(body, &temp_path, error))
            return false;
        has_temp = true;
        PUSH(&words, TEXT("--data-binary"));
        PUSH(&words, format("@{}", temp_path));
    }
    PUSH(&words, TEXT("--"));
    PUSH(&words, url);
    struct process process = {
        .words = words,
        .input = {true, built(&config)},
        .output = PROCESS_CAPTURED,
        .errors = PROCESS_CAPTURED,
    };
    struct process_result result = {};
    struct file_error io = {};
    bool started = process_run(&process, &result, &io);
    if (has_temp)
        (void)file_remove(temp_path, nullptr);
    if (!started) {
        *error = format("curl failed: {}", io.text);
        return false;
    }
    if (result.code != 0) {
        struct slice lossy = lossy_utf8(result.errors.at, result.errors.length);
        *error = slice_trim(lossy);
        return false;
    }
    struct slice text = lossy_utf8(result.output.at, result.output.length);
    uint32_t newline = slice_rfind(text, TEXT("\n"));
    struct slice response_body, code_text;
    if (newline != NONE) {
        response_body = slice_to(text, newline);
        code_text = slice_from(text, newline + 1);
    } else {
        response_body = (struct slice){};
        code_text = slice_trim(text);
    }
    code_text = slice_trim(code_text);
    uint16_t status = 0;
    (void)slice_u16(code_text, &status);
    *out_status = status;
    *out_body = response_body;
    return true;
}

static bool prompt_dev_tty(struct slice prompt, bool *confirmed, struct slice *error) {
    (void)prompt;
    (void)confirmed;
    (void)error;
#ifndef _WIN32
    int32_t fd;
    struct file_error io = {};
    if (!file_open(TEXT("/dev/tty"), (struct file_options){.read = true, .write = true}, &fd, &io)) {
        *error = TEXT("no interactive /dev/tty available");
        return false;
    }
    if (!file_write_to(fd, prompt, &io)) {
        file_close(fd);
        *error = io.text;
        return false;
    }
    struct builder line = {};
    while (true) {
        char c;
        ssize_t got = read(fd, &c, 1);
        if (got < 0) {
            if (errno == EINTR)
                continue;
            int32_t saved = fd;
            struct file_error read_error = file_error_last();
            file_close(saved);
            *error = read_error.text;
            return false;
        }
        if (got == 0 || c == '\n')
            break;
        put_byte(&line, c);
    }
    file_close(fd);
    struct slice answer = slice_trim(built(&line));
    *confirmed = slice_is_ignore_case(answer, "y") || slice_is_ignore_case(answer, "yes");
    return true;
#else
    *error = TEXT("interactive confirmation requires Unix /dev/tty");
    return false;
#endif
}

// ---- Staged envelopes and sent receipts ---------------------------------------------------------

struct cli_feedback_staged_envelope {
    struct json payload;
    size_t secret_matches;
    size_t high_entropy_hits;
    struct slice payload_sha256;
};
struct cli_feedback_sent_receipt {
    struct slice id;
    struct slice delete_token;
    struct slice session_id;
    struct slice sent_at;
    struct slice endpoint;
};
LIST(cli_feedback_sent_receipt_list, struct cli_feedback_sent_receipt);

static const struct serde_field staged_fields[] = {
    {.name = "payload", .at = offsetof(struct cli_feedback_staged_envelope, payload),
     .type = &serde_json},
    {.name = "secretMatches", .at = offsetof(struct cli_feedback_staged_envelope, secret_matches),
     .type = &serde_size},
    {.name = "highEntropyHits",
     .at = offsetof(struct cli_feedback_staged_envelope, high_entropy_hits),
     .type = &serde_size},
    {.name = "payloadSha256",
     .at = offsetof(struct cli_feedback_staged_envelope, payload_sha256),
     .type = &serde_text},
};
static const struct serde_type staged_type = {
    .kind = SERDE_STRUCT, .name = "StagedEnvelope",
    .size = sizeof(struct cli_feedback_staged_envelope),
    .fields = staged_fields,
    .count = sizeof staged_fields / sizeof *staged_fields};
static const struct serde_field sent_receipt_fields[] = {
    {.name = "id", .at = offsetof(struct cli_feedback_sent_receipt, id), .type = &serde_text},
    {.name = "deleteToken", .at = offsetof(struct cli_feedback_sent_receipt, delete_token),
     .type = &serde_text},
    {.name = "sessionId", .at = offsetof(struct cli_feedback_sent_receipt, session_id),
     .type = &serde_text},
    {.name = "sentAt", .at = offsetof(struct cli_feedback_sent_receipt, sent_at),
     .type = &serde_text},
    {.name = "endpoint", .at = offsetof(struct cli_feedback_sent_receipt, endpoint),
     .type = &serde_text},
};
static const struct serde_type sent_receipt_type = {
    .kind = SERDE_STRUCT, .name = "SentReceipt",
    .size = sizeof(struct cli_feedback_sent_receipt),
    .fields = sent_receipt_fields,
    .count = sizeof sent_receipt_fields / sizeof *sent_receipt_fields};
static const struct serde_type sent_receipts_type = {
    .kind = SERDE_LIST, .size = sizeof(struct cli_feedback_sent_receipt_list),
    .step = sizeof(struct cli_feedback_sent_receipt), .of = &sent_receipt_type};

static struct slice pretty_of(const struct serde_type *type, const void *value,
                              struct slice *error) {
    struct slice out = {}, problem = {};
    if (!serde_print_pretty(type, value, &out, &problem)) {
        *error = problem;
        return (struct slice){};
    }
    return out;
}

static bool write_staged_in(struct slice cwd, struct slice subdir,
                            const struct cli_feedback_staged_envelope *staged,
                            struct slice *out_path, struct slice *error) {
    struct slice dir = path_join(cli_feedback_feedback_root(cwd), subdir);
    struct json *sid_value = json_get(&staged->payload, TEXT("sessionId"));
    struct slice sid = sid_value && sid_value->kind == JSON_STRING ? sid_value->string : TEXT("session");
    if (!cli_feedback_is_safe_session_id(sid)) {
        *error = format("invalid sessionId `{}` in feedback payload", sid);
        return false;
    }
    struct slice path = path_join(dir, format("{}.json", sid));
    struct slice bytes = pretty_of(&staged_type, staged, error);
    if (!bytes.length && error->length)
        return false;
    if (!cli_feedback_write_atomic(path, bytes, error))
        return false;
    *out_path = path;
    return true;
}

static bool read_sent_receipts(struct slice path, struct cli_feedback_sent_receipt_list *out,
                               struct slice *error) {
    *out = (struct cli_feedback_sent_receipt_list){};
    struct slice raw;
    struct file_error io = {};
    if (!file_read_text(path, &raw, &io)) {
        if (io.kind == FILE_NOT_FOUND)
            return true;
        *error = format("read {}: {}", path, io.text);
        return false;
    }
    struct slice problem = {};
    if (!serde_read_text(&sent_receipts_type, raw, out, &problem)) {
        *error = format("parse {}: {}", path, problem);
        return false;
    }
    return true;
}

static bool record_sent_receipt(struct slice cwd, struct cli_feedback_sent_receipt receipt,
                                struct slice *error) {
    struct slice root = cli_feedback_feedback_root(cwd);
    struct slice sent_path = path_join(root, TEXT("sent.json"));
    int32_t lock;
    if (!cli_feedback_lock_file(path_join(root, TEXT(".sent.lock")), &lock, error))
        return false;
    struct cli_feedback_sent_receipt_list all = {};
    bool ok = read_sent_receipts(sent_path, &all, error);
    if (ok) {
        PUSH(&all, receipt);
        struct slice bytes = pretty_of(&sent_receipts_type, &all, error);
        if (!bytes.length && error->length)
            ok = false;
        else
            ok = cli_feedback_write_atomic(sent_path, bytes, error);
    }
    cli_feedback_unlock_file(lock);
    return ok;
}

static bool remove_sent_receipt(struct slice cwd, struct slice id, struct slice *error) {
    struct slice root = cli_feedback_feedback_root(cwd);
    struct slice sent_path = path_join(root, TEXT("sent.json"));
    int32_t lock;
    if (!cli_feedback_lock_file(path_join(root, TEXT(".sent.lock")), &lock, error))
        return false;
    struct cli_feedback_sent_receipt_list all = {};
    bool ok = read_sent_receipts(sent_path, &all, error);
    if (ok) {
        RETAIN(item, &all, !slice_equal(item->id, id));
        struct slice bytes = pretty_of(&sent_receipts_type, &all, error);
        if (!bytes.length && error->length)
            ok = false;
        else
            ok = cli_feedback_write_atomic(sent_path, bytes, error);
    }
    cli_feedback_unlock_file(lock);
    return ok;
}

static struct json detect_coexisting(struct slice cwd) {
    struct json_list out = {};
    if (path_exists(path_join(cwd, TEXT("schema.ts")))
        || path_exists(path_join(cwd, TEXT("manifest.json"))))
        PUSH(&out, OBJECT({TEXT("product"), json_text(TEXT("snapback6"))}));
    if (path_is_directory(path_join(cwd, TEXT(".ibex")))
        || path_is_directory(path_join(cwd, TEXT(".ibex3"))))
        PUSH(&out, OBJECT({TEXT("product"), json_text(TEXT("ibex3"))}));
    return json_array(out);
}

static bool build_staged(struct slice cwd, const struct cli_feedback_audit_evaluation *eval,
                         bool include_surface, struct slice_option repro_url_raw,
                         struct slice_option explicit_agent,
                         struct cli_feedback_staged_envelope *out, struct slice *error) {
    struct slice_option repro_url = {};
    if (repro_url_raw.some) {
        struct slice sanitized;
        if (!cli_feedback_sanitize_repro_url(repro_url_raw.value, &sanitized)) {
            *error = TEXT("invalid --repro-url (must be https://)");
            return false;
        }
        repro_url = some_text(sanitized);
    }
    struct cli_feedback_surface_summary surface = {};
    bool has_surface = false;
    if (include_surface) {
        if (!cli_feedback_compute_exact3_surface_summary(cwd, &surface, error))
            return false;
        has_surface = true;
    }
    size_t secret_matches = 0, high_entropy_hits = 0;
    EACH (note, eval->notes) {
        secret_matches += note->secret_matches;
        high_entropy_hits += note->high_entropy_hits;
        struct cli_feedback_redact_report report = cli_feedback_redact_text(note->summary);
        secret_matches += report.secret_matches;
        high_entropy_hits += report.high_entropy_hits;
    }
    EACH (ack, eval->acks) {
        secret_matches += ack->secret_matches;
        high_entropy_hits += ack->high_entropy_hits;
    }
    struct slice agent;
    if (explicit_agent.some) {
        agent = slice_ascii_lower(explicit_agent.value);
    } else {
        struct slice_option env = environment(TEXT("EXACT3_FEEDBACK_AGENT"));
        if (env.some && slice_trim(env.value).length)
            agent = slice_ascii_lower(env.value);
        else
            agent = stdin_is_terminal() ? TEXT("human") : TEXT("unknown");
    }
    struct slice key = cli_feedback_canonical_project_key(cwd);
    struct cli_feedback_config config = cli_feedback_load_config();
    struct cli_feedback_project_consent consent =
        cli_feedback_effective_consent_for(&config, key);
    struct slice_option cohort = eval->meta.cohort_project_id.some
                                     ? eval->meta.cohort_project_id
                                     : consent.cohort_project_id;
    struct slice ended_at = eval->meta.ended_at.some ? eval->meta.ended_at.value
                                                     : cli_feedback_now_rfc3339();
    struct json_list items = {}, acks = {}, events = {};
    EACH (note, eval->notes)
        PUSH(&items, cli_feedback_note_value(note));
    EACH (ack, eval->acks)
        PUSH(&acks, cli_feedback_receipt_ack_value(ack));
    EACH (event, eval->telemetry_events)
        PUSH(&events, cli_feedback_telemetry_event_value(event));
    struct json telemetry =
        OBJECT({TEXT("cliCommands"), json_u64(eval->commands.count)},
               {TEXT("cliFailures"), json_u64(eval->cli_failures)},
               {TEXT("uncodedCliFailures"), json_u64(eval->uncoded_cli_failures)},
               {TEXT("events"), json_array(events)});
    struct json component =
        OBJECT({TEXT("product"), json_text(TEXT("exact3"))},
               {TEXT("version"), json_text(TEXT("0.1.0"))},
               {TEXT("mode"), json_text(TEXT("cli"))},
               {TEXT("features"), json_array((struct json_list){})});
    struct json payload =
        OBJECT({TEXT("schemaVersion"), json_u64(2)},
               {TEXT("product"), json_text(TEXT("exact3"))},
               {TEXT("version"), json_text(TEXT("0.1.0"))},
               {TEXT("runId"), json_option_text(eval->meta.run_id)},
               {TEXT("sessionId"), json_text(eval->meta.session_id)},
               {TEXT("startedAt"), json_text(eval->meta.started_at)},
               {TEXT("endedAt"), json_text(ended_at)},
               {TEXT("cohortProjectId"), json_option_text(cohort)},
               {TEXT("workspaceId"), json_text(cli_feedback_compute_workspace_id_for(key))},
               {TEXT("ephemeral"), json_bool(cli_feedback_is_ephemeral_env())},
               {TEXT("agent"), json_text(agent)},
               {TEXT("platform"), json_text(platform_name())},
               {TEXT("tier"), json_u64(has_surface ? 2 : 1)},
               {TEXT("components"), JSON_LIST(component)},
               {TEXT("coexisting"), detect_coexisting(cwd)},
               {TEXT("auditSummary"), cli_feedback_audit_summary_value(&eval->summary)},
               {TEXT("items"), json_array(items)},
               {TEXT("acks"), json_array(acks)},
               {TEXT("telemetry"), telemetry});
    struct slice_option revision = source_revision();
    if (revision.some) {
        json_set(&payload, TEXT("commit"), json_text(revision.value));
        struct json *components = json_get(&payload, TEXT("components"));
        struct json *first = json_at(components, 0);
        if (first && first->kind == JSON_OBJECT)
            json_set(first, TEXT("commit"), json_text(revision.value));
    }
    if (repro_url.some)
        json_set(&payload, TEXT("reproUrl"), json_text(repro_url.value));
    if (has_surface)
        json_set(&payload, TEXT("surfaceSummary"),
                 cli_feedback_surface_summary_value(&surface));
    struct slice bytes = json_print(payload);
    *out = (struct cli_feedback_staged_envelope){
        .payload = payload,
        .secret_matches = secret_matches,
        .high_entropy_hits = high_entropy_hits,
        .payload_sha256 = cli_feedback_sha256_hex(bytes),
    };
    return true;
}

static bool stage_active(const struct cli_feedback_request *request, struct slice_option cohort,
                         struct cli_feedback_audit_evaluation *eval,
                         struct cli_feedback_staged_envelope *staged, struct slice *error) {
    struct cli_feedback_session_meta meta;
    if (!cli_feedback_resolve_or_create_active_session(request->cwd, cohort, &meta, error))
        return false;
    *eval = cli_feedback_evaluate_session_audit(request->cwd, &meta);
    struct slice_option repro_url = {}, agent = {};
    struct slice value;
    if (request_string(request, TEXT("repro-url"), &value))
        repro_url = some_text(value);
    if (request_string(request, TEXT("agent"), &value))
        agent = some_text(value);
    return build_staged(request->cwd, eval, request_flag(request, TEXT("surface")), repro_url,
                        agent, staged, error);
}

// ---- Actions -------------------------------------------------------------------------------------

static bool act_status(const struct cli_feedback_request *request, struct cli_outcome *out) {
    (void)request;
    struct cli_feedback_config cfg = cli_feedback_load_config();
    struct slice key = cli_feedback_canonical_project_key(request->cwd);
    struct cli_feedback_project_consent consent = cli_feedback_effective_consent_for(&cfg, key);
    struct slice wid = cli_feedback_compute_workspace_id_for(key);
    struct slice endpoint = collector_endpoint((struct slice_option){});
    struct json data =
        OBJECT({TEXT("product"), json_text(TEXT("exact3"))},
               {TEXT("mode"), json_text(slice_of(cli_feedback_consent_mode_name(consent.mode)))},
               {TEXT("includeSurface"), json_bool(consent.include_surface)},
               {TEXT("allowSourceDisclosure"), json_bool(cfg.allow_source_disclosure)},
               {TEXT("cohortProjectId"), json_option_text(consent.cohort_project_id)},
               {TEXT("workspaceId"), json_text(wid)},
               {TEXT("ephemeral"), json_bool(cli_feedback_is_ephemeral_env())},
               {TEXT("agentSandbox"), json_bool(cli_feedback_is_agent_sandbox_env())},
               {TEXT("hasIngestToken"), json_bool(ingest_token().some)},
               {TEXT("endpoint"), json_text(endpoint)});
    struct slice text = format("exact3 feedback: mode={} workspace={} endpoint={}",
                               slice_of(cli_feedback_consent_mode_debug(consent.mode)), wid,
                               endpoint);
    *out = outcome_new(
        OBJECT({TEXT("action"), json_text(TEXT("status"))}, {TEXT("ok"), json_bool(true)},
               {TEXT("data"), data}),
        text);
    return true;
}

static bool act_set_mode(const struct cli_feedback_request *request,
                         enum cli_feedback_consent_mode mode, bool include_surface,
                         struct cli_outcome *out, struct slice *error) {
    struct cli_feedback_config cfg = cli_feedback_load_config();
    struct slice key = cli_feedback_canonical_project_key(request->cwd);
    bool fresh = false;
    struct cli_feedback_project_consent *entry =
        cli_feedback_project_map_entry(&cfg.projects, key, &fresh);
    if (fresh)
        *entry = cli_feedback_project_consent_default();
    entry->mode = mode;
    entry->include_surface = include_surface && mode == CLI_FEEDBACK_CONSENT_ALWAYS;
    if (!cli_feedback_save_config(&cfg, error))
        return false;
    struct json data =
        OBJECT({TEXT("mode"), json_text(slice_of(cli_feedback_consent_mode_name(mode)))},
               {TEXT("includeSurface"), json_bool(include_surface)});
    struct slice text =
        format("Updated exact3 feedback mode to `{}` (include_surface={}).",
               slice_of(cli_feedback_consent_mode_debug(mode)), include_surface);
    *out = outcome_new(
        OBJECT({TEXT("action"), json_text(TEXT("consent"))}, {TEXT("ok"), json_bool(true)},
               {TEXT("data"), data}),
        text);
    return true;
}

static bool act_source_disclosure(bool allow, struct cli_outcome *out, struct slice *error) {
    struct cli_feedback_config cfg = cli_feedback_load_config();
    cfg.allow_source_disclosure = allow;
    if (!cli_feedback_save_config(&cfg, error))
        return false;
    struct json data = OBJECT({TEXT("allowSourceDisclosure"), json_bool(allow)});
    struct slice text =
        format("Updated per-user Source Disclosure opt-in to `{}`.", allow);
    *out = outcome_new(
        OBJECT({TEXT("action"), json_text(TEXT("source-disclosure"))},
               {TEXT("ok"), json_bool(true)}, {TEXT("data"), data}),
        text);
    return true;
}

static bool act_cohort(const struct cli_feedback_request *request, struct cli_outcome *out,
                       struct slice *error) {
    struct slice label;
    if (!nonempty(request, TEXT("label"), &label)) {
        *error = TEXT("`exact feedback cohort` requires `--label <name>`");
        return false;
    }
    struct cli_feedback_config cfg = cli_feedback_load_config();
    struct slice key = cli_feedback_canonical_project_key(request->cwd);
    bool fresh = false;
    struct cli_feedback_project_consent *entry =
        cli_feedback_project_map_entry(&cfg.projects, key, &fresh);
    if (fresh)
        *entry = cli_feedback_project_consent_default();
    entry->cohort_project_id = some_text(label);
    if (!cli_feedback_save_config(&cfg, error))
        return false;
    struct json data = OBJECT({TEXT("cohortProjectId"), json_text(label)});
    struct slice text = format("Saved local cohortProjectId `{}`.", label);
    *out = outcome_new(
        OBJECT({TEXT("action"), json_text(TEXT("cohort"))}, {TEXT("ok"), json_bool(true)},
               {TEXT("data"), data}),
        text);
    return true;
}

static bool act_reset_id(struct cli_outcome *out, struct slice *error) {
    struct slice prefix;
    if (!cli_feedback_reset_machine_salt(&prefix, error))
        return false;
    struct json data = OBJECT({TEXT("saltPrefix"), json_text(prefix)});
    struct slice text = format("Rotated machine feedback salt (prefix: {}...).", prefix);
    *out = outcome_new(
        OBJECT({TEXT("action"), json_text(TEXT("reset-id"))}, {TEXT("ok"), json_bool(true)},
               {TEXT("data"), data}),
        text);
    return true;
}

static bool act_clear(const struct cli_feedback_request *request, struct cli_outcome *out,
                      struct slice *error) {
    struct slice root = cli_feedback_feedback_root(request->cwd);
    if (path_exists(root)) {
        struct file_error io = {};
        if (!directory_remove_all(root, &io)) {
            *error = format("clear feedback dir: {}", io.text);
            return false;
        }
    }
    struct json data = OBJECT({TEXT("cleared"), json_bool(true)});
    struct slice text = format("Cleared local feedback state under {}", root);
    *out = outcome_new(
        OBJECT({TEXT("action"), json_text(TEXT("clear"))}, {TEXT("ok"), json_bool(true)},
               {TEXT("data"), data}),
        text);
    return true;
}

static bool act_begin(const struct cli_feedback_request *request, struct cli_outcome *out,
                      struct slice *error) {
    struct cli_feedback_project_consent consent = cli_feedback_effective_consent(request->cwd);
    if (consent.mode == CLI_FEEDBACK_CONSENT_NEVER) {
        *out = disabled_notice(TEXT("begin"));
        return true;
    }
    struct slice_option label = {};
    struct slice value;
    if (request_string(request, TEXT("label"), &value))
        label = some_text(value);
    else if (consent.cohort_project_id.some)
        label = consent.cohort_project_id;
    struct cli_feedback_session_meta meta;
    if (!cli_feedback_begin_session(request->cwd, label, &meta, error))
        return false;
    struct json data = OBJECT({TEXT("sessionId"), json_text(meta.session_id)});
    struct slice text = format("Started feedback session {}", meta.session_id);
    *out = outcome_new(
        OBJECT({TEXT("action"), json_text(TEXT("begin"))}, {TEXT("ok"), json_bool(true)},
               {TEXT("data"), data}),
        text);
    return true;
}

static bool scrub_into(struct cli_feedback_note *note, struct slice text, struct slice *out) {
    struct cli_feedback_redact_report report = cli_feedback_redact_text(text);
    note->secret_matches += report.secret_matches;
    note->high_entropy_hits += report.high_entropy_hits;
    *out = report.redacted;
    return true;
}

static bool add_detail(const struct cli_feedback_request *request, struct slice sid,
                       struct cli_feedback_note *note, struct slice *error) {
    struct cli_feedback_note_detail detail = {};
    struct slice value;
    if (request_string(request, TEXT("receipt"), &value)) {
        struct cli_feedback_telemetry_line_list commands =
            cli_feedback_command_receipts(request->cwd, sid);
        bool found = false;
        struct cli_feedback_telemetry_line command = {};
        EACH (candidate, commands) {
            if (slice_equal(candidate->id, value)) {
                command = *candidate;
                found = true;
                break;
            }
        }
        if (!found) {
            *error = TEXT("Unknown command receipt in this session. Run `exact feedback audit "
                          "--json` to list commands.");
            return false;
        }
        detail.command = (struct cli_feedback_telemetry_line_option){true, command};
    }
    if (request_string(request, TEXT("repro-url"), &value)) {
        struct slice sanitized;
        if (!cli_feedback_sanitize_repro_url(value, &sanitized)) {
            *error = TEXT("--repro-url requires an HTTPS fixture URL");
            return false;
        }
        struct slice redacted;
        scrub_into(note, sanitized, &redacted);
        detail.repro_url = some_text(redacted);
    }
    bool has_input = request_string(request, TEXT("repro-input"), &value);
    if (has_input && value.length > 4096) {
        *error = TEXT("--repro-input accepts up to 4096 bytes. Use --repro-url for a larger "
                      "fixture.");
        return false;
    }
    struct slice redacted;
    if (request_string(request, TEXT("expected"), &value)) {
        scrub_into(note, value, &redacted);
        detail.expected = some_text(redacted);
    }
    if (request_string(request, TEXT("observed"), &value)) {
        scrub_into(note, value, &redacted);
        detail.observed = some_text(redacted);
    }
    if (request_string(request, TEXT("workaround"), &value)) {
        scrub_into(note, value, &redacted);
        detail.workaround = some_text(redacted);
    }
    if (request_string(request, TEXT("detail"), &value)) {
        scrub_into(note, value, &redacted);
        detail.detail = some_text(redacted);
    }
    if (has_input) {
        request_string(request, TEXT("repro-input"), &value);
        scrub_into(note, value, &redacted);
        detail.repro_input = some_text(redacted);
    }
    bool empty = !detail.expected.some && !detail.observed.some && !detail.workaround.some
                 && !detail.detail.some && !detail.repro_input.some && !detail.repro_url.some
                 && !detail.command.some;
    if (!empty) {
        detail.exact_revision = source_revision();
        note->detail = (struct cli_feedback_note_detail_option){true, detail};
    }
    return true;
}

static bool act_note(const struct cli_feedback_request *request, struct slice action,
                     struct cli_outcome *out, struct slice *error) {
    struct cli_feedback_project_consent consent = cli_feedback_effective_consent(request->cwd);
    if (consent.mode == CLI_FEEDBACK_CONSENT_NEVER) {
        *out = disabled_outcome(action);
        return true;
    }
    struct cli_feedback_note note = {};
    struct cli_feedback_session_meta meta = {};
    struct cli_feedback_redact_report report = {};
    if (slice_is(action, "note")) {
        struct slice kind;
        if (!request_string(request, TEXT("kind"), &kind)) {
            *error = TEXT("`exact feedback note` requires `--kind workaround|rough|win`");
            return false;
        }
        if (!slice_in(kind, "workaround", "rough", "win")) {
            *error = format("invalid --kind `{}` (expected: workaround | rough | win)", kind);
            return false;
        }
        struct slice raw;
        if (!nonempty(request, TEXT("summary"), &raw)) {
            *error = TEXT("`exact feedback note` requires `--summary \"<factual line>\"`");
            return false;
        }
        if (!cli_feedback_resolve_or_create_active_session(request->cwd,
                                                           consent.cohort_project_id, &meta,
                                                           error))
            return false;
        note.kind = kind;
        report = cli_feedback_redact_text(raw);
    } else {
        struct slice label, subject, statuses;
        if (slice_is(action, "need")) {
            struct slice capability;
            if (!request_string(request, TEXT("capability"), &capability)) {
                *error = TEXT("`exact feedback need` requires `--capability <name>`");
                return false;
            }
            label = TEXT("capability");
            subject = capability;
            statuses = TEXT("provided|by-hand|missing");
        } else {
            label = TEXT("checkpoint");
            struct slice stage;
            if (!request_string(request, TEXT("area"), &stage))
                stage = TEXT("milestone");
            subject = stage;
            statuses = TEXT("smooth|rough");
        }
        struct slice status;
        if (!request_string(request, TEXT("status"), &status)) {
            *error = format("`exact feedback {}` requires `--status {}`", action, statuses);
            return false;
        }
        bool valid = false;
        EACH (part, slice_split(statuses, TEXT("|")))
            if (slice_equal(*part, status))
                valid = true;
        if (!valid) {
            *error = format("invalid --status `{}`", status);
            return false;
        }
        if (!cli_feedback_resolve_or_create_active_session(request->cwd,
                                                           consent.cohort_project_id, &meta,
                                                           error))
            return false;
        note.kind = action;
        note.status = some_text(status);
        if (slice_is(action, "need"))
            note.capability = some_text(subject);
        else
            note.area = some_text(subject);
        struct slice raw;
        if (request_string(request, TEXT("summary"), &raw))
            report = cli_feedback_redact_text(raw);
        else
            report = cli_feedback_redact_text(
                format("{} `{}` ({})", label, subject, status));
    }
    note.summary = report.redacted;
    note.secret_matches = report.secret_matches;
    note.high_entropy_hits = report.high_entropy_hits;
    bool has_receipt = false;
    struct slice receipt = {}, value;
    if (request_string(request, TEXT("for"), &receipt))
        has_receipt = true;
    if (slice_is(action, "note")) {
        if (!add_detail(request, meta.session_id, &note, error))
            return false;
        if (request_string(request, TEXT("code"), &value))
            note.error_code = some_text(value);
        if (!has_receipt && request_string(request, TEXT("receipt"), &value)) {
            has_receipt = true;
            receipt = value;
        }
    }
    if (!slice_is(action, "checkpoint")) {
        if (request_string(request, TEXT("area"), &value))
            note.area = some_text(value);
        else
            note.area = (struct slice_option){};
        if (request_string(request, TEXT("seam"), &value))
            note.seam = some_text(value);
        if (has_receipt)
            note.receipt_ref = some_text(receipt);
        int64_t cost;
        if (request_integer(request, TEXT("cost-min"), &cost) && cost >= 0
            && cost <= UINT32_MAX)
            note.cost_min = (struct u32_option){true, (uint32_t)cost};
    }
    note.component = TEXT("exact3");
    note.ts = cli_feedback_now_rfc3339();
    if (!cli_feedback_append_note(request->cwd, meta.session_id, &note, error))
        return false;
    struct json data = OBJECT({TEXT("id"), json_text(note.id)});
    if (!slice_is(action, "checkpoint"))
        json_set(&data, TEXT("sessionId"), json_text(meta.session_id));
    struct slice text =
        format("Recorded {} [{}] in session {}", note.kind, note.id, meta.session_id);
    *out = outcome_new(
        OBJECT({TEXT("action"), json_text(action)}, {TEXT("ok"), json_bool(true)},
               {TEXT("data"), data}),
        text);
    return true;
}

static bool act_ack(const struct cli_feedback_request *request, struct cli_outcome *out,
                    struct slice *error) {
    struct cli_feedback_project_consent consent = cli_feedback_effective_consent(request->cwd);
    if (consent.mode == CLI_FEEDBACK_CONSENT_NEVER) {
        *out = disabled_outcome(TEXT("ack"));
        return true;
    }
    struct slice receipt_id, reason_raw;
    if (!request_string(request, TEXT("receipt"), &receipt_id)) {
        *error = TEXT("`exact feedback ack` requires `--receipt <id>`");
        return false;
    }
    if (!nonempty(request, TEXT("reason"), &reason_raw)) {
        *error = TEXT("`exact feedback ack` requires `--reason \"<text>\"`");
        return false;
    }
    struct cli_feedback_session_meta meta;
    if (!cli_feedback_resolve_or_create_active_session(request->cwd, consent.cohort_project_id,
                                                       &meta, error))
        return false;
    struct cli_feedback_redact_report report = cli_feedback_redact_text(reason_raw);
    struct cli_feedback_receipt_ack ack = {
        .ts = cli_feedback_now_rfc3339(),
        .receipt_id = receipt_id,
        .reason = report.redacted,
        .secret_matches = report.secret_matches,
        .high_entropy_hits = report.high_entropy_hits,
    };
    if (!cli_feedback_append_ack(request->cwd, meta.session_id, &ack, error))
        return false;
    struct json data = OBJECT({TEXT("receiptId"), json_text(receipt_id)});
    struct slice text = format("Acknowledged receipt `{}`.", receipt_id);
    *out = outcome_new(
        OBJECT({TEXT("action"), json_text(TEXT("ack"))}, {TEXT("ok"), json_bool(true)},
               {TEXT("data"), data}),
        text);
    return true;
}

static bool act_audit(const struct cli_feedback_request *request, struct cli_outcome *out,
                      struct slice *error) {
    struct cli_feedback_project_consent consent = cli_feedback_effective_consent(request->cwd);
    if (consent.mode == CLI_FEEDBACK_CONSENT_NEVER) {
        *out = disabled_notice(TEXT("audit"));
        return true;
    }
    struct cli_feedback_session_meta meta;
    if (!cli_feedback_resolve_or_create_active_session(request->cwd, consent.cohort_project_id,
                                                       &meta, error))
        return false;
    struct cli_feedback_audit_evaluation eval = cli_feedback_evaluate_session_audit(request->cwd, &meta);
    struct json_list receipts = {}, commands = {};
    EACH (receipt, eval.receipts)
        PUSH(&receipts, cli_feedback_blocking_receipt_value(receipt));
    EACH (command, eval.commands)
        PUSH(&commands, cli_feedback_telemetry_line_value(command));
    struct json data =
        OBJECT({TEXT("sessionId"), json_text(eval.meta.session_id)},
               {TEXT("summary"), cli_feedback_audit_summary_value(&eval.summary)},
               {TEXT("receipts"), json_array(receipts)},
               {TEXT("commands"), json_array(commands)});
    struct builder text = {};
    put_format(&text, "Session feedback audit (session {}, exact3 {}):", eval.meta.session_id,
               TEXT("0.1.0"));
    struct cli_feedback_telemetry_line *latest = LAST(eval.commands);
    if (latest)
        put_format(&text,
                   "\nLatest command [{}] exact {} (exit {}). Attach it with feedback note "
                   "--receipt {}.",
                   latest->id, latest->verb, (int64_t)latest->exit, latest->id);
    size_t index = 0;
    EACH (receipt, eval.receipts) {
        if (receipt->explained || receipt->acked)
            continue;
        index++;
        put_format(&text, "\n  {}. [{}] {}", (uint64_t)index, receipt->id,
                   receipt->description);
    }
    struct cli_feedback_audit_summary summary = eval.summary;
    put_format(&text,
               "\nNotes: {} workaround, {} need, {} win. Receipts: {} explained, {} acked, {} "
               "unexplained.",
               (uint64_t)summary.workaround_count, (uint64_t)summary.need_count,
               (uint64_t)summary.win_count, (uint64_t)summary.explained_receipts,
               (uint64_t)summary.acked_receipts, (uint64_t)summary.unexplained_receipts);
    bool ok = summary.unexplained_receipts == 0;
    *out = outcome_new(
        OBJECT({TEXT("action"), json_text(TEXT("audit"))}, {TEXT("ok"), json_bool(ok)},
               {TEXT("data"), data}),
        built(&text));
    if (!ok) {
        struct slice message = format("{} blocking feedback receipt(s) still unexplained",
                                      (uint64_t)summary.unexplained_receipts);
        struct json diagnostic = cli_diagnostic_new(&FEEDBACK_AUDIT_INCOMPLETE, message);
        struct slice_list argv = {};
        PUSH(&argv, TEXT("exact"));
        PUSH(&argv, TEXT("feedback"));
        PUSH(&argv, TEXT("audit"));
        cli_diagnostic_add_fix(
            &diagnostic,
            cli_fix_command(TEXT("Record a workaround note or acknowledge each receipt"),
                            APPLICABILITY_NONE, argv));
        PUSH(&out->findings, diagnostic);
    }
    return true;
}

static bool act_preview(const struct cli_feedback_request *request, struct cli_outcome *out,
                        struct slice *error) {
    struct cli_feedback_project_consent consent = cli_feedback_effective_consent(request->cwd);
    struct cli_feedback_audit_evaluation eval = {};
    struct cli_feedback_staged_envelope staged = {};
    if (!stage_active(request, consent.cohort_project_id, &eval, &staged, error))
        return false;
    struct slice text = json_print_pretty(staged.payload);
    *out = outcome_new(
        OBJECT({TEXT("action"), json_text(TEXT("preview"))}, {TEXT("ok"), json_bool(true)},
               {TEXT("data"), staged.payload}),
        text);
    return true;
}

static bool act_stage(const struct cli_feedback_request *request, struct cli_outcome *out,
                      struct slice *error) {
    struct cli_feedback_project_consent consent = cli_feedback_effective_consent(request->cwd);
    if (consent.mode == CLI_FEEDBACK_CONSENT_NEVER) {
        *out = disabled_outcome(TEXT("stage"));
        return true;
    }
    struct cli_feedback_audit_evaluation eval = {};
    struct cli_feedback_staged_envelope staged = {};
    if (!stage_active(request, consent.cohort_project_id, &eval, &staged, error))
        return false;
    struct slice path;
    if (!write_staged_in(request->cwd, TEXT("staged"), &staged, &path, error))
        return false;
    struct cli_feedback_session_meta sealed = eval.meta;
    struct slice ignore = {};
    (void)cli_feedback_seal_session(request->cwd, &sealed, &ignore);
    struct json data =
        OBJECT({TEXT("sessionId"), json_text(sealed.session_id)},
               {TEXT("path"), json_text(path)},
               {TEXT("sha256"), json_text(staged.payload_sha256)});
    struct slice text = format("Staged session {} at {}", sealed.session_id, path);
    *out = outcome_new(
        OBJECT({TEXT("action"), json_text(TEXT("stage"))}, {TEXT("ok"), json_bool(true)},
               {TEXT("data"), data}),
        text);
    return true;
}

static bool staged_session_unsafe(struct slice cwd, const struct cli_feedback_staged_envelope *staged,
                                  struct slice staged_id, struct slice *error) {
    (void)cwd;
    struct json *value = json_get(&staged->payload, TEXT("sessionId"));
    if (value && value->kind == JSON_STRING && !cli_feedback_is_safe_session_id(value->string)) {
        *error = format("invalid sessionId `{}` in staged `{}`", value->string, staged_id);
        return true;
    }
    return false;
}

static bool act_send(const struct cli_feedback_request *request, struct cli_outcome *out,
                     struct slice *error) {
    struct cli_feedback_project_consent consent = cli_feedback_effective_consent(request->cwd);
    if (consent.mode == CLI_FEEDBACK_CONSENT_NEVER) {
        *error = TEXT("feedback is disabled (`never`)");
        return false;
    }
    if (consent.mode == CLI_FEEDBACK_CONSENT_LOCAL) {
        *error = TEXT("project consent is `local`");
        return false;
    }
    struct cli_feedback_staged_envelope staged = {};
    struct cli_feedback_session_meta maybe_meta = {};
    bool has_meta = false;
    struct slice staged_id;
    if (request_string(request, TEXT("staged"), &staged_id)) {
        if (!cli_feedback_is_safe_session_id(staged_id)) {
            *error = format("invalid staged session id `{}`", staged_id);
            return false;
        }
        struct slice path =
            path_join(path_join(cli_feedback_feedback_root(request->cwd), TEXT("staged")),
                      format("{}.json", staged_id));
        struct slice raw;
        struct file_error io = {};
        if (!file_read_text(path, &raw, &io)) {
            *error = format("read staged `{}`: {}", staged_id, io.text);
            return false;
        }
        struct slice problem = {};
        if (!serde_read_text(&staged_type, raw, &staged, &problem)) {
            *error = problem;
            return false;
        }
        if (staged_session_unsafe(request->cwd, &staged, staged_id, error))
            return false;
    } else {
        struct cli_feedback_audit_evaluation eval = {};
        if (!stage_active(request, consent.cohort_project_id, &eval, &staged, error))
            return false;
        maybe_meta = eval.meta;
        has_meta = true;
    }
    struct slice_option token = ingest_token();
    bool auto_send = token.some && env_auto_send();
    bool in_sandbox = cli_feedback_is_agent_sandbox_env();
    bool is_tty = stdin_is_terminal() && stdout_is_terminal();
    uint64_t tier = 1;
    struct json *tier_value = json_get(&staged.payload, TEXT("tier"));
    if (tier_value && tier_value->kind == JSON_UNSIGNED)
        tier = tier_value->whole;
    bool wants_tier2 = tier >= 2;
    struct slice_option hold_reason = {};
    if (staged.secret_matches > 0 || staged.high_entropy_hits > 0)
        hold_reason = some_text(TEXT("the secret scan flagged this diary"));
    else if (auto_send)
        hold_reason = (struct slice_option){};
    else if (in_sandbox)
        hold_reason = some_text(TEXT("EXACT3_SANDBOX or EXACT3_AGENT_SANDBOX is set"));
    else if (consent.mode == CLI_FEEDBACK_CONSENT_ASK)
        hold_reason = some_text(TEXT("this project is set to `ask`"));
    else if (wants_tier2 && !consent.include_surface)
        hold_reason = some_text(TEXT("`--surface` needs `exact feedback always --include-surface`"));
    bool can_prompt = is_tty && !auto_send && !in_sandbox;
    if (hold_reason.some) {
        if (!can_prompt) {
            struct slice path;
            if (!write_staged_in(request->cwd, TEXT("staged"), &staged, &path, error))
                return false;
            if (has_meta) {
                struct slice ignore = {};
                (void)cli_feedback_seal_session(request->cwd, &maybe_meta, &ignore);
            }
            struct json data = OBJECT({TEXT("staged"), json_bool(true)},
                                      {TEXT("path"), json_text(path)},
                                      {TEXT("reason"), json_text(hold_reason.value)});
            struct slice text =
                format("Not sent: {}.\nStaged at {}", hold_reason.value, path);
            *out = outcome_new(
                OBJECT({TEXT("action"), json_text(TEXT("send"))}, {TEXT("ok"), json_bool(true)},
                       {TEXT("data"), data}),
                text);
            return true;
        }
        char *unused = nullptr;
        (void)unused;
        struct slice prompt =
            format("Confirming because {}. Send this exact3 feedback payload to collector? "
                   "[y/N] ",
                   hold_reason.value);
        bool confirmed = false;
        if (!prompt_dev_tty(prompt, &confirmed, error))
            return false;
        if (!confirmed) {
            struct slice path;
            if (!write_staged_in(request->cwd, TEXT("staged"), &staged, &path, error))
                return false;
            struct json data = OBJECT({TEXT("staged"), json_bool(true)},
                                      {TEXT("cancelled"), json_bool(true)},
                                      {TEXT("path"), json_text(path)});
            struct slice text = format("Cancelled; staged at {}", path);
            *out = outcome_new(
                OBJECT({TEXT("action"), json_text(TEXT("send"))}, {TEXT("ok"), json_bool(true)},
                       {TEXT("data"), data}),
                text);
            return true;
        }
    }
    struct slice_option endpoint_option = {};
    struct slice endpoint_arg;
    if (request_string(request, TEXT("endpoint"), &endpoint_arg))
        endpoint_option = some_text(endpoint_arg);
    struct slice endpoint = collector_endpoint(endpoint_option);
    if (!validate_collector_endpoint(endpoint, error))
        return false;
    struct slice url =
        format("{}/v2/diary", slice_trim_end_of(endpoint, TEXT("/")));
    struct slice body = json_print(staged.payload);
    struct curl_header_list headers = {};
    PUSH(&headers, ((struct curl_header){TEXT("Content-Type"), TEXT("application/json")}));
    if (token.some)
        PUSH(&headers, ((struct curl_header){TEXT("X-Feedback-Token"), token.value}));
    uint16_t status = 0;
    struct slice response = {};
    if (!curl_request(TEXT("POST"), url, headers, true, body, &status, &response, error))
        return false;
    if (status == 429 || status >= 500) {
        struct slice path;
        struct slice inner = {};
        if (!write_staged_in(request->cwd, TEXT("outbox"), &staged, &path, &inner)) {
            *error = format("queue outbox after HTTP {}: {}", (uint64_t)status, inner);
            return false;
        }
        if (has_meta) {
            struct slice ignore = {};
            (void)cli_feedback_seal_session(request->cwd, &maybe_meta, &ignore);
        }
        struct json data = OBJECT({TEXT("queued"), json_bool(true)},
                                  {TEXT("path"), json_text(path)});
        struct slice text =
            format("Collector rate-limited/unavailable; queued in outbox at {}", path);
        *out = outcome_new(
            OBJECT({TEXT("action"), json_text(TEXT("send"))}, {TEXT("ok"), json_bool(true)},
                   {TEXT("data"), data}),
            text);
        return true;
    }
    if (status != 200 && status != 201) {
        *error = format("collector rejected (HTTP {}): {}", (uint64_t)status, response);
        return false;
    }
    struct json parsed = json_null();
    struct slice problem = {};
    if (!json_parse(response, &parsed, &problem)) {
        *error = problem;
        return false;
    }
    struct json id_value = json_member(&parsed, TEXT("id"));
    struct json token_value = json_member(&parsed, TEXT("deleteToken"));
    if (id_value.kind != JSON_STRING) {
        *error = TEXT("collector response missing id");
        return false;
    }
    if (token_value.kind != JSON_STRING) {
        *error = TEXT("collector response missing deleteToken");
        return false;
    }
    if (has_meta) {
        struct slice ignore = {};
        (void)cli_feedback_seal_session(request->cwd, &maybe_meta, &ignore);
    }
    struct json *sid_value = json_get(&staged.payload, TEXT("sessionId"));
    struct slice session_id =
        sid_value && sid_value->kind == JSON_STRING ? sid_value->string : TEXT("");
    struct cli_feedback_sent_receipt receipt = {
        .id = id_value.string,
        .delete_token = token_value.string,
        .session_id = session_id,
        .sent_at = cli_feedback_now_rfc3339(),
        .endpoint = endpoint,
    };
    struct slice inner = {};
    if (!record_sent_receipt(request->cwd, receipt, &inner)) {
        *error = format("record sent receipt `{}`: {}", id_value.string, inner);
        return false;
    }
    struct json data = OBJECT({TEXT("id"), json_text(id_value.string)},
                              {TEXT("sent"), json_bool(true)});
    struct slice text = format("Sent feedback diary {} (delete anytime: exact feedback delete "
                               "--id {})",
                               id_value.string, id_value.string);
    *out = outcome_new(
        OBJECT({TEXT("action"), json_text(TEXT("send"))}, {TEXT("ok"), json_bool(true)},
               {TEXT("data"), data}),
        text);
    return true;
}

static bool act_delete(const struct cli_feedback_request *request, struct cli_outcome *out,
                       struct slice *error) {
    struct slice id;
    if (!request_string(request, TEXT("id"), &id)) {
        *error = TEXT("`exact feedback delete` requires `--id <diary-id>`");
        return false;
    }
    struct slice root = cli_feedback_feedback_root(request->cwd);
    struct slice sent_path = path_join(root, TEXT("sent.json"));
    int32_t lock;
    if (!cli_feedback_lock_file(path_join(root, TEXT(".sent.lock")), &lock, error))
        return false;
    struct cli_feedback_sent_receipt_list all = {};
    bool read = read_sent_receipts(sent_path, &all, error);
    cli_feedback_unlock_file(lock);
    if (!read)
        return false;
    struct cli_feedback_sent_receipt receipt = {};
    bool found = false;
    EACH (item, all) {
        if (slice_equal(item->id, id)) {
            receipt = *item;
            found = true;
            break;
        }
    }
    if (!found) {
        *error = format("no stored receipt for `{}`", id);
        return false;
    }
    if (!cli_feedback_is_safe_session_id(id)) {
        *error = format("invalid diary id `{}`", id);
        return false;
    }
    struct slice endpoint_arg, endpoint;
    if (request_string(request, TEXT("endpoint"), &endpoint_arg))
        endpoint = endpoint_arg;
    else
        endpoint = receipt.endpoint;
    if (!validate_collector_endpoint(endpoint, error))
        return false;
    struct slice url = format("{}/v2/diary/{}", slice_trim_end_of(endpoint, TEXT("/")), id);
    struct curl_header_list headers = {};
    PUSH(&headers, ((struct curl_header){TEXT("X-Delete-Token"), receipt.delete_token}));
    uint16_t status = 0;
    struct slice body = {};
    if (!curl_request(TEXT("DELETE"), url, headers, false, (struct slice){}, &status, &body, error))
        return false;
    if (status != 200 && status != 204) {
        *error = format("delete rejected (HTTP {}): {}", (uint64_t)status, body);
        return false;
    }
    struct slice inner = {};
    if (!remove_sent_receipt(request->cwd, id, &inner)) {
        *error = format("update sent receipts after deleting `{}`: {}", id, inner);
        return false;
    }
    struct json data =
        OBJECT({TEXT("deleted"), json_bool(true)}, {TEXT("id"), json_text(id)});
    struct slice text = format("Deleted feedback diary `{}`.", id);
    *out = outcome_new(
        OBJECT({TEXT("action"), json_text(TEXT("delete"))}, {TEXT("ok"), json_bool(true)},
               {TEXT("data"), data}),
        text);
    return true;
}

// ---- Throughput scan and entry points ------------------------------------------------------------

static bool record_cli_exit_quiet(struct slice cwd, struct slice verb) {
    if (slice_in(verb, "feedback", "help", "version", "ops", "explain")
        || cli_feedback_is_globally_disabled())
        return true;
    struct slice_option explicit = environment(TEXT("EXACT3_FEEDBACK_SESSION"));
    if (!path_is_directory(path_join(cwd, TEXT(".exact3"))) && !explicit.some)
        return true;
    struct cli_feedback_project_consent consent = cli_feedback_effective_consent(cwd);
    return consent.mode == CLI_FEEDBACK_CONSENT_NEVER;
}

void cli_feedback_record_cli_exit(struct slice cwd, struct slice verb, struct slice_option host,
                                  const struct cli_envelope *envelope) {
    if (record_cli_exit_quiet(cwd, verb))
        return;
    struct cli_feedback_project_consent consent = cli_feedback_effective_consent(cwd);
    struct cli_feedback_session_meta meta;
    struct slice ignore = {};
    if (!cli_feedback_resolve_or_create_active_session(cwd, consent.cohort_project_id, &meta,
                                                       &ignore))
        return;
    struct slice_list codes = {};
    EACH (finding, envelope->findings) {
        struct json *id_value = json_get(finding, TEXT("id"));
        struct slice id = id_value && id_value->kind == JSON_STRING ? id_value->string
                                                                     : (struct slice){};
        struct builder builder = {};
        for (uint32_t i = 0; i < id.length; i++) {
            char c = id.at[i];
            if (c == '.')
                put_byte(&builder, '_');
            else
                put_byte(&builder, c);
        }
        struct slice code = slice_ascii_upper(built(&builder));
        if (!codes.count || !slice_equal(codes.at[codes.count - 1], code))
            PUSH(&codes, code);
    }
    if (envelope->exit_code != 0 && !codes.count)
        PUSH(&codes, TEXT("UNCODED"));
    struct cli_feedback_telemetry_line line = {
        .ts = cli_feedback_now_rfc3339(),
        .epoch = cli_feedback_now_epoch_secs(),
        .source = TEXT("cli"),
        .component = TEXT("exact3"),
        .exact_revision = source_revision(),
        .verb = verb,
        .target = host,
        .exit = envelope->exit_code,
        .ms = envelope->receipt.elapsed_ms,
        .error_codes = codes,
    };
    (void)cli_feedback_append_cli_telemetry(cwd, meta.session_id, line, &ignore);
}

struct cli_outcome cli_feedback_run(const struct cli_feedback_request *request) {
    struct slice action = request->action;
    struct cli_outcome out = {};
    struct slice error = {};
    bool ok = true;
    if (slice_is(action, "status"))
        ok = act_status(request, &out);
    else if (slice_is(action, "begin"))
        ok = act_begin(request, &out, &error);
    else if (slice_is(action, "note") || slice_is(action, "need")
             || slice_is(action, "checkpoint"))
        ok = act_note(request, action, &out, &error);
    else if (slice_is(action, "ack"))
        ok = act_ack(request, &out, &error);
    else if (slice_is(action, "audit"))
        ok = act_audit(request, &out, &error);
    else if (slice_is(action, "preview"))
        ok = act_preview(request, &out, &error);
    else if (slice_is(action, "stage"))
        ok = act_stage(request, &out, &error);
    else if (slice_is(action, "send"))
        ok = act_send(request, &out, &error);
    else if (slice_is(action, "delete"))
        ok = act_delete(request, &out, &error);
    else if (slice_is(action, "ask"))
        ok = act_set_mode(request, CLI_FEEDBACK_CONSENT_ASK, false, &out, &error);
    else if (slice_is(action, "local"))
        ok = act_set_mode(request, CLI_FEEDBACK_CONSENT_LOCAL, false, &out, &error);
    else if (slice_is(action, "never"))
        ok = act_set_mode(request, CLI_FEEDBACK_CONSENT_NEVER, false, &out, &error);
    else if (slice_is(action, "always"))
        ok = act_set_mode(request, CLI_FEEDBACK_CONSENT_ALWAYS,
                          request_flag(request, TEXT("include-surface")), &out, &error);
    else if (slice_is(action, "allow-source-disclosure"))
        ok = act_source_disclosure(true, &out, &error);
    else if (slice_is(action, "disallow-source-disclosure"))
        ok = act_source_disclosure(false, &out, &error);
    else if (slice_is(action, "cohort"))
        ok = act_cohort(request, &out, &error);
    else if (slice_is(action, "reset-id"))
        ok = act_reset_id(&out, &error);
    else if (slice_is(action, "clear"))
        ok = act_clear(request, &out, &error);
    else {
        error = format(
            "unknown feedback action `{}` (expected: status | begin | note | need | checkpoint | "
            "ack | audit | preview | stage | send | delete | ask | local | always | never | "
            "cohort | reset-id | clear)",
            action);
        ok = false;
    }
    if (!ok)
        return refused_message(error);
    return out;
}
