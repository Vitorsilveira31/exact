// `exact fix`: the core of cli/src/ops/fix.rs and its modules (model.rs, file.rs, replace.rs).
//
// Everything here allocates from the arena the caller has open (`arena_begin`), and nothing is
// released until `arena_end`.
#ifndef EXACT_SELECTION_CLI_FIX_H
#define EXACT_SELECTION_CLI_FIX_H
#include "../base/common.h"
#include "../base/file.h"
#include "../base/outside.h"
#include "../base/serde.h"
#include "../diag/diag.h"

// ---- What a CLI handler calls ---------------------------------------------------------------

// A command to run after this one: `exact_op::Next`.
struct cli_fix_next {
    struct slice_list argv;
    struct slice why;
    enum applicability applicability;
};
LIST(cli_fix_next_list, struct cli_fix_next);

// A file the operation wrote: `exact_op::Artifact`.
struct cli_fix_artifact {
    struct slice path;
    struct slice revision;
    uint64_t bytes;
};
LIST(cli_fix_artifact_list, struct cli_fix_artifact);

struct cli_fix_request {
    struct slice cwd;       // the directory relative paths are read from
    struct slice target;    // the records file, or "-" for standard input
    bool dry_run;           // rehearse every step but the rename
    struct slice_list argv; // the command line of the receipt, from `exact`
};

// `exact_op::Outcome` of `fix`.
struct cli_fix_result {
    bool refused;      // the records could not be read: `result` is null and `text` is empty
    struct json result;
    struct slice text;
    struct diag_diagnostic_list findings;
    struct cli_fix_next_list next;
    struct cli_fix_artifact_list artifacts;
};

// The handler of `exact fix`: reads the records, applies their machine-applicable edits and
// derives the result, findings, next commands and artifacts.
void cli_fix_run(const struct cli_fix_request *request, struct cli_fix_result *out);

// The diagnostic record as JSON, in the form of diag/tables/record.schema.json.
struct json cli_fix_diagnostic_json(const struct diag_diagnostic *d);
struct json cli_fix_next_json(const struct cli_fix_next *n);
struct json cli_fix_artifact_json(const struct cli_fix_artifact *a);

// `write_source` of file.rs: replaces the file at `path` when it still has the revision of
// `before`, with the bytes of `after`. False with the reason when refused.
bool cli_fix_write_source(struct slice path, struct slice before, struct slice after, struct slice *why);
// `io_detail` of file.rs: what a failed file call prints.
struct slice cli_fix_io_detail(const struct file_error *error);

// ---- Parts shared by the files of the port ---------------------------------------------------

// model.rs: a file an edit names: the path as written, and what it resolves to.
struct cli_fix_file {
    struct slice written;
    struct slice identity;
};

// model.rs: why an item was not applied.
struct cli_fix_reason {
    const struct id *id;
    struct slice detail;
};

// model.rs: what a file's new content is, written or rehearsed.
struct cli_fix_written {
    struct slice revision;
    uint64_t bytes;
};

enum cli_fix_outcome_kind : uint8_t {
    CLI_FIX_OUTCOME_APPLIED,
    CLI_FIX_OUTCOME_WOULD_APPLY,
    CLI_FIX_OUTCOME_SKIPPED,
    CLI_FIX_OUTCOME_FAILED,
};

// model.rs: exactly one of the four, with its revision or reason.
struct cli_fix_outcome {
    enum cli_fix_outcome_kind kind;
    struct cli_fix_written written;
    struct cli_fix_reason reason;
};

// model.rs: an edit, and what became of it.
struct cli_fix_item {
    uint32_t record; // the record's place among all records, depth first
    struct diag_fix *fix;
    struct diag_file_edit *edit;
    struct cli_fix_file file;
    struct cli_fix_outcome outcome;
};
LIST(cli_fix_item_list, struct cli_fix_item);

// model.rs: the items of one file with one outcome.
struct cli_fix_row {
    struct slice path;
    struct slice identity;
    struct cli_fix_outcome outcome;
    struct u32_list items; // indices into the item list, in order
};
LIST(cli_fix_row_list, struct cli_fix_row);

struct cli_fix_counts {
    uint32_t applied, would_apply, skipped, failed;
};

// The records of an envelope or of an array, and the command that produced them.
struct cli_fix_records {
    struct diag_diagnostic_list records;
    bool has_producer;
    struct slice_list producer;
};
LIST(cli_fix_record_list, struct diag_diagnostic *);

// The producer of three derivations: `records` in depth-first order, and its optional producer.
struct cli_fix_producer {
    bool some;
    struct slice_list argv;
};

