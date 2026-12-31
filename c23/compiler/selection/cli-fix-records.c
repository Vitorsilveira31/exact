// The serde tables of the diagnostic record and its range (diag/src/lib.rs, diag/src/apply.rs)
// and the JSON reader that checks text is UTF-8, as `serde_json::from_slice` does.
#include "cli-fix.h"
#include "../base/json-reader.h"

static const struct serde_type texts = {
    .kind = SERDE_LIST, .size = sizeof(struct slice_list), .step = sizeof(struct slice), .of = &serde_text};

// ---- The record (diag/src/lib.rs) -------------------------------------------------------------

static const struct serde_variant class_variants[] = {
    {.name = "finding", .rust = "Finding", .kind = DIAG_CLASS_FINDING, .shape = SERDE_EMPTY},
    {.name = "usage", .rust = "Usage", .kind = DIAG_CLASS_USAGE, .shape = SERDE_EMPTY},
    {.name = "environment", .rust = "Environment", .kind = DIAG_CLASS_ENVIRONMENT, .shape = SERDE_EMPTY},
    {.name = "internal", .rust = "Internal", .kind = DIAG_CLASS_INTERNAL, .shape = SERDE_EMPTY},
};
static const struct serde_type class_wire = {
    .kind = SERDE_ENUM, .kind_size = sizeof(enum diag_class), .name = "Class",
    .variants = class_variants, .count = sizeof class_variants / sizeof *class_variants};

static const struct serde_variant severity_variants[] = {
    {.name = "error", .rust = "Error", .kind = SEVERITY_ERROR, .shape = SERDE_EMPTY},
    {.name = "warning", .rust = "Warning", .kind = SEVERITY_WARNING, .shape = SERDE_EMPTY},
};
static const struct serde_type severity_wire = {
    .kind = SERDE_ENUM, .kind_size = sizeof(enum severity), .name = "Severity",
    .variants = severity_variants, .count = sizeof severity_variants / sizeof *severity_variants};

static const struct serde_variant applicability_variants[] = {
    {.name = "machine-applicable", .rust = "MachineApplicable", .kind = APPLICABILITY_MACHINE_APPLICABLE,
     .shape = SERDE_EMPTY},
    {.name = "possibly-wrong", .rust = "PossiblyWrong", .kind = APPLICABILITY_POSSIBLY_WRONG, .shape = SERDE_EMPTY},
    {.name = "none", .rust = "None", .kind = APPLICABILITY_NONE, .shape = SERDE_EMPTY},
};
static const struct serde_type applicability_wire = {
    .kind = SERDE_ENUM, .kind_size = sizeof(enum applicability), .name = "Applicability",
    .variants = applicability_variants, .count = sizeof applicability_variants / sizeof *applicability_variants};

static const struct serde_field range_fields[] = {
    {.name = "file", .at = offsetof(struct diag_range, file), .type = &serde_text},
    {.name = "start", .at = offsetof(struct diag_range, start), .type = &serde_size},
    {.name = "end", .at = offsetof(struct diag_range, end), .type = &serde_size},
    {.name = "line", .at = offsetof(struct diag_range, line), .type = &serde_size},
    {.name = "column", .at = offsetof(struct diag_range, column), .type = &serde_size},
};
static const struct serde_type range_wire = {
    .kind = SERDE_STRUCT, .shape = SERDE_NAMED, .deny_unknown = true, .name = "Range",
    .size = sizeof(struct diag_range), .fields = range_fields, .count = sizeof range_fields / sizeof *range_fields};
static const struct serde_type range_option_wire = {
    .kind = SERDE_OPTION, .size = sizeof(struct diag_range_option),
    .at = offsetof(struct diag_range_option, value), .of = &range_wire};

static const struct serde_field related_fields[] = {
    {.name = "range", .at = offsetof(struct diag_related, range), .type = &range_wire},
    {.name = "note", .at = offsetof(struct diag_related, note), .type = &serde_text},
};
static const struct serde_type related_wire = {
    .kind = SERDE_STRUCT, .shape = SERDE_NAMED, .deny_unknown = true, .name = "Related",
    .size = sizeof(struct diag_related), .fields = related_fields,
    .count = sizeof related_fields / sizeof *related_fields};
