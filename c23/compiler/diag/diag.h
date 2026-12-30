// The diagnostic record (LLP 1172.025 A5): one record type for every layer.
#ifndef COMPILER_DIAG_H
#define COMPILER_DIAG_H
#include "../grants/grants.h"

// A file of a fixture's input or repaired tree.
struct fixture_file {
    struct slice path;
    struct u8_list bytes;
};

// What a record says about the command that reported it. The CLI's exit code follows the class:
// findings, usage, environment, internal error.
enum diag_class : uint8_t {
    // A problem in what was checked: the author's source, app or tree.
    DIAG_CLASS_FINDING,
    // The command was asked wrongly.
    DIAG_CLASS_USAGE,
    // The machine lacks something the command needs.
    DIAG_CLASS_ENVIRONMENT,
    // A defect in Exact itself.
    DIAG_CLASS_INTERNAL,
};

enum severity : uint8_t {
    SEVERITY_ERROR,
    // Counted only under `--strict` (LLP 1172.010 E6).
    SEVERITY_WARNING,
};

// A row of the diagnostic table.
struct id {
    struct slice name;
    enum diag_class class;
    enum severity severity;
    struct slice title;
};

struct fixture_file_list {
    struct fixture_file *at;
    uint32_t count, room;
};

// A row of the diagnostic table with its fixture.
struct diag_catalog_entry {
    struct id id;
    // The layer that produces the record; its tests check the fixture's record against what
    // it emits.
    struct slice layer;
    // The rule, in prose: what holds, and how to repair a breach.
    struct slice rule;
    // The failing input. For the CLI's ids, `command` is the command line.
    struct fixture_file_list input;
    // The record the input produces, as JSON.
    struct slice record;
    // The input after the first machine-applicable fix; empty when the record has none.
    struct fixture_file_list repaired;
};

// A byte range in a source, with the line and column of its start (both counted from 1, the
// column in characters) for a reader.
struct diag_range {
    struct slice file;
    size_t start;
    size_t end;
    size_t line;
    size_t column;
};

struct diag_related {
    struct diag_range range;
    struct slice note;
};

// The platform fact a record turns on, such as what a host does not support.
struct host_fact {
    struct slice host;
    struct slice fact;
};

// How safely a fix may be applied without a reader.
enum applicability : uint8_t {
    // Correct as it stands: `exact fix` applies it, an agent may run it.
    APPLICABILITY_MACHINE_APPLICABLE,
    // Likely right; read it first.
    APPLICABILITY_POSSIBLY_WRONG,
    // The next step, which a reader must complete.
    APPLICABILITY_NONE,
};

struct diag_file_edit_list {
    struct diag_file_edit *at;
    uint32_t count, room;
};

enum diag_action_kind : uint8_t {
    DIAG_ACTION_EDIT,
    DIAG_ACTION_COMMAND,
};
struct diag_action {
    enum diag_action_kind kind;
    union {
        // A structured edit. Each file names the revision it applies to.
        struct {
            struct diag_file_edit_list files;
        } edit;
        // A command to run, as its arguments. A command reads the state it acts on when
        // it runs, so it carries no revision.
        struct {
            struct slice_list argv;
        } command;
    };
};

struct diag_fix {
    struct slice title;
    enum applicability applicability;
    struct diag_action action;
};

struct diag_replacement_list {
    struct diag_replacement *at;
    uint32_t count, room;
};

// Replacements in one file, which apply only while the file's content has the given revision
// (`revision`).
struct diag_file_edit {
    struct slice file;
    struct slice revision;
    struct diag_replacement_list replacements;
};

// Replace bytes `start..end` with `text`.
struct diag_replacement {
    size_t start;
    size_t end;
    struct slice text;
};

struct diag_range_option {
    bool some;
    struct diag_range value;
};

struct diag_related_list {
    struct diag_related *at;
    uint32_t count, room;
};

struct host_fact_option {
    bool some;
    struct host_fact value;
};

struct diag_fix_list {
    struct diag_fix *at;
    uint32_t count, room;
};

struct diag_diagnostic_list {
    struct diag_diagnostic *at;
    uint32_t count, room;
};

// One problem, with the problems it caused grouped under it.
//
// Every field is always present in the JSON form (absent ones as `null` or `[]`), so a reader
// sees one shape.
struct diag_diagnostic {
    struct slice id;
    enum diag_class class;
    enum severity severity;
    struct slice message;
    // The authored range the problem is in.
    struct diag_range_option range;
    // What the author loses because of it, such as "Nothing ran."
    struct slice_option lost;
    struct slice_option expected;
    struct slice_option actual;
    struct diag_related_list related;
    struct host_fact_option host_fact;
    // At least one: a refusal carries its fix (P13).
    struct diag_fix_list fixes;
    struct slice doc;
    struct diag_diagnostic_list consequences;
};

struct diag_catalog_entry_list {
    struct diag_catalog_entry *at;
    uint32_t count, room;
};

struct id_list {
    struct id *at;
    uint32_t count, room;
};

#include "support.h"

// ---- exact-diag/out/catalog.rs ---

// Every row of the table, in table order.
extern const struct diag_catalog_entry_list CATALOG_ENTRIES;
// ---- exact-diag/out/ids.rs ---

