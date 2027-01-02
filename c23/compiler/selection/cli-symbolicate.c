// cli/src/ops/release.rs and delivery/src/faults.rs: offline sidecar symbolication.
#include "cli-symbolicate.h"
#include "../base/file.h"
#include <string.h>

static struct json field(struct json *value, const char *name) {
    return json_member(value, (struct slice){name, (uint32_t)strlen(name)});
}

static struct slice text_field(struct json *value, const char *name) {
    struct json item = field(value, name);
    return item.kind == JSON_STRING ? item.string : (struct slice){};
}

static bool string_field_valid(struct json *value, const char *name) {
    return field(value, name).kind == JSON_STRING;
}

static struct slice path_from_cwd(struct slice cwd, struct slice path) {
    if (path.length && (path.at[0] == '/' || path.at[0] == '\\'))
        return path;
    return format("{}/{}", cwd, path);
}

static uint64_t number_field(struct json *value, const char *name, bool *ok) {
    struct json item = field(value, name);
    if (item.kind != JSON_UNSIGNED || item.whole > UINT32_MAX) {
        *ok = false;
        return 0;
    }
    return (uint32_t)item.whole;
}

static uint64_t number_field_u64(struct json *value, const char *name, bool *ok) {
    struct json item = field(value, name);
    if (item.kind != JSON_UNSIGNED) {
        *ok = false;
        return 0;
    }
    return item.whole;
}

static struct cli_outcome symbolicate_refusal(const struct id *id, struct slice message) {
    struct json_list findings = {};
    PUSH(&findings, cli_diagnostic_new(id, message));
    return cli_outcome_refused(findings);
}

static struct cli_outcome symbolicate_internal(struct slice message) {
    return symbolicate_refusal(&CLI_INTERNAL, message);
}

static struct json location(struct slice file, uint64_t line, uint64_t column, struct slice symbol) {
    struct json result = json_object();
    json_set(&result, TEXT("file"), json_text(file));
    json_set(&result, TEXT("line"), json_u64(line));
    json_set(&result, TEXT("column"), json_u64(column));
    json_set(&result, TEXT("symbol"), symbol.length ? json_text(symbol) : json_null());
    return result;
}

static struct json map_location(struct json *map, struct slice key) {
    struct json value = json_member(map, key);
    if (value.kind != JSON_OBJECT || !text_field(&value, "file").length)
        return json_null();
    bool valid = true;
    uint64_t line = number_field(&value, "line", &valid);
    uint64_t column = number_field(&value, "column", &valid);
    return valid ? location(text_field(&value, "file"), line, column, text_field(&value, "symbol"))
                 : json_null();
}

static bool identity_matches(struct json *record, struct json *archive, struct slice *error) {
    struct json identity = field(record, "identity");
    if (!string_field_valid(&identity, "bundle_digest")
        || !string_field_valid(&identity, "binary_digest")
        || !string_field_valid(archive, "bundle_digest")
        || !string_field_valid(archive, "binary_digest")) {
        *error = TEXT("invalid digest fields");
        return false;
    }
    const char *keys[] = {"bundle_digest", "binary_digest"};
    for (uint32_t i = 0; i < 2; i++) {
        struct slice expected = text_field(archive, keys[i]);
        struct slice got = text_field(&identity, keys[i]);
        if (!slice_equal(expected, got)) {
            *error = format("{} mismatch: symbols `{}`, fault `{}`", keys[i], expected, got);
            return false;
        }
    }
    return true;
}

struct cli_outcome cli_symbolicate(const struct cli_session_params *params) {
    if (!params->has_target)
        return symbolicate_refusal(&CLI_MISSING_ARGUMENT, TEXT("supply a fault record JSON path"));
    struct json symbol_arg = field((struct json *)&params->args, "symbols");
    if (symbol_arg.kind != JSON_STRING || !symbol_arg.string.length)
        return symbolicate_refusal(&CLI_MISSING_ARGUMENT, TEXT("`symbolicate` needs `--symbols`"));
    struct slice fault_path = path_from_cwd(params->cwd, params->target);
    struct u8_list fault_bytes = {}, archive_bytes = {};
    struct file_error io = {};
    if (!file_read(fault_path, &fault_bytes, &io))
        return symbolicate_internal(format("cannot read fault `{}`: {}", params->target, io.text));
    struct slice archive_path = path_from_cwd(params->cwd, symbol_arg.string);
    if (!file_read(archive_path, &archive_bytes, &io))
        return symbolicate_internal(format("cannot read symbols `{}`: {}", archive_path, io.text));
    struct json record = {}, archive = {};
    struct slice parse_error = {};
    if (!json_parse(text_of_bytes(fault_bytes), &record, &parse_error))
        return symbolicate_internal(format("cannot read fault `{}`: {}", params->target, parse_error));
    if (!json_parse(text_of_bytes(archive_bytes), &archive, &parse_error))
        return symbolicate_internal(format("cannot read symbols `{}`: {}", archive_path, parse_error));
    if (record.kind != JSON_OBJECT || archive.kind != JSON_OBJECT
        || field(&record, "identity").kind != JSON_OBJECT || field(&record, "fault").kind != JSON_OBJECT)
        return symbolicate_internal(TEXT("symbolication refused: malformed fault or symbol archive"));
    struct json identity = field(&record, "identity");
    bool timestamp_valid = true;
    (void)number_field_u64(&record, "timestamp_ms", &timestamp_valid);
    if (!timestamp_valid || !string_field_valid(&identity, "release_id")
        || !string_field_valid(&identity, "platform") || !string_field_valid(&identity, "target_arch"))
        return symbolicate_internal(TEXT("symbolication refused: malformed fault identity"));
    struct slice error = {};
    if (!identity_matches(&record, &archive, &error))
        return symbolicate_internal(format("symbolication refused: {}", error));