static const struct serde_type related_list_wire = {
    .kind = SERDE_LIST, .size = sizeof(struct diag_related_list), .step = sizeof(struct diag_related),
    .of = &related_wire};

static const struct serde_field host_fact_fields[] = {
    {.name = "host", .at = offsetof(struct host_fact, host), .type = &serde_text},
    {.name = "fact", .at = offsetof(struct host_fact, fact), .type = &serde_text},
};
static const struct serde_type host_fact_wire = {
    .kind = SERDE_STRUCT, .shape = SERDE_NAMED, .deny_unknown = true, .name = "HostFact",
    .size = sizeof(struct host_fact), .fields = host_fact_fields,
    .count = sizeof host_fact_fields / sizeof *host_fact_fields};
static const struct serde_type host_fact_option_wire = {
    .kind = SERDE_OPTION, .size = sizeof(struct host_fact_option),
    .at = offsetof(struct host_fact_option, value), .of = &host_fact_wire};

static const struct serde_field replacement_fields[] = {
    {.name = "start", .at = offsetof(struct diag_replacement, start), .type = &serde_size},
    {.name = "end", .at = offsetof(struct diag_replacement, end), .type = &serde_size},
    {.name = "text", .at = offsetof(struct diag_replacement, text), .type = &serde_text},
};
static const struct serde_type replacement_wire = {
    .kind = SERDE_STRUCT, .shape = SERDE_NAMED, .deny_unknown = true, .name = "Replacement",
    .size = sizeof(struct diag_replacement), .fields = replacement_fields,
    .count = sizeof replacement_fields / sizeof *replacement_fields};
static const struct serde_type replacements_wire = {
    .kind = SERDE_LIST, .size = sizeof(struct diag_replacement_list), .step = sizeof(struct diag_replacement),
    .of = &replacement_wire};

static const struct serde_field file_edit_fields[] = {
    {.name = "file", .at = offsetof(struct diag_file_edit, file), .type = &serde_text},
    {.name = "revision", .at = offsetof(struct diag_file_edit, revision), .type = &serde_text},
    {.name = "replacements", .at = offsetof(struct diag_file_edit, replacements), .type = &replacements_wire},
};
static const struct serde_type file_edit_wire = {
    .kind = SERDE_STRUCT, .shape = SERDE_NAMED, .deny_unknown = true, .name = "FileEdit",
    .size = sizeof(struct diag_file_edit), .fields = file_edit_fields,
    .count = sizeof file_edit_fields / sizeof *file_edit_fields};
static const struct serde_type files_wire = {
    .kind = SERDE_LIST, .size = sizeof(struct diag_file_edit_list), .step = sizeof(struct diag_file_edit),
    .of = &file_edit_wire};

static const struct serde_field edit_action_fields[] = {
    {.name = "files", .at = offsetof(struct diag_action, edit.files), .type = &files_wire},
};
static const struct serde_field command_action_fields[] = {
    {.name = "argv", .at = offsetof(struct diag_action, command.argv), .type = &texts},
};
static const struct serde_variant action_variants[] = {
    {.name = "edit", .rust = "Edit", .shape = SERDE_NAMED, .kind = DIAG_ACTION_EDIT,
     .fields = edit_action_fields, .count = 1},
    {.name = "command", .rust = "Command", .shape = SERDE_NAMED, .kind = DIAG_ACTION_COMMAND,
     .fields = command_action_fields, .count = 1},
};
static const struct serde_type action_wire = {
    .kind = SERDE_ENUM, .kind_size = sizeof(enum diag_action_kind), .name = "Action", .deny_unknown = true,
    .tagging = SERDE_INTERNAL, .tag = "kind",
    .variants = action_variants, .count = sizeof action_variants / sizeof *action_variants};

static const struct serde_field fix_fields[] = {
    {.name = "title", .at = offsetof(struct diag_fix, title), .type = &serde_text},
    {.name = "applicability", .at = offsetof(struct diag_fix, applicability), .type = &applicability_wire},
    {.name = "action", .at = offsetof(struct diag_fix, action), .type = &action_wire},
};
static const struct serde_type fix_wire = {
    .kind = SERDE_STRUCT, .shape = SERDE_NAMED, .deny_unknown = true, .name = "Fix",
    .size = sizeof(struct diag_fix), .fields = fix_fields, .count = sizeof fix_fields / sizeof *fix_fields};