// No verb was given
extern const struct id CLI_MISSING_VERB;
// The verb is not in the operation table
extern const struct id CLI_UNKNOWN_VERB;
// The verb does not run on that host
extern const struct id CLI_HOST_UNSUPPORTED;
// The command has more arguments than the verb takes
extern const struct id CLI_UNEXPECTED_ARGUMENT;
// The verb needs a host or target that was not given
extern const struct id CLI_MISSING_ARGUMENT;
// The flag is not one the verb takes
extern const struct id CLI_UNKNOWN_FLAG;
// exact failed inside itself
extern const struct id CLI_INTERNAL;
// An argument is not UTF-8
extern const struct id CLI_ARGUMENT_ENCODING;
// The result could not be printed
extern const struct id CLI_OUTPUT_FAILED;
// No diagnostic has that id
extern const struct id EXPLAIN_UNKNOWN_ID;
// A file is not replaceable whole, or replacing it failed
extern const struct id FIX_IO_FAILED;
// The records file cannot be read as records
extern const struct id FIX_RECORDS_MALFORMED;
// A file changed after its fix was computed
extern const struct id FIX_STALE_REVISION;
// An edit does not fit its file
extern const struct id FIX_EDIT_INVALID;
// An edit needs a reader
extern const struct id FIX_NOT_MACHINE_APPLICABLE;
// An error record has no edit to apply
extern const struct id FIX_UNREPAIRED;
// No LLP governs the path
extern const struct id GOVERNS_UNGOVERNED;
// A citation names an LLP with no document
extern const struct id GOVERNS_UNKNOWN_LLP;
// A file governs reads does not hold to its form
extern const struct id GOVERNS_MALFORMED;
// No design record answers here
extern const struct id GOVERNS_NO_RECORD;
// A named argument's value is not of its type
extern const struct id CLI_ARGUMENT_MALFORMED;
// No app the session can run
extern const struct id SESSION_NO_APP;
// No session runs for this app
extern const struct id SESSION_NOT_RUNNING;
// No node carries the test id
extern const struct id SESSION_NO_TARGET;
// No selected node is mounted
extern const struct id SESSION_NO_SELECTION;
// The edit differs from the expectation
extern const struct id SESSION_EXPECTATION;
// The host has no accepted source edit to undo
extern const struct id SESSION_NOTHING_TO_UNDO;
// The source file changed since the edit
extern const struct id SESSION_SOURCE_MOVED;
// The app's engine refused the operation
extern const struct id SESSION_REFUSED;
// The restore abandoned this request's release
extern const struct id SESSION_STALE_GENERATION;
// The arguments do not make one request
extern const struct id SESSION_CONFLICTING_ARGUMENTS;
// The wait's condition did not hold within its bound
extern const struct id SESSION_WAIT_MISSED;
// The checkpoint is not on this session's journal
extern const struct id SESSION_UNKNOWN_CHECKPOINT;
// Replaying the checkpoint gave other turn records
extern const struct id SESSION_NOT_REPRODUCED;
// The record does not answer for the subject
extern const struct id SESSION_WHY_UNANSWERED;
// A fact the app does not hold
extern const struct id VERIFY_FALSE;
// Verification coverage is incomplete
extern const struct id VERIFY_INCOMPLETE;
// An action reads a state after it assigns that state
extern const struct id ANALYZE_READ_AFTER_ASSIGN;
// A control has no accessible name
extern const struct id LOWER_CONTROL_UNNAMED;
// A control shows only an image with no name
extern const struct id LOWER_CONTROL_IMAGE_UNNAMED;
// `press` on an element that is no control
extern const struct id LOWER_PRESS_NOT_CONTROL;
// Board unknown refusal
extern const struct id STUDIO_UNKNOWN;
// Board declared refusal
extern const struct id STUDIO_DECLARED;
// Board no-host refusal
extern const struct id STUDIO_NO_HOST;
// Board live-bound refusal
extern const struct id STUDIO_LIVE_BOUND;
// Board not-reproduced refusal
extern const struct id STUDIO_NOT_REPRODUCED;
// Board edit refusal
extern const struct id STUDIO_EDIT;
// An inherited dial supplies no value to compute with
extern const struct id FORMA_INHERIT_COMPUTED;
// A text field shows nothing on iOS
extern const struct id LOWER_FIELD_INVISIBLE;
// An evaluation may exceed the list-step limit
extern const struct id LOWER_TERMINATION_BOUND;
// No app.contract in the current directory
extern const struct id DEV_NO_APP;
// `exact dev` could not build or launch the app
extern const struct id DEV_REFUSED;
// Contract compiler check reported an error
extern const struct id CHECK_FINDING;
// Contract compiler check reported a warning
extern const struct id CHECK_WARNING;
// Contract source file is not formatted
extern const struct id FMT_UNFORMATTED;
// Release iOS builds require per-app catalogue linking
extern const struct id BUILD_RELEASE_REQUIRES_CATALOGUE_LINK;
// The developer host is missing a build prerequisite
extern const struct id BUILD_HOST_UNAVAILABLE;
// Code signing is unavailable on this host
extern const struct id BUILD_SIGNING_UNAVAILABLE;
// The app cannot be stamped onto the prebuilt iOS development host
extern const struct id BUILD_STAMP_REFUSED;
// Feedback session has unexplained blocking receipts
extern const struct id FEEDBACK_AUDIT_INCOMPLETE;
// This CLI cannot publish an OTA update
extern const struct id PUSH_UNAVAILABLE;
// The candidate fails OTA persisted-state compatibility
extern const struct id PUSH_EVOLUTION_REFUSED;
// The Android builder could not package the app
extern const struct id BUILD_ANDROID_REFUSED;
// The Mac build cannot safely publish the entitlements plist
extern const struct id BUILD_ENTITLEMENTS_CONFLICT;
// No package producer is installed
extern const struct id BUILD_PRODUCER_UNAVAILABLE;
// The update comparison could not complete
extern const struct id PUSH_UPDATE_REFUSED;
// Offline update signing could not complete
extern const struct id SIGN_REFUSED;
// Every id, in table order.
extern const struct id_list IDS_ALL;
#endif