    struct json fault = field(&record, "fault");
    struct slice kind = text_field(&fault, "kind");
    struct json frames = json_array((struct json_list){});
    struct slice summary = {};
    if (slice_is(kind, "contract-plan-site")) {
        if (!string_field_valid(&fault, "refusal_code"))
            return symbolicate_internal(TEXT("symbolication refused: invalid plan refusal code"));
        bool valid = true;
        uint64_t id = number_field(&fault, "site_id", &valid);
        if (!valid)
            return symbolicate_internal(TEXT("symbolication refused: invalid plan site id"));
        struct json map = field(&archive, "plan_sites");
        struct json loc = map_location(&map, format("{}", id));
        if (loc.kind == JSON_NULL)
            return symbolicate_internal(format("symbolication refused: unknown plan site {}", id));
        PUSH(&frames.array, loc);
        summary = format("contract refusal {}", text_field(&fault, "refusal_code"));
    } else if (slice_is(kind, "game-fatal")) {
        if (!string_field_valid(&fault, "code"))
            return symbolicate_internal(TEXT("symbolication refused: invalid game fatal code"));
        bool valid = true;
        uint64_t id = number_field(&fault, "site_id", &valid);
        if (!valid)
            return symbolicate_internal(TEXT("symbolication refused: invalid game site id"));
        struct json map = field(&archive, "game_sites");
        struct json loc = map_location(&map, format("{}", id));
        if (loc.kind == JSON_NULL)
            return symbolicate_internal(format("symbolication refused: unknown game site {}", id));
        PUSH(&frames.array, loc);
        bool frame_valid = true;
        uint64_t frame = number_field_u64(&fault, "frame", &frame_valid);
        if (!frame_valid)
            return symbolicate_internal(TEXT("symbolication refused: invalid game frame"));
        summary = format("game fatal {} at frame {}", text_field(&fault, "code"), frame);
    } else if (slice_is(kind, "rust-panic")) {
        bool valid = true;
        uint64_t id = number_field(&fault, "file_id", &valid);
        uint64_t line = number_field(&fault, "line", &valid);
        uint64_t column = number_field(&fault, "column", &valid);
        if (!valid)
            return symbolicate_internal(TEXT("symbolication refused: invalid rust location"));
        struct json files = field(&archive, "rust_files");
        struct json file_value = json_member(&files, format("{}", id));
        struct slice file = file_value.kind == JSON_STRING ? file_value.string : (struct slice){};
        if (!file.length)
            return symbolicate_internal(format("symbolication refused: unknown rust file {}", id));
        PUSH(&frames.array, location(file, line, column, (struct slice){}));
        summary = TEXT("rust panic");
    } else if (slice_is(kind, "ibex-bytecode")) {
        if (!string_field_valid(&fault, "error_code"))
            return symbolicate_internal(TEXT("symbolication refused: invalid ibex error code"));
        struct json offsets = field(&fault, "bytecode_offsets");
        if (offsets.kind != JSON_ARRAY)
            return symbolicate_internal(TEXT("symbolication refused: invalid ibex offsets"));
        struct json map = field(&archive, "ibex_offsets");
        bool valid = true;
        uint64_t module = number_field(&fault, "module_id", &valid);
        if (!valid)
            return symbolicate_internal(TEXT("symbolication refused: invalid ibex module id"));
        for (uint32_t i = 0; i < offsets.array.count; i++) {
            struct json *offset = &offsets.array.at[i];
            if (offset->kind != JSON_UNSIGNED || offset->whole > UINT32_MAX)
                return symbolicate_internal(TEXT("symbolication refused: invalid ibex offsets"));
            uint32_t value = (uint32_t)offset->whole;
            struct json loc = map_location(&map, format("{}:{}", module, value));
            if (loc.kind == JSON_NULL)
                return symbolicate_internal(format("symbolication refused: unknown ibex offset {}:{}",
                                                  module, value));
            PUSH(&frames.array, loc);
        }
        summary = format("ibex3 exception {}", text_field(&fault, "error_code"));
    } else if (slice_is(kind, "ota-rollback")) {
        struct json event = fault;
        struct json demoted = field(&event, "demoted_release");
        if (!string_field_valid(&event, "reason") || field(&demoted, "manifest_sha256").kind != JSON_STRING)
            return symbolicate_internal(TEXT("symbolication refused: malformed rollback record"));
        bool sequence_valid = true;
        uint64_t sequence = number_field_u64(&demoted, "sequence", &sequence_valid);
        bool exits_valid = true;
        uint64_t exits = number_field(&event, "abnormal_exit_count", &exits_valid);
        if (!sequence_valid || !exits_valid)
            return symbolicate_internal(TEXT("symbolication refused: invalid demoted release sequence"));
        summary = format("ota rollback of seq {} ({}, {} exits)",
                         sequence,
                         text_field(&event, "reason"),
                         exits);
    } else {
        return symbolicate_internal(format("symbolication refused: unknown fault kind `{}`", kind));
    }

    struct json result = json_object();
    json_set(&result, TEXT("release_id"), json_text(text_field(&identity, "release_id")));
    json_set(&result, TEXT("summary"), json_text(summary));
    json_set(&result, TEXT("frames"), frames);
    return cli_outcome_new(result, format("{}: {}", text_field(&identity, "release_id"), summary));
}