// apply.rs: why a set of replacements was refused.
enum cli_fix_edit_error_kind : uint8_t {
    CLI_FIX_EDIT_ERROR_STALE,
    CLI_FIX_EDIT_ERROR_OUT_OF_RANGE,
    CLI_FIX_EDIT_ERROR_OVERLAP,
    CLI_FIX_EDIT_ERROR_UNREADABLE,
};
struct cli_fix_edit_error {
    enum cli_fix_edit_error_kind kind;
    struct slice actual;                        // stale
    size_t start, end, len;                     // out of range
    size_t first_start, first_end;              // overlap, the first range
    size_t second_start, second_end;            // overlap, the second range
    struct slice error;                         // unreadable
};
LIST(cli_fix_edit_error_list, struct cli_fix_edit_error);

// apply.rs: a file's new content, computed and checked but not yet written.
struct cli_fix_planned {
    struct slice file;
    struct slice before;
    struct slice after;
    struct slice bytes;
};

// replace.rs: why a file was not replaced. In every case the file is unchanged.
enum cli_fix_failure_kind : uint8_t {
    CLI_FIX_FAILURE_NONE,
    CLI_FIX_FAILURE_STALE,
    CLI_FIX_FAILURE_IO,
};
struct cli_fix_failure {
    enum cli_fix_failure_kind kind;
    struct slice stale;       // it changed after its edits were computed; this is its revision now
    struct file_error error;  // copying, writing, re-reading or renaming failed
};

// revision.rs: `sha256:` and the hex digest of the bytes.
struct slice cli_fix_revision(struct slice bytes);
// apply.rs: checks the edits to one file against its bytes and computes the new content.
bool cli_fix_plan_file(struct slice file, struct slice bytes, const struct diag_file_edit **edits,
                       uint32_t count, struct cli_fix_planned *planned, struct cli_fix_edit_error_list *errors);

// replace.rs: why replacing the file would part it from another name it has.
struct slice_option cli_fix_linked(const struct file_information *meta);
// replace.rs: replaces the file with `bytes` when it still has revision `before`. With `rehearse`,
// every step but the rename runs.
bool cli_fix_replace(struct slice path, const struct file_information *meta, struct slice before,
                     struct slice bytes, bool rehearse, struct cli_fix_failure *failure);

// file.rs: decides the file at `path` (resolved) for all its machine-applicable edits.
struct cli_fix_outcome cli_fix_decide_file(struct slice path, const struct diag_file_edit **edits,
                                           uint32_t count, bool dry_run);

// model.rs: the derivations of the items and the records.
struct cli_fix_row_list cli_fix_rows(const struct cli_fix_item_list *items);
struct cli_fix_counts cli_fix_counts_of(const struct cli_fix_item_list *items);
struct diag_diagnostic_list cli_fix_findings(const struct cli_fix_item_list *items,
                                             const struct cli_fix_row_list *rows, struct cli_fix_record_list records,
                                             struct cli_fix_producer producer);
struct json cli_fix_result_json(const struct cli_fix_item_list *items, const struct cli_fix_row_list *rows,
                                struct cli_fix_record_list records, bool dry_run);
struct slice cli_fix_text(const struct cli_fix_item_list *items, const struct cli_fix_row_list *rows);
struct cli_fix_next_list cli_fix_next_of(struct cli_fix_record_list records);
struct cli_fix_artifact_list cli_fix_artifacts(const struct cli_fix_row_list *rows);

// diag/src/lib.rs: a record for an id, with its class, severity and doc.
struct diag_diagnostic cli_fix_diagnostic_new(const struct id *id, struct slice message);
// `Applicability::describe`: the level for a person reading a terminal.
struct slice cli_fix_applicability_text(enum applicability applicability);
// `ops::help::step("fix", title)`: the command fix that reads what `fix` takes.
struct diag_fix cli_fix_help_step(struct slice title);

// records: the JSON form of the diagnostic record, as the serde derive of `exact_diag` gives it.
extern const struct serde_type cli_fix_diagnostic_wire;
bool cli_fix_record_read(const struct json *value, struct diag_diagnostic *out, struct slice *error);
// `serde_json::from_slice` of bytes that must be UTF-8.
bool cli_fix_json_parse(struct slice bytes, struct json *out, struct slice *error);
// `Range::in_text`: the range `start..end` of `text`, clamped back to character boundaries.
struct diag_range cli_fix_range_in_text(struct slice file, struct slice text, size_t start, size_t end);
#endif
