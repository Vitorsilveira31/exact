// cli/src/ops/explain.rs and diag/src/catalog.rs: `exact explain`.
//
// Everything here allocates from the arena the caller has open (`arena_begin`), and nothing is
// released until `arena_end`.
#ifndef EXACT_SELECTION_CLI_EXPLAIN_H
#define EXACT_SELECTION_CLI_EXPLAIN_H
#include "../base/common.h"
#include "cli-op.h"

// What `exact explain [id]` found: the result object and the terminal text, as the Rust
// `Outcome` carries them.
struct cli_explain_result {
    // False when the target names no diagnostic id; the caller builds the refusal.
    bool found;
    // `{"entries": [...]}`: every id's summary, or the one entry explained.
    struct json result;
    // The text of `exact explain` (the list) or of `exact explain <id>` (the entry).
    struct slice text;
};

// `exact explain` when `has_target` is false, otherwise `exact explain <target>`. With a target
// that names no id it returns `found` false and leaves `result` and `text` zeroed.
struct cli_explain_result cli_explain_run(bool has_target, struct slice target);

// Every id the list knows: the diagnostic table's, then the Contract compiler's, in the order
// the text prints them. The caller uses it to name the nearest id in a refusal.
struct slice_list cli_explain_ids(void);
#endif
