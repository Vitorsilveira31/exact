// cli/governs/src/*.rs and piece-table/src/*.rs: what governs a path.
#ifndef EXACT_SELECTION_CLI_GOVERNS_H
#define EXACT_SELECTION_CLI_GOVERNS_H
#include "../base/common.h"
#include "../base/outside.h"
#include "../base/file.h"
#include "../diag/diag.h"
#include "cli-op.h"

// ---- piece-table/src/lib.rs ---------------------------------------------------------

static inline struct slice piece_table_source_review(void) {
    return TEXT("llp/1177.010.000-reviewing-source-growth.principle.md");
}
bool piece_table_under(struct slice path, struct slice prefix);

struct piece_table_growth {
    int64_t count;
    struct slice reason;
};
LIST(piece_table_growth_list, struct piece_table_growth);

struct piece_table_row {
    bool has_base;
    int64_t base;
    bool has_growth;
    struct piece_table_growth_list growth;
    struct json metadata;
    bool has_total;
    size_t total;
};
MAP(piece_table_rows, struct slice, struct piece_table_row, slice_order);

// piece-table/src/revision.rs
struct piece_table_revision {
    struct piece_table_rows rows;
    struct slice_size_map checked_ceilings;
    struct slice_list failures;
};

bool piece_table_validate(struct slice text, struct slice *error);
bool piece_table_ceilings(struct slice text, struct slice_size_map *out, struct slice *error);
bool piece_table_transition(struct slice before, struct slice after, struct slice *error);
bool piece_table_ceiling(struct json row, bool *some, size_t *out, struct slice *error);
bool piece_table_revision_transition(struct slice before, struct slice after, struct slice message,
                                     struct piece_table_revision *out, struct slice *error);
bool piece_table_revision_transition_retiring(struct slice before, struct slice after, struct slice message,
                                              const struct slice_set *retired, struct piece_table_revision *out,
                                              struct slice *error);
struct slice_option piece_table_revision_source_owner(const struct piece_table_revision *revision, struct slice file);

// piece-table/src/source.rs
bool piece_table_is_counted(struct slice file);
size_t piece_table_source_lines(struct slice file, struct slice text);

// ---- cli/governs/src/record.rs ------------------------------------------------------

enum governs_status : uint8_t { GOVERNS_STATUS_HOLDS, GOVERNS_STATUS_FAILS, GOVERNS_STATUS_UNMEASURED };

struct governs_pattern {
    struct slice text;
    size_t line;
};
LIST(governs_pattern_list, struct governs_pattern);

struct governs_property {
    struct slice id, statement;
    struct slice_option check;
    enum governs_status status;
    size_t line;
};
LIST(governs_property_list, struct governs_property);

struct governs_document {
    struct slice number, file, title, stated;
    bool stub;
    struct governs_pattern_list governs;
    struct slice_list supersedes, superseded_by;
    struct governs_property_list properties;
};
LIST(governs_document_list, struct governs_document);

struct governs_problem {
    struct diag_range range;
    struct slice message;
};
LIST(governs_problem_list, struct governs_problem);

struct governs_record {
    struct governs_document_list documents;
    struct governs_problem_list problems;
    struct slice_u32_map by_number;
};

const char *governs_status_word(enum governs_status status);
struct diag_range governs_range_in_text(struct slice file, struct slice text, size_t start, size_t end);
bool governs_is_number(struct slice text);
bool governs_pattern_is_dir(const struct governs_pattern *pattern);
bool governs_pattern_contains(const struct governs_pattern *pattern, struct slice path);
bool governs_pattern_within(const struct governs_pattern *pattern, struct slice path);
bool governs_record_read(struct slice root, struct governs_record *out, struct slice *error);
struct governs_record governs_record_parse(struct slice_slice_pair_list files);
const struct governs_document *governs_record_get(const struct governs_record *record, struct slice number);

// ---- cli/governs/src/cite.rs --------------------------------------------------------

struct governs_cite {
    struct slice number;
    struct slice_option section;
    size_t start, end;
};
LIST(governs_cite_list, struct governs_cite);
struct governs_cite_list governs_cite_scan(struct slice text);

// ---- cli/governs/src/tree.rs --------------------------------------------------------

struct slice_option governs_find_root(struct slice cwd);
struct slice_option governs_relative(struct slice root, struct slice cwd, struct slice arg);

struct governs_ignore {
    struct slice_list names, suffixes;
};
struct governs_ignore governs_ignore_read(struct slice root);
bool governs_ignore_skips(const struct governs_ignore *ignore, struct slice name);

enum governs_kind : uint8_t { GOVERNS_KIND_FILE, GOVERNS_KIND_DIRECTORY, GOVERNS_KIND_ABSENT };
enum governs_kind governs_kind_of(struct slice root, struct slice rel);
const char *governs_kind_word(enum governs_kind kind);

enum governs_source : uint8_t { GOVERNS_SOURCE_GIT, GOVERNS_SOURCE_WALK };
const char *governs_source_word(enum governs_source source);