static const struct serde_type fixes_wire = {
    .kind = SERDE_LIST, .size = sizeof(struct diag_fix_list), .step = sizeof(struct diag_fix), .of = &fix_wire};

static const struct serde_type text_option_wire = {
    .kind = SERDE_OPTION, .size = sizeof(struct slice_option),
    .at = offsetof(struct slice_option, value), .of = &serde_text};

static const struct serde_type consequences_wire = {
    .kind = SERDE_LIST, .size = sizeof(struct diag_diagnostic_list), .step = sizeof(struct diag_diagnostic),
    .of = &cli_fix_diagnostic_wire};

#define DIAG_FIELD(row, field, wire) {.name = #field, .at = offsetof(struct row, field), .type = &wire}
static const struct serde_field diagnostic_fields[] = {
    DIAG_FIELD(diag_diagnostic, id, serde_text),
    DIAG_FIELD(diag_diagnostic, class, class_wire),
    DIAG_FIELD(diag_diagnostic, severity, severity_wire),
    DIAG_FIELD(diag_diagnostic, message, serde_text),
    DIAG_FIELD(diag_diagnostic, range, range_option_wire),
    DIAG_FIELD(diag_diagnostic, lost, text_option_wire),
    DIAG_FIELD(diag_diagnostic, expected, text_option_wire),
    DIAG_FIELD(diag_diagnostic, actual, text_option_wire),
    DIAG_FIELD(diag_diagnostic, related, related_list_wire),
    DIAG_FIELD(diag_diagnostic, host_fact, host_fact_option_wire),
    DIAG_FIELD(diag_diagnostic, fixes, fixes_wire),
    DIAG_FIELD(diag_diagnostic, doc, serde_text),
    DIAG_FIELD(diag_diagnostic, consequences, consequences_wire),
};
#undef DIAG_FIELD
const struct serde_type cli_fix_diagnostic_wire = {
    .kind = SERDE_STRUCT, .shape = SERDE_NAMED, .deny_unknown = true, .name = "Diagnostic",
    .size = sizeof(struct diag_diagnostic), .fields = diagnostic_fields,
    .count = sizeof diagnostic_fields / sizeof *diagnostic_fields};

// ---- The record as JSON -----------------------------------------------------------------------

bool cli_fix_record_read(const struct json *value, struct diag_diagnostic *out, struct slice *error) {
    return serde_read_value(&cli_fix_diagnostic_wire, value, out, error);
}

struct json cli_fix_diagnostic_json(const struct diag_diagnostic *d) {
    struct json out = {};
    struct slice error = {};
    if (!serde_value(&cli_fix_diagnostic_wire, d, &out, &error))
        panic(format("a diagnostic record cannot be written as JSON: {}", error));
    return out;
}

// ---- Reading bytes as JSON --------------------------------------------------------------------

bool cli_fix_json_parse(struct slice bytes, struct json *out, struct slice *error) {
    struct json_reader r = {.text = bytes, .depth = JSON_DEPTH, .bytes = true, .error = error};
    TRY(json_read_value(&r, out));
    return json_skip(&r) < 0 || json_refuse_next(&r, "trailing characters");
}

// ---- Range::in_text ---------------------------------------------------------------------------

static uint32_t boundary_before(struct slice text, size_t at) {
    uint32_t position = at > text.length ? text.length : (uint32_t)at;
    while (position > 0 && !slice_is_boundary(text, position))
        position--;
    return position;
}

struct diag_range cli_fix_range_in_text(struct slice file, struct slice text, size_t start, size_t end) {
    uint32_t first = boundary_before(text, start), last = boundary_before(text, end);
    if (last < first) last = first;
    size_t line = 1;
    uint32_t line_start = 0;
    for (uint32_t i = 0; i < first; i++)
        if (text.at[i] == '\n') {
            line++;
            line_start = i + 1;
        }
    uint32_t column = slice_characters(slice_range(text, line_start, first)) + 1;
    return (struct diag_range){file, first, last, line, column};
}