struct governs_listing {
    struct slice_list files;
    enum governs_source source;
};
struct governs_listing governs_tree_files(struct slice root, struct slice rel);

// ---- cli/governs/src/copied.rs ------------------------------------------------------

struct governs_malformed {
    struct slice file, message;
};
LIST(governs_malformed_list, struct governs_malformed);

struct governs_copy {
    struct slice path, from, oracle, check;
    bool gate;
    struct slice file;
};
LIST(governs_copy_list, struct governs_copy);

bool governs_copy_touches(const struct governs_copy *copy, struct slice path);
void governs_copied_read(struct slice root, struct governs_copy_list *copies,
                         struct governs_malformed_list *malformed);

enum governs_owner_kind : uint8_t { GOVERNS_OWNER_ABSENT, GOVERNS_OWNER_ENTRY, GOVERNS_OWNER_MALFORMED };
struct governs_owner {
    enum governs_owner_kind kind;
    struct json entry;
    struct governs_malformed malformed;
};
struct governs_owner governs_copied_owner(struct slice root, struct slice path);

// ---- cli/governs/src/discover.rs ----------------------------------------------------

struct governs_test {
    struct slice name;
    bool ignored;
};
LIST(governs_test_list, struct governs_test);

enum governs_target_kind : uint8_t {
    GOVERNS_TARGET_LIB,
    GOVERNS_TARGET_BIN,
    GOVERNS_TARGET_TEST,
    GOVERNS_TARGET_EXAMPLE,
};

struct governs_target {
    enum governs_target_kind kind;
    struct slice name;
    bool harness, by_default;
    struct slice_list required;
    struct governs_test_list tests;
};
LIST(governs_target_list, struct governs_target);

struct governs_package {
    struct governs_target_list targets;
    struct slice_slice_list_map features;
    struct slice_option default_run;
};
bool governs_discover_package(struct slice dir, struct governs_package *out, struct slice *error);

// ---- cli/governs/src/checks.rs ------------------------------------------------------

LIST(governs_package_ptr_list, struct governs_package *);
struct governs_workspace {
    struct slice root;
    struct slice_slice_map packages;
    struct slice_u32_map loaded_index;
    struct governs_package_ptr_list loaded;
};
bool governs_workspace_read(struct slice root, struct governs_workspace *out, struct slice *error);
struct slice_option governs_workspace_package(const struct governs_workspace *workspace, struct slice name);
bool governs_workspace_resolve(struct governs_workspace *workspace, struct slice check, struct slice *error);
bool governs_workspace_resolve_piece(struct governs_workspace *workspace, struct slice command, struct slice *error);

// ---- cli/governs/src/answer.rs ------------------------------------------------------

enum governs_scope : uint8_t { GOVERNS_SCOPE_PATH, GOVERNS_SCOPE_WITHIN };

struct governs_property_answer {
    struct slice id, statement;
    struct slice_option check;
    struct slice status;
};
LIST(governs_property_answer_list, struct governs_property_answer);

struct governs_governing {
    struct slice number, title, file, status, stated;
    enum governs_scope scope;
    struct slice_list patterns, supersedes, superseded_by;
    struct governs_property_answer_list properties;
};
LIST(governs_governing_list, struct governs_governing);

struct governs_decision {
    struct slice number, title, status;
    size_t sites;
    struct slice_list sections;
};
LIST(governs_decision_list, struct governs_decision);

struct governs_check {
    struct slice command;
    struct bool_option gate;
    struct slice_list judges;
};
LIST(governs_check_list, struct governs_check);

LIST(governs_range_list, struct diag_range);

struct governs_unknown {
    struct slice number;
    struct governs_range_list sites;
};
LIST(governs_unknown_list, struct governs_unknown);

struct governs_answer {
    struct slice path;
    struct slice kind;
    size_t files_read;
    enum governs_source files_from;
    struct governs_governing_list documents;
    struct governs_decision_list decisions;
    struct governs_check_list checks;
    struct json owner;
    struct governs_unknown_list unknown;
    struct governs_malformed_list malformed;
};

struct governs_governing_list governs_governing(const struct governs_record *record, struct slice path);
void governs_decisions(struct slice root, const struct governs_record *record, const struct slice_list *files,
                       struct governs_decision_list *decisions, struct governs_unknown_list *unknown);
struct governs_check_list governs_checks(const struct governs_governing_list *documents,
                                         const struct governs_copy_list *copies, struct slice path);
struct governs_answer governs_answer_for(struct slice root, const struct governs_record *record, struct slice path);
struct json governs_answer_json(const struct governs_answer *answer);

// ---- cli/governs/src/cli.rs ---------------------------------------------------------

struct slice governs_render(const struct governs_answer *answer, struct slice asked);
struct json_list governs_findings(const struct governs_answer *answer, const struct governs_record *record);
struct cli_outcome cli_governs_run(struct slice_option target, struct slice cwd);
#endif
